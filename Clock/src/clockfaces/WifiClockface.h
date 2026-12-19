#ifndef WifiClockface_h
#define WifiClockface_h

#include <Adafruit_GFX.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <memory>
#include "../core/IClockface.h"
#include "../core/CWDateTime.h"
#include "../core/Countdowns.h"

/**
 * Clockface/mode for the Settings menu option.
 * Turns on a SoftAP + captive-portal web server when active so the user can
 * configure home WiFi credentials and menu dial display rotation in NVS, and
 * turns the WiFi radio completely off on teardown().
 */
class WifiClockface : public IClockface {
  public:
    using RotationCallback = void (*)(uint8_t);
    using PowerTimeoutCallback = void (*)(uint16_t, uint16_t);
    using MenuSettingsCallback = void (*)();

  private:
    static constexpr const char *AP_SSID = "MatrixWiFi";

    Adafruit_GFX *_display;
    CWDateTime *_dateTime = nullptr;
    RotationCallback _onRotationChanged = nullptr;
    PowerTimeoutCallback _onPowerTimeoutsChanged = nullptr;
    MenuSettingsCallback _onMenuSettingsChanged = nullptr;
    std::unique_ptr<WebServer> _server;
    std::unique_ptr<DNSServer> _dnsServer;

    // Background STA connection test (WiFi save) / NTP sync (time zone save).
    // Runs from update() so neither the matrix nor the web server is blocked,
    // and only starts after the HTTP response has gone out: once the STA side
    // connects, the SoftAP hops to the home router's channel and the phone may
    // briefly drop off the portal.
    enum StaTestPurpose : uint8_t {
      STA_PURPOSE_WIFI = 0,
      STA_PURPOSE_TZ   = 1
    };

    enum StaTestState : uint8_t {
      STA_TEST_IDLE       = 0,
      STA_TEST_PENDING    = 1, // waiting for the HTTP response to flush
      STA_TEST_CONNECTING = 2,
      STA_TEST_NTP        = 3,
      STA_TEST_DONE       = 4
    };

    bool _active = false;
    uint8_t _animFrame = 0;
    unsigned long _lastAnimMillis = 0;

    String _statusLine;
    uint16_t _statusColor = 0x07FF; // cyan
    String _savedSsid;
    bool _dirtyDisplay = true;

    StaTestState _staState = STA_TEST_IDLE;
    StaTestPurpose _staPurpose = STA_PURPOSE_WIFI;
    String _staSsid;
    String _staPassword;
    unsigned long _staPhaseStart = 0;
    unsigned long _staConnectTimeoutMs = 0;
    bool _staHasWifi = false;
    bool _staConnected = false;
    bool _staNtpSynced = false;
    bool _staTzApplied = false;
    String _staIp;
    bool _rebootPending = false;
    unsigned long _rebootRequestMillis = 0;

    void handleRoot();
    void handleScan();
    void handleSave();
    void handleDisplay();
    void handleReboot();
    void handleTimeZone();
    void handleMessages();
    void handleMagic8();
    void handleFaces();
    void handleDemo();
    void handleDiagReset();
    void handleDaysUntil();
    void handleTime();
    void handleStatus();
    void handleNotFound();

    void startStaTest(StaTestPurpose purpose, const String &ssid,
                      const String &password, unsigned long connectTimeoutMs);
    void pollStaTest();
    void finishStaTest();
    void resetStaTest();

    void drawScreen();
    void drawAntennaIcon(uint8_t waveStep);
    void drawCenteredText(int16_t y, const String &text, uint16_t color);
    void drawCompactIp(int16_t y, const char *ipText, uint16_t color);

    static String escapeHtml(const String &src);
    static String escapeJson(const String &src);
    static String buildCountdownsJson(const Countdowns::Event *events, size_t count);
    // Whether Days Until is in the dial menu, and why, in a sentence.
    static String daysUntilStatus(const Countdowns::Event *events, size_t count,
                                  const Countdowns::Date &today, bool &inMenu);
    static String buildScanJson();
    static String buildCardPage(const char *title, const String &bodyHtml,
                                const char *backHref, const char *backLabel,
                                const char *script = nullptr);
    void stopServices();
    String formatClockTime() const;

  public:
    WifiClockface(Adafruit_GFX *display,
                  RotationCallback onRotationChanged = nullptr,
                  PowerTimeoutCallback onPowerTimeoutsChanged = nullptr,
                  MenuSettingsCallback onMenuSettingsChanged = nullptr);
    ~WifiClockface() override;
    WifiClockface(const WifiClockface &) = delete;
    WifiClockface &operator=(const WifiClockface &) = delete;

    void setup(CWDateTime *dateTime) override;
    void update() override;
    void teardown() override;
};

#endif

