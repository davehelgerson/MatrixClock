#include "PacmanClockface.h"
#include "ClockfaceCommon.h"
#include "../core/Locator.h"
#include "../fonts/hour_font.h"
#include "../fonts/picopixel.h"

const byte PacmanClockface::MAP_CONST[MAP_SIZE][MAP_SIZE] = {
  {4,1,1,1,1,1,7,1,1,1,1,4},
  {1,2,2,1,2,2,2,2,1,2,2,1},
  {1,1,1,1,1,2,2,1,1,1,1,1},
  {2,1,5,5,5,5,5,5,5,5,1,2},
  {2,1,5,5,5,5,5,5,5,5,1,2},
  {3,1,5,5,5,5,5,5,5,5,1,3},
  {3,1,5,5,5,5,5,5,5,5,1,3},
  {2,1,5,5,5,5,5,5,5,5,1,2},
  {2,1,5,5,5,5,5,5,5,5,1,2},
  {1,1,1,1,1,2,2,1,1,1,1,1},
  {1,2,2,1,2,2,2,2,1,2,2,1},
  {4,1,1,1,1,1,1,1,1,1,1,4}
};

const int PacmanClockface::PACMAN_MOVING_BLOCKS[5] = {
  4, MapBlock::EMPTY, MapBlock::FOOD, MapBlock::GATE, MapBlock::SUPER_FOOD
};

const int PacmanClockface::PACMAN_BLOCKING_BLOCKS[4] = {
  3, MapBlock::OUT_OF_MAP, MapBlock::WALL, MapBlock::CLOCK
};

PacmanClockface::PacmanClockface(Adafruit_GFX* display)
    : _display(display)
{
}

PacmanClockface::~PacmanClockface()
{
  delete _pacman;
  _pacman = nullptr;
}

void PacmanClockface::setup(CWDateTime *dateTime)
{
  _dateTime = dateTime;
  randomSeed(esp_random());
  _lastHour = -1;
  _lastMinute = -1;
  _lastDay = -1;

  if (!_display) return;
  Locator::provide(_display);
  Locator::provide(&eventBus);

  memcpy(_MAP, MAP_CONST, sizeof(MAP_CONST));
  _display->setTextSize(1);
  _display->setFont(&hourFont);
  drawMap();
  updateClock(true);

  unsigned long now = millis();
  _lastMoveMillis = now;
  _lastSecMillis = now;
}

void PacmanClockface::teardown()
{
  delete _pacman;
  _pacman = nullptr;
  _lastHour = -1;
  _lastMinute = -1;
  _lastDay = -1;
  if (_display) {
    _display->fillRect(0, 0, 64, 64, 0x0000);
  }
}

void PacmanClockface::update()
{
  if (!_display || !_dateTime || !_pacman) return;

  unsigned long now = millis();
  if ((now - _lastSecMillis) >= 1000) {
    _lastSecMillis = now;
    updateClock(false);
  }

  if (now - _lastMoveMillis >= 75) {
    bool fullBlock =
        ((_pacman->_direction == Direction::LEFT || _pacman->_direction == Direction::RIGHT) && (_pacman->getX() - 2) % 5 == 0) ||
        ((_pacman->_direction == Direction::UP || _pacman->_direction == Direction::DOWN) && (_pacman->getY() - 2) % 5 == 0);

    if (fullBlock) {
      MapBlock nextBlk = nextBlock();
      int col = (_pacman->getX() - 2) / 5;
      int row = (_pacman->getY() - 2) / 5;
      if (col >= 0 && col < MAP_SIZE && row >= 0 && row < MAP_SIZE) {
        _MAP[row][col] = MapBlock::EMPTY;
      }
      directionDecision(nextBlk, (_pacman->_direction == Direction::LEFT || _pacman->_direction == Direction::RIGHT));

      if (nextBlk == MapBlock::SUPER_FOOD) {
        _pacman->setState(Pacman::State::INVENCIBLE);
      }

      if (countBlocks(MapBlock::FOOD) == 0) {
        resetMap();
      }
    }
    _pacman->update();
    _lastMoveMillis = now;
  }
}

void PacmanClockface::drawMap()
{
  if (!_display) return;
  _display->fillRect(0, 0, 64, 64, 0x0000);

  const uint16_t food_color = 0xB58C;
  const uint16_t wall_color = 0x0016;
  const uint16_t spcfood_color = 0xFBE0;

  _display->drawRect(0, 0, 64, 64, wall_color);
  _display->drawRect(1, 1, 62, 62, wall_color);

  for (int i = 0; i < MAP_SIZE; i++) {
    for (int j = 0; j < MAP_SIZE; j++) {
      if (_MAP[j][i] == MapBlock::FOOD || _MAP[j][i] == MapBlock::GATE) {
        _display->fillRect((i * 5) + 3, (j * 5) + 4, 3, 1, food_color);
      } else if (_MAP[j][i] == MapBlock::WALL || _MAP[j][i] == MapBlock::CLOCK) {
        _display->fillRect((i * 5) + 2, (j * 5) + 2, 5, 5, wall_color);
      } else if (_MAP[j][i] == MapBlock::SUPER_FOOD) {
        _display->fillRect((i * 5) + 3, (j * 5) + 3, 3, 3, spcfood_color);
      } else if (_MAP[j][i] == MapBlock::PACMAN) {
        delete _pacman;
        _pacman = new Pacman((i * 5) + 2, (j * 5) + 2);
      }
    }
  }
}

