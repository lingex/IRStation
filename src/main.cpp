#include "SerialConfigRules.h"
#include <EasyConfigMaintenance.h>
#include <Arduino.h>
#include <ArduinoOTA.h>
#include <ArduinoJson.h>
#include "Checksum.h"
#include "LcdSettings.h"
#include "SleepPreset.h"
#include "WebPage.h"
#include <LittleFS.h>
#include <IRac.h>
#include <IRrecv.h>
#include <IRremoteESP8266.h>
#include <IRutils.h>
#include "IrCapture.h"
#include <OneButton.h>
#include <U8g2lib.h>
#include <WebServer.h>
#include <WiFi.h>
#include <EasyWiFi.h>
#include <ESPmDNS.h>
#include <driver/gpio.h>
#include <esp_app_desc.h>
#include <esp_app_format.h>
#include <esp_ota_ops.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <time.h>

#ifndef ESP_ARDUINO_VERSION_MAJOR
#define ESP_ARDUINO_VERSION_MAJOR 2
#endif

#if __has_include("secrets.h")
#include "secrets.h"
#endif

EasyConfigMaintenance serialConfig(Serial, LittleFS, 16384);

#ifndef WIFI_SSID
#define WIFI_SSID ""
#endif

#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD ""
#endif

#ifndef IRSTATION_AP_SSID
#define IRSTATION_AP_SSID "IRStation"
#endif

#ifndef IRSTATION_AP_PASSWORD
#define IRSTATION_AP_PASSWORD "12345678"
// Preserve the OTA credential used by the existing PlatformIO environment.
#ifndef IRSTATION_OTA_PASSWORD
#define IRSTATION_OTA_PASSWORD "irbox"
#endif
#endif

#ifndef IRSTATION_OTA_PASSWORD
#define IRSTATION_OTA_PASSWORD IRSTATION_AP_PASSWORD
#endif

#ifndef DEFAULT_AC_PROTOCOL
#define DEFAULT_AC_PROTOCOL "GREE"
#endif

#ifndef DEFAULT_AC_MODEL
#define DEFAULT_AC_MODEL 1
#endif

#ifndef ESPNOW_CHANNEL
#define ESPNOW_CHANNEL 1
#endif

constexpr uint8_t PIN_IR_OUT = 1;
constexpr uint8_t PIN_IR_IN = 3;
constexpr uint8_t PIN_LCD_RST = 4;
constexpr uint8_t PIN_LCD_DC = 5;
constexpr uint8_t PIN_LCD_SCK = 6;
constexpr uint8_t PIN_LCD_SDA = 7;
constexpr uint8_t PIN_LCD_BL = 8;
constexpr uint8_t PIN_BTN1 = 9;
constexpr uint8_t PIN_BTN2 = 0;
constexpr uint8_t PIN_LED = 10;

constexpr bool LCD_BACKLIGHT_ACTIVE_LOW = true;
constexpr uint8_t LCD_BACKLIGHT_PWM_BITS = 8;
constexpr uint16_t LCD_BACKLIGHT_PWM_HZ = 5000;
constexpr uint16_t LCD_BACKLIGHT_PWM_MAX = (1U << LCD_BACKLIGHT_PWM_BITS) - 1;
constexpr uint8_t LCD_BACKLIGHT_MIN_BRIGHTNESS = 0;
constexpr uint8_t LCD_BACKLIGHT_MAX_BRIGHTNESS = 100;
constexpr uint32_t BACKLIGHT_IDLE_MS = 15UL * 1000UL;
constexpr uint32_t DISPLAY_REFRESH_MS = 1000UL;
constexpr uint32_t BUTTON_DEBOUNCE_MS = 40UL;
constexpr uint32_t BUTTON_LONG_PRESS_MS = 800UL;
constexpr uint32_t CONFIG_SAVE_DELAY_MS = 5UL * 1000UL;
constexpr uint16_t LCD_NOTICE_MS = 2200;
constexpr uint16_t LCD_NOTICE_SHORT_MS = 1400;
constexpr uint8_t DEFAULT_WEEKDAY_SLEEP_HOUR = 7;
constexpr uint8_t DEFAULT_WEEKDAY_SLEEP_MINUTE = 50;
constexpr uint8_t DEFAULT_WEEKEND_SLEEP_HOUR = 8;
constexpr uint8_t DEFAULT_WEEKEND_SLEEP_MINUTE = 0;
constexpr uint8_t DEFAULT_SLEEP_START_TEMP = 25;
constexpr uint8_t DEFAULT_SLEEP_TARGET_TEMP = 27;
constexpr uint8_t TEMP_MIN_C = 18;
constexpr uint8_t TEMP_MAX_C = 35;
constexpr uint16_t IR_CAPTURE_BUFFER_SIZE = 1024;
constexpr uint8_t IR_CAPTURE_TIMEOUT_MS = 50;
constexpr uint8_t IR_RX_EVENT_QUEUE_SIZE = 8;
constexpr uint8_t IR_RAW_HISTORY_SIZE = 3;
constexpr size_t IR_RX_SUMMARY_MAX_LENGTH = 320;
constexpr size_t ESPNOW_MAX_PAYLOAD_SIZE = 250;
constexpr uint8_t ESPNOW_DEBUG_MSG_COUNT = 3;
constexpr const char *CONFIG_FILE = "/config.json";
constexpr const char *CONFIG_TEMP_FILE = "/config.tmp";
constexpr const char *CONFIG_BACKUP_FILE = "/config.bak";
constexpr size_t CONFIG_FILE_MAX_SIZE = 16 * 1024;
constexpr uint16_t DEVICE_RESTART_DELAY_MS = 1000;
constexpr const char *DEFAULT_DEVICE_ID = "IRStation";

U8G2_ST7567_ERC12864_F_4W_SW_SPI u8g2(
    U8G2_R0,
    PIN_LCD_SCK,
    PIN_LCD_SDA,
    U8X8_PIN_NONE,
    PIN_LCD_DC,
    PIN_LCD_RST);

WebServer server(80);
IRac ac(PIN_IR_OUT);
IRrecv irrecv(PIN_IR_IN, IR_CAPTURE_BUFFER_SIZE, IR_CAPTURE_TIMEOUT_MS, true);
decode_results irResults;

struct AirState {
  bool power = false;
  uint8_t temp = 26;
  String mode = "cool";
  String fan = "auto";
  bool swing = false;
  bool displayLight = true;
};

struct IrRxEvent {
  uint32_t sequence = 0;
  uint32_t receivedMs = 0;
  String timestamp;
  uint16_t bits = 0;
  uint16_t rawlen = 0;
  ircapture::Result frame = ircapture::Result::Normal;
  String hex;
  String protocol;
  String summary;
  String error;
  AirState state;
  int16_t model = -1;
  bool acDecoded = false;
  bool noise = false;
};

struct AcCapabilities {
  const char *protocol;
  uint8_t tempMin;
  uint8_t tempMax;
  uint8_t manualFanMax;
  bool supportsSwing;
  bool supportsLight;
};

struct AcModelOption {
  decode_type_t protocol;
  int16_t value;
  const char *name;
  bool isDefault;
};

enum class SleepPresetKind : uint8_t {
  None,
  Weekday,
  Weekend,
};

enum class SleepPresetMode : uint8_t {
  Cool,
  Heat,
};

struct SleepPresetProfile {
  uint8_t startTemp = DEFAULT_SLEEP_START_TEMP;
  uint8_t actionHour = DEFAULT_WEEKDAY_SLEEP_HOUR;
  uint8_t actionMinute = DEFAULT_WEEKDAY_SLEEP_MINUTE;
  uint8_t targetTemp = DEFAULT_SLEEP_TARGET_TEMP;
  PresetSteps steps;
};

AirState air;
AirState editAir;
IrRxEvent irRxEvents[IR_RX_EVENT_QUEUE_SIZE];
ircapture::Pulses<IR_CAPTURE_BUFFER_SIZE> irPulseHistory[IR_RAW_HISTORY_SIZE];
uint8_t irPulseNext = 0;
bool irLearningBlocked = false;
IrRxEvent lastValidIrRx;
OneButton button1(PIN_BTN1, true, true);
OneButton button2(PIN_BTN2, true, true);

enum class SettingItem : uint8_t {
  Mode,
  Temp,
  Fan,
  Swing,
  Light,
  DayActive,
  DayIdle,
  NightActive,
  NightIdle,
  Count,
};

enum class LcdNoticeKind : uint8_t {
  Info,
  Success,
  Warning,
  Error,
};

constexpr const char *MODE_VALUES[] = {"auto", "cool", "heat", "dry", "fan"};
constexpr const char *FAN_VALUES[] = {"auto", "1", "2", "3", "4", "5"};
constexpr uint8_t MODE_VALUE_COUNT = sizeof(MODE_VALUES) / sizeof(MODE_VALUES[0]);
constexpr uint8_t FAN_VALUE_COUNT = sizeof(FAN_VALUES) / sizeof(FAN_VALUES[0]);
constexpr uint8_t SETTING_ITEM_COUNT = static_cast<uint8_t>(SettingItem::Count);

constexpr AcCapabilities DEFAULT_CAPABILITIES = {"*", 16, 30, 3, true, false};
constexpr AcCapabilities PROTOCOL_CAPABILITIES[] = {
    {"GREE", 16, 30, 3, true, true},
    {"KELVINATOR", 16, 30, 5, true, true},
};
constexpr uint8_t PROTOCOL_CAPABILITY_COUNT = sizeof(PROTOCOL_CAPABILITIES) / sizeof(PROTOCOL_CAPABILITIES[0]);

constexpr AcModelOption AC_MODEL_OPTIONS[] = {
    {decode_type_t::ARGO, 1, "WREM2", true},
    {decode_type_t::ARGO, 2, "WREM3", false},
    {decode_type_t::FUJITSU_AC, 1, "ARRAH2E", true},
    {decode_type_t::FUJITSU_AC, 2, "ARDB1", false},
    {decode_type_t::FUJITSU_AC, 3, "ARREB1E", false},
    {decode_type_t::FUJITSU_AC, 4, "ARJW2", false},
    {decode_type_t::FUJITSU_AC, 5, "ARRY4", false},
    {decode_type_t::FUJITSU_AC, 6, "ARREW4E", false},
    {decode_type_t::GREE, 1, "YAW1F", true},
    {decode_type_t::GREE, 2, "YBOFB", false},
    {decode_type_t::GREE, 3, "YX1FSF", false},
    {decode_type_t::HAIER_AC176, 1, "V9014557-A", true},
    {decode_type_t::HAIER_AC176, 2, "V9014557-B", false},
    {decode_type_t::HITACHI_AC1, 1, "R-LT0541-HTA-A", true},
    {decode_type_t::HITACHI_AC1, 2, "R-LT0541-HTA-B", false},
    {decode_type_t::LG, 1, "GE6711AR2853M", true},
    {decode_type_t::LG, 5, "LG6711A20083V", false},
    {decode_type_t::LG2, 2, "AKB75215403", true},
    {decode_type_t::LG2, 3, "AKB74955603", false},
    {decode_type_t::LG2, 4, "AKB73757604", false},
    {decode_type_t::MIRAGE, 1, "KKG9A-C1", true},
    {decode_type_t::MIRAGE, 2, "KKG29A-C1", false},
    {decode_type_t::PANASONIC_AC, 1, "LKE", false},
    {decode_type_t::PANASONIC_AC, 2, "NKE", false},
    {decode_type_t::PANASONIC_AC, 3, "DKE/PKR", false},
    {decode_type_t::PANASONIC_AC, 4, "JKE", true},
    {decode_type_t::PANASONIC_AC, 5, "CKP", false},
    {decode_type_t::PANASONIC_AC, 6, "RKR", false},
    {decode_type_t::SHARP_AC, 1, "A907", true},
    {decode_type_t::SHARP_AC, 2, "A705", false},
    {decode_type_t::SHARP_AC, 3, "A903/820", false},
    {decode_type_t::TCL112AC, 1, "TAC09CHSD", true},
    {decode_type_t::TCL112AC, 2, "GZ055BE1", false},
    {decode_type_t::TEKNOPOINT, 2, "GZ055BE1", true},
    {decode_type_t::VOLTAS, 0, "Full Function", false},
    {decode_type_t::VOLTAS, 1, "122LZF", true},
    {decode_type_t::WHIRLPOOL_AC, 1, "DG11J13A/DG11J1-04", true},
    {decode_type_t::WHIRLPOOL_AC, 2, "DG11J191", false},
};
constexpr uint8_t AC_MODEL_OPTION_COUNT = sizeof(AC_MODEL_OPTIONS) / sizeof(AC_MODEL_OPTIONS[0]);

String acProtocol = DEFAULT_AC_PROTOCOL;
int16_t acModel = DEFAULT_AC_MODEL;
String deviceId = DEFAULT_DEVICE_ID;
String wifiSsid = WIFI_SSID;
String wifiPassword = WIFI_PASSWORD;
String lastIrError;
String lastEspNowUid;
String lastEspNowCmd;
String lastEspNowSender;
String lastEspNowError;
String espNowDebugMessages[ESPNOW_DEBUG_MSG_COUNT];
String lcdNoticeText;
String configError;
String mdnsHostname;
uint32_t lastIrSendMs = 0;
uint32_t lastEspNowRxMs = 0;
uint32_t lastEspNowIgnoredMs = 0;
uint32_t lastActivityMs = 0;
uint32_t lastBacklightRefreshMs = 0;
uint32_t lastDisplayRefreshMs = 0;
uint32_t lcdNoticeUntilMs = 0;
bool backlightOn = false;
bool backlightPwmReady = false;
bool backlightAwake = false;
bool backlightPreviewActive = false;
EasyWiFi network;
bool fileSystemReady = false;
bool configLoaded = false;
bool wifiRestartRequired = false;
bool configSavePending = false;
bool deviceRestartPending = false;
bool settingsMode = false;
bool hasLastValidIrRx = false;
bool displayDirty = true;
PresetSchedule presetSchedule;
bool espNowReady = false;
bool mdnsReady = false;
uint8_t settingsIndex = 0;
LcdSettings lcdSettings;
LcdSettings editLcdSettings;
uint8_t currentBacklightBrightness = 0;
uint8_t backlightPreviewBrightness = 0;
uint8_t espNowDebugNextIndex = 0;
uint8_t espNowDebugCount = 0;
uint8_t irRxEventNextIndex = 0;
uint8_t irRxEventCount = 0;
uint32_t irRxNextSequence = 1;
uint32_t configSaveDueMs = 0;
uint32_t deviceRestartDueMs = 0;
LcdNoticeKind lcdNoticeKind = LcdNoticeKind::Info;
SleepPresetProfile weekdayCoolPreset = {DEFAULT_SLEEP_START_TEMP, DEFAULT_WEEKDAY_SLEEP_HOUR, DEFAULT_WEEKDAY_SLEEP_MINUTE, DEFAULT_SLEEP_TARGET_TEMP};
SleepPresetProfile weekdayHeatPreset = {DEFAULT_SLEEP_START_TEMP, DEFAULT_WEEKDAY_SLEEP_HOUR, DEFAULT_WEEKDAY_SLEEP_MINUTE, DEFAULT_SLEEP_TARGET_TEMP};
SleepPresetProfile weekendCoolPreset = {DEFAULT_SLEEP_START_TEMP, DEFAULT_WEEKEND_SLEEP_HOUR, DEFAULT_WEEKEND_SLEEP_MINUTE, DEFAULT_SLEEP_TARGET_TEMP};
SleepPresetProfile weekendHeatPreset = {DEFAULT_SLEEP_START_TEMP, DEFAULT_WEEKEND_SLEEP_HOUR, DEFAULT_WEEKEND_SLEEP_MINUTE, DEFAULT_SLEEP_TARGET_TEMP};
SleepPresetKind activePresetKind = SleepPresetKind::None;
SleepPresetMode activePresetMode = SleepPresetMode::Cool;
portMUX_TYPE espNowMux = portMUX_INITIALIZER_UNLOCKED;
volatile bool espNowPayloadPending = false;
volatile size_t espNowPayloadLen = 0;
char espNowPayload[ESPNOW_MAX_PAYLOAD_SIZE + 1] = {0};

String onOff(bool value) {
  return value ? "on" : "off";
}

String jsonEscape(const String &text) {
  String out;
  out.reserve(text.length() + 8);
  for (size_t i = 0; i < text.length(); i++) {
    const char c = text[i];
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if (c == '\n') {
      out += "\\n";
    } else {
      out += c;
    }
  }
  return out;
}

void enqueueIrRxEvent(const IrRxEvent &event) {
  irRxEvents[irRxEventNextIndex] = event;
  irRxEventNextIndex = (irRxEventNextIndex + 1) % IR_RX_EVENT_QUEUE_SIZE;
  if (irRxEventCount < IR_RX_EVENT_QUEUE_SIZE) irRxEventCount++;
}

uint8_t irRxEventIndexNewestFirst(uint8_t offset) {
  return (irRxEventNextIndex + IR_RX_EVENT_QUEUE_SIZE - 1 - offset) % IR_RX_EVENT_QUEUE_SIZE;
}

