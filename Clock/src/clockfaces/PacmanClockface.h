#ifndef PacmanClockface_h
#define PacmanClockface_h

#include <Adafruit_GFX.h>
#include "../core/IClockface.h"
#include "../core/CWDateTime.h"
#include "../core/Game.h"
#include "../sprites/pacman.h"

class PacmanClockface : public IClockface {
  private:
    static const int MAP_SIZE = 12;
    static const byte MAP_BORDER_SIZE = 2;
    static const byte MAP_MAX_POS = 64 - MAP_BORDER_SIZE;

    Adafruit_GFX* _display;
    CWDateTime* _dateTime = nullptr;
    Pacman* _pacman = nullptr;
    unsigned long _lastMoveMillis = 0;
    unsigned long _lastSecMillis = 0;
    int8_t _lastHour = -1;
    int8_t _lastMinute = -1;
    int8_t _lastDay = -1;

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
    static const int PACMAN_BLOCKING_BLOCKS[4];

    void drawMap();
    MapBlock nextBlock(Direction dir);
    MapBlock nextBlock();
    void turnRandom();
    int countBlocks(MapBlock elem);
    bool contains(int v, const int* values);
    void resetMap();
    void directionDecision(MapBlock nextBlk, bool moving_axis_x);
    void updateClock(bool force);

  public:
    PacmanClockface(Adafruit_GFX* display);
    ~PacmanClockface() override;
    PacmanClockface(const PacmanClockface &) = delete;
    PacmanClockface &operator=(const PacmanClockface &) = delete;
    void setup(CWDateTime *dateTime) override;
    void update() override;
    void teardown() override;
};

#endif
