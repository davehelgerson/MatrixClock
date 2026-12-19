#include "WifiConfig.h"
#include "WifiRadio.h"
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <algorithm>

namespace {
const char *PREF_NAMESPACE = "wifi";
const char *MSG_NAMESPACE  = "dad"; // Kept as "dad" for NVS backward compatibility
const char *KEY_MSG_MENU   = "menu";
const char *DAYS_NAMESPACE   = "days";
const char *KEY_DAYS_EVENTS  = "events";
const char *MAGIC8_NAMESPACE = "magic8";
const char *KEY_MAGIC8_ANS   = "answers";
const char *KEY_MAGIC8_HOLD  = "hold_s";
const char *KEY_MSG_TOP    = "top";
const char *KEY_MSG_BOT    = "bot";
const char *KEY_MSG_SAY    = "sayings";

const char *const DEFAULT_MSG_SAYINGS[] = {
  "I love you!",
  "You are the best son!",
  "You are amazing!",
  "I love your creativity!",
  "I'm proud of you!",
  "You're my favorite human!",
  "You are the son I always wanted!",
  "You make me happy every day!",
  "You're braver than you know!",
  "I'm so happy that you are my son!",
  "I'm here for you!",
  "I'm lucky to be your dad!",
  "I love adventures with you!",
  "Your smile brightens my day!",
  "Remember to always be kind!",
  "I'm always cheering for you!",
  "Thank you for being you!",
  "You are courageous and strong!"
};
constexpr size_t DEFAULT_MSG_SAYINGS_COUNT = sizeof(DEFAULT_MSG_SAYINGS) / sizeof(DEFAULT_MSG_SAYINGS[0]);

const char *const DEFAULT_MAGIC8_ANSWERS[] = {
  "It is certain",
  "It is decidedly so",
  "Without a doubt",
  "Yes definitely",
  "You may rely on it",
  "As I see it, yes",
  "Most likely",
  "Outlook good",
  "Yes",
  "Signs point to yes",
  "Reply hazy, try again",
  "Ask again later",
  "Better not tell you now",
  "Cannot predict now",
  "Concentrate and ask again",
  "Don't count on it",
  "My reply is no",
  "My sources say no",
  "Outlook not so good",
  "Very doubtful"
};
constexpr size_t DEFAULT_MAGIC8_ANSWERS_COUNT = sizeof(DEFAULT_MAGIC8_ANSWERS) / sizeof(DEFAULT_MAGIC8_ANSWERS[0]);
const char *KEY_SSID       = "ssid";
const char *KEY_PASSWORD   = "pass";
const char *KEY_ROTATION   = "rot";
const char *KEY_DIM_MIN    = "dim_min";
const char *KEY_OFF_MIN    = "off_min";
const char *KEY_MX_ROT     = "mx_rot";
const char *KEY_MX_CLKPH   = "mx_clkph";
const char *KEY_MX_LATBLK  = "mx_latblk";
const char *KEY_MX_SPEED   = "mx_spd";
const char *KEY_MX_DEPTH   = "mx_depth";
const char *KEY_MX_DRIVE   = "mx_drv";
const char *KEY_TZ_INDEX   = "tz_idx";
const char *KEY_DST        = "dst";
const char *KEY_FACE_IDX    = "face_idx";
const char *KEY_FACE_MASK   = "face_mask";
const char *KEY_FACE_MASK32 = "face_m32";
const char *KEY_FACE_CNT    = "face_cnt";
const char *KEY_FACE_VER    = "face_ver";
constexpr uint8_t FACE_SCHEMA_VERSION = 1;
const char *KEY_JOKE_DATE   = "joke_dt";
const char *KEY_JOKE_TEXT  = "joke_txt";
const char *KEY_DEMO_AQ    = "demo_aq";
const char *KEY_DEMO_HH    = "demo_hh";
const char *KEY_DEMO_XMAS  = "demo_xmas";
const char *KEY_DEMO_SNOOPY = "demo_snoopy";
const char *KEY_DEMO_DANDY  = "demo_dandy";

struct TimeZoneOption {
  const char *label;
  const char *posixDst;
  const char *posixStd;
  bool southern;  // Southern Hemisphere: the moon's waxing/waning sides flip
};

const TimeZoneOption TIME_ZONES[] = {
  { "US Eastern (ET)",       "EST5EDT,M3.2.0,M11.1.0",       "EST5",    false },
  { "US Central (CT)",       "CST6CDT,M3.2.0,M11.1.0",       "CST6",    false },
  { "US Mountain (MT)",      "MST7MDT,M3.2.0,M11.1.0",       "MST7",    false },
  { "US Pacific (PT)",       "PST8PDT,M3.2.0,M11.1.0",       "PST8",    false },
  { "US Alaska (AKT)",       "AKST9AKDT,M3.2.0,M11.1.0",     "AKST9",   false },
  { "Hawaii (HST)",          "HST10",                        "HST10",   false },
  { "Atlantic (AT)",         "AST4ADT,M3.2.0,M11.1.0",       "AST4",    false },
  { "UK / London (GMT/BST)", "GMT0BST,M3.5.0/1,M10.5.0",     "GMT0",    false },
  { "Central Europe (CET)",  "CET-1CEST,M3.5.0,M10.5.0/3",   "CET-1",   false },
  { "UTC (GMT)",             "UTC0",                         "UTC0",    false },
  { "Japan (JST)",           "JST-9",                        "JST-9",   false },
  { "Sydney (AEST/AEDT)",    "AEST-10AEDT,M10.1.0,M4.1.0/3", "AEST-10", true  },
};
constexpr uint8_t TIME_ZONE_COUNT = sizeof(TIME_ZONES) / sizeof(TIME_ZONES[0]);
}