bool isTruthy(const String &value) {
  return value == "1" || value == "on" || value == "true" || value == "yes";
}

bool isFalsy(const String &value) {
  return value == "0" || value == "off" || value == "false" || value == "no";
}

bool parseSwitchArg(const String &value, bool current, bool &result) {
  String v = value;
  v.toLowerCase();
  if (v == "toggle") {
    result = !current;
    return true;
  }
  if (isTruthy(v)) {
    result = true;
    return true;
  }
  if (isFalsy(v)) {
    result = false;
    return true;
  }
  return false;
}

bool validMode(const String &value) {
  return value == "auto" || value == "cool" || value == "heat" || value == "dry" || value == "fan";
}

AcCapabilities capabilitiesForProtocol(String protocolName) {
  protocolName.toUpperCase();
  for (uint8_t i = 0; i < PROTOCOL_CAPABILITY_COUNT; i++) {
    if (protocolName == PROTOCOL_CAPABILITIES[i].protocol) return PROTOCOL_CAPABILITIES[i];
  }
  return DEFAULT_CAPABILITIES;
}

AcCapabilities currentCapabilities() {
  return capabilitiesForProtocol(acProtocol);
}

String normalizeFan(String value, const AcCapabilities &capabilities) {
  value.trim();
  value.toLowerCase();
  if (value == "auto" || value == "automatic") return "auto";
  if (value == "min" || value == "minimum" || value == "lowest") return "1";
  if (value == "low" || value == "lo") return capabilities.manualFanMax >= 5 ? "2" : "1";
  if (value == "medium" || value == "med" || value == "mid") return String((capabilities.manualFanMax + 1) / 2);
  if (value == "high" || value == "hi") return capabilities.manualFanMax >= 5 ? "4" : String(capabilities.manualFanMax);
  if (value == "max" || value == "maximum" || value == "highest") return String(capabilities.manualFanMax);
  if (value.length() == 1 && value[0] >= '1' && value[0] <= '5') {
    const uint8_t level = value.toInt();
    if (level >= 1 && level <= capabilities.manualFanMax) return value;
  }
  return "";
}

String normalizeFan(String value) {
  return normalizeFan(value, currentCapabilities());
}

bool validFan(const String &value) {
  return normalizeFan(value).length() > 0;
}

stdAc::opmode_t toStdMode(const String &mode) {
  if (mode == "auto") return stdAc::opmode_t::kAuto;
  if (mode == "heat") return stdAc::opmode_t::kHeat;
  if (mode == "dry") return stdAc::opmode_t::kDry;
  if (mode == "fan") return stdAc::opmode_t::kFan;
  return stdAc::opmode_t::kCool;
}

stdAc::fanspeed_t toStdFan(const String &fan) {
  const AcCapabilities capabilities = currentCapabilities();
  const String normalized = normalizeFan(fan, capabilities);
  if (capabilities.manualFanMax <= 3) {
    if (normalized == "1") return stdAc::fanspeed_t::kMin;
    if (normalized == "2") return stdAc::fanspeed_t::kMedium;
    if (normalized == "3") return stdAc::fanspeed_t::kMax;
    return stdAc::fanspeed_t::kAuto;
  }
  if (normalized == "1") return stdAc::fanspeed_t::kMin;
  if (normalized == "2") return stdAc::fanspeed_t::kLow;
  if (normalized == "3") return stdAc::fanspeed_t::kMedium;
  if (normalized == "4") return stdAc::fanspeed_t::kHigh;
  if (normalized == "5") return stdAc::fanspeed_t::kMax;
  return stdAc::fanspeed_t::kAuto;
}

String fanDisplayLabel(const String &fan) {
  const String normalized = normalizeFan(fan);
  if (normalized == "auto") return "AUTO";
  if (normalized.length()) return "F" + normalized;
  return "AUTO";
}

const char *modeDisplayLabel(const String &mode) {
  if (mode == "auto") return "AUTO";
  if (mode == "heat") return "HEAT";
  if (mode == "dry") return "DRY";
  if (mode == "fan") return "FAN";
  return "COOL";
}

int findValueIndex(const String &value, const char *const values[], uint8_t count) {
  for (uint8_t i = 0; i < count; i++) {
    if (value == values[i]) return i;
  }
  return -1;
}

String cycleValue(const String &value, const char *const values[], uint8_t count, int8_t direction) {
  int index = findValueIndex(value, values, count);
  if (index < 0) index = 0;
  index = (index + direction + count) % count;
  return String(values[index]);
}

SettingItem currentSettingItem() {
  return static_cast<SettingItem>(settingsIndex % SETTING_ITEM_COUNT);
}

const char *settingItemTitle(SettingItem item) {
  switch (item) {
    case SettingItem::Mode: return "MODE";
    case SettingItem::Temp: return "TEMP";
    case SettingItem::Fan: return "FAN";
    case SettingItem::Swing: return "SWING";
    case SettingItem::Light: return "LIGHT";
    case SettingItem::DayActive: return "D-ACT";
    case SettingItem::DayIdle: return "D-IDLE";
    case SettingItem::NightActive: return "N-ACT";
    case SettingItem::NightIdle: return "N-IDLE";
    default: return "SET";
  }
}

bool settingItemAvailable(SettingItem item) {
  const AcCapabilities capabilities = currentCapabilities();
  if (item == SettingItem::Swing) return capabilities.supportsSwing;
  if (item == SettingItem::Light) return capabilities.supportsLight;
  return true;
}

uint8_t availableSettingCount() {
  uint8_t count = 0;
  for (uint8_t i = 0; i < SETTING_ITEM_COUNT; i++) {
    if (settingItemAvailable(static_cast<SettingItem>(i))) count++;
  }
  return count;
}

uint8_t currentSettingPosition() {
  uint8_t position = 0;
  for (uint8_t i = 0; i < SETTING_ITEM_COUNT; i++) {
    const SettingItem item = static_cast<SettingItem>(i);
    if (!settingItemAvailable(item)) continue;
    position++;
    if (i == settingsIndex) return position;
  }
  return 1;
}

bool sameAirState(const AirState &a, const AirState &b) {
  return a.power == b.power &&
         a.temp == b.temp &&
         a.mode == b.mode &&
         a.fan == b.fan &&
         a.swing == b.swing &&
         a.displayLight == b.displayLight;
}

uint8_t normalizedBacklightBrightness(uint8_t value) {
  return constrain(value, LCD_BACKLIGHT_MIN_BRIGHTNESS, LCD_BACKLIGHT_MAX_BRIGHTNESS);
}

uint8_t &settingBrightness(LcdSettings &settings, SettingItem item) {
  switch (item) {
    case SettingItem::DayIdle: return settings.brightness.idle;
    case SettingItem::NightActive: return settings.night.active;
    case SettingItem::NightIdle: return settings.night.idle;
    default: return settings.brightness.active;
  }
}

bool sameLcdBrightness(const LcdSettings &a, const LcdSettings &b) {
  return a.brightness.active == b.brightness.active && a.brightness.idle == b.brightness.idle &&
         a.night.active == b.night.active && a.night.idle == b.night.idle;
}

bool isLcdNight() {
  const time_t now = time(nullptr);
  struct tm tmNow;
  if (now <= 100000 || !localtime_r(&now, &tmNow)) return false;
  return lcdNightAtMinute(tmNow.tm_hour * 60 + tmNow.tm_min, lcdSettings);
}

uint16_t backlightDuty(uint8_t brightness, bool on) {
  if (!on) return LCD_BACKLIGHT_ACTIVE_LOW ? LCD_BACKLIGHT_PWM_MAX : 0;
  const uint16_t onDuty = (static_cast<uint32_t>(normalizedBacklightBrightness(brightness)) * LCD_BACKLIGHT_PWM_MAX + 50) / 100;
  return LCD_BACKLIGHT_ACTIVE_LOW ? LCD_BACKLIGHT_PWM_MAX - onDuty : onDuty;
}

void writeBacklightOutput(uint8_t brightness, bool on) {
  const uint16_t duty = backlightDuty(brightness, on);
  if (backlightPwmReady) {
    ledcWrite(PIN_LCD_BL, duty);
  } else {
    const uint8_t onLevel = LCD_BACKLIGHT_ACTIVE_LOW ? LOW : HIGH;
    digitalWrite(PIN_LCD_BL, on && brightness ? onLevel : !onLevel);
  }
}

void applyBacklightOutput() {
  currentBacklightBrightness = backlightAwake && backlightPreviewActive
                                  ? backlightPreviewBrightness
                                  : lcdBrightnessForState(lcdSettings, isLcdNight(), backlightAwake, air.power);
  backlightOn = currentBacklightBrightness > 0;
  writeBacklightOutput(currentBacklightBrightness, backlightOn);
}

void previewBacklightBrightness(uint8_t brightness) {
  backlightPreviewBrightness = normalizedBacklightBrightness(brightness);
  backlightPreviewActive = true;
  applyBacklightOutput();
}

bool parseBacklightBrightness(String value, uint8_t &brightness) {
  value.trim();
  if (!value.length() || value.length() > 3) return false;
  for (size_t i = 0; i < value.length(); i++) {
    if (!isDigit(value[i])) return false;
  }
  const int parsed = value.toInt();
  if (parsed < LCD_BACKLIGHT_MIN_BRIGHTNESS || parsed > LCD_BACKLIGHT_MAX_BRIGHTNESS) return false;
  brightness = static_cast<uint8_t>(parsed);
  return true;
}

void wakeBacklight() {
  lastActivityMs = millis();
  backlightAwake = true;
  backlightPreviewActive = false;
  applyBacklightOutput();
  displayDirty = true;
}

void noteActivity() {
  network.noteActivity();
  wakeBacklight();
}

bool parseLcdTime(String value, uint16_t &minuteOfDay) {
  value.trim();
  if (value.length() != 5 || value[2] != ':' ||
      !isDigit(value[0]) || !isDigit(value[1]) || !isDigit(value[3]) || !isDigit(value[4])) return false;
  const int hour = value.substring(0, 2).toInt();
  const int minute = value.substring(3).toInt();
  if (hour > 23 || minute > 59) return false;
  minuteOfDay = hour * 60 + minute;
  return true;
}

String lcdTimeString(uint16_t minuteOfDay) {
  char buf[6];
  snprintf(buf, sizeof(buf), "%02u:%02u", minuteOfDay / 60, minuteOfDay % 60);
  return String(buf);
}

bool validateLcdConfig(JsonVariantConst lcd, String &error) {
  using namespace SerialConfigRules;
  return object(lcd, "lcd", error) &&
         object(lcd["brightness"], "lcd.brightness", error) &&
         object(lcd["night"], "lcd.night", error) &&
         integer(lcd["brightness"]["active"], "lcd.brightness.active", 0, 100, error) &&
         integer(lcd["brightness"]["idle"], "lcd.brightness.idle", 0, 100, error) &&
         integer(lcd["night"]["active"], "lcd.night.active", 0, 100, error) &&
         integer(lcd["night"]["idle"], "lcd.night.idle", 0, 100, error) &&
         SerialConfigRules::time(lcd["night"]["start"], "lcd.night.start", error) &&
         SerialConfigRules::time(lcd["night"]["end"], "lcd.night.end", error);
}

void writeLcdSettings(JsonObject lcd) {
  JsonObject brightness = lcd["brightness"].to<JsonObject>();
  brightness["active"] = lcdSettings.brightness.active;
  brightness["idle"] = lcdSettings.brightness.idle;
  JsonObject night = lcd["night"].to<JsonObject>();
  night["start"] = lcdTimeString(lcdSettings.nightStart);
  night["end"] = lcdTimeString(lcdSettings.nightEnd);
  night["active"] = lcdSettings.night.active;
  night["idle"] = lcdSettings.night.idle;
}

bool lcdNoticeActive() {
  return lcdNoticeText.length() && static_cast<int32_t>(millis() - lcdNoticeUntilMs) < 0;
}

void showLcdNotice(const String &text, LcdNoticeKind kind = LcdNoticeKind::Info, uint16_t durationMs = LCD_NOTICE_MS) {
  lcdNoticeText = text;
  lcdNoticeKind = kind;
  lcdNoticeUntilMs = millis() + durationMs;
  displayDirty = true;
}

bool timeIsReady() {
  return time(nullptr) > 100000;
}

bool parsePresetTime(String value, uint8_t &hour, uint8_t &minute) {
  value.trim();
  const int colon = value.indexOf(':');
  if (colon <= 0 || colon >= static_cast<int>(value.length()) - 1) return false;
  for (int i = 0; i < static_cast<int>(value.length()); i++) {
    if (i == colon) continue;
    if (!isDigit(value[i])) return false;
  }
  const int h = value.substring(0, colon).toInt();
  const int m = value.substring(colon + 1).toInt();
  if (h < 0 || h > 23 || m < 0 || m > 59) return false;
  hour = static_cast<uint8_t>(h);
  minute = static_cast<uint8_t>(m);
  return true;
}

String presetTimeString(const SleepPresetProfile &profile) {
  char buf[6];
  snprintf(buf, sizeof(buf), "%02u:%02u", profile.actionHour, profile.actionMinute);
  return String(buf);
}

bool sleepPresetModeFromAir(SleepPresetMode &mode) {
  if (air.mode == "cool") {
    mode = SleepPresetMode::Cool;
    return true;
  }
  if (air.mode == "heat") {
    mode = SleepPresetMode::Heat;
    return true;
  }
  return false;
}

SleepPresetProfile &sleepPresetProfile(SleepPresetKind kind, SleepPresetMode mode) {
  if (kind == SleepPresetKind::Weekend) return mode == SleepPresetMode::Heat ? weekendHeatPreset : weekendCoolPreset;
  return mode == SleepPresetMode::Heat ? weekdayHeatPreset : weekdayCoolPreset;
}

SleepPresetAction sleepPresetAction(SleepPresetKind kind) {
  return kind == SleepPresetKind::Weekend ? SleepPresetAction::Temp : SleepPresetAction::Off;
}

const char *sleepPresetKindName(SleepPresetKind kind) {
  if (kind == SleepPresetKind::Weekday) return "weekday";
  if (kind == SleepPresetKind::Weekend) return "weekend";
  return "none";
}

const char *sleepPresetModeName(SleepPresetMode mode) {
  return mode == SleepPresetMode::Heat ? "heat" : "cool";
}

const char *sleepPresetActionName(SleepPresetAction action) {
  return action == SleepPresetAction::Temp ? "temp" : "off";
}

const char *sleepPresetLcdLabel() {
  if (activePresetKind == SleepPresetKind::Weekday) return activePresetMode == SleepPresetMode::Heat ? "WD HEAT" : "WD COOL";
  if (activePresetKind == SleepPresetKind::Weekend) return activePresetMode == SleepPresetMode::Heat ? "WE HEAT" : "WE COOL";
  return "PRESET";
}

const char *sleepPresetLcdShortLabel() {
  if (activePresetKind == SleepPresetKind::Weekday) return activePresetMode == SleepPresetMode::Heat ? "WDH" : "WDC";
  if (activePresetKind == SleepPresetKind::Weekend) return activePresetMode == SleepPresetMode::Heat ? "WEH" : "WEC";
  return "PRE";
}

time_t nextPresetEpoch(const SleepPresetProfile &profile, time_t now) {
  if (now <= 100000) return 0;

  struct tm target;
  localtime_r(&now, &target);
  target.tm_hour = profile.actionHour;
  target.tm_min = profile.actionMinute;
  target.tm_sec = 0;
  time_t epoch = mktime(&target);
  if (epoch <= now) epoch += 24L * 60L * 60L;
  return epoch;
}

void presetTimeLabel(char *buf, size_t len, time_t epoch) {
  struct tm target;
  localtime_r(&epoch, &target);
  snprintf(buf, len, "%02u:%02u", target.tm_hour, target.tm_min);
}

void cancelPresetSchedule(bool showNotice = false) {
  if (!presetSchedule.active()) return;
  presetSchedule = {};
  activePresetKind = SleepPresetKind::None;
  displayDirty = true;
  if (showNotice) showLcdNotice("PRESET CANCEL", LcdNoticeKind::Info, LCD_NOTICE_SHORT_MS);
}

bool normalizeSleepPresetProfile(SleepPresetProfile &profile, const AcCapabilities &capabilities) {
  bool changed = false;
  if (profile.startTemp != 0) {
    const uint8_t startTemp = constrain(profile.startTemp, capabilities.tempMin, capabilities.tempMax);
    if (startTemp != profile.startTemp) {
      profile.startTemp = startTemp;
      changed = true;
    }
  }
  const uint8_t targetTemp = constrain(profile.targetTemp, capabilities.tempMin, capabilities.tempMax);
  if (targetTemp != profile.targetTemp) {
    profile.targetTemp = targetTemp;
    changed = true;
  }
  for (uint8_t i = 0; i < profile.steps.count; ++i) {
    uint8_t &temp = profile.steps.items[i].temp;
    const uint8_t normalized = constrain(temp, capabilities.tempMin, capabilities.tempMax);
    changed |= temp != normalized;
    temp = normalized;
  }
  if (profile.actionHour > 23) {
    profile.actionHour = DEFAULT_WEEKDAY_SLEEP_HOUR;
    changed = true;
  }
  if (profile.actionMinute > 59) {
    profile.actionMinute = DEFAULT_WEEKDAY_SLEEP_MINUTE;
    changed = true;
  }
  return changed;
}

