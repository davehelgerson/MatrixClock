#include "MarioClockface.h"
#include "ClockfaceCommon.h"
#include "../core/Locator.h"
#include "../core/Game.h"
#include "../assets/assets.h"
#include "../fonts/Super_Mario_Bros__24pt7b.h"

MarioClockface::MarioClockface(Adafruit_GFX* display)
    : _display(display),
      _ground(GROUND, 8, 8),
      _bush(BUSH, 21, 9),
      _cloud1(CLOUD1, 13, 12),
      _cloud2(CLOUD2, 13, 12),
      _hill(HILL, 20, 22),
      _mario(23, 40),
      _hourBlock(13, 8),
      _minuteBlock(32, 8)
{
}

void MarioClockface::setup(CWDateTime *dateTime)
{
  _dateTime = dateTime;
  if (!_display || !_dateTime) return;

  Locator::provide(_display);
  Locator::provide(&eventBus);

  _display->setTextSize(1);
  _display->setFont(&Super_Mario_Bros__24pt7b);
  _display->fillRect(0, 0, 64, 64, SKY_COLOR);

  _ground.fillRow(DISPLAY_HEIGHT - _ground._height);
  _bush.draw(43, 47);
  _hill.draw(0, 34);
  _cloud1.draw(0, 21);
  _cloud2.draw(51, 7);

  TimeSnapshot snap = _dateTime->snapshot();
  _lastHour = static_cast<int8_t>(snap.hour);
  _lastMinute = static_cast<int8_t>(snap.minute);
  _walkedThisMinute = (snap.second >= 30);

  updateTime(snap);
  _hourBlock.init();
  _minuteBlock.init();
  _mario.init();
}

void MarioClockface::teardown()
{
  _hourBlock.teardown();
  _minuteBlock.teardown();
  _mario.teardown();
  _lastHour = -1;
  _lastMinute = -1;
  _walkedThisMinute = false;
  if (_display) {
    _display->fillRect(0, 0, 64, 64, 0x0000);
  }
}

void MarioClockface::updateTime(const TimeSnapshot &snap)
{
  char buf[3];
  snprintf(buf, sizeof(buf), FORMAT_TWO_DIGITS, snap.hour);
  _hourBlock.setText(String(buf));
  snprintf(buf, sizeof(buf), FORMAT_TWO_DIGITS, snap.minute);
  _minuteBlock.setText(String(buf));
}

void MarioClockface::update()
{
  if (!_display || !_dateTime) return;

  _hourBlock.update();
  _minuteBlock.update();
  _mario.update();

  TimeSnapshot snap = _dateTime->snapshot();
  if (snap.minute != _lastMinute || snap.hour != _lastHour) {
    bool hourChanged = (snap.hour != _lastHour);
    _lastHour = static_cast<int8_t>(snap.hour);
    _lastMinute = static_cast<int8_t>(snap.minute);
    _walkedThisMinute = false;

    _mario.jump();
    updateTime(snap);
    if (hourChanged) {
      _hourBlock.init();
    }
    _minuteBlock.init();
  }

  if (!_walkedThisMinute && snap.second >= 30) {
    _walkedThisMinute = true;
    _mario.walk(RIGHT);
  }
}