bool WifiConfig::load(String &ssid, String &password)
{
  ssid = "";
  password = "";

  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, true)) {
    return false;
  }

  String savedSsid = prefs.getString(KEY_SSID, "");
  String savedPass = prefs.getString(KEY_PASSWORD, "");
  prefs.end();

  if (savedSsid.length() == 0) {
    return false;
  }

  ssid = savedSsid;
  password = savedPass;
  return true;
}

bool WifiConfig::save(const String &ssid, const String &password)
{
  if (ssid.length() == 0) {
    return false;
  }

  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, false)) {
    return false;
  }

  size_t ssidWritten = prefs.putString(KEY_SSID, ssid);
  prefs.putString(KEY_PASSWORD, password);
  prefs.end();

  return ssidWritten > 0;
}

bool WifiConfig::hasSavedCredentials()
{
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, true)) {
    return false;
  }
  String savedSsid = prefs.getString(KEY_SSID, "");
  prefs.end();
  return savedSsid.length() > 0;
}

uint8_t WifiConfig::loadTftRotation()
{
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, true)) {
    return DEFAULT_TFT_ROTATION;
  }
  uint8_t rot = prefs.getUChar(KEY_ROTATION, DEFAULT_TFT_ROTATION);
  prefs.end();
  return (rot <= 3) ? rot : DEFAULT_TFT_ROTATION;
}

bool WifiConfig::saveTftRotation(uint8_t rotation)
{
  if (rotation > 3) {
    return false;
  }

  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, false)) {
    return false;
  }
  size_t written = prefs.putUChar(KEY_ROTATION, rotation);
  prefs.end();
  return written > 0;
}

uint16_t WifiConfig::normalizeTimeoutMinutes(uint16_t minutes)
{
  if (minutes < MIN_TIMEOUT_MINUTES) {
    return MIN_TIMEOUT_MINUTES;
  }
  if (minutes > MAX_TIMEOUT_MINUTES) {
    return MAX_TIMEOUT_MINUTES;
  }
  return minutes;
}

uint16_t WifiConfig::loadDimMinutes()
{
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, true)) {
    return DEFAULT_DIM_MINUTES;
  }
  uint16_t val = prefs.getUShort(KEY_DIM_MIN, DEFAULT_DIM_MINUTES);
  prefs.end();
  return normalizeTimeoutMinutes(val);
}

uint16_t WifiConfig::loadOffMinutes()
{
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, true)) {
    return DEFAULT_OFF_MINUTES;
  }
  uint16_t val = prefs.getUShort(KEY_OFF_MIN, DEFAULT_OFF_MINUTES);
  prefs.end();
  return normalizeTimeoutMinutes(val);
}

bool WifiConfig::savePowerTimeouts(uint16_t dimMinutes, uint16_t offMinutes)
{
  if (dimMinutes > MAX_TIMEOUT_MINUTES || offMinutes > MAX_TIMEOUT_MINUTES) {
    return false;
  }

  dimMinutes = normalizeTimeoutMinutes(dimMinutes);
  offMinutes = normalizeTimeoutMinutes(offMinutes);

  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, false)) {
    return false;
  }
  size_t w1 = prefs.putUShort(KEY_DIM_MIN, dimMinutes);
  size_t w2 = prefs.putUShort(KEY_OFF_MIN, offMinutes);
  prefs.end();
  return (w1 > 0) && (w2 > 0);
}

uint8_t WifiConfig::loadMatrixRotation()
{
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, true)) {
    return DEFAULT_MATRIX_ROTATION;
  }
  uint8_t rot = prefs.getUChar(KEY_MX_ROT, DEFAULT_MATRIX_ROTATION);
  prefs.end();
  return (rot <= 3) ? rot : DEFAULT_MATRIX_ROTATION;
}

bool WifiConfig::saveMatrixRotation(uint8_t rotation)
{
  if (rotation > 3) {
    return false;
  }
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, false)) {
    return false;
  }
  size_t w = prefs.putUChar(KEY_MX_ROT, rotation);
  prefs.end();
  return w > 0;
}

bool WifiConfig::loadMatrixClkPhase()
{
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, true)) {
    return DEFAULT_MATRIX_CLKPHASE;
  }
  bool val = prefs.getBool(KEY_MX_CLKPH, DEFAULT_MATRIX_CLKPHASE);
  prefs.end();
  return val;
}

uint8_t WifiConfig::loadMatrixLatchBlanking()
{
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, true)) {
    return DEFAULT_MATRIX_LATCH_BLANKING;
  }
  uint8_t val = prefs.getUChar(KEY_MX_LATBLK, DEFAULT_MATRIX_LATCH_BLANKING);
  prefs.end();
  if (val < MIN_MATRIX_LATCH_BLANKING) return MIN_MATRIX_LATCH_BLANKING;
  if (val > MAX_MATRIX_LATCH_BLANKING) return MAX_MATRIX_LATCH_BLANKING;
  return val;
}

