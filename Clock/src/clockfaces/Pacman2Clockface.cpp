#include "Pacman2Clockface.h"
#include "ClockfaceCommon.h"
#include "../core/Locator.h"
#include "../fonts/hour_font.h"
#include "../fonts/picopixel.h"

namespace {
const uint16_t FOOD_COLOR = 0xB58C;
const uint16_t WALL_COLOR = 0x0016;
const uint16_t SPCFOOD_COLOR = 0xFBE0;
const uint16_t PACMAN_COLOR = 0xFE40;

const uint8_t GHOST_BITMAP[2][5] = {
  {
    0b01110,
    0b11111,
    0b11111,
    0b11111,
    0b10101
  },
  {
    0b01110,
    0b11111,
    0b11111,
    0b11111,
    0b01010
  }
};

const uint8_t DEATH_FRAMES[5][5] = {
  {
    0b01110,
    0b11000,
    0b10000,
    0b11000,
    0b01110
  },
  {
    0b01110,
    0b10001,
    0b00000,
    0b10001,
    0b01110
  },
  {
    0b00100,
    0b10001,
    0b00000,
    0b10001,
    0b00100
  },
  {
    0b00000,
    0b01010,
    0b00100,
    0b01010,
    0b00000
  },
  {
    0b00000,
    0b00000,
    0b00100,
    0b00000,
    0b00000
  }
};

Direction oppositeDir(Direction dir)
{
  switch (dir) {
    case Direction::UP:    return Direction::DOWN;
    case Direction::DOWN:  return Direction::UP;
    case Direction::LEFT:  return Direction::RIGHT;
    case Direction::RIGHT: return Direction::LEFT;
  }
  return Direction::RIGHT;
}
}  // namespace

const byte Pacman2Clockface::MAP_CONST[MAP_SIZE][MAP_SIZE] = {
  {4,1,1,1,1,1,1,1,1,1,1,4},
  {1,2,2,1,2,2,2,2,1,2,2,1},
  {1,1,1,1,1,2,2,1,1,1,1,1},
  {2,1,5,5,5,5,5,5,5,5,1,2},
  {2,1,5,5,5,5,5,5,5,5,1,2},
  {3,1,5,5,5,5,5,5,5,5,1,3},
  {3,1,5,5,5,5,5,5,5,5,1,3},
  {2,1,5,5,5,5,5,5,5,5,1,2},
  {2,1,5,5,5,5,5,5,5,5,1,2},
  {1,1,1,1,7,2,2,1,1,1,1,1},
  {1,2,2,1,2,2,2,2,1,2,2,1},
  {4,1,1,1,1,1,1,1,1,1,1,4}
};

const int Pacman2Clockface::PACMAN_MOVING_BLOCKS[5] = {
  4, MapBlock::EMPTY, MapBlock::FOOD, MapBlock::GATE, MapBlock::SUPER_FOOD
};

Pacman2Clockface::Pacman2Clockface(Adafruit_GFX* display)
    : _display(display), _dateTime(nullptr)
{
}

Pacman2Clockface::~Pacman2Clockface()
{
  delete _pacman;
  _pacman = nullptr;
}

void Pacman2Clockface::setup(CWDateTime *dateTime)
{
  _dateTime = dateTime;
  randomSeed(esp_random());
  _dying = false;
  _deathFrame = 0;
  _showColon = true;
  _invincibleStartMillis = 0;

  if (!_display) return;
  Locator::provide(_display);
  Locator::provide(&eventBus);

  memcpy(_MAP, MAP_CONST, sizeof(MAP_CONST));
  _display->setTextSize(1);
  _display->setFont(&hourFont);
  drawMap();
  initGhosts();
  updateClock();

  unsigned long now = millis();
  _lastMoveMillis = now;
  _lastGhostMillis = now;
  _lastSecMillis = now;
}

void Pacman2Clockface::teardown()
{
  delete _pacman;
  _pacman = nullptr;
  if (_display) {
    _display->fillRect(0, 0, 64, 64, 0x0000);
  }
}

