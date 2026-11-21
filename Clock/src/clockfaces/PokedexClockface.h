#ifndef PokedexClockface_h
#define PokedexClockface_h

#include <Adafruit_GFX.h>
#include "../core/IClockface.h"
#include "../core/CWDateTime.h"

class PokedexClockface : public IClockface {
  private:
    Adafruit_GFX* _display;
    CWDateTime* _dateTime = nullptr;
    int8_t _lastSecond = -1;
    int8_t _lastHour = -1;
    int8_t _lastMinute = -1;
    int8_t _lastWeekday = -1;

    void refreshDate(uint8_t weekday, uint16_t color);
    void refreshTime(const TimeSnapshot &snap);
    void updatePokemon();
    void updateLoadingBar(uint8_t seconds, bool resetBar);

  public:
    PokedexClockface(Adafruit_GFX* display);
    void setup(CWDateTime *dateTime) override;
    void update() override;
    void teardown() override;
};

#endif
