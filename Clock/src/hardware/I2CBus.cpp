#include "I2CBus.h"
#include <Wire.h>

namespace {
SemaphoreHandle_t s_i2cMutex = nullptr;
volatile bool s_ready = false;

void recoverBus(int sdaPin, int sclPin)
{
  const uint32_t halfPeriodUs = 5;  // ~100 kHz
  const uint8_t openDrain = OUTPUT_OPEN_DRAIN | PULLUP;

  // Set the output level before switching direction so neither line glitches low.
  digitalWrite(sclPin, HIGH);
  pinMode(sclPin, openDrain);
  pinMode(sdaPin, INPUT_PULLUP);
  delayMicroseconds(halfPeriodUs);

  // Up to 9 clocks lets a slave finish whatever byte (+ ACK) it was sending.
  for (int i = 0; i < 9 && digitalRead(sdaPin) == LOW; ++i) {
    digitalWrite(sclPin, LOW);
    delayMicroseconds(halfPeriodUs);
    digitalWrite(sclPin, HIGH);
    delayMicroseconds(halfPeriodUs);
  }

  // STOP condition (SDA rising while SCL is high) resets every slave's state.
  digitalWrite(sclPin, LOW);
  delayMicroseconds(halfPeriodUs);
  digitalWrite(sdaPin, LOW);
  pinMode(sdaPin, openDrain);
  delayMicroseconds(halfPeriodUs);
  digitalWrite(sclPin, HIGH);
  delayMicroseconds(halfPeriodUs);
  digitalWrite(sdaPin, HIGH);
  delayMicroseconds(halfPeriodUs);

  pinMode(sdaPin, INPUT_PULLUP);
  pinMode(sclPin, INPUT_PULLUP);
}
}  // namespace

namespace I2CBus {

void init() {
  if (!s_i2cMutex) {
    s_i2cMutex = xSemaphoreCreateMutex();
  }
}

bool lock(TickType_t timeoutTicks) {
  if (!s_i2cMutex) {
    return true;
  }
  return xSemaphoreTake(s_i2cMutex, timeoutTicks) == pdTRUE;
}

void unlock() {
  if (s_i2cMutex) {
    xSemaphoreGive(s_i2cMutex);
  }
}

bool start(int sdaPin, int sclPin) {
  __atomic_store_n(&s_ready, false, __ATOMIC_RELEASE);
  Wire.end();  // no-op if Wire was never started
  recoverBus(sdaPin, sclPin);
  bool ok = Wire.begin(sdaPin, sclPin);
  __atomic_store_n(&s_ready, ok, __ATOMIC_RELEASE);
  return ok;
}

bool ready() {
  return __atomic_load_n(&s_ready, __ATOMIC_ACQUIRE);
}

Guard::Guard(TickType_t timeoutTicks)
    : _locked(lock(timeoutTicks)) {}

Guard::~Guard() {
  if (_locked) {
    unlock();
  }
}

} // namespace I2CBus