void Pacman2Clockface::spawnPacman()
{
  delete _pacman;
  _pacman = new Pacman((PACMAN_SPAWN_COL * 5) + 2, (PACMAN_SPAWN_ROW * 5) + 2);
  _pacman->turn(Direction::LEFT);
  _pacman->init();
}

void Pacman2Clockface::initGhosts()
{
  _ghosts[0] = {0, 0, Direction::RIGHT, 0xF800, 1, 0, false};
  _ghosts[1] = {0, 0, Direction::LEFT,  0x07FF, 10, 0, true};
  for (int i = 0; i < GHOST_COUNT; i++) {
    resetGhost(_ghosts[i]);
  }
}

void Pacman2Clockface::resetGhost(Ghost &g)
{
  g.x = (g.spawnCol * 5) + 2;
  g.y = (g.spawnRow * 5) + 2;
  g.dir = (g.spawnCol < MAP_SIZE / 2) ? Direction::RIGHT : Direction::LEFT;
  drawGhost(g);
}

void Pacman2Clockface::drawGhost(const Ghost &g)
{
  if (!_display) return;
  uint16_t bodyColor = g.color;
  uint16_t eyeColor = 0xFFFF;

  if (_pacman && _pacman->_state == Pacman::State::INVENCIBLE) {
    bool flashing = (millis() - _invincibleStartMillis) >= 5000 && ((millis() / 200) % 2 == 0);
    bodyColor = flashing ? 0xFFFF : 0x001F;
    eyeColor = flashing ? 0x001F : 0xFFFF;
  }

  const uint8_t* rows = GHOST_BITMAP[g.animFrame ? 1 : 0];

  for (int r = 0; r < 5; r++) {
    for (int c = 0; c < 5; c++) {
      if (rows[r] & (1 << (4 - c))) {
        uint16_t pxColor = (r == 1 && (c == 1 || c == 3)) ? eyeColor : bodyColor;
        _display->drawPixel(g.x + c, g.y + r, pxColor);
      }
    }
  }
}

void Pacman2Clockface::redrawCell(int col, int row)
{
  if (!_display || col < 0 || col >= MAP_SIZE || row < 0 || row >= MAP_SIZE) {
    return;
  }
  byte blk = _MAP[row][col];
  if (blk == MapBlock::FOOD || blk == MapBlock::GATE) {
    _display->fillRect((col * 5) + 3, (row * 5) + 4, 3, 1, FOOD_COLOR);
  } else if (blk == MapBlock::SUPER_FOOD) {
    _display->fillRect((col * 5) + 3, (row * 5) + 3, 3, 3, SPCFOOD_COLOR);
  }
}

void Pacman2Clockface::eraseGhostAndRestore(const Ghost &g)
{
  if (!_display) return;
  _display->fillRect(g.x, g.y, 5, 5, 0x0000);

  int col0 = (g.x - 2) / 5;
  int row0 = (g.y - 2) / 5;
  redrawCell(col0, row0);
  if ((g.x - 2) % 5 != 0) {
    redrawCell(col0 + 1, row0);
  }
  if ((g.y - 2) % 5 != 0) {
    redrawCell(col0, row0 + 1);
  }
}

