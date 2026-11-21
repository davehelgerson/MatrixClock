#include "WifiRadio.h"

namespace {
  SemaphoreHandle_t s_radioMutex = nullptr;
  volatile bool s_settingsActive = false;
  volatile uint32_t s_settingsGeneration = 0;
}

namespace WifiRadio {

void init() {
  if (!s_radioMutex) {
    s_radioMutex = xSemaphoreCreateMutex();
  }
}

bool lock(TickType_t timeoutTicks) {
  if (!s_radioMutex) {
    return true;
  }
  return xSemaphoreTake(s_radioMutex, timeoutTicks) == pdTRUE;
}

void unlock() {
  if (s_radioMutex) {
    xSemaphoreGive(s_radioMutex);
  }
}

void setSettingsActive(bool active) {
  if (active) {
    // Bump before publishing the flag so anyone who sees active==true also
    // sees the new generation.
    __atomic_add_fetch(&s_settingsGeneration, 1U, __ATOMIC_RELEASE);
  }
  __atomic_store_n(&s_settingsActive, active, __ATOMIC_RELEASE);
}

bool settingsActive() {
  return __atomic_load_n(&s_settingsActive, __ATOMIC_ACQUIRE);
}

uint32_t settingsGeneration() {
  return __atomic_load_n(&s_settingsGeneration, __ATOMIC_ACQUIRE);
}

Guard::Guard(TickType_t timeoutTicks)
    : _locked(lock(timeoutTicks)) {}

Guard::~Guard() {
  if (_locked) {
    unlock();
  }
}

} // namespace WifiRadio