bool validProtocol(const String &protocolName) {
  String proto = protocolName;
  proto.toUpperCase();
  const decode_type_t protocol = strToDecodeType(proto.c_str());
  return protocol != decode_type_t::UNKNOWN && IRac::isProtocolSupported(protocol);
}

uint8_t modelOptionCount(decode_type_t protocol) {
  uint8_t count = 0;
  for (uint8_t i = 0; i < AC_MODEL_OPTION_COUNT; i++) {
    if (AC_MODEL_OPTIONS[i].protocol == protocol) count++;
  }
  return count;
}

int16_t defaultModelForProtocol(decode_type_t protocol) {
  const AcModelOption *first = nullptr;
  for (uint8_t i = 0; i < AC_MODEL_OPTION_COUNT; i++) {
    const AcModelOption &option = AC_MODEL_OPTIONS[i];
    if (option.protocol != protocol) continue;
    if (!first) first = &option;
    if (option.isDefault) return option.value;
  }
  return first ? first->value : DEFAULT_AC_MODEL;
}

bool validModelForProtocol(decode_type_t protocol, int16_t model) {
  bool hasOptions = false;
  for (uint8_t i = 0; i < AC_MODEL_OPTION_COUNT; i++) {
    const AcModelOption &option = AC_MODEL_OPTIONS[i];
    if (option.protocol != protocol) continue;
    hasOptions = true;
    if (option.value == model) return true;
  }
  return !hasOptions && model == DEFAULT_AC_MODEL;
}

bool parseModelValue(const String &text, int16_t &model) {
  if (!text.length()) return false;
  uint32_t value = 0;
  for (size_t i = 0; i < text.length(); i++) {
    if (!isDigit(text[i])) return false;
    value = value * 10 + static_cast<uint8_t>(text[i] - '0');
    if (value > INT16_MAX) return false;
  }
  model = static_cast<int16_t>(value);
  return true;
}

bool normalizeConfig() {
  bool changed = false;

  deviceId.trim();
  if (!deviceId.length()) {
    deviceId = DEFAULT_DEVICE_ID;
    changed = true;
  }

  acProtocol.toUpperCase();
  if (!validProtocol(acProtocol)) {
    acProtocol = DEFAULT_AC_PROTOCOL;
    acProtocol.toUpperCase();
    changed = true;
  }

  const AcCapabilities capabilities = currentCapabilities();
  if (air.temp < capabilities.tempMin || air.temp > capabilities.tempMax) {
    air.temp = constrain(air.temp, capabilities.tempMin, capabilities.tempMax);
    changed = true;
  }
  if (!validMode(air.mode)) {
    air.mode = "cool";
    changed = true;
  }
  const String normalizedFan = normalizeFan(air.fan, capabilities);
  if (!normalizedFan.length()) {
    air.fan = "auto";
    changed = true;
  } else if (normalizedFan != air.fan) {
    air.fan = normalizedFan;
    changed = true;
  }

  const decode_type_t configuredProtocol = strToDecodeType(acProtocol.c_str());
  if (!validModelForProtocol(configuredProtocol, acModel)) {
    acModel = defaultModelForProtocol(configuredProtocol);
    changed = true;
  }

  changed = normalizeSleepPresetProfile(weekdayCoolPreset, capabilities) || changed;
  changed = normalizeSleepPresetProfile(weekdayHeatPreset, capabilities) || changed;
  changed = normalizeSleepPresetProfile(weekendCoolPreset, capabilities) || changed;
  changed = normalizeSleepPresetProfile(weekendHeatPreset, capabilities) || changed;

  for (SettingItem item : {SettingItem::DayActive, SettingItem::DayIdle, SettingItem::NightActive, SettingItem::NightIdle}) {
    uint8_t &brightness = settingBrightness(lcdSettings, item);
    const uint8_t normalized = normalizedBacklightBrightness(brightness);
    if (normalized != brightness) {
      brightness = normalized;
      changed = true;
    }
  }

  return changed;
}

void writeSleepPresetProfile(JsonObject item, const SleepPresetProfile &profile, SleepPresetAction action) {
  item["startTemp"] = profile.startTemp;
  item["time"] = presetTimeString(profile);
  item["action"] = sleepPresetActionName(action);
  if (action == SleepPresetAction::Temp) item["targetTemp"] = profile.targetTemp;
  profile.steps.write(item);
}

void writePresetProfiles(JsonObject preset) {
  JsonObject weekday = preset["weekday"].to<JsonObject>();
  writeSleepPresetProfile(weekday["cool"].to<JsonObject>(), weekdayCoolPreset, SleepPresetAction::Off);
  writeSleepPresetProfile(weekday["heat"].to<JsonObject>(), weekdayHeatPreset, SleepPresetAction::Off);
  JsonObject weekend = preset["weekend"].to<JsonObject>();
  writeSleepPresetProfile(weekend["cool"].to<JsonObject>(), weekendCoolPreset, SleepPresetAction::Temp);
  writeSleepPresetProfile(weekend["heat"].to<JsonObject>(), weekendHeatPreset, SleepPresetAction::Temp);
}

bool saveConfigFile() {
  if (serialConfig.restartRequired()) {
    configSavePending = false;
    configError = "Serial configuration saved; restart before saving runtime state";
    return false;
  }
  if (!fileSystemReady) {
    configError = "LittleFS is not mounted";
    return false;
  }

  normalizeConfig();

  JsonDocument doc;
  doc["id"] = deviceId;

  JsonObject wifi = doc["wifi"].to<JsonObject>();
  wifi["ssid"] = wifiSsid;
  wifi["password"] = wifiPassword;

  JsonObject state = doc["state"].to<JsonObject>();
  state["power"] = air.power;
  state["temp"] = air.temp;
  state["mode"] = air.mode;
  state["fan"] = air.fan;
  state["swing"] = air.swing;
  state["displayLight"] = air.displayLight;

  JsonObject ir = doc["ir"].to<JsonObject>();
  ir["protocol"] = acProtocol;
  ir["model"] = acModel;

  writeLcdSettings(doc["lcd"].to<JsonObject>());

  writePresetProfiles(doc["preset"].to<JsonObject>());

  File file = LittleFS.open(CONFIG_FILE, "w");
  if (!file) {
    configError = "Unable to write config file";
    return false;
  }

  const size_t written = serializeJsonPretty(doc, file);
  file.println();
  file.close();

  if (!written) {
    configError = "Unable to serialize config file";
    return false;
  }

  configError = "";
  configLoaded = true;
  return true;
}

bool stageConfigDocument(JsonDocument &doc, bool &hadPreviousConfig) {
  if (!fileSystemReady) {
    configError = "LittleFS is not mounted";
    return false;
  }

  LittleFS.remove(CONFIG_TEMP_FILE);
  LittleFS.remove(CONFIG_BACKUP_FILE);

  File file = LittleFS.open(CONFIG_TEMP_FILE, "w");
  if (!file) {
    configError = "Unable to create temporary config file";
    return false;
  }

  const size_t written = serializeJsonPretty(doc, file);
  file.println();
  file.close();
  if (!written) {
    LittleFS.remove(CONFIG_TEMP_FILE);
    configError = "Unable to serialize temporary config file";
    return false;
  }

  hadPreviousConfig = LittleFS.exists(CONFIG_FILE);
  if (hadPreviousConfig && !LittleFS.rename(CONFIG_FILE, CONFIG_BACKUP_FILE)) {
    LittleFS.remove(CONFIG_TEMP_FILE);
    configError = "Unable to back up current config file";
    return false;
  }

  if (!LittleFS.rename(CONFIG_TEMP_FILE, CONFIG_FILE)) {
    if (hadPreviousConfig) LittleFS.rename(CONFIG_BACKUP_FILE, CONFIG_FILE);
    LittleFS.remove(CONFIG_TEMP_FILE);
    configError = "Unable to replace config file";
    return false;
  }

  return true;
}

void finishStagedConfig(bool keepNewConfig, bool hadPreviousConfig) {
  if (!keepNewConfig) {
    LittleFS.remove(CONFIG_FILE);
    if (hadPreviousConfig) LittleFS.rename(CONFIG_BACKUP_FILE, CONFIG_FILE);
  }
  LittleFS.remove(CONFIG_TEMP_FILE);
  LittleFS.remove(CONFIG_BACKUP_FILE);
}

void scheduleConfigSave() {
  configSavePending = true;
  configSaveDueMs = millis() + CONFIG_SAVE_DELAY_MS;
}

void flushConfigSaveIfDue() {
  if (!configSavePending) return;
  if (static_cast<int32_t>(millis() - configSaveDueMs) < 0) return;
  if (saveConfigFile()) {
    configSavePending = false;
    showLcdNotice("CONFIG SAVED", LcdNoticeKind::Success, LCD_NOTICE_SHORT_MS);
  } else {
    configSaveDueMs = millis() + CONFIG_SAVE_DELAY_MS;
    showLcdNotice("SAVE FAILED", LcdNoticeKind::Error);
  }
}

bool validatePresetSteps(JsonVariantConst root, String &error) {
  const auto caps = capabilitiesForProtocol(root["ir"]["protocol"] | DEFAULT_AC_PROTOCOL);
  for (const char *day : {"weekday", "weekend"}) {
    for (const char *mode : {"cool", "heat"}) {
      PresetSteps steps;
      if (!steps.read(root["preset"][day][mode]["steps"], caps.tempMin, caps.tempMax)) {
        error = String("Invalid preset.") + day + "." + mode + ".steps";
        return false;
      }
    }
  }
  return true;
}

void loadSleepPresetProfile(JsonVariantConst value, SleepPresetProfile &profile) {
  if (value.isNull()) return;
  const auto caps = currentCapabilities();
  profile.steps.read(value["steps"], caps.tempMin, caps.tempMax);
  JsonVariantConst startTempValue = value["startTemp"];
  if (startTempValue.isNull()) startTempValue = value["temp"];
  if (!startTempValue.isNull()) profile.startTemp = startTempValue.as<uint8_t>();

  JsonVariantConst targetTempValue = value["targetTemp"];
  if (!targetTempValue.isNull()) profile.targetTemp = targetTempValue.as<uint8_t>();

  JsonVariantConst timeValue = value["time"];
  if (timeValue.isNull()) timeValue = value["actionTime"];
  if (!timeValue.isNull()) {
    uint8_t hour;
    uint8_t minute;
    if (parsePresetTime(timeValue.as<String>(), hour, minute)) {
      profile.actionHour = hour;
      profile.actionMinute = minute;
    }
  }
}

void resetConfigBackedValues() {
  deviceId = DEFAULT_DEVICE_ID;
  wifiSsid = WIFI_SSID;
  wifiPassword = WIFI_PASSWORD;
  air = AirState{};
  acProtocol = DEFAULT_AC_PROTOCOL;
  acModel = DEFAULT_AC_MODEL;
  lcdSettings = LcdSettings{};
  weekdayCoolPreset = SleepPresetProfile{DEFAULT_SLEEP_START_TEMP, DEFAULT_WEEKDAY_SLEEP_HOUR, DEFAULT_WEEKDAY_SLEEP_MINUTE, DEFAULT_SLEEP_TARGET_TEMP};
  weekdayHeatPreset = SleepPresetProfile{DEFAULT_SLEEP_START_TEMP, DEFAULT_WEEKDAY_SLEEP_HOUR, DEFAULT_WEEKDAY_SLEEP_MINUTE, DEFAULT_SLEEP_TARGET_TEMP};
  weekendCoolPreset = SleepPresetProfile{DEFAULT_SLEEP_START_TEMP, DEFAULT_WEEKEND_SLEEP_HOUR, DEFAULT_WEEKEND_SLEEP_MINUTE, DEFAULT_SLEEP_TARGET_TEMP};
  weekendHeatPreset = SleepPresetProfile{DEFAULT_SLEEP_START_TEMP, DEFAULT_WEEKEND_SLEEP_HOUR, DEFAULT_WEEKEND_SLEEP_MINUTE, DEFAULT_SLEEP_TARGET_TEMP};
  cancelPresetSchedule(false);
}

void loadConfigFile(bool recoverFiles = true) {
  configLoaded = false;
  if (!fileSystemReady) fileSystemReady = LittleFS.begin(false, "/littlefs", 10, "littlefs");
  if (!fileSystemReady) {
    configError = "LittleFS mount failed";
    normalizeConfig();
    return;
  }

  if (recoverFiles) {
    LittleFS.remove(CONFIG_TEMP_FILE);
    if (!LittleFS.exists(CONFIG_FILE) && LittleFS.exists(CONFIG_BACKUP_FILE)) {
      LittleFS.rename(CONFIG_BACKUP_FILE, CONFIG_FILE);
    } else if (LittleFS.exists(CONFIG_FILE)) {
      LittleFS.remove(CONFIG_BACKUP_FILE);
    }
  }

  if (!LittleFS.exists(CONFIG_FILE)) {
    configError = "";
    resetConfigBackedValues();
    normalizeConfig();
    saveConfigFile();
    return;
  }

  File file = LittleFS.open(CONFIG_FILE, "r");
  if (!file) {
    configError = "Unable to read config file";
    normalizeConfig();
    return;
  }

  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, file);
  file.close();
  if (error) {
    configError = "Invalid config JSON: " + String(error.c_str());
    normalizeConfig();
    return;
  }

  if (!validateLcdConfig(doc["lcd"], configError) || !validatePresetSteps(doc, configError)) return;
  resetConfigBackedValues();

  JsonVariant deviceIdValue = doc["id"];
  if (!deviceIdValue.isNull()) deviceId = deviceIdValue.as<String>();

  JsonVariant wifiSsidValue = doc["wifi"]["ssid"];
  if (!wifiSsidValue.isNull()) wifiSsid = wifiSsidValue.as<String>();
  JsonVariant wifiPasswordValue = doc["wifi"]["password"];
  if (!wifiPasswordValue.isNull()) wifiPassword = wifiPasswordValue.as<String>();

  JsonVariant powerValue = doc["state"]["power"];
  if (!powerValue.isNull()) air.power = powerValue.as<bool>();
  JsonVariant tempValue = doc["state"]["temp"];
  if (!tempValue.isNull()) air.temp = tempValue.as<uint8_t>();
  JsonVariant modeValue = doc["state"]["mode"];
  if (!modeValue.isNull()) air.mode = modeValue.as<String>();
  JsonVariant fanValue = doc["state"]["fan"];
  if (!fanValue.isNull()) air.fan = fanValue.as<String>();
  JsonVariant swingValue = doc["state"]["swing"];
  if (!swingValue.isNull()) air.swing = swingValue.as<bool>();
  JsonVariant displayLightValue = doc["state"]["displayLight"];
  if (displayLightValue.isNull()) displayLightValue = doc["state"]["light"];
  if (!displayLightValue.isNull()) air.displayLight = displayLightValue.as<bool>();

  lcdSettings.brightness.active = doc["lcd"]["brightness"]["active"] | lcdSettings.brightness.active;
  lcdSettings.brightness.idle = doc["lcd"]["brightness"]["idle"] | lcdSettings.brightness.idle;
  lcdSettings.night.active = doc["lcd"]["night"]["active"] | lcdSettings.night.active;
  lcdSettings.night.idle = doc["lcd"]["night"]["idle"] | lcdSettings.night.idle;
  if (!doc["lcd"]["night"]["start"].isNull()) parseLcdTime(doc["lcd"]["night"]["start"].as<String>(), lcdSettings.nightStart);
  if (!doc["lcd"]["night"]["end"].isNull()) parseLcdTime(doc["lcd"]["night"]["end"].as<String>(), lcdSettings.nightEnd);
  applyBacklightOutput();

  JsonVariant protocolValue = doc["ir"]["protocol"];
  if (!protocolValue.isNull()) acProtocol = protocolValue.as<String>();
  JsonVariant modelValue = doc["ir"]["model"];
  if (!modelValue.isNull()) acModel = modelValue.as<int16_t>();

  loadSleepPresetProfile(doc["preset"]["weekday"]["cool"], weekdayCoolPreset);
  loadSleepPresetProfile(doc["preset"]["weekday"]["heat"], weekdayHeatPreset);
  loadSleepPresetProfile(doc["preset"]["weekend"]["cool"], weekendCoolPreset);
  loadSleepPresetProfile(doc["preset"]["weekend"]["heat"], weekendHeatPreset);

  JsonVariant legacyPresetTimeValue = doc["preset"]["offTime"];
  if (!legacyPresetTimeValue.isNull()) {
    uint8_t hour;
    uint8_t minute;
    if (parsePresetTime(legacyPresetTimeValue.as<String>(), hour, minute)) {
      weekdayCoolPreset.actionHour = hour;
      weekdayCoolPreset.actionMinute = minute;
      weekdayHeatPreset.actionHour = hour;
      weekdayHeatPreset.actionMinute = minute;
    }
  }

  configLoaded = true;
  configError = "";
  if (normalizeConfig()) saveConfigFile();
}

