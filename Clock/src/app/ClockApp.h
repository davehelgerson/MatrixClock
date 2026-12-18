#ifndef ClockApp_h
#define ClockApp_h

#include <Arduino.h>
#include <esp_timer.h>
#include <Arduino_GFX_Library.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <lvgl.h>
#include "../core/CWDateTime.h"
#include "../core/IClockface.h"
#include "../core/ClockfaceRegistry.h"

class ClockApp {
  public:
    void begin();

    // FreeRTOS task loops & timer hooks
    void runTftTask();
    void runControlTask();
    void runTimeTask();
    void pollEncoder();
    void flushDisplay(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p);
    void readTouchpad(lv_indev_drv_t *indev_driver, lv_indev_data_t *data);
    void setTftRotation(uint8_t rotation);
    void setPowerTimeouts(uint16_t dimMinutes, uint16_t offMinutes);
    void refreshMenuLabels();
    void setBootStatus(const char *status);
    // Task_Time: re-reads the Days Until events and decides whether the face
    // belongs in the dial menu today (call refreshMenuLabels() to apply).
    void refreshDaysUntilShowing();

  private:
    static const uint16_t TFT_WIDTH  = 240;
    static const uint16_t TFT_HEIGHT = 240;
    static const uint8_t  PANEL_RES_X = 64;
    static const uint8_t  PANEL_RES_Y = 64;
    static const uint8_t  PANEL_CHAIN = 1;
    static const int     CLOCKFACE_COUNT = ClockfaceRegistry::COUNT;

    Arduino_ESP32SPI *_bus = nullptr;
    Arduino_GFX *_gfx = nullptr;
    MatrixPanel_I2S_DMA *_dmaDisplay = nullptr;

    CWDateTime _dateTime;
    IClockface *_clockfaces[CLOCKFACE_COUNT] = {nullptr};
    int _visibleFaces[CLOCKFACE_COUNT] = {0};
    int _visibleCount = 0;

    lv_disp_draw_buf_t _drawBuf;
    lv_color_t _buf[TFT_WIDTH * TFT_HEIGHT / 10];

    portMUX_TYPE _encoderMux = portMUX_INITIALIZER_UNLOCKED;
    portMUX_TYPE _menuMux = portMUX_INITIALIZER_UNLOCKED;
    esp_timer_handle_t _encoderTimer = nullptr;
    volatile int _encoderDelta = 0;
    uint8_t _encoderState = 0;
    uint8_t _encoderMask = 0;
    uint8_t _lastRawAb = 3;
    uint8_t _debouncedAb = 3;
    uint8_t _rawStableCount = 0;

    volatile int _brightness = 30;
    volatile int _gifIndex = 0;
    volatile unsigned long _lastActivityMillis = 0;
    volatile bool _screenSleeping = false;
    volatile bool _screenDimmed = false;
    volatile bool _wakeRequested = false;
    volatile uint8_t _tftRotation = 3;
    volatile bool _rotationDirty = false;
    volatile bool _rollerOptionsDirty = false;
    volatile uint16_t _dimMinutes = 5;
    volatile uint16_t _offMinutes = 15;

    // Cross-task requests: hardware is only touched by the task that owns it.
    // _gfx (SPI TFT) belongs to Task_TFT; _dmaDisplay belongs to Task_Time.
    volatile bool _tftOnRequested = true;
    volatile int _matrixBrightnessRequested = -1; // 0-255, -1 = no change pending
    volatile bool _buttonPressPending = false;
    bool _touchSuppressed = false;
    bool _lastButtonRaw = true;       // INPUT_PULLUP: true = released
    bool _debouncedButton = true;
    unsigned long _buttonChangeMillis = 0;

    // Boot screen: Task_TFT runs LVGL from early in begin(); the setup task
    // posts status text (string literals only) for it to show, then sets
    // _bootComplete to hand the dial over to the menu.
    static const uint32_t BOOT_FADE_MS = 400;
    const char *volatile _bootStatus = "Starting up...";
    volatile bool _bootComplete = false;
    // Task_TFT only. Off until the I2C bus is up and the boot screen has
    // faded out; it takes no input and touches would reach the menu beneath.
    bool _touchEnabled = false;

    // Days Until is in the dial menu only on days it has an event to show.
    // Written on Task_Time (daily check, settings saves), read by
    // rebuildVisibleMenu() on Task_TFT. True until the first check.
    volatile bool _daysUntilShowing = true;
    int32_t _lastDailyCheckDay = INT32_MIN;  // Task_Time only

    void runDailyCheck();
    void initPins();
    void initTft();
    void initMatrix();
    void initClockfaces();
    void handleEncoder();
    void handleButton();
    void handlePowerState();
    void updateUiWidgets();
    void requestMatrixBrightness(int percent);
    void rebuildVisibleMenu(bool animateOff);
    int rollerPositionForFace(int faceIndex) const;
};

extern ClockApp clockApp;

#endif