static bool isValidMatrixSpeedMhz(uint8_t val)
{
  return val == 5 || val == 6 || val == 8 || val == 10 || val == 16 || val == 20;
}

uint8_t WifiConfig::loadMatrixSpeedMhz()
{
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, true)) {
    return DEFAULT_MATRIX_SPEED_MHZ;
  }
  uint8_t val = prefs.getUChar(KEY_MX_SPEED, DEFAULT_MATRIX_SPEED_MHZ);
  prefs.end();
  return isValidMatrixSpeedMhz(val) ? val : DEFAULT_MATRIX_SPEED_MHZ;
}

uint8_t WifiConfig::loadMatrixColorDepth()
{
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, true)) {
    return DEFAULT_MATRIX_COLOR_DEPTH;
  }
  uint8_t val = prefs.getUChar(KEY_MX_DEPTH, DEFAULT_MATRIX_COLOR_DEPTH);
  prefs.end();
  if (val < MIN_MATRIX_COLOR_DEPTH) return MIN_MATRIX_COLOR_DEPTH;
  if (val > MAX_MATRIX_COLOR_DEPTH) return MAX_MATRIX_COLOR_DEPTH;
  return val;
}

uint8_t WifiConfig::loadMatrixDriveStrength()
{
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, true)) {
    return DEFAULT_MATRIX_DRIVE_STRENGTH;
  }
  uint8_t val = prefs.getUChar(KEY_MX_DRIVE, DEFAULT_MATRIX_DRIVE_STRENGTH);
  prefs.end();
  return (val <= MAX_MATRIX_DRIVE_STRENGTH) ? val : DEFAULT_MATRIX_DRIVE_STRENGTH;
}

bool WifiConfig::saveMatrixTiming(bool clkPhase, uint8_t latchBlanking,
                                  uint8_t speedMhz, uint8_t colorDepth,
                                  uint8_t driveStrength)
{
  if (latchBlanking < MIN_MATRIX_LATCH_BLANKING) latchBlanking = MIN_MATRIX_LATCH_BLANKING;
  if (latchBlanking > MAX_MATRIX_LATCH_BLANKING) latchBlanking = MAX_MATRIX_LATCH_BLANKING;
  if (!isValidMatrixSpeedMhz(speedMhz)) speedMhz = DEFAULT_MATRIX_SPEED_MHZ;
  if (colorDepth < MIN_MATRIX_COLOR_DEPTH) colorDepth = MIN_MATRIX_COLOR_DEPTH;
  if (colorDepth > MAX_MATRIX_COLOR_DEPTH) colorDepth = MAX_MATRIX_COLOR_DEPTH;
  if (driveStrength > MAX_MATRIX_DRIVE_STRENGTH) driveStrength = DEFAULT_MATRIX_DRIVE_STRENGTH;

  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, false)) {
    return false;
  }
  size_t w1 = prefs.putBool(KEY_MX_CLKPH, clkPhase);
  size_t w2 = prefs.putUChar(KEY_MX_LATBLK, latchBlanking);
  size_t w3 = prefs.putUChar(KEY_MX_SPEED, speedMhz);
  size_t w4 = prefs.putUChar(KEY_MX_DEPTH, colorDepth);
  size_t w5 = prefs.putUChar(KEY_MX_DRIVE, driveStrength);
  prefs.end();
  return (w1 > 0) && (w2 > 0) && (w3 > 0) && (w4 > 0) && (w5 > 0);
}

uint8_t WifiConfig::getTimeZoneCount()
{
  return TIME_ZONE_COUNT;
}

const char *WifiConfig::getTimeZoneLabel(uint8_t index)
{
  if (index >= TIME_ZONE_COUNT) {
    index = DEFAULT_TZ_INDEX;
  }
  return TIME_ZONES[index].label;
}

uint8_t WifiConfig::loadTimeZoneIndex()
{
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, true)) {
    return DEFAULT_TZ_INDEX;
  }
  uint8_t idx = prefs.getUChar(KEY_TZ_INDEX, DEFAULT_TZ_INDEX);
  prefs.end();
  if (idx >= TIME_ZONE_COUNT) {
    return DEFAULT_TZ_INDEX;
  }
  return idx;
}

bool WifiConfig::loadDstEnabled()
{
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, true)) {
    return DEFAULT_DST_ENABLED;
  }
  bool enabled = prefs.getBool(KEY_DST, DEFAULT_DST_ENABLED);
  prefs.end();
  return enabled;
}

bool WifiConfig::saveTimeZone(uint8_t index, bool dstEnabled)
{
  if (index >= TIME_ZONE_COUNT) {
    return false;
  }

  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, false)) {
    return false;
  }
  size_t w1 = prefs.putUChar(KEY_TZ_INDEX, index);
  size_t w2 = prefs.putBool(KEY_DST, dstEnabled);
  prefs.end();
  return (w1 > 0) && (w2 > 0);
}

static bool loadPrefBool(const char *ns, const char *key, bool fallback)
{
  Preferences prefs;
  if (!prefs.begin(ns, true)) {
    return fallback;
  }
  bool value = prefs.getBool(key, fallback);
  prefs.end();
  return value;
}

