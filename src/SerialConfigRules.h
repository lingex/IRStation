#pragma once
#include <ArduinoJson.h>

namespace SerialConfigRules {
inline bool fail(String &error, const char *field, const char *rule) {
  error = String(field) + " " + rule;
  return false;
}
inline bool text(JsonVariantConst value, const char *field, size_t limit, String &error) {
  return value.isNull() || (value.is<const char *>() && value.as<String>().length() <= limit) ||
         fail(error, field, "must be a string within its byte limit");
}
inline bool object(JsonVariantConst value, const char *field, String &error) {
  return value.isNull() || value.is<JsonObjectConst>() || fail(error, field, "must be an object");
}
inline bool integer(JsonVariantConst value, const char *field, int low, int high, String &error) {
  return value.isNull() || (value.is<int>() && value.as<int>() >= low && value.as<int>() <= high) ||
         fail(error, field, "must be an integer in the supported range");
}
inline bool checkBoolean(JsonVariantConst value, const char *field, String &error) {
  return value.isNull() || value.is<bool>() || fail(error, field, "must be a boolean");
}
inline bool time(JsonVariantConst value, const char *field, String &error) {
  if (value.isNull()) return true;
  const String v = value.as<String>();
  return (value.is<const char *>() && v.length() == 5 && v[2] == ':' &&
          v[0] >= '0' && v[0] <= '2' && v[1] >= '0' && v[1] <= '9' &&
          v[3] >= '0' && v[3] <= '5' && v[4] >= '0' && v[4] <= '9' &&
          v.substring(0, 2).toInt() < 24) || fail(error, field, "must use HH:MM (00:00-23:59)");
}
}
