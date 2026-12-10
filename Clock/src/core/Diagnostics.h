#ifndef DIAGNOSTICS_H
#define DIAGNOSTICS_H

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

/**
 * Crash forensics that survive a reboot.
 *
 * A heartbeat keeps a heap/uptime snapshot in RTC memory, which survives
 * panic, watchdog and software resets. At boot, if the previous run ended
 * abnormally (panic, watchdog, brownout), the reset reason and that last
 * snapshot are saved to NVS, so they are still there after a power cycle.
 * Settings serves everything as JSON at /diag and shows it on its
 * Diagnostics tab.
 */
namespace Diagnostics {
  // Call first thing in setup(), after Serial.begin().
  void recordBoot();
  // Call about once a second from a task that runs from early in startup, so
  // a crash during startup records how far it got.
  void heartbeat();
  // Report this task's minimum free stack in /diag.
  void watchTask(TaskHandle_t handle);
  // True if this boot followed a crash, watchdog or brownout reset.
  bool restartedUnexpectedly();
  // Saves when the unexpected restart happened: call once the clock knows the
  // time again, with the local time (startup takes seconds, so "about then").
  void stampUnexpectedRestart(const char *localTime);
  // Forgets the saved restart history (count and last details).
  bool clearHistory();
  String toJson();
}

#endif
