#pragma once

#include <ArduinoJson.h>
#include <stdint.h>
#include <time.h>

constexpr uint8_t MAX_PRESET_STEPS = 4;

struct PresetStep {
  bool beforeEnd;
  uint16_t minutes;
  uint8_t temp;
};

struct PresetSteps {
  PresetStep items[MAX_PRESET_STEPS]{};
  uint8_t count = 0;

  bool read(JsonVariantConst value, int minimum, int maximum) {
    count = 0;
    if (value.isUnbound()) return true;
    if (!value.is<JsonArrayConst>() || value.size() > MAX_PRESET_STEPS) return false;
    for (JsonVariantConst entry : value.as<JsonArrayConst>()) {
      const bool beforeEnd = !entry["beforeEnd"].isUnbound();
      const auto minutes = entry[beforeEnd ? "beforeEnd" : "afterStart"];
      const auto temp = entry["temp"];
      if (entry.size() != 2 || !minutes.is<int>() || minutes < 1 || minutes > 1439 ||
          !temp.is<int>() || temp < minimum || temp > maximum) return false;
      items[count++] = {beforeEnd, minutes.as<uint16_t>(), temp.as<uint8_t>()};
    }
    return true;
  }

  void write(JsonObject profile) const {
    if (!count) return;
    JsonArray steps = profile["steps"].to<JsonArray>();
    for (uint8_t i = 0; i < count; ++i) {
      JsonObject step = steps.add<JsonObject>();
      step[items[i].beforeEnd ? "beforeEnd" : "afterStart"] = items[i].minutes;
      step["temp"] = items[i].temp;
    }
  }
};

enum class SleepPresetAction : uint8_t { Off, Temp };

struct PresetEvent {
  time_t epoch;
  SleepPresetAction action;
  uint8_t temp;
};

// Freeze the run at startup so editing a profile only affects future runs.
class PresetSchedule {
 public:
  void start(time_t now, const PresetSteps &steps, PresetEvent end) {
    index = count = 0;
    for (uint8_t i = 0; i < steps.count; ++i) {
      const auto &step = steps.items[i];
      const time_t offset = step.minutes * 60L;
      const time_t epoch = step.beforeEnd ? end.epoch - offset : now + offset;
      if (epoch >= end.epoch) continue;
      // Stable order makes the last configured step win a tie.
      uint8_t pos = count++;
      while (pos && events[pos - 1].epoch > epoch) {
        events[pos] = events[pos - 1];
        --pos;
      }
      events[pos] = {epoch, SleepPresetAction::Temp, step.temp};
    }
    events[count++] = end;
  }

  bool active() const { return index < count; }
  const PresetEvent &next() const { return events[index]; }
  const PresetEvent &last() const { return events[count - 1]; }

  // Late starts and clock jumps only need one IR command.
  bool takeDue(time_t now, PresetEvent &due) {
    if (!active() || next().epoch > now) return false;
    do {
      due = events[index++];
    } while (active() && next().epoch <= now);
    return true;
  }

 private:
  PresetEvent events[MAX_PRESET_STEPS + 1]{};
  uint8_t index = 0;
  uint8_t count = 0;
};