void Pacman2Clockface::update()
{
  if (!_display || !_dateTime || !_pacman) return;

  if ((millis() - _lastSecMillis) >= 1000) {
    _showColon = !_showColon;
    updateClock();
    _lastSecMillis = millis();
  }

  if (_dying) {
    updateDeathAnimation();
    return;
  }

  if (millis() - _lastMoveMillis >= 75) {
    bool fullBlock =
        ((_pacman->_direction == Direction::LEFT || _pacman->_direction == Direction::RIGHT) && (_pacman->getX() - 2) % 5 == 0) ||
        ((_pacman->_direction == Direction::UP || _pacman->_direction == Direction::DOWN) && (_pacman->getY() - 2) % 5 == 0);

    bool wrapped = false;
    if (fullBlock) {
      int col = (_pacman->getX() - 2) / 5;
      int row = (_pacman->getY() - 2) / 5;
      if (col >= 0 && col < MAP_SIZE && row >= 0 && row < MAP_SIZE) {
        MapBlock currentBlk = static_cast<MapBlock>(_MAP[row][col]);
        _MAP[row][col] = MapBlock::EMPTY;

        if (currentBlk == MapBlock::SUPER_FOOD) {
          _pacman->setState(Pacman::State::INVENCIBLE);
          _invincibleStartMillis = millis();
        }
      }

      if (countBlocks(MapBlock::FOOD) == 0) {
        resetMap();
        return;
      }

      choosePacmanDirection();

      // Side tunnel wrap-around on rows 5 and 6
      if (isTunnelRow(row)) {
        if (col == 0 && _pacman->_direction == Direction::LEFT) {
          _display->fillRect(_pacman->getX(), _pacman->getY(), 5, 5, 0x0000);
          _pacman->setPosition(((MAP_SIZE - 1) * 5) + 2, _pacman->getY());
          _pacman->init();
          wrapped = true;
        } else if (col == MAP_SIZE - 1 && _pacman->_direction == Direction::RIGHT) {
          _display->fillRect(_pacman->getX(), _pacman->getY(), 5, 5, 0x0000);
          _pacman->setPosition(2, _pacman->getY());
          _pacman->init();
          wrapped = true;
        }
      }
    }
    if (!wrapped) {
      _pacman->update();
    }
    _lastMoveMillis = millis();

    if (checkGhostCollisions()) {
      return;
    }
  }

  if (millis() - _lastGhostMillis >= 85) {
    updateGhosts();
    _lastGhostMillis = millis();
    checkGhostCollisions();
  }
}

void Pacman2Clockface::updateGhosts()
{
  for (int i = 0; i < GHOST_COUNT; i++) {
    Ghost &g = _ghosts[i];
    eraseGhostAndRestore(g);

    bool atTile = ((g.x - 2) % 5 == 0) && ((g.y - 2) % 5 == 0);
    if (atTile) {
      turnGhost(i);

      int col = (g.x - 2) / 5;
      int row = (g.y - 2) / 5;
      if (isTunnelRow(row)) {
        if (col == 0 && g.dir == Direction::LEFT) {
          g.x = ((MAP_SIZE - 1) * 5) + 2;
          g.animFrame = !g.animFrame;
          drawGhost(g);
          continue;
        } else if (col == MAP_SIZE - 1 && g.dir == Direction::RIGHT) {
          g.x = 2;
          g.animFrame = !g.animFrame;
          drawGhost(g);
          continue;
        }
      }
    }

    if (g.dir == Direction::RIGHT) g.x += 1;
    else if (g.dir == Direction::LEFT) g.x -= 1;
    else if (g.dir == Direction::DOWN) g.y += 1;
    else if (g.dir == Direction::UP) g.y -= 1;

    if ((g.x + g.y) % 2 == 0) {
      g.animFrame = !g.animFrame;
    }
    drawGhost(g);
  }
}

