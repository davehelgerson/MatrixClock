#ifndef I2C_BUS_H
#define I2C_BUS_H

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

/**
 * Shared FreeRTOS mutex for the Wire I2C bus accessed by both the touch
 * controller (Core 0) and the PCF8563 RTC (Core 1).
 */
namespace I2CBus {
  void init();
  bool lock(TickType_t timeoutTicks = portMAX_DELAY);
  void unlock();

  // (Re)starts Wire on these pins. It first clocks free a bus left stuck by a
  // reset in the middle of a transfer: a watchdog/panic reset restarts the
  // ESP32 but not the RTC or touch chip, and a slave caught mid-byte keeps
  // holding SDA low until it is clocked out. Call before other tasks use I2C.
  bool start(int sdaPin, int sclPin);

  // False unless the last start() succeeded. Don't touch Wire otherwise:
  // after a failed Wire.begin(), a transaction returns early still holding
  // Wire's internal lock (the next one deadlocks), and a library calling
  // Wire.begin() itself would take the default pins 8/9, the matrix CLK/LAT.
  bool ready();

  class Guard {
    public:
      explicit Guard(TickType_t timeoutTicks = pdMS_TO_TICKS(50));
      ~Guard();
      bool locked() const { return _locked; }
    private:
      bool _locked;
  };
}

#endif