bool WifiConfig::loadDemoAquarium()
{
  return loadPrefBool(PREF_NAMESPACE, KEY_DEMO_AQ, false);
}

bool WifiConfig::loadDemoHauntedHouse()
{
  return loadPrefBool(PREF_NAMESPACE, KEY_DEMO_HH, false);
}

bool WifiConfig::loadDemoChristmas()
{
  return loadPrefBool(PREF_NAMESPACE, KEY_DEMO_XMAS, false);
}

bool WifiConfig::loadDemoSnoopy()
{
  return loadPrefBool(PREF_NAMESPACE, KEY_DEMO_SNOOPY, false);
}

bool WifiConfig::loadDemoDandysWorld()
{
  return loadPrefBool(PREF_NAMESPACE, KEY_DEMO_DANDY, false);
}

bool WifiConfig::saveDemoModes(bool aquarium, bool hauntedHouse, bool christmas,
                               bool snoopy, bool dandysWorld)
{
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, false)) {
    return false;
  }
  size_t w1 = prefs.putBool(KEY_DEMO_AQ, aquarium);
  size_t w2 = prefs.putBool(KEY_DEMO_HH, hauntedHouse);
  size_t w3 = prefs.putBool(KEY_DEMO_XMAS, christmas);
  size_t w4 = prefs.putBool(KEY_DEMO_SNOOPY, snoopy);
  size_t w5 = prefs.putBool(KEY_DEMO_DANDY, dandysWorld);
  prefs.end();
  return (w1 > 0) && (w2 > 0) && (w3 > 0) && (w4 > 0) && (w5 > 0);
}

bool WifiConfig::isSouthernHemisphereTimeZone()
{
  return TIME_ZONES[loadTimeZoneIndex()].southern;
}

const char *WifiConfig::getPosixTimeZone()
{
  uint8_t idx = loadTimeZoneIndex();
  bool dst = loadDstEnabled();
  return dst ? TIME_ZONES[idx].posixDst : TIME_ZONES[idx].posixStd;
}

static String loadMsgStr(const char *key, const char *defVal)
{
  Preferences prefs;
  if (!prefs.begin(MSG_NAMESPACE, true)) {
    return String(defVal);
  }
  String val = prefs.getString(key, defVal);
  prefs.end();
  return val;
}

static bool saveMsgStr(const char *key, const String &val)
{
  Preferences prefs;
  if (!prefs.begin(MSG_NAMESPACE, false)) {
    return false;
  }
  prefs.putString(key, val);
  prefs.end();
  return true;
}

String WifiConfig::toDisplayAscii(const String &src, size_t maxLen)
{
  String out;
  out.reserve(std::min(src.length(), maxLen));
  auto append = [&out, maxLen](const char *s) {
    while (*s && out.length() < maxLen) {
      out += *s++;
    }
  };

  const size_t len = src.length();
  size_t i = 0;
  while (i < len && out.length() < maxLen) {
    const uint8_t c = static_cast<uint8_t>(src[i]);

    if (c < 0x80) {
      if (c >= 0x20 && c <= 0x7E) {
        out += static_cast<char>(c);
      } else if (c == '\t' || c == '\n' || c == '\r') {
        out += ' ';
      }
      ++i;
      continue;
    }

    // Multi-byte UTF-8 sequence: work out its length from the lead byte.
    size_t seqLen = 1;
    if ((c & 0xE0) == 0xC0) seqLen = 2;
    else if ((c & 0xF0) == 0xE0) seqLen = 3;
    else if ((c & 0xF8) == 0xF0) seqLen = 4;
    if (seqLen == 1 || i + seqLen > len) {
      ++i;  // Stray continuation byte or truncated sequence
      continue;
    }

    const uint8_t b1 = static_cast<uint8_t>(src[i + 1]);
    if (seqLen == 2 && c == 0xC2 && b1 == 0xA0) {
      append(" ");                                    // U+00A0 no-break space
    } else if (seqLen == 3 && c == 0xE2 && b1 == 0x80) {
      const uint8_t b2 = static_cast<uint8_t>(src[i + 2]);
      if (b2 >= 0x98 && b2 <= 0x9B) append("'");      // U+2018..201B single quotes
      else if (b2 == 0xB2) append("'");               // U+2032 prime
      else if (b2 >= 0x9C && b2 <= 0x9F) append("\""); // U+201C..201F double quotes
      else if (b2 == 0xB3) append("\"");              // U+2033 double prime
      else if (b2 >= 0x90 && b2 <= 0x95) append("-"); // U+2010..2015 hyphens/dashes
      else if (b2 == 0xA6) append("...");             // U+2026 ellipsis
      else if (b2 == 0xA2) append("*");               // U+2022 bullet
      else if (b2 >= 0x80 && b2 <= 0x8A) append(" "); // U+2000..200A spaces
      // Anything else in this block (zero-width chars etc.) is dropped.
    }
    // All other non-ASCII (accents, emoji, ...) is dropped.
    i += seqLen;
  }
  return out;
}

