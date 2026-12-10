#include "CWDateTime.h"
#include "WifiConfig.h"
#include <Arduino.h>
#include "../hardware/pin_config.h"
#include "../hardware/I2CBus.h"
#include <WiFi.h>
#include <esp_sntp.h>
#include <time.h>

const char* ntpServer = "pool.ntp.org";

static const unsigned long WIFI_CONNECT_TIMEOUT_MS = 15000UL;
static const unsigned long RTC_RESYNC_INTERVAL_MS  = 30000UL;
static const int           RTC_BEGIN_ATTEMPTS      = 4;
static const time_t        MIN_VALID_EPOCH         = 1700000000L;

char daysOfTheWeek[7][12] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};

bool CWDateTime::updateRtcFromTm(const struct tm &timeinfo, const char *logMsg)
{
  DateTime synced(
    timeinfo.tm_year + 1900,
    timeinfo.tm_mon + 1,
    timeinfo.tm_mday,
    timeinfo.tm_hour,
    timeinfo.tm_min,
    timeinfo.tm_sec
  );

  if (_rtcAvailable) {
    I2CBus::Guard guard(pdMS_TO_TICKS(1000));
    if (!guard.locked()) {
      Serial.println("I2C bus busy, RTC not updated");
      return false;
    }
    rtc.adjust(synced);
  }

  portENTER_CRITICAL(&_cacheMux);
  _cachedUnixTime = synced.unixtime();
  _lastSyncMillis = millis();
  portEXIT_CRITICAL(&_cacheMux);
  if (logMsg) {
    Serial.println(logMsg);
  }
  return true;
}

bool CWDateTime::syncTimeNtp()
{
  if (WiFi.status() != WL_CONNECTED) {
    return false;
  }

  // POSIX TZ string applies DST automatically only between switch dates.
  configTzTime(WifiConfig::getPosixTimeZone(), ntpServer);

  struct tm timeinfo;
  if (!getLocalTime(&timeinfo, 5000)) {
    Serial.println("NTP failed, using existing RTC time");
    return false;
  }

  return updateRtcFromTm(timeinfo, "RTC set from NTP");
}

bool CWDateTime::startNtpSync()
{
  if (WiFi.status() != WL_CONNECTED) {
    return false;
  }
  // Clear any completion flag left over from an earlier sync so pollNtpSync()
  // only reports the sync started here.
  sntp_set_sync_status(SNTP_SYNC_STATUS_RESET);
  configTzTime(WifiConfig::getPosixTimeZone(), ntpServer);
  return true;
}

bool CWDateTime::pollNtpSync()
{
  if (sntp_get_sync_status() != SNTP_SYNC_STATUS_COMPLETED) {
    return false;
  }
  time_t nowSec = time(nullptr);
  struct tm timeinfo;
  if (nowSec < MIN_VALID_EPOCH || !localtime_r(&nowSec, &timeinfo)) {
    return false;
  }
  return updateRtcFromTm(timeinfo, "RTC set from NTP");
}

bool CWDateTime::applyTimeZone()
{
  time_t nowSec = time(nullptr);
  if (nowSec < MIN_VALID_EPOCH) {
    return false;
  }

  setenv("TZ", WifiConfig::getPosixTimeZone(), 1);
  tzset();

  struct tm timeinfo;
  if (!localtime_r(&nowSec, &timeinfo)) {
    return false;
  }

  return updateRtcFromTm(timeinfo, "RTC updated for new time zone");
}

bool CWDateTime::beginRtc()
{
  for (int attempt = 1; attempt <= RTC_BEGIN_ATTEMPTS; ++attempt) {
    if (attempt > 1) {
      delay(50);
    }
    // Wire must be running on our pins before rtc.begin(): that calls
    // Wire.begin() itself, which would otherwise claim the default pins 8/9,
    // the matrix CLK/LAT lines.
    if (!I2CBus::start(TOUCH_SDA, TOUCH_SCL)) {
      Serial.printf("I2C start failed (attempt %d/%d)\n", attempt, RTC_BEGIN_ATTEMPTS);
      continue;
    }

    I2CBus::Guard guard;
    if (rtc.begin()) {
      return true;
    }
    Serial.printf("RTC not responding (attempt %d/%d)\n", attempt, RTC_BEGIN_ATTEMPTS);
  }
  return false;
}