void Pacman2Clockface::turnGhost(int ghostIdx)
{
  Ghost &g = _ghosts[ghostIdx];
  Direction candidates[4];
  int count = 0;
  Direction opp = oppositeDir(g.dir);

  for (int d = 0; d < 4; d++) {
    Direction dir = static_cast<Direction>(d);
    if (dir == opp) continue;
    if (contains(nextBlockAt(g.x, g.y, dir), PACMAN_MOVING_BLOCKS)) {
      candidates[count++] = dir;
    }
  }

  if (count == 0) {
    if (contains(nextBlockAt(g.x, g.y, opp), PACMAN_MOVING_BLOCKS)) {
      g.dir = opp;
    }
    return;
  }

  int col = (g.x - 2) / 5;
  int row = (g.y - 2) / 5;
  int pacCol = (_pacman->getX() - 2) / 5;
  int pacRow = (_pacman->getY() - 2) / 5;

  bool frightened = (_pacman && _pacman->_state == Pacman::State::INVENCIBLE);

  // Target tile: Red (0) chases Pac-Man directly; Cyan (1) targets 2 tiles ahead
  int targetCol = pacCol;
  int targetRow = pacRow;
  if (!frightened && ghostIdx == 1) {
    if (_pacman->_direction == Direction::RIGHT) targetCol += 2;
    else if (_pacman->_direction == Direction::LEFT) targetCol -= 2;
    else if (_pacman->_direction == Direction::DOWN) targetRow += 2;
    else if (_pacman->_direction == Direction::UP) targetRow -= 2;
  }

  // Frightened ghosts always flee; normal ghosts use chase bias (75% Red, 65% Cyan)
  int chaseChance = (ghostIdx == 0) ? 75 : 65;
  if (!frightened && random(100) >= chaseChance) {
    g.dir = candidates[random(count)];
    return;
  }

  Direction bestDir = candidates[0];
  int bestScore = frightened ? -1 : 9999;

  for (int i = 0; i < count; i++) {
    int ncol, nrow;
    if (!stepCell(col, row, candidates[i], ncol, nrow)) continue;
    int dist = abs(ncol - targetCol) + abs(nrow - targetRow);
    if (frightened) {
      if (dist > bestScore) {
        bestScore = dist;
        bestDir = candidates[i];
      }
    } else {
      if (dist < bestScore) {
        bestScore = dist;
        bestDir = candidates[i];
      }
    }
  }

  g.dir = bestDir;
}

bool Pacman2Clockface::checkGhostCollisions()
{
  if (!_pacman || _dying) return false;

  int px = _pacman->getX();
  int py = _pacman->getY();

  for (int i = 0; i < GHOST_COUNT; i++) {
    Ghost &g = _ghosts[i];
    if (abs(px - g.x) < 4 && abs(py - g.y) < 4) {
      if (_pacman->_state == Pacman::State::INVENCIBLE) {
        eraseGhostAndRestore(g);
        resetGhost(g);
      } else {
        _dying = true;
        _deathFrame = 0;
        _lastDeathMillis = millis();
        return true;
      }
    }
  }
  return false;
}

void Pacman2Clockface::updateDeathAnimation()
{
  if (!_display) return;
  if (millis() - _lastDeathMillis < 120) {
    return;
  }
  _lastDeathMillis = millis();

  int px = _pacman->getX();
  int py = _pacman->getY();

  _display->fillRect(px, py, 5, 5, 0x0000);

  if (_deathFrame < 5) {
    for (int r = 0; r < 5; r++) {
      for (int c = 0; c < 5; c++) {
        if (DEATH_FRAMES[_deathFrame][r] & (1 << (4 - c))) {
          _display->drawPixel(px + c, py + r, PACMAN_COLOR);
        }
      }
    }
    _deathFrame++;
  } else {
    _dying = false;
    for (int i = 0; i < GHOST_COUNT; i++) {
      eraseGhostAndRestore(_ghosts[i]);
      resetGhost(_ghosts[i]);
    }
    spawnPacman();
    updateClock();
  }
}

void Pacman2Clockface::drawMap()
{
  if (!_display) return;
  _display->fillRect(0, 0, 64, 64, 0x0000);

  _display->drawRect(0, 0, 64, 64, WALL_COLOR);
  _display->drawRect(1, 1, 62, 62, WALL_COLOR);

  // Open side tunnels on rows 5 and 6 (y = 27..36)
  _display->fillRect(0, 27, 2, 10, 0x0000);
  _display->fillRect(62, 27, 2, 10, 0x0000);

  for (int i = 0; i < MAP_SIZE; i++) {
    for (int j = 0; j < MAP_SIZE; j++) {
      if (_MAP[j][i] == MapBlock::FOOD || _MAP[j][i] == MapBlock::GATE) {
        _display->fillRect((i * 5) + 3, (j * 5) + 4, 3, 1, FOOD_COLOR);
      } else if (_MAP[j][i] == MapBlock::WALL || _MAP[j][i] == MapBlock::CLOCK) {
        _display->fillRect((i * 5) + 2, (j * 5) + 2, 5, 5, WALL_COLOR);
      } else if (_MAP[j][i] == MapBlock::SUPER_FOOD) {
        _display->fillRect((i * 5) + 3, (j * 5) + 3, 3, 3, SPCFOOD_COLOR);
      } else if (_MAP[j][i] == MapBlock::PACMAN) {
        spawnPacman();
      }
    }
  }
}