String WifiConfig::loadMessagesMenuName()
{
  String s = toDisplayAscii(loadMsgStr(KEY_MSG_MENU, DEFAULT_MSG_MENU_NAME));
  s.trim();
  return (s.length() > 0) ? s : String(DEFAULT_MSG_MENU_NAME);
}

bool WifiConfig::saveMessagesMenuName(const String &name)
{
  String s = name;
  s.replace("\n", " ");
  s.replace("\r", "");
  s.trim();
  if (s.length() == 0) {
    s = DEFAULT_MSG_MENU_NAME;
  }
  return saveMsgStr(KEY_MSG_MENU, s);
}

String WifiConfig::loadMessagesTopText()
{
  return toDisplayAscii(loadMsgStr(KEY_MSG_TOP, DEFAULT_MSG_TOP_TEXT));
}

bool WifiConfig::saveMessagesTopText(const String &text)
{
  return saveMsgStr(KEY_MSG_TOP, text);
}

String WifiConfig::loadMessagesBottomText()
{
  return toDisplayAscii(loadMsgStr(KEY_MSG_BOT, DEFAULT_MSG_BOT_TEXT));
}

bool WifiConfig::saveMessagesBottomText(const String &text)
{
  return saveMsgStr(KEY_MSG_BOT, text);
}

void WifiConfig::loadDefaultMessages(std::vector<String> &out)
{
  out.clear();
  out.reserve(DEFAULT_MSG_SAYINGS_COUNT);
  for (size_t i = 0; i < DEFAULT_MSG_SAYINGS_COUNT; ++i) {
    out.emplace_back(DEFAULT_MSG_SAYINGS[i]);
  }
}

void WifiConfig::loadMessages(std::vector<String> &out)
{
  out.clear();
  Preferences prefs;
  if (!prefs.begin(MSG_NAMESPACE, true)) {
    loadDefaultMessages(out);
    return;
  }

  if (!prefs.isKey(KEY_MSG_SAY)) {
    prefs.end();
    loadDefaultMessages(out);
    return;
  }

  String raw = prefs.getString(KEY_MSG_SAY, "");
  prefs.end();

  int start = 0;
  while (start <= (int)raw.length()) {
    int nl = raw.indexOf('\n', start);
    String line = toDisplayAscii((nl < 0) ? raw.substring(start) : raw.substring(start, nl));
    line.trim();
    if (line.length() > 0) {
      out.push_back(line);
    }
    if (nl < 0) break;
    start = nl + 1;
  }

  if (out.empty()) {
    loadDefaultMessages(out);
  }
}

bool WifiConfig::saveMessages(const std::vector<String> &sayings)
{
  String joined;
  for (size_t i = 0; i < sayings.size(); ++i) {
    String line = sayings[i];
    line.replace("\r", "");
    line.replace("\n", " ");
    line.trim();
    if (line.length() == 0) continue;
    if (joined.length() > 0) joined += "\n";
    joined += line;
  }

  Preferences prefs;
  if (!prefs.begin(MSG_NAMESPACE, false)) {
    return false;
  }
  if (joined.length() == 0) {
    prefs.remove(KEY_MSG_SAY);
  } else {
    prefs.putString(KEY_MSG_SAY, joined);
  }
  prefs.end();
  return true;
}

void WifiConfig::loadDefaultMagic8Answers(std::vector<String> &out)
{
  out.clear();
  out.reserve(DEFAULT_MAGIC8_ANSWERS_COUNT);
  for (size_t i = 0; i < DEFAULT_MAGIC8_ANSWERS_COUNT; ++i) {
    out.emplace_back(DEFAULT_MAGIC8_ANSWERS[i]);
  }
}

void WifiConfig::loadMagic8Answers(std::vector<String> &out)
{
  out.clear();
  Preferences prefs;
  if (!prefs.begin(MAGIC8_NAMESPACE, true)) {
    loadDefaultMagic8Answers(out);
    return;
  }
  String raw = prefs.isKey(KEY_MAGIC8_ANS) ? prefs.getString(KEY_MAGIC8_ANS, "") : "";
  prefs.end();

  int start = 0;
  while (start < (int)raw.length()) {
    int nl = raw.indexOf('\n', start);
    if (nl < 0) nl = raw.length();
    String line = toDisplayAscii(raw.substring(start, nl), 48);
    line.trim();
    if (line.length() > 0) {
      out.push_back(line);
    }
    start = nl + 1;
  }

  if (out.empty()) {
    loadDefaultMagic8Answers(out);
  }
}

bool WifiConfig::saveMagic8Answers(const std::vector<String> &answers)
{
  String joined;
  size_t count = 0;
  for (size_t i = 0; i < answers.size() && count < 40; ++i) {
    String line = toDisplayAscii(answers[i], 48);
    line.replace("\r", "");
    line.replace("\n", " ");
    line.trim();
    if (line.length() == 0) continue;
    if (joined.length() > 0) joined += "\n";
    joined += line;
    ++count;
  }
  if (joined.length() == 0) {
    std::vector<String> defaults;
    loadDefaultMagic8Answers(defaults);
    return saveMagic8Answers(defaults);
  }

  Preferences prefs;
  if (!prefs.begin(MAGIC8_NAMESPACE, false)) {
    return false;
  }
  size_t w = prefs.putString(KEY_MAGIC8_ANS, joined);
  prefs.end();
  return w > 0;
}

