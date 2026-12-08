#ifndef ClockfaceCommon_h
#define ClockfaceCommon_h

#include <Adafruit_GFX.h>
#include "../core/CWDateTime.h"
#include "../core/EventBus.h"

extern EventBus eventBus;
extern const char* FORMAT_TWO_DIGITS;

void drawClockDigit(Adafruit_GFX* display, uint8_t digit, int16_t x, int16_t y, uint16_t color);
void drawClockNumber(Adafruit_GFX* display, uint8_t value, int16_t x, int16_t y, uint16_t color);
void drawCompactClockDigit(Adafruit_GFX* display, uint8_t digit, int16_t x, int16_t y, uint16_t color, uint8_t scale);
void drawCompactClockTime(Adafruit_GFX* display, uint8_t hour, uint8_t minute, int16_t x, int16_t y, uint16_t color, uint8_t scale, bool showColon = true);
void drawAmPm(Adafruit_GFX* d, bool am, int16_t lx, int16_t ly, uint16_t color);
void drawCompactTime12h(Adafruit_GFX* display, int hour24, int minute, bool isAM,
                        int16_t x, int16_t y, uint16_t timeColor, uint16_t amPmColor);

// Shared date label lookups
const char* shortMonthName(int month);
const char* upperWeekdayName(int weekday);

// Draws a short "MON D" date (e.g. "NOV 21") in Picopixel, right-aligned so the
// text ends just left of column rightEdgeX, with its baseline at baselineY.
void drawShortDateRight(Adafruit_GFX* display, int month, int day,
                        int16_t rightEdgeX, int16_t baselineY, uint16_t color);

// Shared utility & RGB565 framebuffer helpers for animated clockfaces
float randFloat(float lo, float hi);
void drawFbCompactTimePill(uint16_t* fb, int16_t width, int16_t height,
                           int hour24, int minute, bool isAM,
                           int16_t pillTopY, uint16_t bgColor, uint16_t fgColor);
void flushFbDiff(Adafruit_GFX* display, const uint16_t* fb, uint16_t* prevFb,
                 int16_t width, int16_t height, bool forceFull);

// Framebuffer version of drawShortDateRight: a "MON D" date on a 7-row pill
// (same height/style as drawFbCompactTimePill), text right-aligned to end just
// left of rightEdgeX. The text baseline is pillTopY + 5, which lines it up with
// the time digits of a time pill drawn at the same pillTopY.
void drawFbShortDatePill(uint16_t* fb, int16_t width, int16_t height,
                         int month, int day, int16_t rightEdgeX,
                         int16_t pillTopY, uint16_t bgColor, uint16_t fgColor);

// Shared Demo Mode pacing across animated clockfaces (Aquarium, Haunted House,
// Christmas, Snoopy): plays each event in turn with FIRST_DELAY_S before the
// first act and GAP_S after each act completes, then repeats.
struct DemoScheduler {
  static constexpr float FIRST_DELAY_S = 2.0f;
  static constexpr float GAP_S         = 5.0f;

  bool enabled = false;
  uint8_t step = 0;
  float waitS  = FIRST_DELAY_S;

  void reset(bool enable) {
    enabled = enable;
    step = 0;
    waitS = FIRST_DELAY_S;
  }

  // Returns true on the frame when the next step should trigger.
  // While busy is true, keeps the inter-step gap armed so a full GAP_S pause
  // elapses after the current animation finishes.
  bool pollNext(float dt, bool busy) {
    if (!enabled) return false;
    if (busy) {
      waitS = GAP_S;
      return false;
    }
    waitS -= dt;
    if (waitS > 0.0f) return false;
    waitS = GAP_S;
    return true;
  }

  void advance(uint8_t stepCount) {
    if (stepCount > 0) {
      step = static_cast<uint8_t>((step + 1) % stepCount);
    }
  }
};

// Astronomical lunar phase in [0.0, 1.0): 0.00 = New Moon, 0.25 = First Quarter,
// 0.50 = Full Moon, 0.75 = Last Quarter. Uses UTC time(nullptr) when NTP-synced,
// falling back to Gregorian calendar calculation on TimeSnapshot when offline.
float computeAstronomicalMoonPhase(const TimeSnapshot &snap);

// Precomputed 3D lunar lighting parameters for spherical moon shading.
struct MoonIllum {
  float sx = 0.0f;
  float sz = -1.0f;
  float frac = 0.0f; // 0.0 = New, 1.0 = Full

  void setPhase(float moonPhase, bool southernHemisphere);
  // Returns 0 (unlit earthshine) .. 255 (full sunlit) across a soft terminator.
  uint8_t pixelAlpha(int16_t dx, int16_t dy, float moonR) const;
};

#endif

