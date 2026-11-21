#include "MessagesClockface.h"
#include "ClockfaceCommon.h"
#include "../core/WifiConfig.h"

namespace {
const uint16_t MESSAGES_BG            = 0x0000;
const uint16_t MESSAGES_CLOCK_COLOR   = 0xFFFF;
const uint16_t MESSAGES_LABEL_COLOR   = 0xFED6; // Warm cream-gold
const uint16_t MESSAGES_COLORS[]      = {
  0x07FF, // Cyan
  0xFFE0, // Gold
  0xFD20, // Orange
  0xF81F, // Pink
  0x07E0, // Green
  0x5DFF  // Sky blue
};
const uint8_t MESSAGES_COLOR_COUNT    = sizeof(MESSAGES_COLORS) / sizeof(MESSAGES_COLORS[0]);
const uint8_t  MESSAGES_TEXT_SCALE    = 1;
const int16_t  MESSAGES_CHAR_W        = 6 * MESSAGES_TEXT_SCALE;
const int16_t  MESSAGES_CHAR_H        = 8 * MESSAGES_TEXT_SCALE;
const int16_t  MESSAGES_SCROLL_Y      = 28;
const uint16_t MESSAGES_SCROLL_MS     = 35;
const uint16_t MESSAGES_CLOCK_POLL_MS = 500;
}  // namespace

MessagesClockface::MessagesClockface(Adafruit_GFX* display)
    : _display(display), _msgColor(MESSAGES_COLORS[0])
{
}

void MessagesClockface::setup(CWDateTime *dateTime)
{
  _dateTime = dateTime;
  randomSeed(esp_random());

  _topText = WifiConfig::loadMessagesTopText();
  _bottomText = WifiConfig::loadMessagesBottomText();
  WifiConfig::loadMessages(_sayings);
  if (_sayings.empty()) {
    WifiConfig::loadDefaultMessages(_sayings);
  }

  if (_display) {
    _display->fillRect(0, 0, 64, 64, MESSAGES_BG);
  }

  _lastHour = -1;
  _lastMinute = -1;
  drawLabels();
  updateClock();

  _msgIndex = -1;
  pickNextMessage();

  _lastScrollMillis = millis();
  _lastClockMillis = _lastScrollMillis;
}

void MessagesClockface::teardown()
{
  _lastHour = -1;
  _lastMinute = -1;
  if (_display) {
    _display->fillRect(0, 0, 64, 64, MESSAGES_BG);
  }
}

void MessagesClockface::drawLabels()
{
  if (!_display) return;
  _display->setFont(nullptr);
  _display->setTextWrap(false);
  _display->setTextSize(1);
  _display->setTextColor(MESSAGES_LABEL_COLOR, MESSAGES_BG);

  // Upper-left header in crisp 5x7 font
  _display->setCursor(2, 2);
  _display->print(_topText);

  // Lower-right footer in crisp 5x7 font
  if (_bottomText == "- Dad") {
    _display->fillRect(39, 58, 4, 1, MESSAGES_LABEL_COLOR);
    _display->setCursor(45, 55);
    _display->print("Dad");
  } else {
    int16_t footerX = 63 - static_cast<int16_t>(_bottomText.length()) * MESSAGES_CHAR_W;
    if (footerX < 33) footerX = 33;
    _display->setCursor(footerX, 55);
    _display->print(_bottomText);
  }
}

void MessagesClockface::pickNextMessage()
{
  int16_t msgCount = static_cast<int16_t>(_sayings.size());
  if (msgCount <= 0) {
    _msgIndex = 0;
    _msgWidth = 0;
    _scrollX = 64;
    return;
  }

  if (_msgIndex < 0 || _msgIndex >= msgCount || msgCount == 1) {
    _msgIndex = random(msgCount);
  } else {
    int16_t nextIdx = random(msgCount - 1);
    if (nextIdx >= _msgIndex) {
      nextIdx++;
    }
    _msgIndex = nextIdx;
  }

  uint8_t nextColorIdx = random(MESSAGES_COLOR_COUNT);
  if (MESSAGES_COLOR_COUNT > 1 && MESSAGES_COLORS[nextColorIdx] == _msgColor) {
    nextColorIdx = (nextColorIdx + 1) % MESSAGES_COLOR_COUNT;
  }
  _msgColor = MESSAGES_COLORS[nextColorIdx];
  _msgWidth = static_cast<int16_t>(_sayings[_msgIndex].length()) * MESSAGES_CHAR_W;
  _scrollX = 64;
}

void MessagesClockface::updateClock()
{
  if (!_display || !_dateTime) return;

  TimeSnapshot snap = _dateTime->snapshot();
  int h12 = snap.hour % 12;
  if (h12 == 0) h12 = 12;

  if (h12 == _lastHour && snap.minute == _lastMinute && snap.isAM == _lastIsAM) {
    return;
  }
  _lastHour = static_cast<int8_t>(h12);
  _lastMinute = static_cast<int8_t>(snap.minute);
  _lastIsAM = snap.isAM;

  _display->fillRect(0, 55, 32, 9, MESSAGES_BG);
  drawCompactTime12h(_display, snap.hour, snap.minute, snap.isAM, 2, 57, MESSAGES_CLOCK_COLOR, MESSAGES_CLOCK_COLOR);
}

void MessagesClockface::drawScrollingMessage()
{
  if (!_display) return;
  _display->setFont(nullptr);
  _display->setTextWrap(false);
  _display->setTextSize(1);

  if (_sayings.empty() || _msgIndex < 0 || _msgIndex >= static_cast<int16_t>(_sayings.size())) return;
  const String &msg = _sayings[_msgIndex];
  size_t len = msg.length();

  for (size_t i = 0; i < len; i++) {
    int16_t charX = _scrollX + static_cast<int16_t>(i) * MESSAGES_CHAR_W;
    if (charX + MESSAGES_CHAR_W <= 0) continue;
    if (charX >= 64) break;
    _display->drawChar(charX, MESSAGES_SCROLL_Y, static_cast<unsigned char>(msg[i]),
                       _msgColor, MESSAGES_BG, MESSAGES_TEXT_SCALE, MESSAGES_TEXT_SCALE);
  }

  int16_t trailX = _scrollX + _msgWidth;
  if (trailX >= 0 && trailX < 64) {
    _display->drawFastVLine(trailX, MESSAGES_SCROLL_Y, MESSAGES_CHAR_H, MESSAGES_BG);
  }
}

void MessagesClockface::update()
{
  if (!_display || !_dateTime) return;

  unsigned long now = millis();
  if ((now - _lastClockMillis) >= MESSAGES_CLOCK_POLL_MS) {
    _lastClockMillis = now;
    updateClock();
  }

  if ((now - _lastScrollMillis) >= MESSAGES_SCROLL_MS) {
    _lastScrollMillis = now;
    _scrollX--;
    if (_scrollX < -_msgWidth) {
      pickNextMessage();
    } else {
      drawScrollingMessage();
    }
  }
}
