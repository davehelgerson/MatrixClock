#ifndef WIFI_CONFIG_H
#define WIFI_CONFIG_H

#include <Arduino.h>
#include <vector>
#include "ClockfaceRegistry.h"
#include "Countdowns.h"

/**
 * Persists and retrieves home WiFi credentials and device display settings
 * in ESP32 NVS storage.
 */
class WifiConfig
{
  public:
    static constexpr uint8_t  DEFAULT_TFT_ROTATION = 3;
    static constexpr uint16_t DEFAULT_DIM_MINUTES  = 5;
    static constexpr uint16_t DEFAULT_OFF_MINUTES  = 15;
    static constexpr uint16_t MIN_TIMEOUT_MINUTES  = 1;
    static constexpr uint16_t MAX_TIMEOUT_MINUTES  = 720;
    static constexpr uint16_t DEFAULT_MAGIC8_HOLD_SECONDS = 13;
    static constexpr uint16_t MIN_MAGIC8_HOLD_SECONDS     = 3;
    static constexpr uint16_t MAX_MAGIC8_HOLD_SECONDS     = 120;
    static constexpr uint8_t  DEFAULT_TZ_INDEX     = 0;
    static constexpr bool     DEFAULT_DST_ENABLED  = true;

    static constexpr uint8_t  DEFAULT_MATRIX_ROTATION       = 0;
    static constexpr bool     DEFAULT_MATRIX_CLKPHASE       = false;
    static constexpr uint8_t  DEFAULT_MATRIX_LATCH_BLANKING = 1;
    static constexpr uint8_t  MIN_MATRIX_LATCH_BLANKING     = 1;
    static constexpr uint8_t  MAX_MATRIX_LATCH_BLANKING     = 4;
    static constexpr uint8_t  DEFAULT_MATRIX_SPEED_MHZ      = 8;
    static constexpr uint8_t  DEFAULT_MATRIX_COLOR_DEPTH    = 8;
    static constexpr uint8_t  MIN_MATRIX_COLOR_DEPTH        = 5;
    static constexpr uint8_t  MAX_MATRIX_COLOR_DEPTH        = 8;
    static constexpr uint8_t  DEFAULT_MATRIX_DRIVE_STRENGTH = 2; // 0=5mA, 1=10mA, 2=20mA, 3=40mA
    static constexpr uint8_t  MAX_MATRIX_DRIVE_STRENGTH     = 3;

    static constexpr const char *DEFAULT_MSG_MENU_NAME = "Messages";
    static constexpr const char *DEFAULT_MSG_TOP_TEXT  = "To Logan:";
    static constexpr const char *DEFAULT_MSG_BOT_TEXT  = "- Dad";

    static constexpr int JOKE_FACE_INDEX     = ClockfaceRegistry::JOKE_INDEX;
    static constexpr int SETTINGS_FACE_INDEX = ClockfaceRegistry::SETTINGS_INDEX;

    static uint16_t normalizeTimeoutMinutes(uint16_t minutes);

    // Converts UTF-8 text to the printable ASCII the matrix fonts can draw:
    // smart quotes/dashes/ellipsis/NBSP map to ASCII equivalents, whitespace
    // control chars become spaces, other non-ASCII is dropped. Output is capped
    // at maxLen characters.
    static String toDisplayAscii(const String &src, size_t maxLen = SIZE_MAX);

    static bool load(String &ssid, String &password);
    static bool save(const String &ssid, const String &password);
    static bool hasSavedCredentials();

    static uint8_t loadTftRotation();
    static bool saveTftRotation(uint8_t rotation);

    static uint16_t loadDimMinutes();
    static uint16_t loadOffMinutes();
    static bool savePowerTimeouts(uint16_t dimMinutes, uint16_t offMinutes);

    static uint8_t loadMatrixRotation();
    static bool saveMatrixRotation(uint8_t rotation);

    static bool loadMatrixClkPhase();
    static uint8_t loadMatrixLatchBlanking();
    static uint8_t loadMatrixSpeedMhz();
    static uint8_t loadMatrixColorDepth();
    static uint8_t loadMatrixDriveStrength();
    static bool saveMatrixTiming(bool clkPhase, uint8_t latchBlanking,
                                 uint8_t speedMhz, uint8_t colorDepth,
                                 uint8_t driveStrength);

    static uint8_t getTimeZoneCount();
    static const char *getTimeZoneLabel(uint8_t index);
    static uint8_t loadTimeZoneIndex();
    static bool loadDstEnabled();
    static bool saveTimeZone(uint8_t index, bool dstEnabled);
    static const char *getPosixTimeZone();
    static bool isSouthernHemisphereTimeZone();

    static String loadMessagesMenuName();
    static bool saveMessagesMenuName(const String &name);
    static String loadMessagesTopText();
    static bool saveMessagesTopText(const String &text);
    static String loadMessagesBottomText();
    static bool saveMessagesBottomText(const String &text);
    static void loadDefaultMessages(std::vector<String> &out);
    static void loadMessages(std::vector<String> &out);
    static bool saveMessages(const std::vector<String> &sayings);

    static void loadDefaultMagic8Answers(std::vector<String> &out);
    static void loadMagic8Answers(std::vector<String> &out);
    static bool saveMagic8Answers(const std::vector<String> &answers);
    static uint16_t loadMagic8HoldSeconds();
    static bool saveMagic8HoldSeconds(uint16_t seconds);

    // Days Until events. Until the list is first saved this returns the
    // default holidays, dated in `defaultYear`; a list saved empty stays empty.
    static size_t loadCountdowns(Countdowns::Event *out, size_t maxEvents, int defaultYear);
    static bool saveCountdowns(const Countdowns::Event *events, size_t count);

    static int loadSelectedFace(int faceCount, int settingsIndex);
    static bool saveSelectedFace(int index);
    static void migrateFaceIndicesIfNeeded();

    // Demo mode: faces that cycle through all of their events back-to-back
    // (5 s apart) instead of on their normal timers.
    static bool loadDemoAquarium();
    static bool loadDemoHauntedHouse();
    static bool loadDemoChristmas();
    static bool loadDemoSnoopy();
    static bool loadDemoDandysWorld();
    static bool saveDemoModes(bool aquarium, bool hauntedHouse, bool christmas,
                              bool snoopy, bool dandysWorld);

    static uint32_t loadEnabledFacesMask();
    static bool saveEnabledFacesMask(uint32_t mask, int settingsIndex);
    static bool isFaceEnabled(uint32_t mask, int index, int settingsIndex);

    static bool loadDailyJoke(String &dateOut, String &jokeOut);
    static bool saveDailyJoke(const String &date, const String &joke);
    static String getFallbackDailyJoke(int year, int month, int day);
    static bool fetchDailyJokeIfNeeded(int year, int month, int day, bool connectWifiIfNeeded);
};

#endif
