#include "DaysUntilClockface.h"
#include "ClockfaceCommon.h"
#include "../core/WifiConfig.h"
#include <stdio.h>
#include <string.h>

namespace {
const uint16_t COLOR_BG     = 0x0000;
const uint16_t COLOR_LABEL  = 0xFED6;  // warm cream-gold, like Messages' labels
const uint16_t COLOR_TIME   = 0xFFFF;
const uint16_t COLOR_COUNT  = 0xFFFF;
const uint16_t COLOR_TODAY  = 0xFFE0;  // bright yellow; no name color uses it
const uint16_t COLOR_STATUS = 0xC618;  // light gray
const uint16_t NAME_COLORS[] = {
  0x07FF, // Cyan
  0xFD20, // Orange
  0xF81F, // Pink
  0x07E0, // Green
  0x5DFF  // Sky blue
};
const uint8_t NAME_COLOR_COUNT = sizeof(NAME_COLORS) / sizeof(NAME_COLORS[0]);

const int16_t  PANEL_W        = 64;
const int16_t  CHAR_W         = 6;   // classic 5x7 font cell
const int16_t  CHAR_H         = 8;
const int16_t  TITLE_X        = 2;
const int16_t  TITLE_Y        = 2;
const int16_t  ROW_Y[2]       = {20, 36};
// The next event starts this far before the current one ends.
const int16_t  OVERLAP_PX     = 4 * CHAR_W;
// Items two apart share a row; pad short ones so those keep at least 2
// characters between them.
const int16_t  MIN_SPAN_PX    = 2 * OVERLAP_PX + 2 * CHAR_W;
const uint16_t SCROLL_MS      = 35;  // same speed as Messages
const uint16_t CLOCK_POLL_MS  = 500;
// Bottom line: time like Messages, date right-aligned in the same 5px band.
const int16_t  BOTTOM_Y          = 55;
const int16_t  TIME_X            = 2;
const int16_t  TIME_Y            = 57;
const int16_t  DATE_RIGHT_EDGE_X = 62;  // date text ends just left of this column
const int16_t  DATE_BASELINE_Y   = 61;

Countdowns::Date toDate(const TimeSnapshot &snap)
{
  Countdowns::Date date = {snap.year, snap.month, snap.day};
  return date;
}
}  // namespace

DaysUntilClockface::DaysUntilClockface(Adafruit_GFX *display)
    : _display(display)
{
  resetSegments();
}

void DaysUntilClockface::setup(CWDateTime *dateTime)
{
  _dateTime = dateTime;
  TimeSnapshot snap = _dateTime ? _dateTime->snapshot() : TimeSnapshot();

  // Reloaded on every visit: the list may have been edited in Settings.
  _eventCount = WifiConfig::loadCountdowns(_events, Countdowns::MAX_EVENTS, snap.year);
  _today = toDate(snap);
  _colorIndex = 0;

  if (_display) {
    _display->fillRect(0, 0, PANEL_W, 64, COLOR_BG);
    drawTitle();
    drawBottomLine(snap, true);
  }
  _mode = MODE_NONE;
  rebuildOrder();
  _lastScrollMillis = millis();
  _lastClockMillis = _lastScrollMillis;
}

void DaysUntilClockface::teardown()
{
  resetSegments();
  _mode = MODE_NONE;
  if (_display) {
    _display->fillRect(0, 0, PANEL_W, 64, COLOR_BG);
  }
}

void DaysUntilClockface::update()
{
  if (!_display || !_dateTime) return;

  unsigned long now = millis();
  if (now - _lastClockMillis >= CLOCK_POLL_MS) {
    _lastClockMillis = now;
    pollClock();
  }
  if (_mode == MODE_SCROLLING && now - _lastScrollMillis >= SCROLL_MS) {
    _lastScrollMillis = now;
    scrollStep();
  }
}

void DaysUntilClockface::pollClock()
{
  TimeSnapshot snap = _dateTime->snapshot();
  Countdowns::Date today = toDate(snap);
  const bool newDay = today.year != _today.year || today.month != _today.month || today.day != _today.day;
  if (newDay) {
    // Counts change at midnight, and events can start or stop showing.
    _today = today;
    rebuildOrder();
  }
  // A time sync or a date set by hand can change the date but not the minute.
  drawBottomLine(snap, newDay);
}

void DaysUntilClockface::rebuildOrder()
{
  if (!Countdowns::isKnownDate(_today)) {
    _orderCount = 0;
    setMode(MODE_WAITING);
    return;
  }
  _orderCount = Countdowns::showingOrder(_events, _eventCount, _today, _order);
  _nextOrder = 0;
  setMode(_orderCount > 0 ? MODE_SCROLLING : MODE_NOTHING);
}

void DaysUntilClockface::setMode(Mode mode)
{
  if (mode == _mode) {
    return;  // e.g. still scrolling after midnight: carry on with the new counts
  }
  _mode = mode;
  resetSegments();
  if (!_display) return;
  _display->fillRect(0, ROW_Y[0], PANEL_W, ROW_Y[1] + CHAR_H - ROW_Y[0], COLOR_BG);
  if (mode == MODE_WAITING) {
    drawStatus("Waiting", "for time");
  } else if (mode == MODE_NOTHING) {
    drawStatus("Nothing", "coming up");
  }
}

void DaysUntilClockface::resetSegments()
{
  for (uint8_t i = 0; i < MAX_SEGMENTS; ++i) {
    _segments[i].used = false;
  }
  _newest = -1;
}