void PacmanClockface::updateClock(bool force)
{
  if (!_display || !_dateTime) return;

  TimeSnapshot snap = _dateTime->snapshot();
  if (!force && snap.hour == _lastHour && snap.minute == _lastMinute && snap.day == _lastDay) {
    return;
  }
  _lastHour = static_cast<int8_t>(snap.hour);
  _lastMinute = static_cast<int8_t>(snap.minute);
  _lastDay = static_cast<int8_t>(snap.day);

  _display->drawRect(12, 17, 40, 30, 0x0016);
  _display->drawRect(13, 18, 38, 28, 0x0016);
  _display->fillRect(14, 19, 36, 26, 0x0000);

  _display->setTextSize(1);
  _display->setFont(&Picopixel);
  _display->setTextColor(0xAD55);

  char dateBuf[12];
  snprintf(dateBuf, sizeof(dateBuf), "%s %d", shortMonthName(snap.month), snap.day);

  int16_t x1, y1;
  uint16_t w, h;
  _display->getTextBounds(dateBuf, 0, 36, &x1, &y1, &w, &h);
  _display->setCursor(32 - (w / 2) - x1, 36);
  _display->print(dateBuf);

  _display->setTextColor(0xFE40);
  const char* dayStr = upperWeekdayName(snap.weekday);
  _display->getTextBounds(dayStr, 0, 43, &x1, &y1, &w, &h);
  _display->setCursor(32 - (w / 2) - x1, 43);
  _display->print(dayStr);

  drawCompactClockTime(_display, static_cast<uint8_t>(snap.hour), static_cast<uint8_t>(snap.minute), 15, 20, 0xFE40, 2);
}

PacmanClockface::MapBlock PacmanClockface::nextBlock()
{
  return nextBlock(_pacman->_direction);
}

PacmanClockface::MapBlock PacmanClockface::nextBlock(Direction dir)
{
  MapBlock map_block = MapBlock::OUT_OF_MAP;

  if (dir == Direction::RIGHT) {
    if (_pacman->getX() + _pacman->SPRITE_SIZE < MAP_MAX_POS) {
      map_block = static_cast<MapBlock>(_MAP[(_pacman->getY() - 2) / 5][((_pacman->getX() - 2) / 5) + 1]);
    }
  } else if (dir == Direction::DOWN) {
    if (_pacman->getY() + _pacman->SPRITE_SIZE < MAP_MAX_POS) {
      map_block = static_cast<MapBlock>(_MAP[((_pacman->getY() - 2) / 5) + 1][(_pacman->getX() - 2) / 5]);
    }
  } else if (dir == Direction::LEFT) {
    if ((_pacman->getX() - 2) > 0) {
      map_block = static_cast<MapBlock>(_MAP[(_pacman->getY() - 2) / 5][((_pacman->getX() - 2) / 5) - 1]);
    }
  } else if (dir == Direction::UP) {
    if ((_pacman->getY() - 2) > 0) {
      map_block = static_cast<MapBlock>(_MAP[((_pacman->getY() - 2) / 5) - 1][(_pacman->getX() - 2) / 5]);
    }
  }

  return map_block;
}

void PacmanClockface::resetMap()
{
  memcpy(_MAP, MAP_CONST, sizeof(MAP_CONST));
  drawMap();
  updateClock(true);
}

void PacmanClockface::directionDecision(MapBlock nextBlk, bool moving_axis_x)
{
  if (contains(nextBlk, PACMAN_BLOCKING_BLOCKS)) {
    turnRandom();
  } else if (moving_axis_x && contains(nextBlock(Direction::DOWN), PACMAN_MOVING_BLOCKS) && random(100) % 2 == 0) {
    _pacman->turn(Direction::DOWN);
  } else if (moving_axis_x && contains(nextBlock(Direction::UP), PACMAN_MOVING_BLOCKS) && random(100) % 2 == 0) {
    _pacman->turn(Direction::UP);
  } else if (!moving_axis_x && contains(nextBlock(Direction::LEFT), PACMAN_MOVING_BLOCKS) && random(100) % 2 == 0) {
    _pacman->turn(Direction::LEFT);
  } else if (!moving_axis_x && contains(nextBlock(Direction::RIGHT), PACMAN_MOVING_BLOCKS) && random(100) % 2 == 0) {
    _pacman->turn(Direction::RIGHT);
  }
}

bool PacmanClockface::contains(int v, const int* values)
{
  for (int i = 1; i < values[0] + 1; i++) {
    if (v == values[i])
      return true;
  }
  return false;
}

void PacmanClockface::turnRandom()
{
  for (int attempt = 0; attempt < 20; attempt++) {
    int dir = random(4);
    _pacman->turn(static_cast<Direction>(dir));
    if (contains(nextBlock(), PACMAN_MOVING_BLOCKS)) {
      return;
    }
  }
  for (int d = 0; d < 4; d++) {
    _pacman->turn(static_cast<Direction>(d));
    if (contains(nextBlock(), PACMAN_MOVING_BLOCKS)) {
      return;
    }
  }
}

int PacmanClockface::countBlocks(MapBlock elem)
{
  int count = 0;
  for (int i = 0; i < MAP_SIZE; i++) {
    for (int j = 0; j < MAP_SIZE; j++) {
      if (_MAP[i][j] == elem)
        count++;
    }
  }
  return count;
}
