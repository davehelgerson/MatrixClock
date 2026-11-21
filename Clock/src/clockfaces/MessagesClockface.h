#ifndef MessagesClockface_h
#define MessagesClockface_h

#include <Adafruit_GFX.h>
#include <vector>
#include "../core/IClockface.h"
#include "../core/CWDateTime.h"

class MessagesClockface : public IClockface {
  private:
    Adafruit_GFX* _display;
    CWDateTime* _dateTime = nullptr;
    int16_t _msgIndex = -1;
    int16_t _scrollX = 64;
    int16_t _msgWidth = 0;
    uint16_t _msgColor = 0x07FF;
    unsigned long _lastScrollMillis = 0;
    unsigned long _lastClockMillis = 0;
    int8_t _lastHour = -1;
    int8_t _lastMinute = -1;
    bool _lastIsAM = true;
    String _topText;
    String _bottomText;
    std::vector<String> _sayings;

    void pickNextMessage();
    void updateClock();
    void drawLabels();
    void drawScrollingMessage();

  public:
    MessagesClockface(Adafruit_GFX* display);
    void setup(CWDateTime *dateTime) override;
    void update() override;
    void teardown() override;
};

#endif
