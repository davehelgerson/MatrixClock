#ifndef MapleClockface_h
#define MapleClockface_h

#include <Adafruit_GFX.h>
#include "../core/IClockface.h"
#include "../core/CWDateTime.h"
#include "../core/Game.h"
#include "../sprites/maple.h"

class MapleClockface : public IClockface {
  private:
    Adafruit_GFX* _display;
    CWDateTime* _dateTime = nullptr;
    MapleCat _maple;
    int8_t _lastHour = -1;
    int8_t _lastMinute = -1;
    Direction _nextWalkDir = RIGHT;

    void drawBackground();
    void updateClock(const TimeSnapshot &snap);

  public:
    MapleClockface(Adafruit_GFX* display);
    void setup(CWDateTime *dateTime) override;
    void update() override;
    void teardown() override;
};

#endif