uint16_t WifiConfig::loadMagic8HoldSeconds()
{
  Preferences prefs;
  if (!prefs.begin(MAGIC8_NAMESPACE, true)) {
    return DEFAULT_MAGIC8_HOLD_SECONDS;
  }
  uint16_t val = prefs.isKey(KEY_MAGIC8_HOLD)
                 ? prefs.getUShort(KEY_MAGIC8_HOLD, DEFAULT_MAGIC8_HOLD_SECONDS)
                 : DEFAULT_MAGIC8_HOLD_SECONDS;
  prefs.end();
  if (val < MIN_MAGIC8_HOLD_SECONDS) return MIN_MAGIC8_HOLD_SECONDS;
  if (val > MAX_MAGIC8_HOLD_SECONDS) return MAX_MAGIC8_HOLD_SECONDS;
  return val;
}

bool WifiConfig::saveMagic8HoldSeconds(uint16_t seconds)
{
  if (seconds < MIN_MAGIC8_HOLD_SECONDS) seconds = MIN_MAGIC8_HOLD_SECONDS;
  if (seconds > MAX_MAGIC8_HOLD_SECONDS) seconds = MAX_MAGIC8_HOLD_SECONDS;

  Preferences prefs;
  if (!prefs.begin(MAGIC8_NAMESPACE, false)) {
    return false;
  }
  size_t w = prefs.putUShort(KEY_MAGIC8_HOLD, seconds);
  prefs.end();
  return w > 0;
}

size_t WifiConfig::loadCountdowns(Countdowns::Event *out, size_t maxEvents, int defaultYear)
{
  Preferences prefs;
  // Opened read-write: a read-only open of a namespace that doesn't exist yet
  // logs an nvs_open error every time, and this runs daily and on every visit.
  if (!prefs.begin(DAYS_NAMESPACE, false)) {
    return Countdowns::defaults(out, maxEvents, defaultYear);
  }
  if (!prefs.isKey(KEY_DAYS_EVENTS)) {
    prefs.end();
    return Countdowns::defaults(out, maxEvents, defaultYear);
  }
  String raw = prefs.getString(KEY_DAYS_EVENTS, "");
  prefs.end();
  return Countdowns::parse(raw.c_str(), out, maxEvents);
}

bool WifiConfig::saveCountdowns(const Countdowns::Event *events, size_t count)
{
  // About 1.5 KB: the callers run on Task_Time, which has a 20 KB stack.
  char text[Countdowns::MAX_SERIALIZED_LEN];
  if (!Countdowns::serialize(events, count, text, sizeof(text))) {
    return false;
  }
  Preferences prefs;
  if (!prefs.begin(DAYS_NAMESPACE, false)) {
    return false;
  }
  // An empty list is saved too (as ""), so deleting every event sticks
  // instead of bringing the defaults back.
  prefs.putString(KEY_DAYS_EVENTS, text);
  // putString() returns 0 for an empty string even when it worked: read back.
  bool ok = prefs.isKey(KEY_DAYS_EVENTS) && prefs.getString(KEY_DAYS_EVENTS, "") == text;
  prefs.end();
  return ok;
}

int WifiConfig::loadSelectedFace(int faceCount, int settingsIndex)
{
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, true)) {
    return 0;
  }
  int idx = prefs.getInt(KEY_FACE_IDX, 0);
  prefs.end();
  if (idx < 0 || idx >= faceCount || idx == settingsIndex) {
    return 0;
  }
  return idx;
}

bool WifiConfig::saveSelectedFace(int index)
{
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, false)) {
    return false;
  }
  size_t w = prefs.putInt(KEY_FACE_IDX, index);
  prefs.putUChar(KEY_FACE_VER, FACE_SCHEMA_VERSION);
  prefs.end();
  return w > 0;
}

uint32_t WifiConfig::loadEnabledFacesMask()
{
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, true)) {
    return 0xFFFFFFFFUL;
  }

  uint32_t mask = 0xFFFFFFFFUL;
  if (prefs.isKey(KEY_FACE_MASK32)) {
    mask = prefs.getUInt(KEY_FACE_MASK32, 0xFFFFFFFFUL);
    if (prefs.isKey(KEY_FACE_CNT)) {
      uint8_t savedCount = prefs.getUChar(KEY_FACE_CNT, 32);
      if (savedCount < 32) {
        mask |= (0xFFFFFFFFUL << savedCount);
      }
    }
  } else if (prefs.isKey(KEY_FACE_MASK)) {
    // Migrate legacy 16-bit mask while preserving previously disabled faces
    // and defaulting any newly added faces to enabled.
    uint16_t legacyMask = prefs.getUShort(KEY_FACE_MASK, 0xFFFF);
    mask = static_cast<uint32_t>(legacyMask) | 0xFFFF0000UL;
    if (prefs.isKey(KEY_FACE_CNT)) {
      uint8_t savedCount = prefs.getUChar(KEY_FACE_CNT, 16);
      if (savedCount < 32) {
        mask |= (0xFFFFFFFFUL << savedCount);
      }
    } else {
      int topBit = -1;
      for (int b = 15; b >= 0; --b) {
        if ((legacyMask & (1U << b)) != 0) {
          topBit = b;
          break;
        }
      }
      if (topBit >= 0 && topBit < 32) {
        mask |= (0xFFFFFFFFUL << topBit);
      }
    }
  }
  prefs.end();
  return mask;
}

