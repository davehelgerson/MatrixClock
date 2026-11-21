#ifndef WIFI_RADIO_H
#define WIFI_RADIO_H

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

/**
 * Arbitrates the WiFi radio between the Settings face (SoftAP + captive
 * portal on the drawing task) and background users such as the daily joke
 * fetch task on Core 0.
 *
 * Rules:
 *  - Hold a Guard around every WiFi mode change (WiFi.mode / softAP / begin
 *    that starts the radio, and the disconnect + WIFI_OFF that stops it).
 *  - While Settings is active it owns the radio: background users must not
 *    start or power down WiFi (check settingsActive() under the Guard).
 */
namespace WifiRadio {
  void init();
  bool lock(TickType_t timeoutTicks = portMAX_DELAY);
  void unlock();

  void setSettingsActive(bool active);
  bool settingsActive();
  // Incremented every time Settings claims the radio. Background users compare
  // it before/after their work to detect a Settings visit that came and went.
  uint32_t settingsGeneration();

  class Guard {
    public:
      explicit Guard(TickType_t timeoutTicks = portMAX_DELAY);
      ~Guard();
      Guard(const Guard &) = delete;
      Guard &operator=(const Guard &) = delete;
      bool locked() const { return _locked; }
    private:
      bool _locked;
  };
}

#endif
