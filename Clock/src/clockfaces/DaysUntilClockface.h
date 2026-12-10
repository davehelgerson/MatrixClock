#ifndef DaysUntilClockface_h
#define DaysUntilClockface_h

#include <Adafruit_GFX.h>
#include "../core/IClockface.h"
#include "../core/CWDateTime.h"
#include "../core/Countdowns.h"

/**
 * Days Until: counts down to the events on Settings' Days Until tab, soonest
 * first. Each event ("Christmas Day: 15 days") scrolls along one row; events
 * alternate rows in a two-step staircase, each starting under (or over) the
 * last 3 characters of the one before. Time bottom-left, date bottom-right.
 */
class DaysUntilClockface : public IClockface {
  public:
    explicit DaysUntilClockface(Adafruit_GFX *display);
    void setup(CWDateTime *dateTime) override;
    void update() override;
    void teardown() override;

  private:
    enum Mode : uint8_t { MODE_NONE, MODE_SCROLLING, MODE_WAITING, MODE_NOTHING };

    // One event's text on its way across a row; up to MAX_SEGMENTS at once.
    struct Segment {
      bool used;
      uint8_t row;          // 0 = top, 1 = bottom
      int16_t x;            // left edge in pixels; moves left
      int16_t textWidth;
      int16_t spanWidth;    // textWidth, padded so short items don't crowd their row
      uint8_t length;
      uint8_t nameChars;    // "Name:" is drawn in nameColor, the count in countColor
      uint16_t nameColor;
      uint16_t countColor;
      char text[Countdowns::MAX_NAME_LEN + 16];
    };
    static const uint8_t MAX_SEGMENTS = 4;

    Adafruit_GFX *_display;
    CWDateTime *_dateTime = nullptr;
    Countdowns::Event _events[Countdowns::MAX_EVENTS];
    size_t _eventCount = 0;
    uint8_t _order[Countdowns::MAX_EVENTS];
    size_t _orderCount = 0;
    size_t _nextOrder = 0;
    Countdowns::Date _today = {0, 0, 0};
    Segment _segments[MAX_SEGMENTS];
    int8_t _newest = -1;    // _segments index of the latest event started
    uint8_t _colorIndex = 0;
    Mode _mode = MODE_NONE;
    unsigned long _lastScrollMillis = 0;
    unsigned long _lastClockMillis = 0;
    int _lastHour = -1;
    int _lastMinute = -1;

    void pollClock();
    void rebuildOrder();
    void setMode(Mode mode);
    void resetSegments();
    void spawnSegment(int16_t x, uint8_t row);
    void scrollStep();
    void drawSegment(const Segment &segment);
    void drawTitle();
    void drawStatus(const char *line1, const char *line2);
    void drawBottomLine(const TimeSnapshot &snap, bool force);
};

#endif