void Pacman2Clockface::updateClock()
{
  if (!_display || !_dateTime) return;
  TimeSnapshot snap = _dateTime->snapshot();

  _display->drawRect(12, 17, 40, 30, WALL_COLOR);
  _display->drawRect(13, 18, 38, 28, WALL_COLOR);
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

  _display->setTextColor(PACMAN_COLOR);
  const char* dayStr = upperWeekdayName(snap.weekday);
  _display->getTextBounds(dayStr, 0, 43, &x1, &y1, &w, &h);
  _display->setCursor(32 - (w / 2) - x1, 43);
  _display->print(dayStr);

  drawCompactClockTime(_display, static_cast<uint8_t>(snap.hour), static_cast<uint8_t>(snap.minute), 15, 20, PACMAN_COLOR, 2, _showColon);
}

bool Pacman2Clockface::isTunnelRow(int row) const
{
  return row == 5 || row == 6;
}

bool Pacman2Clockface::stepCell(int col, int row, Direction dir, int &outCol, int &outRow) const
{
  if (col < 0 || col >= MAP_SIZE || row < 0 || row >= MAP_SIZE) {
    return false;
  }
  outCol = col;
  outRow = row;

  if (dir == Direction::RIGHT) {
    if (col + 1 < MAP_SIZE) {
      outCol = col + 1;
      return true;
    } else if (isTunnelRow(row)) {
      outCol = 0;
      return true;
    }
  } else if (dir == Direction::LEFT) {
    if (col - 1 >= 0) {
      outCol = col - 1;
      return true;
    } else if (isTunnelRow(row)) {
      outCol = MAP_SIZE - 1;
      return true;
    }
  } else if (dir == Direction::DOWN) {
    if (row + 1 < MAP_SIZE) {
      outRow = row + 1;
      return true;
    }
  } else if (dir == Direction::UP) {
    if (row - 1 >= 0) {
      outRow = row - 1;
      return true;
    }
  }
  return false;
}

bool Pacman2Clockface::isTileNearGhost(int col, int row) const
{
  if (_pacman && _pacman->_state == Pacman::State::INVENCIBLE) {
    return false;
  }
  for (int i = 0; i < GHOST_COUNT; i++) {
    int gCol = (_ghosts[i].x - 2) / 5;
    int gRow = (_ghosts[i].y - 2) / 5;
    if (abs(col - gCol) + abs(row - gRow) <= 2) {
      return true;
    }
  }
  return false;
}

Pacman2Clockface::MapBlock Pacman2Clockface::nextBlockAt(int x, int y, Direction dir)
{
  int col = (x - 2) / 5;
  int row = (y - 2) / 5;
  int ncol, nrow;
  if (stepCell(col, row, dir, ncol, nrow)) {
    return static_cast<MapBlock>(_MAP[nrow][ncol]);
  }
  return MapBlock::OUT_OF_MAP;
}

void Pacman2Clockface::resetMap()
{
  memcpy(_MAP, MAP_CONST, sizeof(MAP_CONST));
  drawMap();
  initGhosts();
  updateClock();
}

