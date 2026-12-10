#ifndef BootScreen_h
#define BootScreen_h

#include <lvgl.h>

/**
 * Splash for the round display while the clock starts up (WiFi, NTP, joke
 * fetch can take 5-20 s), so the panel never shows its uninitialised memory
 * and a reboot doesn't look like a dead clock.
 *
 * It is an overlay on LVGL's top layer rather than a screen of its own, so it
 * never interrupts the screen change ui_init() leaves pending (the SquareLine
 * logo screen switching to the menu after 2.5 s): LVGL 8.3.11 crashes when a
 * screen is loaded while another screen change is pending.
 *
 * LVGL is not thread-safe: call these only before Task_TFT starts or from
 * Task_TFT itself.
 */
namespace BootScreen {
  // Builds the splash over whatever screen is active.
  void show();
  // Replaces the status line under the title.
  void setStatus(const char *text);
  // Once `menu` is on screen with no screen change in progress, starts fading
  // the splash out (it deletes itself when the fade ends) and returns true.
  // Returns false while that switch is still pending; call again later.
  bool finish(lv_obj_t *menu, uint32_t fadeMs);
}

#endif
