#ifndef CWDateTimeCf_h
#define CWDateTimeCf_h

#include <Arduino.h>
#include <RTClib.h>
#include <time.h>

struct TimeSnapshot
{
  int year;
  int month;
  int day;
  int hour;
  int minute;
  int second;
  int weekday;
  bool isAM;
};

class CWDateTime
{
  private:
    RTC_PCF8563 rtc;
    portMUX_TYPE _cacheMux = portMUX_INITIALIZER_UNLOCKED;
    uint32_t _cachedUnixTime = 0;
    unsigned long _lastSyncMillis = 0;
    // False if the RTC never answered at boot; time then comes from the ESP32
    // system clock (set by NTP when WiFi is configured). Written only in begin().
    bool _rtcAvailable = false;

    bool beginRtc();
    static bool systemClockNow(DateTime &out);
    DateTime now();
    bool updateRtcFromTm(const struct tm &timeinfo, const char *logMsg);

  public:
    // onStatus (optional) is told which slow step is running, for the boot screen.
    void begin(void (*onStatus)(const char *status) = nullptr);
    bool syncTimeNtp();
    // Non-blocking NTP: startNtpSync() kicks off SNTP (WiFi must be connected),
    // then call pollNtpSync() each loop; it returns true once SNTP has completed
    // and the RTC has been updated.
    bool startNtpSync();
    bool pollNtpSync();
    bool applyTimeZone();
    void formatDateTime(char *buf, size_t len);
    TimeSnapshot snapshot();

    char *getHour(const char *format);
    char *getMinute(const char *format);
    char *getSecond(const char *format);
    int getHour();
    int getMinute();
    int getSecond();

    int getWeekday();
    bool isAM();

    int getDay();
    int getMonth();
    int getYear();
};

#endif