bool WifiConfig::saveEnabledFacesMask(uint32_t mask, int settingsIndex)
{
  if (settingsIndex >= 0 && settingsIndex < 32) {
    mask |= (0xFFFFFFFFUL << settingsIndex);
  }
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, false)) {
    return false;
  }
  size_t w = prefs.putUInt(KEY_FACE_MASK32, mask);
  if (settingsIndex >= 0 && settingsIndex < 32) {
    prefs.putUChar(KEY_FACE_CNT, static_cast<uint8_t>(settingsIndex));
  }
  prefs.putUChar(KEY_FACE_VER, FACE_SCHEMA_VERSION);
  prefs.end();
  return w > 0;
}

void WifiConfig::migrateFaceIndicesIfNeeded()
{
  {
    Preferences prefs;
    if (!prefs.begin(PREF_NAMESPACE, true)) {
      return;
    }
    uint8_t ver = prefs.getUChar(KEY_FACE_VER, 0);
    prefs.end();
    if (ver >= FACE_SCHEMA_VERSION) {
      return;
    }
  }

  // Schema v0 -> v1: original FACE_PACMAN (index 1) was removed, shifting old
  // indices 2..15 down by 1 into 1..14 (Pacman..Christmas), with Settings at 15.
  // Rebuild the v1 layout (Settings at SCHEMA_V1_SETTINGS_INDEX), not the
  // current one, so faces added later before Settings default to enabled.
  const int V1_SETTINGS_INDEX = ClockfaceRegistry::SCHEMA_V1_SETTINGS_INDEX;
  uint32_t oldMask = loadEnabledFacesMask();

  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, false)) {
    return;
  }
  if (prefs.isKey(KEY_FACE_MASK32) || prefs.isKey(KEY_FACE_MASK)) {
    uint32_t newMask = (oldMask & 0x1UL) |
                       ((oldMask >> 1) & 0x7FFEUL) |
                       (0xFFFFFFFFUL << V1_SETTINGS_INDEX);
    prefs.putUInt(KEY_FACE_MASK32, newMask);
    prefs.putUChar(KEY_FACE_CNT, static_cast<uint8_t>(V1_SETTINGS_INDEX));
  }
  if (prefs.isKey(KEY_FACE_IDX)) {
    int oldIdx = prefs.getInt(KEY_FACE_IDX, 0);
    if (oldIdx >= 2 && oldIdx <= V1_SETTINGS_INDEX) {
      prefs.putInt(KEY_FACE_IDX, oldIdx - 1);
    }
  }
  prefs.putUChar(KEY_FACE_VER, FACE_SCHEMA_VERSION);
  prefs.end();
}

bool WifiConfig::isFaceEnabled(uint32_t mask, int index, int settingsIndex)
{
  if (index == settingsIndex) {
    return true;
  }
  if (index < 0 || index >= 32) {
    return false;
  }
  return (mask & (1UL << index)) != 0;
}

bool WifiConfig::loadDailyJoke(String &dateOut, String &jokeOut)
{
  dateOut = "";
  jokeOut = "";
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, true)) {
    return false;
  }
  dateOut = prefs.getString(KEY_JOKE_DATE, "");
  jokeOut = prefs.getString(KEY_JOKE_TEXT, "");
  prefs.end();
  return dateOut.length() > 0 && jokeOut.length() > 0;
}

bool WifiConfig::saveDailyJoke(const String &date, const String &joke)
{
  if (date.length() == 0 || joke.length() == 0) {
    return false;
  }
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, false)) {
    return false;
  }
  prefs.putString(KEY_JOKE_DATE, date);
  prefs.putString(KEY_JOKE_TEXT, joke);
  prefs.end();
  return true;
}

String WifiConfig::getFallbackDailyJoke(int year, int month, int day)
{
  static const char *const KID_JOKES[] = {
    "Why did the math book look sad? Because it had too many problems!",
    "What do you call a bear with no teeth? A gummy bear!",
    "Why couldn't the bicycle stand up by itself? It was two-tired!",
    "What do you call a sleeping dinosaur? A dino-snore!",
    "Why did the golfer bring two pairs of pants? In case he got a hole in one!",
    "What do you call a fake noodle? An impasta!",
    "Why did the banana go to the doctor? Because it wasn't peeling well!",
    "What kind of tree fits in your hand? A palm tree!",
    "Why did the cookie go to the nurse? Because it felt crummy!",
    "What do you call a cow with no legs? Ground beef!",
    "Why are fish so smart? Because they live in schools!",
    "What did one ocean say to the other? Nothing, they just waved!",
    "Why did the picture go to jail? Because it was framed!",
    "What has keys that open no locks? A piano!",
    "Why did the robot go on vacation? To recharge its batteries!",
    "What do you call cheese that isn't yours? Nacho cheese!",
    "Why did the scarecrow win an award? He was outstanding in his field!",
    "What kind of room has no doors or windows? A mushroom!",
    "Why can't you give Elsa a balloon? Because she will let it go!",
    "What do you call a boomerang that won't come back? A stick!"
  };
  constexpr size_t COUNT = sizeof(KID_JOKES) / sizeof(KID_JOKES[0]);
  uint32_t seed = (uint32_t)(year * 372 + month * 31 + day);
  return String(KID_JOKES[seed % COUNT]);
}

