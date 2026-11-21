#ifndef MarioClockface_h
#define MarioClockface_h

#include <Adafruit_GFX.h>
#include "../core/IClockface.h"
#include "../core/CWDateTime.h"
#include "../core/Tile.h"
#include "../core/Object.h"
#include "../sprites/mario.h"
#include "../sprites/block.h"

class MarioClockface : public IClockface {
  private:
    Adafruit_GFX* _display;
    CWDateTime* _dateTime = nullptr;

    Tile _ground;
    Object _bush;
    Object _cloud1;
    Object _cloud2;
    Object _hill;
    Mario _mario;
    Block _hourBlock;
    Block _minuteBlock;

    int8_t _lastHour = -1;
    int8_t _lastMinute = -1;
    bool _walkedThisMinute = false;

    void updateTime(const TimeSnapshot &snap);

  public:
    MarioClockface(Adafruit_GFX* display);
    void setup(CWDateTime *dateTime) override;
    void update() override;
    void teardown() override;
};

#endif
