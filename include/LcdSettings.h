#pragma once

#include <stdint.h>
#include <stdio.h>
#include <time.h>

struct LcdBrightness {
  uint8_t active;
  uint8_t idle;
};

struct LcdSettings {
  LcdBrightness brightness = {45, 10};
  LcdBrightness night = {35, 0};
  uint16_t nightStart = 23 * 60;
  uint16_t nightEnd = 7 * 60 + 55;
};

inline bool lcdNightAtMinute(uint16_t minute, const LcdSettings &settings) {
  if (settings.nightStart == settings.nightEnd) return false;
  if (settings.nightStart < settings.nightEnd) {
    return minute >= settings.nightStart && minute < settings.nightEnd;
  }
  return minute >= settings.nightStart || minute < settings.nightEnd;
}

inline uint8_t lcdBrightnessForState(const LcdSettings &settings, bool night, bool active, bool power) {
  const LcdBrightness &profile = night ? settings.night : settings.brightness;
  return active ? profile.active : (power ? profile.idle : 0);
}

inline const char *lcdDaySuffix(uint8_t day) {
  if (day >= 11 && day <= 13) return "th";
  switch (day % 10) {
    case 1: return "st";
    case 2: return "nd";
    case 3: return "rd";
    default: return "th";
  }
}

inline void formatLcdDateTime(char *buffer, size_t size, const struct tm &localTime) {
  constexpr const char *months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  snprintf(buffer, size, "%02d:%02d  %s,%d%s", localTime.tm_hour, localTime.tm_min,
           months[localTime.tm_mon], localTime.tm_mday, lcdDaySuffix(localTime.tm_mday));
}