void saveState() {
  scheduleConfigSave();
  showLcdNotice("SAVE IN 10s", LcdNoticeKind::Info, LCD_NOTICE_SHORT_MS);
}

void saveConfig() {
  scheduleConfigSave();
  showLcdNotice("CONFIG IN 10s", LcdNoticeKind::Info, LCD_NOTICE_SHORT_MS);
}

void exitPresetModeForPowerOverride() {
  if (!presetSchedule.active()) return;
  cancelPresetSchedule(false);
  saveConfig();
  showLcdNotice("PRESET EXIT", LcdNoticeKind::Info);
}

void holdIrOutputOff() {
  // RMT teardown disables GPIO output. Restore push-pull GPIO control and
  // remove the pull-up left by IRsend::begin() so the driver stays off.
  const gpio_num_t pin = static_cast<gpio_num_t>(PIN_IR_OUT);
  ESP_ERROR_CHECK(gpio_set_level(pin, 0));
  const gpio_config_t config = {
      .pin_bit_mask = 1ULL << PIN_IR_OUT,
      .mode = GPIO_MODE_OUTPUT,
      .pull_up_en = GPIO_PULLUP_DISABLE,
      .pull_down_en = GPIO_PULLDOWN_DISABLE,
      .intr_type = GPIO_INTR_DISABLE,
  };
  ESP_ERROR_CHECK(gpio_config(&config));
}

bool sendCurrentAc() {
  holdIrOutputOff();
  String proto = acProtocol;
  proto.toUpperCase();
  const decode_type_t protocol = strToDecodeType(proto.c_str());
  if (protocol == decode_type_t::UNKNOWN || !IRac::isProtocolSupported(protocol)) {
    lastIrError = "Unsupported protocol: " + acProtocol;
    showLcdNotice("IR UNSUPPORT", LcdNoticeKind::Error);
    return false;
  }

  const AcCapabilities capabilities = currentCapabilities();
  ac.next.protocol = protocol;
  ac.next.model = acModel;
  ac.next.power = air.power;
  ac.next.mode = toStdMode(air.mode);
  ac.next.celsius = true;
  ac.next.degrees = air.temp;
  ac.next.fanspeed = toStdFan(air.fan);
  ac.next.swingv = capabilities.supportsSwing && air.swing ? stdAc::swingv_t::kAuto : stdAc::swingv_t::kOff;
  ac.next.swingh = stdAc::swingh_t::kOff;
  ac.next.quiet = false;
  ac.next.turbo = false;
  ac.next.econo = false;
  ac.next.light = capabilities.supportsLight ? air.displayLight : false;
  ac.next.filter = false;
  ac.next.clean = false;
  ac.next.beep = true;
  ac.next.sleep = -1;
  ac.next.clock = -1;

  const bool sent = ac.sendAc();
  // sendAc() has now destroyed its temporary transmitter and released RMT.
  holdIrOutputOff();
  if (!sent) {
    lastIrError = "IR send failed for protocol: " + acProtocol;
    showLcdNotice("IR SEND FAIL", LcdNoticeKind::Error);
    return false;
  }

  lastIrError = "";
  lastIrSendMs = millis();
  showLcdNotice("IR SENT", LcdNoticeKind::Success, LCD_NOTICE_SHORT_MS);
  digitalWrite(PIN_LED, HIGH);
  delay(35);
  digitalWrite(PIN_LED, LOW);
  return true;
}

String currentIsoTimestamp() {
  time_t now = time(nullptr);
  if (now < 100000) return "";
  struct tm tmNow;
  localtime_r(&now, &tmNow);
  char buf[24];
  strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S", &tmNow);
  return String(buf);
}

void recordEspNowDebugMessage(const char *payload, size_t payloadLen) {
  String timestamp = currentIsoTimestamp();
  if (!timestamp.length()) timestamp = "0000-00-00T00:00:00";

  String entry;
  entry.reserve(timestamp.length() + 1 + payloadLen);
  entry += timestamp;
  entry += ' ';
  for (size_t i = 0; i < payloadLen; i++) entry += payload[i];

  espNowDebugMessages[espNowDebugNextIndex] = entry;
  espNowDebugNextIndex = (espNowDebugNextIndex + 1) % ESPNOW_DEBUG_MSG_COUNT;
  if (espNowDebugCount < ESPNOW_DEBUG_MSG_COUNT) espNowDebugCount++;
}

uint8_t currentWiFiChannel() {
  uint8_t primary = 0;
  wifi_second_chan_t secondary = WIFI_SECOND_CHAN_NONE;
  if (esp_wifi_get_channel(&primary, &secondary) == ESP_OK && primary) return primary;
  return ESPNOW_CHANNEL;
}