void Pacman2Clockface::choosePacmanDirection()
{
  int col = (_pacman->getX() - 2) / 5;
  int row = (_pacman->getY() - 2) / 5;
  Direction cur = _pacman->_direction;
  Direction opp = oppositeDir(cur);
  bool isSuper = (_pacman->_state == Pacman::State::INVENCIBLE);

  // If super, chase the nearest ghost within 5 tiles
  if (isSuper) {
    int nearestDist = 9999;
    int targetCol = -1;
    int targetRow = -1;
    for (int i = 0; i < GHOST_COUNT; i++) {
      int gCol = (_ghosts[i].x - 2) / 5;
      int gRow = (_ghosts[i].y - 2) / 5;
      int d = abs(col - gCol) + abs(row - gRow);
      if (d <= 5 && d < nearestDist) {
        nearestDist = d;
        targetCol = gCol;
        targetRow = gRow;
      }
    }

    if (targetCol >= 0) {
      Direction bestDir = cur;
      int bestDist = 9999;
      bool found = false;
      for (int d = 0; d < 4; d++) {
        Direction dir = static_cast<Direction>(d);
        int ncol, nrow;
        if (!stepCell(col, row, dir, ncol, nrow)) continue;
        MapBlock blk = static_cast<MapBlock>(_MAP[nrow][ncol]);
        if (!contains(blk, PACMAN_MOVING_BLOCKS)) continue;
        // Avoid wasting another super pellet while already super if another path exists
        int penalty = (blk == MapBlock::SUPER_FOOD) ? 10 : 0;
        int dist = abs(ncol - targetCol) + abs(nrow - targetRow) + penalty;
        if (!found || dist < bestDist) {
          bestDist = dist;
          bestDir = dir;
          found = true;
        }
      }
      if (found) {
        if (bestDir != cur) _pacman->turn(bestDir);
        return;
      }
    }
  }

  Direction safeFood[4];
  int safeFoodCount = 0;
  bool straightIsSafeFood = false;

  Direction safeSuper[4];
  int safeSuperCount = 0;

  Direction safeMove[4];
  int safeMoveCount = 0;
  bool straightIsSafeMove = false;

  Direction anyMove[4];
  int anyMoveCount = 0;

  for (int d = 0; d < 4; d++) {
    Direction dir = static_cast<Direction>(d);
    int ncol, nrow;
    if (!stepCell(col, row, dir, ncol, nrow)) continue;

    MapBlock blk = static_cast<MapBlock>(_MAP[nrow][ncol]);
    if (!contains(blk, PACMAN_MOVING_BLOCKS)) continue;

    anyMove[anyMoveCount++] = dir;
    if (!isTileNearGhost(ncol, nrow)) {
      if (dir != opp && !(isSuper && blk == MapBlock::SUPER_FOOD)) {
        safeMove[safeMoveCount++] = dir;
        if (dir == cur) straightIsSafeMove = true;
      }
      if (blk == MapBlock::FOOD || (!isSuper && blk == MapBlock::SUPER_FOOD)) {
        safeFood[safeFoodCount++] = dir;
        if (dir == cur) straightIsSafeFood = true;
      } else if (isSuper && blk == MapBlock::SUPER_FOOD) {
        safeSuper[safeSuperCount++] = dir;
      }
    }
  }

  // Add slight randomness (15%) at multi-way intersections so paths vary between runs
  if (safeFoodCount > 0 && !(safeMoveCount > 1 && random(100) < 15)) {
    Direction chosen = (straightIsSafeFood && random(100) % 2 == 0) ? cur : safeFood[random(safeFoodCount)];
    if (chosen != cur) _pacman->turn(chosen);
  } else if (safeMoveCount > 0) {
    Direction chosen = (straightIsSafeMove && random(100) % 2 == 0) ? cur : safeMove[random(safeMoveCount)];
    if (chosen != cur) _pacman->turn(chosen);
  } else if (safeSuperCount > 0) {
    Direction chosen = safeSuper[random(safeSuperCount)];
    if (chosen != cur) _pacman->turn(chosen);
  } else if (anyMoveCount > 0) {
    Direction nonOpp[4];
    int nonOppCount = 0;
    for (int i = 0; i < anyMoveCount; i++) {
      if (anyMove[i] != opp) nonOpp[nonOppCount++] = anyMove[i];
    }
    Direction chosen = (nonOppCount > 0) ? nonOpp[random(nonOppCount)] : anyMove[random(anyMoveCount)];
    if (chosen != cur) _pacman->turn(chosen);
  }
}

bool Pacman2Clockface::contains(int v, const int* values)
{
  for (int i = 1; i < values[0] + 1; i++) {
    if (v == values[i])
      return true;
  }
  return false;
}

int Pacman2Clockface::countBlocks(MapBlock elem)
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
