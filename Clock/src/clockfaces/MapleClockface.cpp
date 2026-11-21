#include "MapleClockface.h"
#include "ClockfaceCommon.h"
#include "../core/Locator.h"

MapleClockface::MapleClockface(Adafruit_GFX* display)
    : _display(display), _maple(4, MAPLE_CAT_GROUND_Y)
{
}

void MapleClockface::setup(CWDateTime *dateTime)
{
  _dateTime = dateTime;
  if (!_display || !_dateTime) return;

  Locator::provide(_display);
  drawBackground();

  TimeSnapshot snap = _dateTime->snapshot();
  _lastHour = static_cast<int8_t>(snap.hour);
  _lastMinute = static_cast<int8_t>(snap.minute);
  updateClock(snap);
  _maple.init();
}

void MapleClockface::teardown()
{
  _lastHour = -1;
  _lastMinute = -1;
  if (_display) {
    _display->fillRect(0, 0, 64, 64, 0x0000);
  }
}

void MapleClockface::drawBackground()
{
  if (!_display) return;

  _display->fillRect(0, 0, 64, 64, MAPLE_BG);
  _display->fillRect(0, MAPLE_FLOOR_Y, 64, 64 - MAPLE_FLOOR_Y, MAPLE_FLOOR);
  _display->fillCircle(3, 12, 3, MAPLE_MOON);

  _display->drawPixel(5,  2,  MAPLE_TIME);
  _display->drawPixel(1,  6,  MAPLE_TIME);
  _display->drawPixel(62, 4,  MAPLE_TIME);
  _display->drawPixel(60, 10, MAPLE_TIME);
  _display->drawPixel(14, 29, MAPLE_TIME);
  _display->drawPixel(28, 28, MAPLE_TIME);
  _display->drawPixel(42, 30, MAPLE_TIME);
}

void MapleClockface::updateClock(const TimeSnapshot &snap)
{
  if (!_display) return;

  int h12 = snap.hour % 12;
  if (h12 == 0) h12 = 12;

  _display->fillRect(7, 4, 52, 23, MAPLE_BG);

  drawCompactClockTime(_display, static_cast<uint8_t>(h12), static_cast<uint8_t>(snap.minute), 7, 4, MAPLE_TIME, 3);
  if (h12 < 10) {
    _display->fillRect(7, 4, 12, 15, MAPLE_BG);
  }

  drawAmPm(_display, snap.isAM, 45, 22, MAPLE_TIME);
}

void MapleClockface::update()
{
  if (!_display || !_dateTime) return;
  _maple.update();

  TimeSnapshot snap = _dateTime->snapshot();
  if (snap.minute != _lastMinute || snap.hour != _lastHour) {
    _lastHour = static_cast<int8_t>(snap.hour);
    _lastMinute = static_cast<int8_t>(snap.minute);
    updateClock(snap);

    if (snap.minute == 0) {
      _maple.jump();
    } else {
      _maple.walk(_nextWalkDir);
      _nextWalkDir = (_nextWalkDir == RIGHT) ? LEFT : RIGHT;
    }
  }
}