#if ESP_ARDUINO_VERSION_MAJOR >= 3
void onEspNowReceived(const esp_now_recv_info_t *, const uint8_t *data, int len) {
#else
void onEspNowReceived(const uint8_t *, const uint8_t *data, int len) {
#endif
  if (!data || len <= 0) return;
  const size_t copyLen = min(static_cast<size_t>(len), ESPNOW_MAX_PAYLOAD_SIZE);
  portENTER_CRITICAL_ISR(&espNowMux);
  memcpy(espNowPayload, data, copyLen);
  espNowPayload[copyLen] = '\0';
  espNowPayloadLen = copyLen;
  espNowPayloadPending = true;
  portEXIT_CRITICAL_ISR(&espNowMux);
}

bool copyPendingEspNowPayload(char *payload, size_t payloadSize, size_t &payloadLen) {
  if (!payload || payloadSize == 0) return false;
  portENTER_CRITICAL(&espNowMux);
  const bool pending = espNowPayloadPending;
  if (pending) {
    const size_t pendingLen = espNowPayloadLen;
    payloadLen = min(pendingLen, payloadSize - 1);
    memcpy(payload, espNowPayload, payloadLen);
    payload[payloadLen] = '\0';
    espNowPayloadPending = false;
  }
  portEXIT_CRITICAL(&espNowMux);
  return pending;
}

bool validateEspNowChecksum(JsonDocument &doc) {
  String received = doc["chk"] | "";
  received.trim();
  received.toUpperCase();
  if (!received.length()) {
    lastEspNowError = "Missing chk";
    return false;
  }
  const String expected = commandChecksum(doc);

#if 0
  Serial.print("payload: ");
  serializeJson(doc, Serial);
  Serial.println();
  Serial.print("Received chk: ");
  Serial.println(received);
  Serial.print("Expected chk: ");
  Serial.println(expected);
#endif

  if (received != expected) {
    lastEspNowError = "Invalid chk";
    return false;
  }
  return true;
}

using EspNowCommandHandler = void (*)(const String &uid, const String &sender, JsonVariantConst data);

struct EspNowCommandRoute {
  const char *cmd;
  EspNowCommandHandler handler;
};

enum class EspNowControlCommand : uint8_t {
  TempUp,
  TempDown,
  Swing,
  Light,
};

bool runPresetAction(SleepPresetKind kind, bool hasTemperature = false, uint8_t temperature = 0);

bool readEspNowTemperature(JsonVariantConst data, uint8_t &temperature) {
  JsonVariantConst value = data["temp"];
  if (!value.is<int>()) return false;

  const int parsed = value.as<int>();
  const AcCapabilities capabilities = currentCapabilities();
  if (parsed < capabilities.tempMin || parsed > capabilities.tempMax) return false;

  temperature = static_cast<uint8_t>(parsed);
  return true;
}

void executeEspNowPowerCommand(const String &uid, const String &sender, JsonVariantConst data) {
  lastEspNowUid = uid;
  lastEspNowCmd = "power";
  lastEspNowSender = sender;
  lastEspNowRxMs = millis();
  lastEspNowError = "";
  noteActivity();

  if (settingsMode) {
    lastEspNowError = "LCD settings mode active";
    showLcdNotice("ESPNOW BUSY", LcdNoticeKind::Warning, LCD_NOTICE_SHORT_MS);
    return;
  }

  if (presetSchedule.active()) exitPresetModeForPowerOverride();
  air.power = !air.power;
  uint8_t temperature;
  if (readEspNowTemperature(data, temperature)) air.temp = temperature;
  if (!air.power) cancelPresetSchedule(false);
  normalizeConfig();
  saveState();
  if (!sendCurrentAc()) {
    lastEspNowError = lastIrError.length() ? lastIrError : "IR send failed";
    return;
  }
  showLcdNotice("ESPNOW POWER", LcdNoticeKind::Success, LCD_NOTICE_SHORT_MS);
}

void executeEspNowControlCommand(EspNowControlCommand command, const char *cmd, const String &uid, const String &sender) {
  lastEspNowUid = uid;
  lastEspNowCmd = cmd;
  lastEspNowSender = sender;
  lastEspNowRxMs = millis();
  lastEspNowError = "";
  noteActivity();

  if (settingsMode) {
    lastEspNowError = "LCD settings mode active";
    showLcdNotice("ESPNOW BUSY", LcdNoticeKind::Warning, LCD_NOTICE_SHORT_MS);
    return;
  }

  const AcCapabilities capabilities = currentCapabilities();
  const char *notice = "ESPNOW CONTROL";
  switch (command) {
    case EspNowControlCommand::TempUp:
      air.temp = constrain(static_cast<int>(air.temp) + 1, capabilities.tempMin, capabilities.tempMax);
      notice = "ESPNOW TEMP +1";
      break;
    case EspNowControlCommand::TempDown:
      air.temp = constrain(static_cast<int>(air.temp) - 1, capabilities.tempMin, capabilities.tempMax);
      notice = "ESPNOW TEMP -1";
      break;
    case EspNowControlCommand::Swing:
      air.swing = !air.swing;
      notice = "ESPNOW SWING";
      break;
    case EspNowControlCommand::Light:
      if (!capabilities.supportsLight) {
        lastEspNowError = "Display light unsupported by current protocol";
        showLcdNotice("LIGHT UNSUPPORT", LcdNoticeKind::Error, LCD_NOTICE_SHORT_MS);
        return;
      }
      air.displayLight = !air.displayLight;
      notice = "ESPNOW LIGHT";
      break;
  }

  normalizeConfig();
  saveState();
  if (!sendCurrentAc()) {
    lastEspNowError = lastIrError.length() ? lastIrError : "IR send failed";
    return;
  }
  showLcdNotice(notice, LcdNoticeKind::Success, LCD_NOTICE_SHORT_MS);
}

void executeEspNowTempUpCommand(const String &uid, const String &sender, JsonVariantConst) {
  executeEspNowControlCommand(EspNowControlCommand::TempUp, "t_up", uid, sender);
}

void executeEspNowTempDownCommand(const String &uid, const String &sender, JsonVariantConst) {
  executeEspNowControlCommand(EspNowControlCommand::TempDown, "t_down", uid, sender);
}

void executeEspNowSwingCommand(const String &uid, const String &sender, JsonVariantConst) {
  executeEspNowControlCommand(EspNowControlCommand::Swing, "swing", uid, sender);
}

void executeEspNowLightCommand(const String &uid, const String &sender, JsonVariantConst) {
  executeEspNowControlCommand(EspNowControlCommand::Light, "light", uid, sender);
}

void executeEspNowPresetCommand(SleepPresetKind kind, const char *cmd, const String &uid, const String &sender, JsonVariantConst data) {
  lastEspNowUid = uid;
  lastEspNowCmd = cmd;
  lastEspNowSender = sender;
  lastEspNowRxMs = millis();
  lastEspNowError = "";
  noteActivity();

  if (settingsMode) {
    lastEspNowError = "LCD settings mode active";
    showLcdNotice("ESPNOW BUSY", LcdNoticeKind::Warning, LCD_NOTICE_SHORT_MS);
    return;
  }

  lastIrError = "";
  uint8_t temperature = 0;
  const bool hasTemperature = readEspNowTemperature(data, temperature);
  if (!runPresetAction(kind, hasTemperature, temperature)) {
    lastEspNowError = lastIrError.length() ? lastIrError : "Preset start failed";
  }
}

void executeEspNowWeekdayCommand(const String &uid, const String &sender, JsonVariantConst data) {
  executeEspNowPresetCommand(SleepPresetKind::Weekday, "weekday", uid, sender, data);
}

void executeEspNowWeekendCommand(const String &uid, const String &sender, JsonVariantConst data) {
  executeEspNowPresetCommand(SleepPresetKind::Weekend, "weekend", uid, sender, data);
}

constexpr EspNowCommandRoute ESPNOW_COMMAND_ROUTES[] = {
    {"power", executeEspNowPowerCommand},
    {"t_up", executeEspNowTempUpCommand},
    {"t_down", executeEspNowTempDownCommand},
    {"swing", executeEspNowSwingCommand},
    {"light", executeEspNowLightCommand},
    {"weekday", executeEspNowWeekdayCommand},
    {"weekend", executeEspNowWeekendCommand},
};
constexpr uint8_t ESPNOW_COMMAND_ROUTE_COUNT = sizeof(ESPNOW_COMMAND_ROUTES) / sizeof(ESPNOW_COMMAND_ROUTES[0]);

bool dispatchEspNowCommand(const String &cmd, const String &uid, const String &sender, JsonVariantConst data) {
  for (uint8_t i = 0; i < ESPNOW_COMMAND_ROUTE_COUNT; i++) {
    if (cmd == ESPNOW_COMMAND_ROUTES[i].cmd) {
      ESPNOW_COMMAND_ROUTES[i].handler(uid, sender, data);
      return true;
    }
  }

  lastEspNowUid = uid;
  lastEspNowCmd = cmd;
  lastEspNowSender = sender;
  lastEspNowRxMs = millis();
  lastEspNowError = "Unsupported command: " + cmd;
  return false;
}

void processEspNowCommand() {
  char payload[ESPNOW_MAX_PAYLOAD_SIZE + 1] = {0};
  size_t payloadLen = 0;
  if (!copyPendingEspNowPayload(payload, sizeof(payload), payloadLen)) return;
  recordEspNowDebugMessage(payload, payloadLen);

  JsonDocument doc;
  const DeserializationError error = deserializeJson(doc, payload, payloadLen);
  if (error) {
    lastEspNowError = "Invalid JSON: " + String(error.c_str());
    lastEspNowRxMs = millis();
    return;
  }

  String to = doc["to"] | "";
  to.trim();
  if (to != deviceId && to != "all") {
    lastEspNowIgnoredMs = millis();
    return;
  }

  if (!validateEspNowChecksum(doc)) {
    lastEspNowRxMs = millis();
    return;
  }

  String uid = doc["uid"] | "";
  uid.trim();
  String cmd = doc["cmd"] | "";
  cmd.trim();
  cmd.toLowerCase();
  String sender = doc["id"] | "";

  if (!uid.length() || !cmd.length()) {
    lastEspNowError = "Missing uid or cmd";
    lastEspNowRxMs = millis();
    return;
  }

  if (uid == lastEspNowUid) {
    lastEspNowIgnoredMs = millis();
    return;
  }

  dispatchEspNowCommand(cmd, uid, sender, doc["dat"]);
}

void setupEspNow() {
  espNowReady = false;
  const esp_err_t initErr = esp_now_init();
  if (initErr != ESP_OK) {
    lastEspNowError = "ESP-NOW init failed: " + String(static_cast<int>(initErr));
    showLcdNotice("ESPNOW FAIL", LcdNoticeKind::Error);
    return;
  }
  if (esp_now_register_recv_cb(onEspNowReceived) != ESP_OK) {
    lastEspNowError = "ESP-NOW callback failed";
    showLcdNotice("ESPNOW CB", LcdNoticeKind::Error);
    return;
  }
  espNowReady = true;
  lastEspNowError = "";
}

bool runPresetAction(SleepPresetKind kind, bool hasTemperature, uint8_t temperature) {
  SleepPresetMode mode;
  if (!sleepPresetModeFromAir(mode)) {
    lastIrError = "Sleep preset requires current mode cool or heat";
    showLcdNotice("COOL/HEAT ONLY", LcdNoticeKind::Error);
    return false;
  }

  SleepPresetProfile &profile = sleepPresetProfile(kind, mode);
  const time_t now = time(nullptr);
  const time_t actionEpoch = nextPresetEpoch(profile, now);
  if (!actionEpoch) {
    showLcdNotice("TIME NOT SET", LcdNoticeKind::Error);
    return false;
  }

  cancelPresetSchedule(false);
  air.power = true;
  if (profile.startTemp != 0) air.temp = profile.startTemp;
  PresetSchedule schedule;
  schedule.start(now, profile.steps, {actionEpoch, sleepPresetAction(kind), profile.targetTemp});
  PresetEvent due;
  if (schedule.takeDue(now, due)) air.temp = due.temp;
  if (hasTemperature) air.temp = temperature;
  normalizeConfig();
  saveState();
  if (!sendCurrentAc()) return false;

  presetSchedule = schedule;
  activePresetKind = kind;
  activePresetMode = mode;
  showLcdNotice(kind == SleepPresetKind::Weekend ? "WEEKEND SET" : "WORKDAY SET", LcdNoticeKind::Success);
  return true;
}

void processPresetSchedule() {
  if (!presetSchedule.active()) return;
  const time_t now = time(nullptr);
  PresetEvent due;
  if (!presetSchedule.takeDue(now, due)) return;
  if (!presetSchedule.active()) activePresetKind = SleepPresetKind::None;
  const SleepPresetAction action = due.action;
  const uint8_t targetTemp = due.temp;
  noteActivity();

  if (!air.power) {
    cancelPresetSchedule();
    showLcdNotice("PRESET DONE", LcdNoticeKind::Success, LCD_NOTICE_SHORT_MS);
    return;
  }

  if (action == SleepPresetAction::Off) {
    air.power = false;
    if (settingsMode) editAir.power = false;
    saveState();
    if (sendCurrentAc()) showLcdNotice("PRESET OFF", LcdNoticeKind::Success);
    return;
  }

  air.temp = targetTemp;
  if (settingsMode) editAir.temp = targetTemp;
  normalizeConfig();
  saveState();
  if (sendCurrentAc()) showLcdNotice("PRESET TEMP", LcdNoticeKind::Success);
}

String isoTime() {
  return currentIsoTimestamp();
}

String ipString() {
  return network.isAPActive() ? WiFi.softAPIP().toString() : WiFi.localIP().toString();
}

String mdnsHostnameFromDeviceId(const String &value) {
  String hostname;
  hostname.reserve(63);
  for (size_t i = 0; i < value.length() && hostname.length() < 63; i++) {
    char c = value[i];
    if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
    const bool alphaNumeric = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
    if (alphaNumeric) {
      hostname += c;
    } else if (hostname.length() && hostname[hostname.length() - 1] != '-') {
      hostname += '-';
    }
  }
  while (hostname.endsWith("-")) hostname.remove(hostname.length() - 1);

  if (!hostname.length()) {
    char fallback[24];
    snprintf(fallback, sizeof(fallback), "irstation-%06lx",
             static_cast<unsigned long>(ESP.getEfuseMac() & 0xFFFFFF));
    hostname = fallback;
  }
  return hostname;
}

bool startMdns() {
  if (mdnsReady) {
    MDNS.end();
    mdnsReady = false;
  }

  mdnsHostname = mdnsHostnameFromDeviceId(deviceId);
  if (!MDNS.begin(mdnsHostname.c_str())) return false;

  MDNS.setInstanceName(deviceId.c_str());
  MDNS.addService("http", "tcp", 80);
  MDNS.addServiceTxt("http", "tcp", "id", deviceId.c_str());
  MDNS.addServiceTxt("http", "tcp", "path", "/");
  mdnsReady = true;
  return true;
}

void appendEspNowDebugMessagesJson(String &json) {
  json += ",\"debugMsg\":[";
  for (uint8_t i = 0; i < espNowDebugCount; i++) {
    const uint8_t index = (espNowDebugNextIndex + ESPNOW_DEBUG_MSG_COUNT - espNowDebugCount + i) % ESPNOW_DEBUG_MSG_COUNT;
    if (i) json += ",";
    json += "\"";
    json += jsonEscape(espNowDebugMessages[index]);
    json += "\"";
  }
  json += "]";
}

void appendAirStateJson(String &json, const AirState &state) {
  json += "{\"power\":";
  json += state.power ? "true" : "false";
  json += ",\"temp\":";
  json += state.temp;
  json += ",\"mode\":\"";
  json += state.mode;
  json += "\",\"fan\":\"";
  json += state.fan;
  json += "\",\"swing\":";
  json += state.swing ? "true" : "false";
  json += ",\"displayLight\":";
  json += state.displayLight ? "true" : "false";
  json += "}";
}

void appendIrRxEventJson(String &json, const IrRxEvent &event, bool includeState = false) {
  json += "{\"sequence\":";
  json += event.sequence;
  json += ",\"protocol\":\"";
  json += jsonEscape(event.protocol);
  json += "\",\"model\":";
  json += event.model;
  json += ",\"lastMs\":";
  json += event.receivedMs;
  json += ",\"timestamp\":\"";
  json += event.timestamp;
  json += "\",\"bits\":";
  json += event.bits;
  json += ",\"rawlen\":";
  json += event.rawlen;
  json += ",\"partial\":";
  json += event.frame == ircapture::Result::Partial ? "true" : "false";
  json += ",\"recovered\":";
  json += event.frame == ircapture::Result::Recovered ? "true" : "false";
  json += ",\"hex\":\"";
  json += event.hex;
  json += "\"";
  json += ",\"acDecoded\":";
  json += event.acDecoded ? "true" : "false";
  json += ",\"confirmed\":";
  json += event.acDecoded ? "true" : "false";
  json += ",\"noise\":";
  json += event.noise ? "true" : "false";
  json += ",\"summary\":\"";
  json += jsonEscape(event.summary);
  json += "\",\"error\":\"";
  json += jsonEscape(event.error);
  json += "\"";
  if (includeState && event.acDecoded) {
    json += ",\"state\":";
    appendAirStateJson(json, event.state);
  }
  json += "}";
}

String stateJson() {
  applyBacklightOutput();
  const AcCapabilities capabilities = currentCapabilities();
  String json;
  json.reserve(3200);
  json += "{\"ok\":true";
  json += ",\"state\":{\"power\":";
  json += air.power ? "true" : "false";
  json += ",\"temp\":";
  json += air.temp;
  json += ",\"mode\":\"";
  json += air.mode;
  json += "\",\"fan\":\"";
  json += air.fan;
  json += "\",\"swing\":";
  json += air.swing ? "true" : "false";
  json += ",\"displayLight\":";
  json += air.displayLight ? "true" : "false";
  json += "}";
  json += ",\"device\":{\"id\":\"";
  json += jsonEscape(deviceId);
  json += "\",\"wifi\":\"";
  json += network.isAPActive() ? "ap" : "sta";
  json += "\",\"ip\":\"";
  json += ipString();
  json += "\",\"rssi\":";
  json += network.isAPActive() ? 0 : WiFi.RSSI();
  json += ",\"heap\":";
  json += ESP.getFreeHeap();
  json += ",\"uptime\":";
  json += millis() / 1000;
  json += ",\"backlight\":";
  json += backlightOn ? "true" : "false";
  json += ",\"currentBacklightBrightness\":";
  json += currentBacklightBrightness;
  json += ",\"settingsMode\":";
  json += settingsMode ? "true" : "false";
  json += ",\"mdns\":{\"ready\":";
  json += mdnsReady ? "true" : "false";
  json += ",\"hostname\":\"";
  json += jsonEscape(mdnsHostname);
  json += "\",\"url\":\"http://";
  json += jsonEscape(mdnsHostname);
  json += ".local/\"}";
  json += "}";
  json += ",\"lcd\":";
  JsonDocument lcdDoc;
  writeLcdSettings(lcdDoc.to<JsonObject>());
  String lcdJson;
  serializeJson(lcdDoc, lcdJson);
  json += lcdJson;
  json += ",\"espnow\":{\"ready\":";
  json += espNowReady ? "true" : "false";
  json += ",\"channel\":";
  json += currentWiFiChannel();
  json += ",\"targetChannel\":";
  json += ESPNOW_CHANNEL;
  json += ",\"lastUid\":\"";
  json += jsonEscape(lastEspNowUid);
  json += "\",\"lastCmd\":\"";
  json += jsonEscape(lastEspNowCmd);
  json += "\",\"lastSender\":\"";
  json += jsonEscape(lastEspNowSender);
  json += "\",\"lastMs\":";
  json += lastEspNowRxMs;
  json += ",\"lastIgnoredMs\":";
  json += lastEspNowIgnoredMs;
  json += ",\"error\":\"";
  json += jsonEscape(lastEspNowError);
  json += "\"";
  appendEspNowDebugMessagesJson(json);
  json += "}";
  json += ",\"capabilities\":{\"tempMin\":";
  json += capabilities.tempMin;
  json += ",\"tempMax\":";
  json += capabilities.tempMax;
  json += ",\"fanMax\":";
  json += capabilities.manualFanMax;
  json += ",\"swing\":";
  json += capabilities.supportsSwing ? "true" : "false";
  json += ",\"displayLight\":";
  json += capabilities.supportsLight ? "true" : "false";
  json += "}";
  json += ",\"preset\":{\"active\":";
  json += presetSchedule.active() ? "true" : "false";
  json += ",\"scheduleActive\":";
  json += presetSchedule.active() ? "true" : "false";
  json += ",\"kind\":\"";
  json += sleepPresetKindName(activePresetKind);
  json += "\",\"mode\":\"";
  json += sleepPresetModeName(activePresetMode);
  json += "\"";
  if (presetSchedule.active()) {
    const auto &next = presetSchedule.next();
    const auto &end = presetSchedule.last();
    char timeBuf[6];
    presetTimeLabel(timeBuf, sizeof(timeBuf), next.epoch);
    json += ",\"action\":\"";
    json += sleepPresetActionName(next.action);
    json += "\",\"time\":\"";
    json += timeBuf;
    json += "\",\"nextEpoch\":";
    json += static_cast<long>(next.epoch);
    json += ",\"targetTemp\":";
    json += next.temp;
    if (next.epoch != end.epoch) {
      presetTimeLabel(timeBuf, sizeof(timeBuf), end.epoch);
      json += ",\"endTime\":\"";
      json += timeBuf;
      json += "\",\"endTargetTemp\":";
      json += end.temp;
    }
  } else {
    json += ",\"action\":\"off\",\"time\":\"\",\"nextEpoch\":0,\"targetTemp\":";
    json += DEFAULT_SLEEP_TARGET_TEMP;
  }
  json += ",\"profiles\":";
  JsonDocument profiles;
  writePresetProfiles(profiles.to<JsonObject>());
  String profilesJson;
  serializeJson(profiles, profilesJson);
  json += profilesJson;
  json += "}";
  json += ",\"ir\":{\"protocol\":\"";
  json += jsonEscape(acProtocol);
  json += "\",\"model\":";
  json += acModel;
  json += ",\"lastSendMs\":";
  json += lastIrSendMs;
  json += ",\"lastError\":\"";
  json += jsonEscape(lastIrError);
  json += "\",\"rx\":";
  appendIrRxEventJson(json, lastValidIrRx);
  json += ",\"rxQueueCount\":";
  json += irRxEventCount;
  json += ",\"rxSequence\":";
  json += irRxNextSequence - 1;
  json += ",\"learningBlocked\":";
  json += irLearningBlocked ? "true" : "false";
  json += "}";
  json += ",\"config\":{\"file\":\"";
  json += CONFIG_FILE;
  json += "\",\"loaded\":";
  json += configLoaded ? "true" : "false";
  json += ",\"fsReady\":";
  json += fileSystemReady ? "true" : "false";
  json += ",\"fsTotal\":";
  json += fileSystemReady ? LittleFS.totalBytes() : 0;
  json += ",\"fsUsed\":";
  json += fileSystemReady ? LittleFS.usedBytes() : 0;
  json += ",\"wifiRestartRequired\":";
  json += wifiRestartRequired ? "true" : "false";
  json += ",\"savePending\":";
  json += configSavePending ? "true" : "false";
  json += ",\"restartPending\":";
  json += deviceRestartPending ? "true" : "false";
  json += ",\"saveDelayMs\":";
  json += CONFIG_SAVE_DELAY_MS;
  json += ",\"error\":\"";
  json += jsonEscape(configError);
  json += "\"}";
  json += ",\"time\":\"";
  json += isoTime();
  json += "\"}";
  return json;
}

void sendApi(const String &body, int code = 200) {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json; charset=utf-8", body);
}

void sendError(int code, const String &message) {
  sendApi("{\"ok\":false,\"error\":\"" + jsonEscape(message) + "\"}", code);
}

bool rejectIfSettingsMode() {
  if (!settingsMode) return false;
  showLcdNotice("SET ACTIVE", LcdNoticeKind::Warning, LCD_NOTICE_SHORT_MS);
  sendError(409, "LCD settings mode active");
  return true;
}

String modeFromStd(stdAc::opmode_t mode) {
  switch (mode) {
    case stdAc::opmode_t::kAuto: return "auto";
    case stdAc::opmode_t::kHeat: return "heat";
    case stdAc::opmode_t::kDry: return "dry";
    case stdAc::opmode_t::kFan: return "fan";
    case stdAc::opmode_t::kCool:
    default: return "cool";
  }
}

String fanFromStd(stdAc::fanspeed_t fan, const AcCapabilities &capabilities) {
  if (fan == stdAc::fanspeed_t::kAuto) return "auto";
  if (capabilities.manualFanMax <= 3) {
    switch (fan) {
      case stdAc::fanspeed_t::kMin:
      case stdAc::fanspeed_t::kLow: return "1";
      case stdAc::fanspeed_t::kMedium:
      case stdAc::fanspeed_t::kMediumHigh: return "2";
      case stdAc::fanspeed_t::kHigh:
      case stdAc::fanspeed_t::kMax: return "3";
      default: return "auto";
    }
  }
  switch (fan) {
    case stdAc::fanspeed_t::kMin: return "1";
    case stdAc::fanspeed_t::kLow: return "2";
    case stdAc::fanspeed_t::kMedium: return "3";
    case stdAc::fanspeed_t::kHigh:
    case stdAc::fanspeed_t::kMediumHigh: return "4";
    case stdAc::fanspeed_t::kMax: return "5";
    default: return "auto";
  }
}

uint8_t tempFromStd(const stdAc::state_t &state, const AcCapabilities &capabilities) {
  const float celsius = state.celsius ? state.degrees : (state.degrees - 32.0f) * 5.0f / 9.0f;
  const int rounded = static_cast<int>(celsius + 0.5f);
  return constrain(rounded, capabilities.tempMin, capabilities.tempMax);
}

AirState airFromStdState(const stdAc::state_t &state, const AcCapabilities &capabilities) {
  AirState next;
  next.power = state.power && state.mode != stdAc::opmode_t::kOff;
  next.temp = tempFromStd(state, capabilities);
  next.mode = modeFromStd(state.mode);
  next.fan = fanFromStd(state.fanspeed, capabilities);
  next.swing = capabilities.supportsSwing && state.swingv != stdAc::swingv_t::kOff;
  next.displayLight = capabilities.supportsLight ? state.light : air.displayLight;
  return next;
}

String irRxJson() {
  String json;
  json.reserve(768 + 768 * irRxEventCount);
  json += "{\"ok\":true,\"rx\":";
  appendIrRxEventJson(json, lastValidIrRx);
  json += ",\"learningBlocked\":";
  json += irLearningBlocked ? "true" : "false";
  if (hasLastValidIrRx) {
    json += ",\"state\":";
    appendAirStateJson(json, lastValidIrRx.state);
  }
  json += ",\"queue\":{\"capacity\":";
  json += IR_RX_EVENT_QUEUE_SIZE;
  json += ",\"count\":";
  json += irRxEventCount;
  json += ",\"events\":[";
  for (uint8_t i = 0; i < irRxEventCount; i++) {
    if (i) json += ",";
    appendIrRxEventJson(json, irRxEvents[irRxEventIndexNewestFirst(i)], true);
  }
  json += "]}";
  json += "}";
  return json;
}

String protocolsJson() {
  constexpr uint8_t MAX_PROTOCOLS = 80;
  String protocols[MAX_PROTOCOLS];
  uint8_t count = 0;

  for (int i = 0; i <= static_cast<int>(decode_type_t::kLastDecodeType); i++) {
    const decode_type_t protocol = static_cast<decode_type_t>(i);
    if (!IRac::isProtocolSupported(protocol)) continue;

    const String name = typeToString(protocol);
    if (!name.length() || name == "UNKNOWN") continue;
    if (count >= MAX_PROTOCOLS) break;

    int insertAt = count;
    while (insertAt > 0 && protocols[insertAt - 1].compareTo(name) > 0) {
      protocols[insertAt] = protocols[insertAt - 1];
      insertAt--;
    }
    protocols[insertAt] = name;
    count++;
  }

  String json;
  json.reserve(4096);
  json += "{\"ok\":true,\"current\":\"";
  json += jsonEscape(acProtocol);
  json += "\",\"currentModel\":";
  json += acModel;
  json += ",\"protocols\":[";
  for (uint8_t i = 0; i < count; i++) {
    if (i) json += ",";
    json += "\"";
    json += jsonEscape(protocols[i]);
    json += "\"";
  }
  json += "],\"models\":{";
  bool firstProtocol = true;
  for (uint8_t i = 0; i < count; i++) {
    const decode_type_t protocol = strToDecodeType(protocols[i].c_str());
    if (!modelOptionCount(protocol)) continue;
    if (!firstProtocol) json += ",";
    firstProtocol = false;
    json += "\"";
    json += jsonEscape(protocols[i]);
    json += "\":[";
    bool firstModel = true;
    for (uint8_t j = 0; j < AC_MODEL_OPTION_COUNT; j++) {
      const AcModelOption &option = AC_MODEL_OPTIONS[j];
      if (option.protocol != protocol) continue;
      if (!firstModel) json += ",";
      firstModel = false;
      json += "{\"value\":";
      json += option.value;
      json += ",\"name\":\"";
      json += jsonEscape(option.name);
      json += "\",\"default\":";
      json += option.isDefault ? "true" : "false";
      json += "}";
    }
    json += "]";
  }
  json += "}}";
  return json;
}

bool shouldSendIr() {
  if (!server.hasArg("send")) return true;
  String value = server.arg("send");
  value.toLowerCase();
  return !isFalsy(value);
}

bool sendIrIfRequested() {
  if (!shouldSendIr()) return true;
  if (sendCurrentAc()) return true;
  sendError(500, lastIrError.length() ? lastIrError : "IR send failed");
  return false;
}

bool applyControlArgs(AirState &target, bool &changed) {
  changed = false;
  const AcCapabilities capabilities = currentCapabilities();

  if (server.hasArg("power")) {
    bool value;
    if (!parseSwitchArg(server.arg("power"), target.power, value)) return false;
    target.power = value;
    changed = true;
  }

  if (server.hasArg("temp")) {
    int value = server.arg("temp").toInt();
    if (value < capabilities.tempMin || value > capabilities.tempMax) return false;
    target.temp = value;
    changed = true;
  }

  if (server.hasArg("delta")) {
    int value = static_cast<int>(target.temp) + server.arg("delta").toInt();
    target.temp = constrain(value, capabilities.tempMin, capabilities.tempMax);
    changed = true;
  }

  if (server.hasArg("mode")) {
    String value = server.arg("mode");
    value.toLowerCase();
    if (!validMode(value)) return false;
    target.mode = value;
    changed = true;
  }

  if (server.hasArg("fan")) {
    String value = normalizeFan(server.arg("fan"));
    if (!value.length()) return false;
    target.fan = value;
    changed = true;
  }

  if (server.hasArg("swing")) {
    bool value;
    if (!parseSwitchArg(server.arg("swing"), target.swing, value)) return false;
    target.swing = value;
    changed = true;
  }

  if (server.hasArg("light") || server.hasArg("displayLight")) {
    bool value;
    const String arg = server.hasArg("light") ? server.arg("light") : server.arg("displayLight");
    if (!capabilities.supportsLight) return false;
    if (!parseSwitchArg(arg, target.displayLight, value)) return false;
    target.displayLight = value;
    changed = true;
  }

  return true;
}

void handleRoot() {
  noteActivity();
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

void handleState() {
  wakeBacklight();  // Dashboard polling keeps the LCD awake without extending AP idle time.
  sendApi(stateJson());
}

void handleProtocols() {
  noteActivity();
  sendApi(protocolsJson());
}

void handleControl() {
  noteActivity();
  if (rejectIfSettingsMode()) return;

  AirState next = air;
  bool changed = false;
  if (!applyControlArgs(next, changed)) {
    sendError(400, "Invalid control argument");
    return;
  }
  if (presetSchedule.active() && server.hasArg("power")) exitPresetModeForPowerOverride();
  if (changed) {
    air = next;
    normalizeConfig();
    if (!air.power) cancelPresetSchedule(false);
    saveState();
  }
  if (!sendIrIfRequested()) return;
  sendApi(stateJson());
}

void handlePower() {
  String value = server.hasArg("value") ? server.arg("value") : "toggle";
  noteActivity();
  if (rejectIfSettingsMode()) return;

  bool parsed;
  if (!parseSwitchArg(value, air.power, parsed)) {
    sendError(400, "Invalid power value");
    return;
  }
  if (presetSchedule.active()) exitPresetModeForPowerOverride();
  air.power = parsed;
  if (!air.power) cancelPresetSchedule(false);
  saveState();
  if (!sendIrIfRequested()) return;
  sendApi(stateJson());
}

void handleTemp() {
  noteActivity();
  if (rejectIfSettingsMode()) return;

  const AcCapabilities capabilities = currentCapabilities();
  if (server.hasArg("value")) {
    int value = server.arg("value").toInt();
    if (value < capabilities.tempMin || value > capabilities.tempMax) {
      sendError(400, "Temperature out of range");
      return;
    }
    air.temp = value;
  } else if (server.hasArg("delta")) {
    int value = static_cast<int>(air.temp) + server.arg("delta").toInt();
    air.temp = constrain(value, capabilities.tempMin, capabilities.tempMax);
  } else {
    sendError(400, "Missing value or delta");
    return;
  }
  saveState();
  if (!sendIrIfRequested()) return;
  sendApi(stateJson());
}

void handleMode() {
  noteActivity();
  if (rejectIfSettingsMode()) return;

  if (!server.hasArg("value")) {
    sendError(400, "Missing mode value");
    return;
  }
  String value = server.arg("value");
  value.toLowerCase();
  if (!validMode(value)) {
    sendError(400, "Invalid mode value");
    return;
  }
  air.mode = value;
  saveState();
  if (!sendIrIfRequested()) return;
  sendApi(stateJson());
}

void handleFan() {
  noteActivity();
  if (rejectIfSettingsMode()) return;

  if (!server.hasArg("value")) {
    sendError(400, "Missing fan value");
    return;
  }
  String value = server.arg("value");
  value = normalizeFan(value);
  if (!value.length()) {
    sendError(400, "Invalid fan value");
    return;
  }
  air.fan = value;
  saveState();
  if (!sendIrIfRequested()) return;
  sendApi(stateJson());
}

void handleSwing() {
  noteActivity();
  if (rejectIfSettingsMode()) return;

  String value = server.hasArg("value") ? server.arg("value") : "toggle";
  bool parsed;
  if (!parseSwitchArg(value, air.swing, parsed)) {
    sendError(400, "Invalid swing value");
    return;
  }
  air.swing = parsed;
  saveState();
  if (!sendIrIfRequested()) return;
  sendApi(stateJson());
}

void handleLight() {
  noteActivity();
  if (rejectIfSettingsMode()) return;

  if (!currentCapabilities().supportsLight) {
    sendError(400, "Display light unsupported by current protocol");
    return;
  }
  String value = server.hasArg("value") ? server.arg("value") : "toggle";
  bool parsed;
  if (!parseSwitchArg(value, air.displayLight, parsed)) {
    sendError(400, "Invalid light value");
    return;
  }
  air.displayLight = parsed;
  saveState();
  if (!sendIrIfRequested()) return;
  sendApi(stateJson());
}

bool parseSleepPresetKindArg(SleepPresetKind &kind) {
  String value = server.hasArg("kind") ? server.arg("kind") : (server.hasArg("type") ? server.arg("type") : "weekday");
  value.toLowerCase();
  if (value == "weekday" || value == "workday" || value == "wd") {
    kind = SleepPresetKind::Weekday;
    return true;
  }
  if (value == "weekend" || value == "we") {
    kind = SleepPresetKind::Weekend;
    return true;
  }
  return false;
}

bool parsePresetTempArg(const String &value, uint8_t &temp, bool allowZero = false) {
  if (!value.length()) return false;
  for (uint8_t i = 0; i < value.length(); i++) {
    if (!isDigit(value[i])) return false;
  }
  const AcCapabilities capabilities = currentCapabilities();
  const int parsed = value.toInt();
  if (allowZero && parsed == 0) {
    temp = 0;
    return true;
  }
  if (parsed < capabilities.tempMin || parsed > capabilities.tempMax) return false;
  temp = static_cast<uint8_t>(parsed);
  return true;
}

bool updatePresetTempArg(const String &argName, uint8_t &target, bool &changed, bool allowZero = false) {
  if (!server.hasArg(argName)) return true;
  uint8_t value;
  if (!parsePresetTempArg(server.arg(argName), value, allowZero)) return false;
  target = value;
  changed = true;
  return true;
}

bool updatePresetTimeArg(const String &argName, SleepPresetProfile &profile, bool &changed) {
  if (!server.hasArg(argName)) return true;
  uint8_t hour;
  uint8_t minute;
  if (!parsePresetTime(server.arg(argName), hour, minute)) return false;
  profile.actionHour = hour;
  profile.actionMinute = minute;
  changed = true;
  return true;
}

bool applySleepPresetConfigArgs(bool &changed) {
  const auto caps = currentCapabilities();
  const char *prefixes[] = {"wdCool", "wdHeat", "weCool", "weHeat"};
  SleepPresetProfile *profiles[] = {&weekdayCoolPreset, &weekdayHeatPreset, &weekendCoolPreset, &weekendHeatPreset};
  SleepPresetProfile staged[4];
  for (uint8_t i = 0; i < 4; ++i) {
    const String prefix = prefixes[i];
    auto &profile = staged[i];
    profile = *profiles[i];
    if (!updatePresetTempArg(prefix + "Temp", profile.startTemp, changed, true) ||
        !updatePresetTimeArg(prefix + "Time", profile, changed) ||
        (i >= 2 && !updatePresetTempArg(prefix + "Target", profile.targetTemp, changed))) return false;
    const String key = prefix + "Steps";
    if (server.hasArg(key)) {
      JsonDocument steps;
      if (deserializeJson(steps, server.arg(key)) ||
          !profile.steps.read(steps.as<JsonVariantConst>(), caps.tempMin, caps.tempMax)) return false;
      changed = true;
    }
  }
  for (uint8_t i = 0; i < 4; ++i) *profiles[i] = staged[i];
  return true;
}

void handlePreset() {
  noteActivity();
  if (rejectIfSettingsMode()) return;

  bool changed = false;
  if (!applySleepPresetConfigArgs(changed)) {
    sendError(400, "Invalid preset config argument");
    return;
  }

  if (changed) {
    normalizeConfig();
    saveConfig();
    showLcdNotice("PRESET SAVED", LcdNoticeKind::Info);
  }

  if (server.hasArg("run") || server.hasArg("kind") || server.hasArg("type")) {
    SleepPresetKind kind;
    if (!parseSleepPresetKindArg(kind)) {
      sendError(400, "Invalid preset kind");
      return;
    }
    if (!runPresetAction(kind)) {
      sendError(500, lastIrError.length() ? lastIrError : "Preset start failed");
      return;
    }
  }

  sendApi(stateJson());
}

void handlePresetRun() {
  noteActivity();
  if (rejectIfSettingsMode()) return;
  SleepPresetKind kind;
  if (!parseSleepPresetKindArg(kind)) {
    sendError(400, "Invalid preset kind");
    return;
  }
  if (!runPresetAction(kind)) {
    sendError(500, lastIrError.length() ? lastIrError : "Preset start failed");
    return;
  }
  sendApi(stateJson());
}

void handlePresetCancel() {
  noteActivity();
  if (rejectIfSettingsMode()) return;
  cancelPresetSchedule(true);
  sendApi(stateJson());
}

void handleConfig() {
  noteActivity();
  if (rejectIfSettingsMode()) return;

  bool wifiChanged = false;
  bool irChanged = false;
  bool backlightChanged = false;
  LcdSettings nextLcdSettings = lcdSettings;
  const char *brightnessArgs[] = {"dayActive", "dayIdle", "nightActive", "nightIdle"};
  const SettingItem brightnessItems[] = {SettingItem::DayActive, SettingItem::DayIdle, SettingItem::NightActive, SettingItem::NightIdle};
  for (uint8_t i = 0; i < 4; i++) {
    if (!server.hasArg(brightnessArgs[i])) continue;
    if (!parseBacklightBrightness(server.arg(brightnessArgs[i]), settingBrightness(nextLcdSettings, brightnessItems[i]))) {
      sendError(400, String(brightnessArgs[i]) + " must be an integer from 0 to 100");
      return;
    }
    backlightChanged = true;
  }
  if (server.hasArg("nightStart")) {
    if (!parseLcdTime(server.arg("nightStart"), nextLcdSettings.nightStart)) {
      sendError(400, "nightStart must use HH:MM (00:00-23:59)");
      return;
    }
    backlightChanged = true;
  }
  if (server.hasArg("nightEnd")) {
    if (!parseLcdTime(server.arg("nightEnd"), nextLcdSettings.nightEnd)) {
      sendError(400, "nightEnd must use HH:MM (00:00-23:59)");
      return;
    }
    backlightChanged = true;
  }
  String nextProtocol = acProtocol;
  int16_t nextModel = acModel;
  if (server.hasArg("protocol")) {
    nextProtocol = server.arg("protocol");
    nextProtocol.toUpperCase();
    if (!validProtocol(nextProtocol)) {
      sendError(400, "Unsupported IR protocol");
      return;
    }
    if (!server.hasArg("model")) {
      nextModel = defaultModelForProtocol(strToDecodeType(nextProtocol.c_str()));
    }
  }
  if (server.hasArg("model")) {
    if (!parseModelValue(server.arg("model"), nextModel)) {
      sendError(400, "Invalid IR model");
      return;
    }
  }
  if (server.hasArg("protocol") || server.hasArg("model")) {
    const decode_type_t protocol = strToDecodeType(nextProtocol.c_str());
    if (!validModelForProtocol(protocol, nextModel)) {
      sendError(400, "IR model is not valid for selected protocol");
      return;
    }
    acProtocol = nextProtocol;
    acModel = nextModel;
    irChanged = true;
  }
  if (server.hasArg("ssid")) {
    wifiSsid = server.arg("ssid");
    wifiChanged = true;
  }
  if (server.hasArg("password")) {
    wifiPassword = server.arg("password");
    wifiChanged = true;
  }
  lcdSettings = nextLcdSettings;
  applyBacklightOutput();
  if (wifiChanged) wifiRestartRequired = true;
  normalizeConfig();
  saveConfig();
  if (wifiChanged) {
    showLcdNotice("WIFI SAVE 10s", LcdNoticeKind::Info);
  } else if (irChanged) {
    showLcdNotice("BRAND SAVE 10s", LcdNoticeKind::Info);
  } else if (backlightChanged) {
    showLcdNotice("BRIGHT SAVE", LcdNoticeKind::Info, LCD_NOTICE_SHORT_MS);
  }
  sendApi(stateJson());
}

void handleReloadConfig() {
  noteActivity();
  if (rejectIfSettingsMode()) return;

  const String oldSsid = wifiSsid;
  const String oldPassword = wifiPassword;
  configSavePending = false;
  loadConfigFile();
  if (wifiSsid != oldSsid || wifiPassword != oldPassword) wifiRestartRequired = true;
  if (!configError.length()) startMdns();
  showLcdNotice(configError.length() ? "CONFIG ERROR" : "CONFIG LOADED",
                configError.length() ? LcdNoticeKind::Error : LcdNoticeKind::Success);
  sendApi(stateJson());
}

void handleConfigFileGet() {
  noteActivity();
  if (!fileSystemReady) {
    sendError(503, "LittleFS is not mounted");
    return;
  }

  if (configSavePending) {
    if (!saveConfigFile()) {
      sendError(500, configError);
      return;
    }
    configSavePending = false;
  }

  if (!LittleFS.exists(CONFIG_FILE) && !saveConfigFile()) {
    sendError(500, configError);
    return;
  }

  File file = LittleFS.open(CONFIG_FILE, "r");
  if (!file) {
    sendError(500, "Unable to read config file");
    return;
  }
  if (file.size() > CONFIG_FILE_MAX_SIZE) {
    file.close();
    sendError(413, "Config file is too large");
    return;
  }

  String content = file.readString();
  file.close();
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json; charset=utf-8", content);
}

void handleConfigFileSave() {
  noteActivity();
  if (rejectIfSettingsMode()) return;
  if (!fileSystemReady) {
    sendError(503, "LittleFS is not mounted");
    return;
  }

  const String body = server.arg("plain");
  if (!body.length()) {
    sendError(400, "Config JSON body is empty");
    return;
  }
  if (body.length() > CONFIG_FILE_MAX_SIZE) {
    sendError(413, "Config JSON is too large");
    return;
  }

  JsonDocument doc;
  const DeserializationError error = deserializeJson(doc, body);
  if (error) {
    sendError(400, "Invalid config JSON: " + String(error.c_str()));
    return;
  }
  if (!doc.is<JsonObject>()) {
    sendError(400, "Config JSON root must be an object");
    return;
  }

  String validationError;
  if (!validateLcdConfig(doc["lcd"], validationError) || !validatePresetSteps(doc, validationError)) {
    sendError(400, validationError);
    return;
  }
  const String oldSsid = wifiSsid;
  const String oldPassword = wifiPassword;
  configSavePending = false;

  bool hadPreviousConfig = false;
  if (!stageConfigDocument(doc, hadPreviousConfig)) {
    sendError(500, configError);
    return;
  }

  loadConfigFile(false);
  if (configError.length()) {
    const String loadError = configError;
    finishStagedConfig(false, hadPreviousConfig);
    loadConfigFile();
    sendError(500, "Saved config could not be loaded: " + loadError);
    return;
  }

  finishStagedConfig(true, hadPreviousConfig);
  if (wifiSsid != oldSsid || wifiPassword != oldPassword) wifiRestartRequired = true;
  startMdns();
  displayDirty = true;
  showLcdNotice(wifiRestartRequired ? "SAVE / REBOOT" : "CONFIG LOADED",
                wifiRestartRequired ? LcdNoticeKind::Warning : LcdNoticeKind::Success);

  String json = "{\"ok\":true,\"saved\":true,\"hotReloaded\":true,\"wifiRestartRequired\":";
  json += wifiRestartRequired ? "true" : "false";
  json += ",\"file\":\"";
  json += CONFIG_FILE;
  json += "\"}";
  sendApi(json);
}

void scheduleRestart() {
  deviceRestartPending = true;
  deviceRestartDueMs = millis() + DEVICE_RESTART_DELAY_MS;
  showLcdNotice("RESTARTING", LcdNoticeKind::Warning, DEVICE_RESTART_DELAY_MS);
}

bool savePendingConfig() {
  if (!configSavePending) return true;
  if (!saveConfigFile()) return false;
  configSavePending = false;
  return true;
}

void handleRestart() {
  noteActivity();
  if (rejectIfSettingsMode()) return;
  if (!savePendingConfig()) {
    sendError(500, configError);
    return;
  }
  scheduleRestart();
  sendApi("{\"ok\":true,\"restarting\":true}");
}

void handleSend() {
  noteActivity();
  if (rejectIfSettingsMode()) return;
  if (!sendIrIfRequested()) return;
  sendApi(stateJson());
}

void handleIrStatus() {
  noteActivity();
  sendApi(irRxJson());
}

void handleIrRaw() {
  noteActivity();
  const String sequence = server.arg("sequence");
  for (const auto &raw : irPulseHistory) {
    if (!raw.count || sequence != String(raw.sequence)) continue;
    String json;
    if (!json.reserve(64 + raw.count * 7)) {
      sendError(503, "Insufficient memory for IR timings");
      return;
    }
    json += "{\"sequence\":";
    json += raw.sequence;
    json += ",\"durationsUs\":[";
    for (uint16_t i = 0; i < raw.count; ++i) {
      if (i) json += ',';
      json += raw.microseconds(i);
    }
    json += "]}";
    sendApi(json);
    return;
  }
  sendError(404, "IR timings no longer available");
}

void handleIrApply() {
  noteActivity();
  if (rejectIfSettingsMode()) return;
  if (irLearningBlocked) {
    sendError(409, "Incomplete IR frame. Press the remote again.");
    return;
  }
  if (!hasLastValidIrRx) {
    sendError(400, "No decoded A/C IR state available");
    return;
  }

  if (server.hasArg("sequence") && server.arg("sequence") != String(lastValidIrRx.sequence)) {
    sendError(409, "IR capture changed. Check the latest state.");
    return;
  }
  const bool updateProtocol = !server.hasArg("protocol") || !isFalsy(server.arg("protocol"));
  if (updateProtocol && lastValidIrRx.protocol.length() && validProtocol(lastValidIrRx.protocol)) {
    acProtocol = lastValidIrRx.protocol;
    const decode_type_t protocol = strToDecodeType(acProtocol.c_str());
    acModel = validModelForProtocol(protocol, lastValidIrRx.model)
                  ? lastValidIrRx.model
                  : defaultModelForProtocol(protocol);
  }
  air = lastValidIrRx.state;
  normalizeConfig();
  if (!air.power) cancelPresetSchedule(false);
  saveState();
  showLcdNotice("IR APPLIED", LcdNoticeKind::Success);
  sendApi(stateJson());
}

void handleHelp() {
  noteActivity();
  sendApi(F("{\"ok\":true,\"configFile\":\"/config.json\",\"endpoints\":[\"/api/state\",\"/api/protocols\",\"/api/control?power=on&mode=cool&temp=26&fan=auto&swing=off&light=on\",\"/api/power?value=toggle\",\"/api/temp?delta=1\",\"/api/mode?value=heat\",\"/api/fan?value=5\",\"/api/swing?value=toggle\",\"/api/light?value=toggle\",\"/api/preset?wdCoolTemp=25&wdCoolTime=07:50&weCoolTarget=27\",\"/api/preset/run?kind=weekday\",\"/api/preset/run?kind=weekend\",\"/api/preset/cancel\",\"/api/send\",\"/api/ir\",\"/api/ir/raw?sequence=1\",\"/api/ir/apply\",\"/api/config?protocol=KELVINATOR&model=1\",\"/api/config?dayActive=45&dayIdle=10&nightActive=35&nightIdle=0&nightStart=23:00&nightEnd=07:55\",\"/api/config?ssid=YOUR_WIFI&password=YOUR_PASSWORD\",\"GET /api/config-file\",\"POST /api/config-file\",\"POST /api/restart\",\"POST /api/firmware\",\"/api/reload-config\"]}"));
}

void handleNotFound() {
  noteActivity();
  sendError(404, "Not found");
}

void drawWifiBars(int x, int y, int rssi) {
  const int bars = network.isAPActive() ? 4 : !network.isConnected() ? 0 : (rssi > -55 ? 4 : rssi > -67 ? 3 : rssi > -75 ? 2 : rssi > -85 ? 1 : 0);
  for (int i = 0; i < 4; i++) {
    const int h = 2 + i * 2;
    if (i < bars) {
      u8g2.drawBox(x + i * 4, y - h, 3, h);
    } else {
      u8g2.drawFrame(x + i * 4, y - h, 3, h);
    }
  }
}

void drawModeIcon(const AirState &state, int x, int y) {
  if (state.mode == "cool") {
    u8g2.drawLine(x - 6, y, x + 6, y);
    u8g2.drawLine(x - 4, y - 5, x + 4, y + 5);
    u8g2.drawLine(x - 4, y + 5, x + 4, y - 5);
    u8g2.drawCircle(x, y, 2);
  } else if (state.mode == "heat") {
    u8g2.drawDisc(x, y, 5);
    for (int i = 0; i < 8; i++) {
      const float a = i * 0.785398f;
      u8g2.drawLine(x + cos(a) * 8, y + sin(a) * 8, x + cos(a) * 11, y + sin(a) * 11);
    }
  } else if (state.mode == "dry") {
    u8g2.drawTriangle(x, y - 9, x - 7, y + 3, x + 7, y + 3);
    u8g2.drawCircle(x, y + 3, 7);
  } else if (state.mode == "fan") {
    u8g2.drawCircle(x, y, 2);
    u8g2.drawEllipse(x, y - 5, 3, 7);
    u8g2.drawEllipse(x - 5, y + 3, 7, 3);
    u8g2.drawEllipse(x + 5, y + 3, 7, 3);
  } else {
    u8g2.drawFrame(x - 9, y - 9, 18, 18);
    u8g2.drawStr(x - 5, y + 4, "A");
  }
}

void drawFanIcon(const AirState &state, int x, int y) {
  const String normalized = normalizeFan(state.fan);
  const uint8_t maxBars = currentCapabilities().manualFanMax;
  const uint8_t filled = normalized == "auto" ? 1 : normalized.toInt();
  for (uint8_t i = 0; i < maxBars; i++) {
    const uint8_t h = 2 + i * 2;
    if (i < filled) {
      u8g2.drawBox(x + i * 5, y - h, 3, h);
    } else {
      u8g2.drawFrame(x + i * 5, y - h, 3, h);
    }
  }
}

const char *noticeIconText() {
  switch (lcdNoticeKind) {
    case LcdNoticeKind::Success: return "OK";
    case LcdNoticeKind::Warning: return "!";
    case LcdNoticeKind::Error: return "!!";
    case LcdNoticeKind::Info:
    default: return "i";
  }
}

String clippedLcdText(String text, uint8_t maxChars) {
  if (text.length() <= maxChars) return text;
  return text.substring(0, maxChars - 1) + ".";
}

void drawNoticeOverlay() {
  if (!lcdNoticeActive()) return;

  u8g2.setDrawColor(1);
  u8g2.drawBox(0, 50, 128, 14);
  u8g2.setDrawColor(0);
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(3, 61, noticeIconText());
  const String text = clippedLcdText(lcdNoticeText, 17);
  u8g2.drawStr(22, 61, text.c_str());
  u8g2.setDrawColor(1);
}

void drawSettingProgress(uint8_t active, uint8_t total) {
  if (!total) return;
  const uint8_t startX = 128 - total * 6;
  for (uint8_t i = 0; i < total; i++) {
    const uint8_t x = startX + i * 6;
    if (i + 1 == active) {
      u8g2.drawBox(x, 15, 4, 4);
    } else {
      u8g2.drawFrame(x, 15, 4, 4);
    }
  }
}

void drawToggleIcon(int x, int y, bool on) {
  u8g2.drawFrame(x, y, 28, 14);
  u8g2.drawBox(on ? x + 15 : x + 3, y + 3, 10, 8);
}

void drawTopBar(const char *leftText) {
  char buf[24] = {0};
  time_t now = time(nullptr);
  struct tm tmNow;
  const bool hasTime = now > 100000 && localtime_r(&now, &tmNow);

  u8g2.setFont(u8g2_font_6x10_tf);
  if (leftText && leftText[0]) {
    u8g2.drawStr(0, 8, leftText);
  } else if (hasTime) {
    formatLcdDateTime(buf, sizeof(buf), tmNow);
    u8g2.drawStr(0, 8, buf);
  } else {
    u8g2.drawStr(0, 8, network.isAPActive() ? "AP MODE" : "TIME --:--");
  }
  u8g2.drawStr(93, 8, network.isAPActive() ? "AP" : "STA");
  drawWifiBars(112, 8, WiFi.RSSI());
  u8g2.drawHLine(0, 11, 128);
}

void drawSettingsDisplay() {
  u8g2.clearBuffer();

  char buf[24] = {0};
  const uint8_t settingCount = availableSettingCount();
  const uint8_t settingPosition = currentSettingPosition();
  snprintf(buf, sizeof(buf), "SET %u/%u", settingPosition, settingCount);
  drawTopBar(buf);

  const SettingItem item = currentSettingItem();
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawBox(0, 14, 42, 10);
  u8g2.setDrawColor(0);
  u8g2.drawStr(3, 22, settingItemTitle(item));
  u8g2.setDrawColor(1);
  if (!sameAirState(editAir, air) || !sameLcdBrightness(editLcdSettings, lcdSettings)) u8g2.drawStr(48, 22, "EDIT");
  drawSettingProgress(settingPosition, settingCount);

  switch (item) {
    case SettingItem::Mode:
      drawModeIcon(editAir, 20, 39);
      u8g2.setFont(u8g2_font_6x12_tf);
      u8g2.drawStr(50, 42, modeDisplayLabel(editAir.mode));
      break;
    case SettingItem::Temp:
      u8g2.setFont(u8g2_font_logisoso28_tf);
      snprintf(buf, sizeof(buf), "%u", editAir.temp);
      u8g2.drawStr(38, 44, buf);
      u8g2.drawCircle(78, 20, 2);
      u8g2.setFont(u8g2_font_6x12_tf);
      u8g2.drawStr(82, 29, "C");
      snprintf(buf, sizeof(buf), "%u-%u", currentCapabilities().tempMin, currentCapabilities().tempMax);
      u8g2.setFont(u8g2_font_6x10_tf);
      u8g2.drawStr(92, 42, buf);
      break;
    case SettingItem::Fan: {
      drawFanIcon(editAir, 16, 44);
      const String label = fanDisplayLabel(editAir.fan);
      u8g2.setFont(u8g2_font_6x12_tf);
      u8g2.drawStr(54, 42, label.c_str());
      snprintf(buf, sizeof(buf), "1-%u", currentCapabilities().manualFanMax);
      u8g2.setFont(u8g2_font_6x10_tf);
      u8g2.drawStr(98, 42, buf);
      break;
    }
    case SettingItem::Swing:
      drawToggleIcon(16, 29, editAir.swing);
      u8g2.setFont(u8g2_font_6x12_tf);
      u8g2.drawStr(54, 42, editAir.swing ? "ON" : "OFF");
      break;
    case SettingItem::Light:
      drawToggleIcon(16, 29, editAir.displayLight);
      u8g2.setFont(u8g2_font_6x12_tf);
      u8g2.drawStr(54, 42, editAir.displayLight ? "ON" : "OFF");
      break;
    case SettingItem::DayActive:
    case SettingItem::DayIdle:
    case SettingItem::NightActive:
    case SettingItem::NightIdle: {
      const uint8_t brightness = settingBrightness(editLcdSettings, item);
      u8g2.drawFrame(13, 29, 46, 10);
      if (brightness) u8g2.drawBox(15, 31, map(brightness, LCD_BACKLIGHT_MIN_BRIGHTNESS, LCD_BACKLIGHT_MAX_BRIGHTNESS, 0, 42), 6);
      u8g2.setFont(u8g2_font_6x12_tf);
      snprintf(buf, sizeof(buf), "%u%%", brightness);
      u8g2.drawStr(70, 42, buf);
      break;
    }
    default:
      break;
  }

  u8g2.drawHLine(0, 49, 128);
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(0, 61, "B1 NEXT  B2 +/-");

  drawNoticeOverlay();
  u8g2.sendBuffer();
  displayDirty = false;
}

void drawDisplay() {
  if (settingsMode) {
    drawSettingsDisplay();
    return;
  }

  u8g2.clearBuffer();
  char buf[24] = {0};
  drawTopBar(nullptr);

  drawModeIcon(air, 14, 31);
  u8g2.setFont(u8g2_font_logisoso28_tf);
  snprintf(buf, sizeof(buf), "%u", air.temp);
  u8g2.drawStr(39, 43, buf);
  u8g2.drawCircle(78, 20, 2);
  u8g2.setFont(u8g2_font_6x12_tf);
  u8g2.drawStr(82, 29, "C");

  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(96, 24, air.power ? "ON" : "OFF");
  u8g2.drawFrame(94, 28, 23, 12);
  if (air.power) u8g2.drawBox(97, 31, 17, 6);

  u8g2.drawHLine(0, 47, 128);
  drawFanIcon(air, 2, 61);
  const String fanLabel = fanDisplayLabel(air.fan);
  u8g2.drawStr(30, 61, fanLabel.c_str());
  if (presetSchedule.active()) {
    char presetTimeBuf[6];
    const auto &next = presetSchedule.next();
    presetTimeLabel(presetTimeBuf, sizeof(presetTimeBuf), next.epoch);
    u8g2.setFont(u8g2_font_5x8_tf);
    if (next.action == SleepPresetAction::Temp)
      snprintf(buf, sizeof(buf), "%s %s >%u", sleepPresetLcdShortLabel(), presetTimeBuf, next.temp);
    else
      snprintf(buf, sizeof(buf), "%s %s OFF", sleepPresetLcdShortLabel(), presetTimeBuf);
    u8g2.drawStr(58, 61, buf);
  } else {
    u8g2.drawStr(64, 61, air.swing ? "SWING" : "FIX");
  }
  const AcCapabilities capabilities = currentCapabilities();
  if (!presetSchedule.active()) u8g2.drawStr(100, 61, capabilities.supportsLight ? (air.displayLight ? "LCD" : "lcd") : "--");

  const char *statusMark = "";
  if (lastIrError.length()) {
    statusMark = "!";
  } else if (lastIrSendMs && millis() - lastIrSendMs < 3000) {
    statusMark = "*";
  } else if (lastEspNowRxMs && millis() - lastEspNowRxMs < 5000) {
    statusMark = "E";
  } else if (hasLastValidIrRx && lastValidIrRx.receivedMs && millis() - lastValidIrRx.receivedMs < 5000) {
    statusMark = "R";
  } else if (configSavePending) {
    statusMark = "S";
  }
  if (statusMark[0]) u8g2.drawStr(121, 61, statusMark);

  drawNoticeOverlay();
  u8g2.sendBuffer();
  displayDirty = false;
}

void refreshBacklight() {
  const uint32_t now = millis();
  bool changed = false;
  if (backlightAwake && now - lastActivityMs >= BACKLIGHT_IDLE_MS) {
    backlightAwake = false;
    backlightPreviewActive = false;
    changed = true;
  }
  if (changed || displayDirty || now - lastBacklightRefreshMs >= DISPLAY_REFRESH_MS) {
    applyBacklightOutput();
    lastBacklightRefreshMs = now;
  }
}

void stepDraftTemp(int8_t direction) {
  const AcCapabilities capabilities = currentCapabilities();
  if (direction > 0) {
    editAir.temp = editAir.temp >= capabilities.tempMax ? capabilities.tempMin : editAir.temp + 1;
  } else {
    editAir.temp = editAir.temp <= capabilities.tempMin ? capabilities.tempMax : editAir.temp - 1;
  }
}

void stepDraftBacklight(int8_t direction) {
  uint8_t &brightness = settingBrightness(editLcdSettings, currentSettingItem());
  int value = brightness + (direction > 0 ? 5 : -5);
  if (value > LCD_BACKLIGHT_MAX_BRIGHTNESS) value = LCD_BACKLIGHT_MIN_BRIGHTNESS;
  if (value < LCD_BACKLIGHT_MIN_BRIGHTNESS) value = LCD_BACKLIGHT_MAX_BRIGHTNESS;
  brightness = static_cast<uint8_t>(value);
  previewBacklightBrightness(brightness);
}

void stepDraftSetting(int8_t direction) {
  switch (currentSettingItem()) {
    case SettingItem::Mode:
      editAir.mode = cycleValue(editAir.mode, MODE_VALUES, MODE_VALUE_COUNT, direction);
      break;
    case SettingItem::Temp:
      stepDraftTemp(direction);
      break;
    case SettingItem::Fan:
      editAir.fan = cycleValue(normalizeFan(editAir.fan), FAN_VALUES, currentCapabilities().manualFanMax + 1, direction);
      break;
    case SettingItem::Swing:
      editAir.swing = !editAir.swing;
      break;
    case SettingItem::Light:
      editAir.displayLight = !editAir.displayLight;
      break;
    case SettingItem::DayActive:
    case SettingItem::DayIdle:
    case SettingItem::NightActive:
    case SettingItem::NightIdle:
      stepDraftBacklight(direction);
      break;
    default:
      break;
  }
}

void enterSettingsMode() {
  editAir = air;
  editLcdSettings = lcdSettings;
  settingsIndex = 0;
  settingsMode = true;
  noteActivity();
  showLcdNotice("SETTINGS", LcdNoticeKind::Info, LCD_NOTICE_SHORT_MS);
  drawDisplay();
}

void commitSettingsMode() {
  air = editAir;
  lcdSettings = editLcdSettings;
  normalizeConfig();
  settingsMode = false;
  saveState();
  showLcdNotice("SET SAVED", LcdNoticeKind::Success);
  noteActivity();
  drawDisplay();
}

void handleButton1Click() {
  noteActivity();
  if (settingsMode) {
    do {
      settingsIndex = (settingsIndex + 1) % SETTING_ITEM_COUNT;
    } while (!settingItemAvailable(currentSettingItem()));
    drawDisplay();
  } else {
    showLcdNotice("LCD ON", LcdNoticeKind::Info, LCD_NOTICE_SHORT_MS);
  }
}

void handleButton1LongPress() {
  if (settingsMode) {
    commitSettingsMode();
  } else {
    enterSettingsMode();
  }
}

void handleButton2Click() {
  noteActivity();
  if (settingsMode) {
    stepDraftSetting(1);
  } else if (presetSchedule.active()) {
    exitPresetModeForPowerOverride();
    air.power = !air.power;
    saveState();
    sendCurrentAc();
  } else {
    air.power = !air.power;
    if (!air.power) cancelPresetSchedule(false);
    saveState();
    sendCurrentAc();
  }
  drawDisplay();
}

void handleButton2LongPress() {
  noteActivity();
  if (settingsMode) {
    stepDraftSetting(-1);
    drawDisplay();
  } else if (presetSchedule.active()) {
    cancelPresetSchedule(true);
    drawDisplay();
  }
}

void pollIrReceiver() {
  if (!irrecv.decode(&irResults)) return;

  const uint32_t now = millis();
  if (lastIrSendMs && now - lastIrSendMs < 700) return;

  IrRxEvent event;
  event.sequence = irRxNextSequence++;
  event.receivedMs = now;
  event.timestamp = currentIsoTimestamp();
  event.rawlen = irResults.rawlen;
  irPulseHistory[irPulseNext].capture(event.sequence, irResults);
  irPulseNext = (irPulseNext + 1) % IR_RAW_HISTORY_SIZE;
  event.frame = ircapture::checkFrame(irrecv, irResults);
  event.protocol = typeToString(irResults.decode_type, irResults.repeat);
  event.error = irResults.overflow ? "Capture buffer overflow" : "";
  event.noise = irResults.overflow || irResults.decode_type == decode_type_t::UNKNOWN;
  // UNKNOWN carries a hash and an estimated length, not decoded data.
  if (!event.noise) {
    event.bits = irResults.bits;
    event.hex = resultToHexidecimal(&irResults);
  }

  String summary = IRAcUtils::resultAcToString(&irResults);
  if (!summary.length()) summary = resultToHumanReadableBasic(&irResults);
  summary.replace("\r", " ");
  summary.replace("\n", " ");
  if (summary.length() > IR_RX_SUMMARY_MAX_LENGTH) {
    summary.remove(IR_RX_SUMMARY_MAX_LENGTH);
    summary += "...";
  }
  event.summary = summary;

  stdAc::state_t decoded = ac.next;
  if (event.frame == ircapture::Result::Partial) {
    event.error = "Partial decode";
    irLearningBlocked = true;
  } else if (!irResults.overflow && IRAcUtils::decodeToState(&irResults, &decoded, &ac.next)) {
    const String protocolName = typeToString(decoded.protocol);
    const AcCapabilities capabilities = capabilitiesForProtocol(protocolName);
    event.state = airFromStdState(decoded, capabilities);
    event.protocol = protocolName;
    event.model = decoded.model;
    event.acDecoded = true;
    event.noise = false;
    lastValidIrRx = event;
    hasLastValidIrRx = true;
    irLearningBlocked = false;
  }

  enqueueIrRxEvent(event);

  if (!settingsMode) {
    if (event.acDecoded) {
      noteActivity();
      showLcdNotice("IR AC RX", LcdNoticeKind::Success);
    } else if (irResults.overflow) {
      noteActivity();
      showLcdNotice("IR OVERFLOW", LcdNoticeKind::Warning);
    }
  }
}

void startNetworkServices() {
  server.begin();
  startMdns();
  ArduinoOTA.begin();
  displayDirty = true;
}

void stopNetworkServices() {
  ArduinoOTA.end();
  server.stop();
  if (mdnsReady) MDNS.end();
  mdnsReady = false;
  displayDirty = true;
}

void setupWiFi() {
  mdnsHostname = mdnsHostnameFromDeviceId(deviceId);
  network.setHostname(mdnsHostname);
  network.setAP(IRSTATION_AP_SSID, IRSTATION_AP_PASSWORD, ESPNOW_CHANNEL);
  network.onAPStarted([] {
    WiFi.softAPsetHostname(mdnsHostname.c_str());
    startNetworkServices();
  });
  network.onAPStopped(stopNetworkServices);
  network.onConnected([] {
    configTime(8 * 3600, 0, "ntp.aliyun.com", "pool.ntp.org");
    startNetworkServices();
  });
  network.onDisconnected(stopNetworkServices);
  network.begin(wifiSsid, wifiPassword);
}

void showOtaStart() {
  irrecv.disableIRIn();
  showLcdNotice("OTA UPDATING", LcdNoticeKind::Success);
  drawDisplay();
}

void abortOta() {
  Update.abort();
  irrecv.enableIRIn();
  showLcdNotice("OTA FAILED", LcdNoticeKind::Error);
}

// Only consume raw bodies. Multipart forms must never reach the flash writer.
class FirmwareHandler final : public RequestHandler {
  int status = 415;
  String error;
  bool writing = false;

  void fail(int code, const String &message) {
    status = code;
    error = message;
    if (writing) abortOta();
    writing = false;
  }

  void begin(WebServer &web) {
    if (web.header("Content-Type") != "application/octet-stream")
      return fail(415, "Expected a firmware binary");
    if (!strlen(IRSTATION_OTA_PASSWORD) || !web.header("Authorization").startsWith("Basic ") ||
        !web.authenticate("ota", IRSTATION_OTA_PASSWORD))
      return fail(401, "Invalid OTA password");
    if (settingsMode || deviceRestartPending || Update.isRunning())
      return fail(409, "Device busy. Exit LCD settings and try again.");
    const int size = web.clientContentLength();
    const auto *partition = esp_ota_get_next_update_partition(nullptr);
    if (!partition) return fail(503, "No OTA partition");
    if (size < 4096) return fail(400, "Invalid firmware size");
    if (static_cast<size_t>(size) > partition->size) return fail(413, "Firmware exceeds OTA partition");
    if (!savePendingConfig()) return fail(500, configError);
    if (!Update.begin(size, U_FLASH)) return fail(500, Update.errorString());
    writing = true;
    showOtaStart();
  }

 public:
  bool canHandle(WebServer &, HTTPMethod method, const String &uri) override {
    return method == HTTP_POST && uri == "/api/firmware";
  }

  bool canRaw(WebServer &, const String &) override { return true; }

  void raw(WebServer &web, const String &, HTTPRaw &chunk) override {
    if (chunk.status == RAW_START) {
      noteActivity();
      return begin(web);
    }
    if (!writing) return;
    if (chunk.status == RAW_ABORTED) return fail(400, "Upload interrupted");
    if (chunk.status != RAW_WRITE) return;
    if (chunk.totalSize == chunk.currentSize) {
      esp_image_header_t header;
      uint32_t magic;
      constexpr size_t offset = sizeof(header) + sizeof(esp_image_segment_header_t);
      if (chunk.currentSize < offset + sizeof(magic)) return fail(400, "Incomplete firmware header");
      memcpy(&header, chunk.buf, sizeof(header));
      memcpy(&magic, chunk.buf + offset, sizeof(magic));
      if (header.magic != ESP_IMAGE_HEADER_MAGIC || header.chip_id != ESP_CHIP_ID_ESP32C3 || magic != ESP_APP_DESC_MAGIC_WORD)
        return fail(400, "Select an ESP32-C3 application firmware.bin");
    }
    if (Update.write(chunk.buf, chunk.currentSize) != chunk.currentSize) return fail(500, Update.errorString());
  }

  bool handle(WebServer &, HTTPMethod, const String &) override {
    if (writing && !Update.end()) fail(400, Update.errorString());
    if (writing) {
      writing = false;
      scheduleRestart();
      sendApi("{\"ok\":true,\"restarting\":true}");
    } else {
      sendError(status, error.length() ? error : "Expected a firmware binary");
    }
    status = 415;
    error = "";
    return true;
  }
};

void setupOta() {
  // The application owns mDNS so changing device ID keeps working.
  ArduinoOTA.setMdnsEnabled(false);
  ArduinoOTA.setPassword(IRSTATION_OTA_PASSWORD);
  ArduinoOTA.onStart([] {
    // Filesystem updates require USB; keep the mounted config partition intact.
    if (ArduinoOTA.getCommand() != U_FLASH || settingsMode || deviceRestartPending) {
      Update.abort();
      return;
    }
    if (!savePendingConfig()) {
      Update.abort();
      return;
    }
    showOtaStart();
    Serial.println("OTA firmware update started");
  });
  ArduinoOTA.onEnd([] { Serial.println("OTA complete; rebooting"); });
  ArduinoOTA.onError([](ota_error_t error) {
    abortOta();
    Serial.printf("OTA error: %u\n", static_cast<unsigned>(error));
  });
}

void setupWeb() {
  const char *headers[] = {"Content-Type"};
  server.collectHeaders(headers, 1);
  server.addHandler(new FirmwareHandler());
  server.on("/api/setup-activity", HTTP_POST, [] {
    network.noteActivity();
    server.send(204);
  });
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/state", HTTP_GET, handleState);
  server.on("/api/protocols", HTTP_GET, handleProtocols);
  server.on("/api/control", HTTP_GET, handleControl);
  server.on("/api/power", HTTP_GET, handlePower);
  server.on("/api/temp", HTTP_GET, handleTemp);
  server.on("/api/mode", HTTP_GET, handleMode);
  server.on("/api/fan", HTTP_GET, handleFan);
  server.on("/api/swing", HTTP_GET, handleSwing);
  server.on("/api/light", HTTP_GET, handleLight);
  server.on("/api/preset", HTTP_GET, handlePreset);
  server.on("/api/preset/run", HTTP_GET, handlePresetRun);
  server.on("/api/preset/cancel", HTTP_GET, handlePresetCancel);
  server.on("/api/send", HTTP_GET, handleSend);
  server.on("/api/ir", HTTP_GET, handleIrStatus);
  server.on("/api/ir/raw", HTTP_GET, handleIrRaw);
  server.on("/api/ir/apply", HTTP_GET, handleIrApply);
  server.on("/api/config", HTTP_GET, handleConfig);
  server.on("/api/config-file", HTTP_GET, handleConfigFileGet);
  server.on("/api/config-file", HTTP_POST, handleConfigFileSave);
  server.on("/api/restart", HTTP_POST, handleRestart);
  server.on("/api/reload-config", HTTP_GET, handleReloadConfig);
  server.on("/api/help", HTTP_GET, handleHelp);
  server.onNotFound(handleNotFound);
}

bool validateSerialConfig(const String &content, String &error) {
  using namespace SerialConfigRules;
  JsonDocument doc;
  const auto result = deserializeJson(doc, content);
  if (result) { error = result.c_str(); return false; }
  JsonObjectConst root = doc.as<JsonObjectConst>();
  if (!text(root["id"], "id", 64, error)) return false;
  for (const char *key : {"wifi", "state", "lcd", "ir", "preset"})
    if (!object(root[key], key, error)) return false;
  if (!text(root["wifi"]["ssid"], "wifi.ssid", 32, error) ||
      !text(root["wifi"]["password"], "wifi.password", 64, error) ||
      !validateLcdConfig(root["lcd"], error) || !validatePresetSteps(root, error) ||
      !integer(root["ir"]["model"], "ir.model", 0, INT16_MAX, error)) return false;
  String protocol = root["ir"]["protocol"] | DEFAULT_AC_PROTOCOL;
  protocol.toUpperCase();
  if (!validProtocol(protocol)) return fail(error, "ir.protocol", "is not supported");
  const decode_type_t protocolType = strToDecodeType(protocol.c_str());
  if (!root["ir"]["model"].isNull() && !validModelForProtocol(protocolType, root["ir"]["model"].as<int16_t>()))
    return fail(error, "ir.model", "is not supported by the selected protocol");
  const auto caps = capabilitiesForProtocol(protocol);
  JsonObjectConst state = root["state"].as<JsonObjectConst>();
  if (!integer(state["temp"], "state.temp", caps.tempMin, caps.tempMax, error)) return false;
  for (const char *key : {"power", "swing", "displayLight", "light"})
    if (!checkBoolean(state[key], key, error)) return false;
  if (!state["mode"].isNull() && !validMode(state["mode"].as<String>()))
    return fail(error, "state.mode", "is not supported");
  if (!state["fan"].isNull() && normalizeFan(state["fan"].as<String>(), caps).isEmpty())
    return fail(error, "state.fan", "is not supported");
  for (const char *day : {"weekday", "weekend"}) {
    if (!object(root["preset"][day], day, error)) return false;
    for (const char *mode : {"cool", "heat"}) {
      const JsonVariantConst value = root["preset"][day][mode];
      if (!object(value, mode, error)) return false;
      const JsonObjectConst profile = value.as<JsonObjectConst>();
      if (!time(profile["time"], "preset.time", error) ||
          !integer(profile["targetTemp"], "preset.targetTemp", caps.tempMin, caps.tempMax, error)) return false;
      if (!profile["startTemp"].isNull() &&
          !(profile["startTemp"].is<int>() && profile["startTemp"].as<int>() == 0) &&
          !integer(profile["startTemp"], "preset.startTemp", caps.tempMin, caps.tempMax, error)) return false;
      if (!profile["action"].isNull() && profile["action"] != "off" && profile["action"] != "temp")
        return fail(error, "preset.action", "must be off or temp");
    }
  }
  error = "";
  return true;
}

void setup() {
  holdIrOutputOff();
  pinMode(PIN_LCD_BL, OUTPUT);
  backlightPwmReady = ledcAttach(PIN_LCD_BL, LCD_BACKLIGHT_PWM_HZ, LCD_BACKLIGHT_PWM_BITS);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_IR_IN, INPUT);
  button1.setDebounceMs(BUTTON_DEBOUNCE_MS);
  button2.setDebounceMs(BUTTON_DEBOUNCE_MS);
  button1.setPressMs(BUTTON_LONG_PRESS_MS);
  button2.setPressMs(BUTTON_LONG_PRESS_MS);
  button1.attachClick(handleButton1Click);
  button1.attachLongPressStart(handleButton1LongPress);
  button2.attachClick(handleButton2Click);
  button2.attachLongPressStart(handleButton2LongPress);
  digitalWrite(PIN_LED, LOW);
  noteActivity();

  Serial.setRxBufferSize(2048);
  Serial.begin(115200);
  delay(100);

  loadConfigFile();
  serialConfig.begin("IRStation", fileSystemReady, validateSerialConfig, [] { ESP.restart(); });
  applyBacklightOutput();

  u8g2.begin();
  u8g2.setContrast(20);
  u8g2.setDisplayRotation(U8G2_R2);
  drawDisplay();

  irrecv.enableIRIn();
  setupWeb();
  setupOta();
  setupWiFi();
  setupEspNow();
  drawDisplay();
}

void loop() {
  serialConfig.poll();
  // A timed sleep preset and unsaved local edits must survive a router outage.
  if (presetSchedule.active() || settingsMode || configSavePending) network.noteActivity();
  if (!deviceRestartPending && !Update.isRunning()) network.loop();
  if (!deviceRestartPending && (network.isConnected() || network.isAPActive())) {
    ArduinoOTA.handle();
    server.handleClient();
  }
  if (deviceRestartPending && static_cast<int32_t>(millis() - deviceRestartDueMs) >= 0) {
    delay(50);
    ESP.restart();
    return;
  }
  button1.tick();
  button2.tick();
  processEspNowCommand();
  pollIrReceiver();
  refreshBacklight();
  flushConfigSaveIfDue();
  processPresetSchedule();

  if (displayDirty || millis() - lastDisplayRefreshMs > DISPLAY_REFRESH_MS) {
    lastDisplayRefreshMs = millis();
    drawDisplay();
  }
}
