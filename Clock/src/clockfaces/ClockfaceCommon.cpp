#include "ClockfaceCommon.h"
#include "../core/WifiConfig.h"
#include "../fonts/picopixel.h"
#include <math.h>
#include <time.h>

EventBus eventBus;

const char* FORMAT_TWO_DIGITS = "%02d";

const uint8_t CLOCK_DIGITS[10][7] = {
  {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E},
  {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},
  {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F},
  {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E},
  {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02},
  {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},
  {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E},
  {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
  {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E},
  {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}
};

const uint8_t COMPACT_CLOCK_DIGITS[10][5] = {
  {0x07, 0x05, 0x05, 0x05, 0x07},
  {0x02, 0x06, 0x02, 0x02, 0x07},
  {0x07, 0x01, 0x07, 0x04, 0x07},
  {0x07, 0x01, 0x07, 0x01, 0x07},
  {0x05, 0x05, 0x07, 0x01, 0x01},
  {0x07, 0x04, 0x07, 0x01, 0x07},
  {0x07, 0x04, 0x07, 0x05, 0x07},
  {0x07, 0x01, 0x01, 0x01, 0x01},
  {0x07, 0x05, 0x07, 0x05, 0x07},
  {0x07, 0x05, 0x07, 0x01, 0x07}
};

void drawClockDigit(Adafruit_GFX* display, uint8_t digit, int16_t x, int16_t y, uint16_t color)
{
  if (!display || digit > 9) return;
  for (uint8_t row = 0; row < 7; row++) {
    for (uint8_t col = 0; col < 5; col++) {
      if (CLOCK_DIGITS[digit][row] & (0x10 >> col)) {
        display->drawPixel(x + col, y + row, color);
      }
    }
  }
}

void drawClockNumber(Adafruit_GFX* display, uint8_t value, int16_t x, int16_t y, uint16_t color)
{
  drawClockDigit(display, value / 10, x, y, color);
  drawClockDigit(display, value % 10, x + 6, y, color);
}

void drawCompactClockDigit(Adafruit_GFX* display, uint8_t digit, int16_t x, int16_t y, uint16_t color, uint8_t scale)
{
  if (!display || digit > 9) return;
  for (uint8_t row = 0; row < 5; row++) {
    for (uint8_t col = 0; col < 3; col++) {
      if (COMPACT_CLOCK_DIGITS[digit][row] & (0x04 >> col)) {
        display->fillRect(x + (col * scale), y + (row * scale), scale, scale, color);
      }
    }
  }
}

void drawCompactClockTime(Adafruit_GFX* display, uint8_t hour, uint8_t minute, int16_t x, int16_t y, uint16_t color, uint8_t scale, bool showColon)
{
  drawCompactClockDigit(display, hour / 10, x, y, color, scale);
  drawCompactClockDigit(display, hour % 10, x + (4 * scale), y, color, scale);
  if (showColon) {
    display->fillRect(x + (8 * scale), y + scale, scale, scale, color);
    display->fillRect(x + (8 * scale), y + (3 * scale), scale, scale, color);
  }
  drawCompactClockDigit(display, minute / 10, x + (10 * scale), y, color, scale);
  drawCompactClockDigit(display, minute % 10, x + (14 * scale), y, color, scale);
}

// Draws 7x5 pixel-art "AM" or "PM" at (lx, ly).
void drawAmPm(Adafruit_GFX* d, bool am, int16_t lx, int16_t ly, uint16_t color)
{
  if (am) {
    d->drawPixel(lx + 1, ly,     color);
    d->drawPixel(lx,     ly + 1, color); d->drawPixel(lx + 2, ly + 1, color);
    d->fillRect( lx,     ly + 2, 3, 1, color);
    d->drawPixel(lx,     ly + 3, color); d->drawPixel(lx + 2, ly + 3, color);
    d->drawPixel(lx,     ly + 4, color); d->drawPixel(lx + 2, ly + 4, color);
  } else {
    d->fillRect( lx,     ly,     2, 1, color);
    d->drawPixel(lx,     ly + 1, color); d->drawPixel(lx + 2, ly + 1, color);
    d->fillRect( lx,     ly + 2, 2, 1, color);
    d->drawPixel(lx,     ly + 3, color);
    d->drawPixel(lx,     ly + 4, color);
  }
  const int16_t mx = lx + 4;
  d->drawPixel(mx,     ly,     color); d->drawPixel(mx + 2, ly,     color);
  d->fillRect( mx,     ly + 1, 3, 1, color);
  d->drawPixel(mx,     ly + 2, color); d->drawPixel(mx + 2, ly + 2, color);
  d->drawPixel(mx,     ly + 3, color); d->drawPixel(mx + 2, ly + 3, color);
  d->drawPixel(mx,     ly + 4, color); d->drawPixel(mx + 2, ly + 4, color);
}

void drawCompactTime12h(Adafruit_GFX* display, int hour24, int minute, bool isAM,
                        int16_t x, int16_t y, uint16_t timeColor, uint16_t amPmColor)
{
  if (!display) return;
  if (hour24 < 0 || hour24 > 23) hour24 = 0;
  if (minute < 0 || minute > 59) minute = 0;

  int h12 = hour24 % 12;
  if (h12 == 0) h12 = 12;

  if (h12 >= 10) {
    drawCompactClockDigit(display, static_cast<uint8_t>(h12 / 10), x, y, timeColor, 1);
    x += 4;
  }
  drawCompactClockDigit(display, static_cast<uint8_t>(h12 % 10), x, y, timeColor, 1);
  x += 4;
  display->drawPixel(x, y + 1, timeColor);
  display->drawPixel(x, y + 3, timeColor);
  x += 2;
  drawCompactClockDigit(display, static_cast<uint8_t>(minute / 10), x, y, timeColor, 1);
  x += 4;
  drawCompactClockDigit(display, static_cast<uint8_t>(minute % 10), x, y, timeColor, 1);
  x += 5;
  drawAmPm(display, isAM, x, y, amPmColor);
}

const char* shortMonthName(int month)
{
  static const char* const MONTHS[12] = {
    "JAN", "FEB", "MAR", "APR", "MAY", "JUN",
    "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"
  };
  return (month >= 1 && month <= 12) ? MONTHS[month - 1] : "---";
}

const char* upperWeekdayName(int weekday)
{
  static const char* const WEEKDAYS[7] = {
    "SUNDAY", "MONDAY", "TUESDAY", "WEDNESDAY", "THURSDAY", "FRIDAY", "SATURDAY"
  };
  return (weekday >= 0 && weekday < 7) ? WEEKDAYS[weekday] : "";
}

namespace {
// Lets Adafruit_GFX text/shape routines draw into an RGB565 framebuffer.
class FramebufferGfx : public Adafruit_GFX {
  public:
    FramebufferGfx(uint16_t* fb, int16_t width, int16_t height)
      : Adafruit_GFX(width, height), _fb(fb) {}

    void drawPixel(int16_t x, int16_t y, uint16_t color) override {
      if (_fb && x >= 0 && x < _width && y >= 0 && y < _height) {
        _fb[y * _width + x] = color;
      }
    }

  private:
    uint16_t* _fb;
};

struct ShortDateLayout {
  char text[12];
  int16_t cursorX;   // Cursor x that right-aligns the text
  int16_t textLeft;  // First column the text occupies
};

// Formats "MON D", selects the Picopixel font on gfx, and computes the cursor
// position that makes the text end just left of rightEdgeX.
ShortDateLayout layoutShortDate(Adafruit_GFX* gfx, int month, int day,
                                int16_t rightEdgeX, int16_t baselineY)
{
  ShortDateLayout layout;
  snprintf(layout.text, sizeof(layout.text), "%s %d", shortMonthName(month), day);

  gfx->setFont(&Picopixel);
  gfx->setTextSize(1);
  gfx->setTextWrap(false);
  int16_t x1, y1;
  uint16_t w, h;
  gfx->getTextBounds(layout.text, 0, baselineY, &x1, &y1, &w, &h);
  layout.cursorX = rightEdgeX - static_cast<int16_t>(w) - x1;
  layout.textLeft = layout.cursorX + x1;
  return layout;
}
}  // namespace

void drawShortDateRight(Adafruit_GFX* display, int month, int day,
                        int16_t rightEdgeX, int16_t baselineY, uint16_t color)
{
  if (!display) return;

  ShortDateLayout layout = layoutShortDate(display, month, day, rightEdgeX, baselineY);
  display->setTextColor(color);
  display->setCursor(layout.cursorX, baselineY);
  display->print(layout.text);
}

void drawFbShortDatePill(uint16_t* fb, int16_t width, int16_t height,
                         int month, int day, int16_t rightEdgeX,
                         int16_t pillTopY, uint16_t bgColor, uint16_t fgColor)
{
  if (!fb) return;

  FramebufferGfx gfx(fb, width, height);
  const int16_t baselineY = pillTopY + 5;
  ShortDateLayout layout = layoutShortDate(&gfx, month, day, rightEdgeX, baselineY);

  // 1px padding left of the text; the text already ends 1px short of rightEdgeX.
  const int16_t pillLeft = layout.textLeft - 1;
  gfx.fillRect(pillLeft, pillTopY, rightEdgeX - pillLeft + 1, 7, bgColor);

  gfx.setTextColor(fgColor);
  gfx.setCursor(layout.cursorX, baselineY);
  gfx.print(layout.text);
}

float randFloat(float lo, float hi)
{
  float u = static_cast<float>(random(0, 10001)) / 10000.0f;
  return lo + u * (hi - lo);
}

void drawFbCompactTimePill(uint16_t* fb, int16_t width, int16_t height,
                           int hour24, int minute, bool isAM,
                           int16_t pillTopY, uint16_t bgColor, uint16_t fgColor)
{
  if (!fb) return;
  if (hour24 < 0 || hour24 > 23) hour24 = 0;
  if (minute < 0 || minute > 59) minute = 0;

  auto setPx = [fb, width, height](int16_t px, int16_t py, uint16_t col) {
    if (px >= 0 && px < width && py >= 0 && py < height) {
      fb[py * width + px] = col;
    }
  };

  int h12 = hour24 % 12;
  if (h12 == 0) h12 = 12;

  int16_t boxRight = (h12 >= 10) ? 30 : 26;
  for (int16_t py = pillTopY; py <= pillTopY + 6; ++py) {
    for (int16_t px = 2; px <= boxRight; ++px) {
      setPx(px, py, bgColor);
    }
  }

  auto drawDigit = [&setPx](uint8_t d, int16_t x, int16_t y, uint16_t col) {
    if (d > 9) return;
    for (uint8_t r = 0; r < 5; ++r) {
      for (uint8_t c = 0; c < 3; ++c) {
        if (COMPACT_CLOCK_DIGITS[d][r] & (0x04 >> c)) {
          setPx(x + c, y + r, col);
        }
      }
    }
  };

  int16_t x = 3;
  const int16_t y = pillTopY + 1;
  if (h12 >= 10) {
    drawDigit(static_cast<uint8_t>(h12 / 10), x, y, fgColor);
    x += 4;
  }
  drawDigit(static_cast<uint8_t>(h12 % 10), x, y, fgColor);
  x += 4;
  setPx(x, y + 1, fgColor);
  setPx(x, y + 3, fgColor);
  x += 2;
  drawDigit(static_cast<uint8_t>(minute / 10), x, y, fgColor);
  x += 4;
  drawDigit(static_cast<uint8_t>(minute % 10), x, y, fgColor);
  x += 5;

  // 7x5 AM/PM
  if (isAM) {
    setPx(x + 1, y,     fgColor);
    setPx(x,     y + 1, fgColor); setPx(x + 2, y + 1, fgColor);
    setPx(x,     y + 2, fgColor); setPx(x + 1, y + 2, fgColor); setPx(x + 2, y + 2, fgColor);
    setPx(x,     y + 3, fgColor); setPx(x + 2, y + 3, fgColor);
    setPx(x,     y + 4, fgColor); setPx(x + 2, y + 4, fgColor);
  } else {
    setPx(x,     y,     fgColor); setPx(x + 1, y,     fgColor);
    setPx(x,     y + 1, fgColor); setPx(x + 2, y + 1, fgColor);
    setPx(x,     y + 2, fgColor); setPx(x + 1, y + 2, fgColor);
    setPx(x,     y + 3, fgColor);
    setPx(x,     y + 4, fgColor);
  }
  int16_t mx = x + 4;
  setPx(mx,     y,     fgColor); setPx(mx + 2, y,     fgColor);
  setPx(mx,     y + 1, fgColor); setPx(mx + 1, y + 1, fgColor); setPx(mx + 2, y + 1, fgColor);
  setPx(mx,     y + 2, fgColor); setPx(mx + 2, y + 2, fgColor);
  setPx(mx,     y + 3, fgColor); setPx(mx + 2, y + 3, fgColor);
  setPx(mx,     y + 4, fgColor); setPx(mx + 2, y + 4, fgColor);
}

void flushFbDiff(Adafruit_GFX* display, const uint16_t* fb, uint16_t* prevFb,
                 int16_t width, int16_t height, bool forceFull)
{
  if (!display || !fb || !prevFb) return;
  for (int16_t y = 0; y < height; ++y) {
    int row = y * width;
    for (int16_t x = 0; x < width; ++x) {
      int idx = row + x;
      uint16_t col = fb[idx];
      if (forceFull || col != prevFb[idx]) {
        display->drawPixel(x, y, col);
        prevFb[idx] = col;
      }
    }
  }
}

namespace {
// Standard-time offset of a POSIX TZ string such as "EST5EDT,..." or "AEST-10",
// in seconds to add to local time to get UTC (POSIX: positive = west of UTC).
long posixStdOffsetSec(const char *tz)
{
  if (tz == nullptr) return 0;
  const char *p = tz;
  while ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z')) ++p;
  long sign = 1;
  if (*p == '-') { sign = -1; ++p; }
  else if (*p == '+') { ++p; }
  long hours = 0;
  while (*p >= '0' && *p <= '9') hours = hours * 10 + (*p++ - '0');
  long minutes = 0;
  if (*p == ':') {
    ++p;
    while (*p >= '0' && *p <= '9') minutes = minutes * 10 + (*p++ - '0');
  }
  return sign * (hours * 3600L + minutes * 60L);
}
}  // namespace

float computeAstronomicalMoonPhase(const TimeSnapshot &snap)
{
  // Known exact New Moon epoch: 2024-01-11 11:57:00 UTC (Unix 1704974220)
  static const double REF_NEW_MOON_UNIX = 1704974220.0;
  static const double SYNODIC_MONTH_SEC = 29.530588853 * 86400.0;

  double unixSec = 0.0;
  time_t sysNow = time(nullptr);
  if (sysNow >= 1700000000L) {
    unixSec = static_cast<double>(sysNow);
  } else {
    // Offline fallback: Gregorian civil date to Unix days (Howard Hinnant algorithm)
    int y = snap.year;
    unsigned m = static_cast<unsigned>(snap.month);
    unsigned d = static_cast<unsigned>(snap.day);
    if (y < 2000) y = 2026;
    if (m < 1 || m > 12) m = 1;
    if (d < 1 || d > 31) d = 1;
    y -= (m <= 2) ? 1 : 0;
    int era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = static_cast<unsigned>(y - era * 400);
    unsigned doy = (153U * (m > 2U ? (m - 3U) : (m + 9U)) + 2U) / 5U + d - 1U;
    unsigned doe = yoe * 365U + yoe / 4U - yoe / 100U + doy;
    long days = static_cast<long>(era) * 146097L + static_cast<long>(doe) - 719468L;
    unixSec = static_cast<double>(days) * 86400.0 +
              static_cast<double>(snap.hour) * 3600.0 +
              static_cast<double>(snap.minute) * 60.0 +
              static_cast<double>(snap.second);
    // The RTC holds local time: shift to UTC using the configured zone's
    // standard offset (DST is ignored; 1h is negligible for lunar phase)
    unixSec += static_cast<double>(posixStdOffsetSec(WifiConfig::getPosixTimeZone()));
  }

  double cycles = (unixSec - REF_NEW_MOON_UNIX) / SYNODIC_MONTH_SEC;
  double frac = cycles - floor(cycles);
  if (frac < 0.0) frac += 1.0;
  return static_cast<float>(frac);
}

void MoonIllum::setPhase(float moonPhase, bool southernHemisphere)
{
  const float theta = moonPhase * 2.0f * 3.14159265f;
  sx = (southernHemisphere ? -1.0f : 1.0f) * sinf(theta);
  sz = -cosf(theta);
  frac = 0.5f * (1.0f - cosf(theta));
}

uint8_t MoonIllum::pixelAlpha(int16_t dx, int16_t dy, float moonR) const
{
  float nx = static_cast<float>(dx) / moonR;
  float ny = static_cast<float>(dy) / moonR;
  float nzSq = 1.0f - nx * nx - ny * ny;
  float nz = (nzSq > 0.0f) ? sqrtf(nzSq) : 0.0f;
  float dot = nx * sx + nz * sz;
  if (dot >= 0.10f) return 255U;
  if (dot <= -0.10f) return 0U;
  float a = ((dot + 0.10f) / 0.20f) * 255.0f;
  if (a <= 0.0f) return 0U;
  if (a >= 255.0f) return 255U;
  return static_cast<uint8_t>(a + 0.5f);
}

