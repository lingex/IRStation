#include "SleepPreset.h"
#include <cassert>
#include <string>

// Host test. Include include/ and the ArduinoJson src/ directory.
int main() {
  JsonDocument doc;
  PresetSteps steps;
  auto read = [&](const char *json) {
    assert(!deserializeJson(doc, json));
    return steps.read(doc["steps"], 16, 30);
  };
  assert(read("{}") && !steps.count);
  assert(steps.read(doc.as<JsonVariantConst>()["preset"]["weekday"]["cool"]["steps"], 16, 30));
  assert(read(R"({"steps":[]})") && !steps.count);
  assert(!read(R"({"steps":null})"));
  assert(!read(R"({"steps":{}})"));
  assert(!read(R"({"steps":[{"temp":26}]})"));
  assert(!read(R"({"steps":[{"afterStart":1,"beforeEnd":20,"temp":25}]})"));
  assert(!read(R"({"steps":[{"beforeEnd":0,"temp":25}]})"));
  assert(!read(R"({"steps":[{"afterStart":1440,"temp":25}]})"));
  assert(!read(R"({"steps":[{"afterStart":1.5,"temp":25}]})"));
  assert(!read(R"({"steps":[{"beforeEnd":30,"temp":31}]})"));
  assert(!read(R"({"steps":[{},{},{},{},{}]})"));

  PresetSchedule run;
  PresetEvent due{};
  const time_t now = 1700000000;
  const PresetEvent off{now + 120 * 60, SleepPresetAction::Off, 0};
  assert(read("{}"));
  run.start(now, steps, off);
  assert(!run.takeDue(off.epoch - 1, due));
  assert(run.takeDue(off.epoch, due) && due.action == SleepPresetAction::Off && !run.active());

  const char *mixed = R"({"steps":[{"beforeEnd":30,"temp":27},{"afterStart":10,"temp":26},{"afterStart":120,"temp":19},{"beforeEnd":120,"temp":24}]})";
  assert(read(mixed));
  JsonDocument saved;
  steps.write(saved.to<JsonObject>());
  std::string text;
  serializeJson(saved, text);
  assert(text == mixed);
  run.start(now, steps, off);
  assert(run.takeDue(now, due) && due.temp == 24);
  assert(run.next().epoch == now + 600 && run.next().temp == 26);
  assert(run.takeDue(off.epoch - 1800, due) && due.temp == 27);
  assert(run.next().action == SleepPresetAction::Off);
  assert(run.takeDue(off.epoch, due) && !run.active());

  // Starting 15 minutes before the end immediately applies the latest
  // beforeEnd. The 10 minute step is still due, the 120 minute step is skipped.
  run.start(off.epoch - 900, steps, off);
  assert(run.takeDue(off.epoch - 900, due) && due.temp == 27);
  assert(run.next().epoch == off.epoch - 300 && run.next().temp == 26);
  assert(run.takeDue(off.epoch, due) && due.action == SleepPresetAction::Off && !run.active());

  assert(read(R"({"steps":[{"beforeEnd":30,"temp":27},{"afterStart":90,"temp":28}]})"));
  run.start(now, steps, {off.epoch, SleepPresetAction::Temp, 25});
  assert(run.takeDue(off.epoch - 1800, due) && due.temp == 28);
  assert(!run.takeDue(off.epoch - 1, due));
  assert(run.takeDue(off.epoch, due) && due.temp == 25 && !run.active());
}