void DaysUntilClockface::spawnSegment(int16_t x, uint8_t row)
{
  if (_orderCount == 0) return;
  int8_t slot = -1;
  for (uint8_t i = 0; i < MAX_SEGMENTS; ++i) {
    if (!_segments[i].used) {
      slot = static_cast<int8_t>(i);
      break;
    }
  }
  if (slot < 0) return;

  if (_nextOrder >= _orderCount) {
    _nextOrder = 0;
  }
  const Countdowns::Event &event = _events[_order[_nextOrder]];
  _nextOrder = (_nextOrder + 1) % _orderCount;

  const int32_t days = Countdowns::daysUntil(event, _today);
  char count[16];
  Countdowns::formatCount(days, count, sizeof(count));

  Segment &s = _segments[slot];
  snprintf(s.text, sizeof(s.text), "%s: %s", event.name, count);
  s.length = static_cast<uint8_t>(strlen(s.text));
  s.nameChars = static_cast<uint8_t>(strlen(event.name) + 1);
  s.nameColor = NAME_COLORS[_colorIndex];
  _colorIndex = (_colorIndex + 1) % NAME_COLOR_COUNT;
  s.countColor = (days == 0) ? COLOR_TODAY : COLOR_COUNT;
  s.textWidth = static_cast<int16_t>(s.length * CHAR_W);
  s.spanWidth = (s.textWidth > MIN_SPAN_PX) ? s.textWidth : MIN_SPAN_PX;
  s.row = row;
  s.x = x;
  s.used = true;
  _newest = slot;
}

void DaysUntilClockface::scrollStep()
{
  for (uint8_t i = 0; i < MAX_SEGMENTS; ++i) {
    Segment &s = _segments[i];
    if (!s.used) continue;
    --s.x;
    if (s.x + s.textWidth < 0) {
      s.used = false;  // fully off the left edge, trail column included
    }
  }

  // The staircase: the next event starts OVERLAP_PX before the newest one
  // ends, on the other row.
  if (_newest < 0 || !_segments[_newest].used) {
    spawnSegment(PANEL_W, 0);
  } else {
    const Segment &newest = _segments[_newest];
    const int16_t nextX = newest.x + newest.spanWidth - OVERLAP_PX;
    if (nextX <= PANEL_W) {
      spawnSegment(nextX, newest.row ? 0 : 1);
    }
  }

  _display->setFont(nullptr);
  _display->setTextWrap(false);
  _display->setTextSize(1);
  for (uint8_t i = 0; i < MAX_SEGMENTS; ++i) {
    if (_segments[i].used) {
      drawSegment(_segments[i]);
    }
  }
}

void DaysUntilClockface::drawSegment(const Segment &s)
{
  const int16_t y = ROW_Y[s.row];
  for (uint8_t i = 0; i < s.length; ++i) {
    const int16_t charX = s.x + static_cast<int16_t>(i) * CHAR_W;
    if (charX + CHAR_W <= 0) continue;
    if (charX >= PANEL_W) break;
    const uint16_t color = (i < s.nameChars) ? s.nameColor : s.countColor;
    _display->drawChar(charX, y, static_cast<unsigned char>(s.text[i]), color, COLOR_BG, 1, 1);
  }
  // Characters are drawn with their background, so each 1px step only
  // leaves the column just past the last one to clear.
  const int16_t trailX = s.x + s.textWidth;
  if (trailX >= 0 && trailX < PANEL_W) {
    _display->drawFastVLine(trailX, y, CHAR_H, COLOR_BG);
  }
}

void DaysUntilClockface::drawTitle()
{
  _display->setFont(nullptr);
  _display->setTextWrap(false);
  _display->setTextSize(1);
  _display->setTextColor(COLOR_LABEL, COLOR_BG);
  _display->setCursor(TITLE_X, TITLE_Y);
  _display->print("Days Until");
}

void DaysUntilClockface::drawStatus(const char *line1, const char *line2)
{
  _display->setFont(nullptr);
  _display->setTextWrap(false);
  _display->setTextSize(1);
  _display->setTextColor(COLOR_STATUS, COLOR_BG);
  const char *lines[2] = {line1, line2};
  for (uint8_t row = 0; row < 2; ++row) {
    const int16_t width = static_cast<int16_t>(strlen(lines[row])) * CHAR_W - 1;
    _display->setCursor((PANEL_W - width) / 2, ROW_Y[row]);
    _display->print(lines[row]);
  }
}

void DaysUntilClockface::drawBottomLine(const TimeSnapshot &snap, bool force)
{
  if (!_display) return;
  if (!force && snap.hour == _lastHour && snap.minute == _lastMinute) {
    return;  // pollClock forces a redraw when the date changes
  }
  _lastHour = snap.hour;
  _lastMinute = snap.minute;

  _display->fillRect(0, BOTTOM_Y, PANEL_W, 64 - BOTTOM_Y, COLOR_BG);
  drawCompactTime12h(_display, snap.hour, snap.minute, snap.isAM, TIME_X, TIME_Y, COLOR_TIME, COLOR_TIME);
  drawShortDateRight(_display, snap.month, snap.day, DATE_RIGHT_EDGE_X, DATE_BASELINE_Y, COLOR_LABEL);
  _display->setFont(nullptr);  // drawShortDateRight leaves Picopixel selected
}