void CWDateTime::begin(void (*onStatus)(const char *status))
{
  delay(500);  // give RTC time to power up
  I2CBus::init();

  // Never stop here on failure: halting in setup() leaves both displays dark
  // until the power is cycled. Without the RTC the clock runs on the ESP32
  // system clock instead (correct once NTP syncs below).
  _rtcAvailable = beginRtc();
  if (!_rtcAvailable) {
    Serial.println("Couldn't find RTC! Using the system clock");
    // Until NTP sets the system clock, now() counts up from 2000-01-01.
    uint32_t noTime = DateTime(2000, 1, 1, 0, 0, 0).unixtime();
    portENTER_CRITICAL(&_cacheMux);
    _cachedUnixTime = noTime;
    _lastSyncMillis = millis();
    portEXIT_CRITICAL(&_cacheMux);
  }

  String ssid;
  String password;
  if (WifiConfig::load(ssid, password)) {
    // Connect to WiFi with timeout so offline boot still uses RTC time
    if (onStatus) onStatus("Connecting to WiFi...");
    Serial.print("Connecting to WiFi");
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid.c_str(), password.c_str());
    unsigned long wifiStart = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - wifiStart) < WIFI_CONNECT_TIMEOUT_MS) {
      delay(500);
      Serial.print(".");
    }

    if (WiFi.status() == WL_CONNECTED) {
      Serial.println(" connected");
      if (onStatus) onStatus("Syncing time...");
      syncTimeNtp();
      if (WifiConfig::isFaceEnabled(WifiConfig::loadEnabledFacesMask(),
                                    WifiConfig::JOKE_FACE_INDEX,
                                    WifiConfig::SETTINGS_FACE_INDEX)) {
        if (onStatus) onStatus("Fetching joke...");
        DateTime cur = now();
        WifiConfig::fetchDailyJokeIfNeeded(cur.year(), cur.month(), cur.day(), false);
      }
    } else {
      Serial.println(" WiFi timeout, using existing RTC time");
    }

    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
  } else {
    Serial.println("No saved WiFi configured, using existing RTC time");
  }

  // With neither the RTC nor NTP there is no real time; count up from 2000-01-01.
  DateTime current(2000, 1, 1, 0, 0, 0);
  if (_rtcAvailable) {
    I2CBus::Guard guard;
    current = rtc.now();
  } else {
    systemClockNow(current);
  }
  portENTER_CRITICAL(&_cacheMux);
  _cachedUnixTime = current.unixtime();
  _lastSyncMillis = millis();
  portEXIT_CRITICAL(&_cacheMux);
  Serial.println(_rtcAvailable ? "RTC ready" : "Clock ready (no RTC)");
  Serial.println(current.timestamp());
}

bool CWDateTime::systemClockNow(DateTime &out)
{
  time_t sys = time(nullptr);
  struct tm timeinfo;
  if (sys < MIN_VALID_EPOCH || !localtime_r(&sys, &timeinfo)) {
    return false;
  }
  out = DateTime(timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
                 timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
  return true;
}

DateTime CWDateTime::now()
{
  uint32_t cachedUnix = 0;
  unsigned long lastSync = 0;
  portENTER_CRITICAL(&_cacheMux);
  cachedUnix = _cachedUnixTime;
  lastSync = _lastSyncMillis;
  portEXIT_CRITICAL(&_cacheMux);

  unsigned long elapsed = millis() - lastSync;
  if (!_rtcAvailable) {
    DateTime sys;
    if (systemClockNow(sys)) {
      return sys;
    }
  } else if (cachedUnix == 0 || elapsed >= RTC_RESYNC_INTERVAL_MS) {
    I2CBus::Guard guard;
    if (guard.locked()) {
      DateTime hw = rtc.now();
      portENTER_CRITICAL(&_cacheMux);
      _cachedUnixTime = hw.unixtime();
      _lastSyncMillis = millis();
      portEXIT_CRITICAL(&_cacheMux);
      return hw;
    }
  }
  return DateTime(cachedUnix + (uint32_t)(elapsed / 1000UL));
}

TimeSnapshot CWDateTime::snapshot()
{
  DateTime dt = now();
  TimeSnapshot snap;
  snap.year    = dt.year();
  snap.month   = dt.month();
  snap.day     = dt.day();
  snap.hour    = dt.hour();
  snap.minute  = dt.minute();
  snap.second  = dt.second();
  snap.weekday = dt.dayOfTheWeek();
  snap.isAM    = (snap.hour < 12);
  return snap;
}

char *CWDateTime::getHour(const char *format)
{
  static char buffer[3] = {'\0'};
  snprintf(buffer, sizeof(buffer), format, now().hour());
  return buffer;
}

char *CWDateTime::getMinute(const char *format)
{
  static char buffer[3] = {'\0'};
  snprintf(buffer, sizeof(buffer), format, now().minute());
  return buffer;
}

char *CWDateTime::getSecond(const char *format)
{
  static char buffer[3] = {'\0'};
  snprintf(buffer, sizeof(buffer), format, now().second());
  return buffer;
}

int CWDateTime::getHour()
{
  return now().hour();
}

int CWDateTime::getMinute()
{
  return now().minute();
}

int CWDateTime::getSecond()
{
  return now().second();
}

int CWDateTime::getWeekday()
{
  return now().dayOfTheWeek();
}

bool CWDateTime::isAM()
{
  return now().hour() < 12;
}

int CWDateTime::getDay()
{
  return now().day();
}

int CWDateTime::getMonth()
{
  return now().month();
}

int CWDateTime::getYear()
{
  return now().year();
}

void CWDateTime::formatDateTime(char *buf, size_t len)
{
  if (!buf || len == 0) {
    return;
  }

  static const char *SHORT_DAYS[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  static const char *SHORT_MONTHS[] = {"", "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                       "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

  DateTime dt = now();
  uint8_t dow = dt.dayOfTheWeek();
  uint8_t mon = dt.month();
  int hour24 = dt.hour();
  bool am = hour24 < 12;
  int hour12 = hour24 % 12;
  if (hour12 == 0) {
    hour12 = 12;
  }

  const char *dayStr = (dow < 7) ? SHORT_DAYS[dow] : "---";
  const char *monStr = (mon >= 1 && mon <= 12) ? SHORT_MONTHS[mon] : "---";

  snprintf(buf, len, "%s, %s %d - %d:%02d:%02d %s",
           dayStr, monStr, dt.day(),
           hour12, dt.minute(), dt.second(), am ? "AM" : "PM");
}
