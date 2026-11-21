#ifndef Pacman2Clockface_h
#define Pacman2Clockface_h

#include <Adafruit_GFX.h>
#include "../core/IClockface.h"
#include "../core/CWDateTime.h"
#include "../core/Game.h"
#include "../sprites/pacman.h"

class Pacman2Clockface : public IClockface {
  private:
    static const int MAP_SIZE = 12;
    static const int GHOST_COUNT = 2;
    static const int PACMAN_SPAWN_COL = 4;
    static const int PACMAN_SPAWN_ROW = 9;

    Adafruit_GFX* _display;
    CWDateTime* _dateTime;
    Pacman* _pacman = nullptr;
    unsigned long _lastMoveMillis = 0;
    unsigned long _lastGhostMillis = 0;
    unsigned long _lastSecMillis = 0;
    unsigned long _lastDeathMillis = 0;
    unsigned long _invincibleStartMillis = 0;

    bool _dying = false;
    bool _showColon = true;
    uint8_t _deathFrame = 0;

    struct Ghost {
      int x;
      int y;
      Direction dir;
      uint16_t color;
      int spawnCol;
      int spawnRow;
      bool animFrame;
    };

    Ghost _ghosts[GHOST_COUNT];

    enum MapBlock {
      EMPTY = 0,
      FOOD = 1,
      WALL = 2,
      GATE = 3,
      SUPER_FOOD = 4,
      CLOCK = 5,
      PACMAN = 7,
      OUT_OF_MAP = 99
    };

    static const byte MAP_CONST[MAP_SIZE][MAP_SIZE];
    byte _MAP[MAP_SIZE][MAP_SIZE] = {};

    static const int PACMAN_MOVING_BLOCKS[5];

    void drawMap();
    void redrawCell(int col, int row);
    void spawnPacman();
    void initGhosts();
    void resetGhost(Ghost &g);
    void drawGhost(const Ghost &g);
    void eraseGhostAndRestore(const Ghost &g);
    void updateGhosts();
    void updateDeathAnimation();
    bool checkGhostCollisions();

    bool isTunnelRow(int row) const;
    bool stepCell(int col, int row, Direction dir, int &outCol, int &outRow) const;
    bool isTileNearGhost(int col, int row) const;

    MapBlock nextBlockAt(int x, int y, Direction dir);
    void turnGhost(int ghostIdx);
    int countBlocks(MapBlock elem);
    bool contains(int v, const int* values);
    void resetMap();
    void choosePacmanDirection();
    void updateClock();

  public:
    Pacman2Clockface(Adafruit_GFX* display);
    ~Pacman2Clockface() override;
    Pacman2Clockface(const Pacman2Clockface &) = delete;
    Pacman2Clockface &operator=(const Pacman2Clockface &) = delete;
    void setup(CWDateTime *dateTime) override;
    void update() override;
    void teardown() override;
};

#endif