namespace {
String extractJsonStringField(const String &json, const char *key)
{
  String pattern = String("\"") + key + "\"";
  int idx = json.indexOf(pattern);
  if (idx < 0) return "";
  int colon = json.indexOf(':', idx + pattern.length());
  if (colon < 0) return "";
  int startQuote = json.indexOf('"', colon + 1);
  if (startQuote < 0) return "";

  String out;
  bool escaped = false;
  for (int i = startQuote + 1; i < (int)json.length(); ++i) {
    char c = json[i];
    if (escaped) {
      if (c == 'n' || c == 'r') out += ' ';
      else if (c == 't') out += ' ';
      else out += c;
      escaped = false;
    } else if (c == '\\') {
      escaped = true;
    } else if (c == '"') {
      return out;
    } else {
      out += c;
    }
  }
  return "";
}
}  // namespace

bool WifiConfig::fetchDailyJokeIfNeeded(int year, int month, int day, bool connectWifiIfNeeded)
{
  char dateBuf[16];
  snprintf(dateBuf, sizeof(dateBuf), "%04d-%02d-%02d", year, month, day);
  String today(dateBuf);

  String cachedDate, cachedJoke;
  if (loadDailyJoke(cachedDate, cachedJoke) && cachedDate == today) {
    return true;
  }

  // Any Settings visit after this point (even one that has already ended by
  // the time we finish) means our connection may have been torn down.
  const uint32_t settingsGenAtStart = WifiRadio::settingsGeneration();

  bool weStartedWifi = false;
  if (WiFi.status() != WL_CONNECTED && connectWifiIfNeeded) {
    String ssid, pass;
    if (load(ssid, pass)) {
      {
        WifiRadio::Guard radio;
        if (WifiRadio::settingsActive()) {
          // Settings owns the radio (SoftAP); don't reconfigure it. Nothing is
          // cached, so the next Joke face visit retries the fetch.
          return false;
        }
        WiFi.persistent(false);
        WiFi.mode(WIFI_STA);
        WiFi.begin(ssid.c_str(), pass.c_str());
        weStartedWifi = true;
      }
      unsigned long start = millis();
      while (WiFi.status() != WL_CONNECTED && (millis() - start) < 6000UL &&
             !WifiRadio::settingsActive()) {
        delay(250);
      }
    }
  }

  String fetchedJoke;
  // Don't run a ~40 KB TLS handshake alongside the Settings portal, even if
  // the STA side happens to be connected (e.g. during Settings' own WiFi test).
  if (WiFi.status() == WL_CONNECTED && !WifiRadio::settingsActive()) {
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.setTimeout(3000);
    if (http.begin(client, "https://v2.jokeapi.dev/joke/Pun,Misc?blacklistFlags=nsfw,religious,political,racist,sexist,explicit&safe-mode")) {
      int code = http.GET();
      if (code == HTTP_CODE_OK) {
        // Cap HTTP body read to 1024 bytes to prevent heap exhaustion on unexpected responses
        String payload;
        payload.reserve(512);
        WiFiClient *stream = http.getStreamPtr();
        unsigned long readStart = millis();
        while (stream && payload.length() < 1024 && (millis() - readStart) < 3000UL) {
          while (stream->available() && payload.length() < 1024) {
            payload += static_cast<char>(stream->read());
          }
          if (!http.connected() && !stream->available()) {
            break;
          }
          delay(10);
        }
        String single = extractJsonStringField(payload, "joke");
        if (single.length() > 0) {
          fetchedJoke = single;
        } else {
          String setup = extractJsonStringField(payload, "setup");
          String delivery = extractJsonStringField(payload, "delivery");
          if (setup.length() > 0 && delivery.length() > 0) {
            fetchedJoke = setup + "  " + delivery;
          }
        }
      }
      http.end();
    }
  }

  bool interruptedBySettings = false;
  {
    WifiRadio::Guard radio;
    const bool settingsNow = WifiRadio::settingsActive();
    interruptedBySettings = settingsNow ||
                            (WifiRadio::settingsGeneration() != settingsGenAtStart);
    if (weStartedWifi && !settingsNow) {
      WiFi.disconnect(true);
      WiFi.mode(WIFI_OFF);
    }
    // else if Settings is active it owns the radio (SoftAP); leave it running.
  }

  if (fetchedJoke.length() == 0) {
    if (interruptedBySettings) {
      // The fetch was interrupted, not refused: don't pin the fallback joke for
      // the whole day so the next Joke face visit can try again.
      return false;
    }
    fetchedJoke = getFallbackDailyJoke(year, month, day);
  }

  // Sanitize to printable ASCII (smart quotes/dashes mapped) and cap length
  String cleanJoke = toDisplayAscii(fetchedJoke, 160);
  cleanJoke.trim();
  if (cleanJoke.length() == 0) {
    cleanJoke = getFallbackDailyJoke(year, month, day);
  }
  saveDailyJoke(today, cleanJoke);
  return true;
}
