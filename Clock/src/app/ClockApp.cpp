#include "ClockApp.h"
#include <ui.h>
#include <driver/gpio.h>
#include <soc/gpio_reg.h>
#include <soc/lcd_cam_struct.h>
#include <soc/soc.h>
#include "../hardware/pin_config.h"
#include "../hardware/touch.h"
#include "../core/WifiConfig.h"
#include "../core/WifiRadio.h"
#include "../core/Diagnostics.h"
#include "../clockfaces/Clockface.h"
#include "BootScreen.h"

static_assert(ENCODER_CLK >= 32 && ENCODER_DT >= 32,
              "Encoder pins must map to GPIO_IN1_REG");

// Referenced by LVGL SquareLine events in lib/ui/src/ui_events.c
volatile int page_index = 0;

ClockApp clockApp;

namespace {
  const int SETTINGS_FACE_INDEX = WifiConfig::SETTINGS_FACE_INDEX;
  // HUB75 brtCtrlOEv2(255) rounds OE active width to all 64 columns when
  // latch_blanking == 1, wiping out OE blanking at 100% brightness. Capping at
  // 244 (~98% perceived brightness) preserves >=2 clocks of OE blanking.
  const int MAX_RAW_MATRIX_BRIGHTNESS = 244;

  enum EncoderState : uint8_t {
    ENC_START     = 0,
    ENC_CW_BEGIN  = 1,
    ENC_CW_NEXT   = 2,
    ENC_CW_FINAL  = 3,
    ENC_CCW_BEGIN = 4,
    ENC_CCW_NEXT  = 5,
    ENC_CCW_FINAL = 6
  };

  // Buxton full-step quadrature transition tables indexed by [state][ab],
  // emitting +/-1 only once per complete 4-phase detent cycle so one physical
  // bump moves exactly one menu item and contact bounce is ignored.
  DRAM_ATTR const uint8_t ENCODER_NEXT_STATE[7][4] = {
    // 00         01             10             11
    {ENC_START,   ENC_CCW_BEGIN, ENC_CW_BEGIN,  ENC_START}, // ENC_START
    {ENC_CW_NEXT, ENC_START,     ENC_CW_BEGIN,  ENC_START}, // ENC_CW_BEGIN
    {ENC_CW_NEXT, ENC_CW_FINAL,  ENC_CW_BEGIN,  ENC_START}, // ENC_CW_NEXT
    {ENC_CW_NEXT, ENC_CW_FINAL,  ENC_START,     ENC_START}, // ENC_CW_FINAL  -> 11 emits +1
    {ENC_CCW_NEXT,ENC_CCW_BEGIN, ENC_START,     ENC_START}, // ENC_CCW_BEGIN
    {ENC_CCW_NEXT,ENC_CCW_BEGIN, ENC_CCW_FINAL, ENC_START}, // ENC_CCW_NEXT
    {ENC_CCW_NEXT,ENC_START,     ENC_CCW_FINAL, ENC_START}  // ENC_CCW_FINAL -> 11 emits -1
  };

  DRAM_ATTR const int8_t ENCODER_STEP[7][4] = {
    {0, 0, 0,  0},
    {0, 0, 0,  0},
    {0, 0, 0,  0},
    {0, 0, 0,  1},
    {0, 0, 0,  0},
    {0, 0, 0,  0},
    {0, 0, 0, -1}
  };

  inline uint8_t IRAM_ATTR readEncoderAb() {
    uint32_t in1 = REG_READ(GPIO_IN1_REG);
    uint8_t clk = (in1 >> (ENCODER_CLK - 32)) & 0x01U;
    uint8_t dt  = (in1 >> (ENCODER_DT - 32)) & 0x01U;
    return (clk << 1) | dt;
  }

  void onRotationSettingChanged(uint8_t rotation) {
    clockApp.setTftRotation(rotation);
  }

  void onPowerTimeoutsChanged(uint16_t dimMinutes, uint16_t offMinutes) {
    clockApp.setPowerTimeouts(dimMinutes, offMinutes);
  }

  void onMenuSettingsChanged() {
    clockApp.refreshDaysUntilShowing();
    clockApp.refreshMenuLabels();
  }

  void dispFlushThunk(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p) {
    clockApp.flushDisplay(disp, area, color_p);
  }

  void touchpadReadThunk(lv_indev_drv_t *indev_driver, lv_indev_data_t *data) {
    clockApp.readTouchpad(indev_driver, data);
  }

  void encoderTimerThunk(void *arg) {
    (void)arg;
    clockApp.pollEncoder();
  }

  void tftTaskThunk(void *pvParameters) {
    clockApp.runTftTask();
  }

  void controlTaskThunk(void *pvParameters) {
    clockApp.runControlTask();
  }

  void timeTaskThunk(void *pvParameters) {
    clockApp.runTimeTask();
  }

  void bootStatusThunk(const char *status) {
    clockApp.setBootStatus(status);
  }
} // namespace

void ClockApp::begin()
{
#if ARDUINO_USB_MODE && ARDUINO_USB_CDC_ON_BOOT
  // Serial is the native USB CDC port. Once a host has read it, writes wait up
  // to 100 ms whenever its TX buffer is full, which happens as soon as the host
  // stops reading (PC asleep, monitor closed). Drop log output instead of
  // stalling the display/control tasks. Never call Serial.flush(): it waits,
  // with no timeout, until the host has read everything.
  Serial.setTxBufferSize(1024);
#endif
  Serial.begin(115200);
#if ARDUINO_USB_MODE && ARDUINO_USB_CDC_ON_BOOT
  Serial.setTxTimeoutMs(0);
#endif
  Diagnostics::recordBoot();
  delay(1000);
  Serial.println("Starting up...");

  WifiRadio::init();
  WifiConfig::migrateFaceIndicesIfNeeded();
  initPins();
  initTft();

  // From here on only Task_TFT touches LVGL. Starting it now keeps the boot
  // screen animated through the slow steps below (WiFi, NTP, joke fetch).
  TaskHandle_t tftTask = nullptr;
  xTaskCreatePinnedToCore(tftTaskThunk, "Task_TFT", 10240, nullptr, 2, &tftTask, 0);
  Diagnostics::watchTask(tftTask);

  initMatrix();

  _dimMinutes = WifiConfig::loadDimMinutes();
  _offMinutes = WifiConfig::loadOffMinutes();
  _dateTime.begin(bootStatusThunk);
  refreshDaysUntilShowing();
  refreshMenuLabels();
  // After a crash or watchdog restart, note when it happened now that the
  // clock has the time again. Without RTC or WiFi it reads 2000: skip that.
  if (Diagnostics::restartedUnexpectedly() && _dateTime.getYear() >= 2024) {
    char when[40];
    _dateTime.formatDateTime(when, sizeof(when));
    Diagnostics::stampUnexpectedRestart(when);
  }
  initClockfaces();

  // The dial is polled from initPins() on, but the menu wasn't on screen:
  // drop turns made during startup rather than jump faces when it appears.
  portENTER_CRITICAL(&_encoderMux);
  _encoderDelta = 0;
  portEXIT_CRITICAL(&_encoderMux);

  TaskHandle_t controlTask = nullptr;
  TaskHandle_t timeTask = nullptr;
  xTaskCreatePinnedToCore(controlTaskThunk, "Task_Control", 4096, nullptr, 1, &controlTask, 0);
  xTaskCreatePinnedToCore(timeTaskThunk, "Task_Time", 20480, nullptr, 1, &timeTask, 1);
  Diagnostics::watchTask(controlTask);
  Diagnostics::watchTask(timeTask);

  __atomic_store_n(&_lastActivityMillis, millis(), __ATOMIC_RELEASE);
  // Task_TFT fades from the boot screen to the menu.
  __atomic_store_n(&_bootComplete, true, __ATOMIC_RELEASE);
  Serial.println("Setup done");
}

void ClockApp::setBootStatus(const char *status)
{
  if (status) {
    __atomic_store_n(&_bootStatus, status, __ATOMIC_RELEASE);
  }
}

void ClockApp::initPins()
{
  // Backlight stays off until initTft() has drawn the boot screen; until
  // then the panel shows whatever is in its memory (noise after power-on).
  pinMode(TFT_BLK, OUTPUT);
  digitalWrite(TFT_BLK, LOW);

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(ENCODER_CLK, INPUT_PULLUP);
  pinMode(ENCODER_DT, INPUT_PULLUP);

  uint8_t ab = readEncoderAb();
  _encoderMask = (ab == 0) ? 0x03U : 0x00U;
  _lastRawAb = ab ^ _encoderMask;
  _debouncedAb = _lastRawAb;
  _rawStableCount = 2;
  _encoderState = ENC_START;

  esp_timer_create_args_t timerArgs = {};
  timerArgs.callback = encoderTimerThunk;
  timerArgs.arg = nullptr;
  timerArgs.dispatch_method = ESP_TIMER_TASK;
  timerArgs.name = "enc_poll";
  if (esp_timer_create(&timerArgs, &_encoderTimer) == ESP_OK) {
    esp_timer_start_periodic(_encoderTimer, 500);
  }
}

void ClockApp::initTft()
{
  _tftRotation = WifiConfig::loadTftRotation();
  _bus = new Arduino_ESP32SPI(TFT_DC, TFT_CS, TFT_SCLK, TFT_MOSI, TFT_MISO, HSPI, true);
  _gfx = new Arduino_GC9A01(_bus, TFT_RES, _tftRotation, true /* IPS */);
  _gfx->begin();
  delay(200);

  lv_init();
  lv_disp_draw_buf_init(&_drawBuf, _buf, nullptr, TFT_WIDTH * TFT_HEIGHT / 10);

  static lv_disp_drv_t dispDrv;
  lv_disp_drv_init(&dispDrv);
  dispDrv.hor_res = TFT_WIDTH;
  dispDrv.ver_res = TFT_HEIGHT;
  dispDrv.flush_cb = dispFlushThunk;
  dispDrv.draw_buf = &_drawBuf;
  lv_disp_drv_register(&dispDrv);

  static lv_indev_drv_t indevDrv;
  lv_indev_drv_init(&indevDrv);
  indevDrv.type = LV_INDEV_TYPE_POINTER;
  indevDrv.read_cb = touchpadReadThunk;
  lv_indev_drv_register(&indevDrv);

  ui_init();
  lv_obj_set_style_anim_time(ui_Roller1, 120, LV_PART_MAIN);
  _gifIndex = WifiConfig::loadSelectedFace(CLOCKFACE_COUNT, SETTINGS_FACE_INDEX);
  rebuildVisibleMenu(true);

  // Draw the whole boot screen now (Task_TFT isn't running yet), then light
  // the backlight, so the panel's power-on noise is never visible.
  BootScreen::show();
  lv_refr_now(nullptr);
  digitalWrite(TFT_BLK, HIGH);
}

void ClockApp::initMatrix()
{
  HUB75_I2S_CFG mxconfig(PANEL_RES_X, PANEL_RES_Y, PANEL_CHAIN);
  mxconfig.clkphase = WifiConfig::loadMatrixClkPhase();
  mxconfig.latch_blanking = WifiConfig::loadMatrixLatchBlanking();
  uint8_t speedMhz = WifiConfig::loadMatrixSpeedMhz();
  if (speedMhz == 20) {
    mxconfig.i2sspeed = HUB75_I2S_CFG::HZ_20M;
  } else if (speedMhz == 16) {
    mxconfig.i2sspeed = HUB75_I2S_CFG::HZ_16M;
  } else {
    mxconfig.i2sspeed = HUB75_I2S_CFG::HZ_8M;
    if (speedMhz == 5) {
      // Keep scan refresh well above 60 Hz when running at 5 MHz
      mxconfig.min_refresh_rate = 75;
    }
  }
  mxconfig.setPixelColorDepthBits(WifiConfig::loadMatrixColorDepth());
  _dmaDisplay = new MatrixPanel_I2S_DMA(mxconfig);
  _dmaDisplay->begin(R1_PIN, G1_PIN, B1_PIN, R2_PIN, G2_PIN, B2_PIN,
                     A_PIN, B_PIN, C_PIN, D_PIN, E_PIN, LAT_PIN, OE_PIN, CLK_PIN);

  // Override the HUB75 library's coarse ESP32-S3 clock divider (where HZ_8M
  // actually runs at 160/16 = 10 MHz) with exact 160 MHz PLL dividers.
  uint8_t lcdDiv = 20; // 8.0 MHz default
  if (speedMhz == 5)       lcdDiv = 32; // 5.0 MHz
  else if (speedMhz == 6)  lcdDiv = 25; // 6.4 MHz
  else if (speedMhz == 8)  lcdDiv = 20; // 8.0 MHz
  else if (speedMhz == 10) lcdDiv = 16; // 10.0 MHz
  else if (speedMhz == 16) lcdDiv = 10; // 16.0 MHz
  else if (speedMhz == 20) lcdDiv = 8;  // 20.0 MHz
  LCD_CAM.lcd_clock.lcd_clkm_div_num = lcdDiv;
  LCD_CAM.lcd_user.lcd_update = 1;

  // Override the HUB75 library's hardcoded 40 mA (GPIO_DRIVE_CAP_3) drive on
  // all 14 ribbon pins to tame ringing and adjacent-wire crosstalk onto G2.
  gpio_drive_cap_t driveCap = static_cast<gpio_drive_cap_t>(WifiConfig::loadMatrixDriveStrength());
  const int8_t matrixPins[] = {
    R1_PIN, G1_PIN, B1_PIN, R2_PIN, G2_PIN, B2_PIN,
    A_PIN, B_PIN, C_PIN, D_PIN, E_PIN, LAT_PIN, OE_PIN, CLK_PIN
  };
  for (int8_t pin : matrixPins) {
    if (pin >= 0) {
      gpio_set_drive_capability(static_cast<gpio_num_t>(pin), driveCap);
    }
  }

  _dmaDisplay->setRotation(WifiConfig::loadMatrixRotation());
  _dmaDisplay->setBrightness(map(_brightness, 0, 100, 0, MAX_RAW_MATRIX_BRIGHTNESS));
  _dmaDisplay->clearScreen();
}

void ClockApp::initClockfaces()
{
  using namespace ClockfaceRegistry;
  _clockfaces[FACE_MARIO]     = new MarioClockface(_dmaDisplay);
  _clockfaces[FACE_PACMAN]    = new PacmanClockface(_dmaDisplay);
  _clockfaces[FACE_POKEDEX]   = new PokedexClockface(_dmaDisplay);
  _clockfaces[FACE_MAPLE]     = new MapleClockface(_dmaDisplay);
  _clockfaces[FACE_MESSAGES]  = new MessagesClockface(_dmaDisplay);
  _clockfaces[FACE_STARS]     = new StarsClockface(_dmaDisplay);
  _clockfaces[FACE_PIPES]     = new PipesClockface(_dmaDisplay);
  _clockfaces[FACE_ANALOG]    = new AnalogClockface(_dmaDisplay);
  _clockfaces[FACE_MATRIX]    = new MatrixRainClockface(_dmaDisplay);
  _clockfaces[FACE_INVADERS]  = new InvadersClockface(_dmaDisplay);
  _clockfaces[FACE_JOKE]      = new JokeClockface(_dmaDisplay);
  _clockfaces[FACE_HOURGLASS] = new HourglassClockface(_dmaDisplay);
  _clockfaces[FACE_AQUARIUM]      = new AquariumClockface(_dmaDisplay);
  _clockfaces[FACE_HAUNTED_HOUSE] = new HauntedHouseClockface(_dmaDisplay);
  _clockfaces[FACE_CHRISTMAS]     = new ChristmasClockface(_dmaDisplay);
  _clockfaces[FACE_SNOOPY]        = new SnoopyClockface(_dmaDisplay);
  _clockfaces[FACE_DAYS_UNTIL]    = new DaysUntilClockface(_dmaDisplay);
  _clockfaces[FACE_DANDYS_WORLD]  = new DandysWorldClockface(_dmaDisplay);
  _clockfaces[FACE_MAGIC8]        = new Magic8BallClockface(_dmaDisplay);
  _clockfaces[FACE_SETTINGS]      = new WifiClockface(_dmaDisplay,
                                                  onRotationSettingChanged,
                                                  onPowerTimeoutsChanged,
                                                  onMenuSettingsChanged);

  int startIdx = (_gifIndex >= 0 && _gifIndex < CLOCKFACE_COUNT) ? _gifIndex : 0;
  _clockfaces[startIdx]->setup(&_dateTime);
}

void ClockApp::runTftTask()
{
  bool tftOn = true;
  bool bootScreenUp = true;
  const char *shownStatus = nullptr;
  unsigned long fadeStartMillis = 0;
  unsigned long lastHeartbeat = millis();
  while (1) {
    // Here rather than in Task_Control: this task runs from early in startup,
    // so a crash during startup still records how long the clock had run.
    if (millis() - lastHeartbeat >= 1000UL) {
      lastHeartbeat = millis();
      Diagnostics::heartbeat();
    }
    if (bootScreenUp) {
      const char *status = __atomic_load_n(&_bootStatus, __ATOMIC_ACQUIRE);
      if (status != shownStatus) {
        BootScreen::setStatus(status);
        shownStatus = status;
      }
      // finish() waits for ui_init()'s logo-to-menu switch (~3 s after
      // power-on) to complete, so a fast boot still shows the splash briefly.
      if (__atomic_load_n(&_bootComplete, __ATOMIC_ACQUIRE) &&
          BootScreen::finish(ui_Screen1, BOOT_FADE_MS)) {
        bootScreenUp = false;
        fadeStartMillis = millis();
      }
    } else if (!_touchEnabled && millis() - fadeStartMillis >= BOOT_FADE_MS + 200UL) {
      _touchEnabled = true;
    }
    bool wantOn = __atomic_load_n(&_tftOnRequested, __ATOMIC_ACQUIRE);
    if (wantOn != tftOn) {
      tftOn = wantOn;
      if (tftOn) {
        _gfx->displayOn();
        digitalWrite(TFT_BLK, HIGH);
      } else {
        digitalWrite(TFT_BLK, LOW);
        _gfx->displayOff();
      }
    }
    if (__atomic_exchange_n(&_rotationDirty, false, __ATOMIC_ACQ_REL)) {
      _gfx->setRotation(__atomic_load_n(&_tftRotation, __ATOMIC_ACQUIRE));
      lv_obj_invalidate(lv_scr_act());
    }
    if (__atomic_exchange_n(&_rollerOptionsDirty, false, __ATOMIC_ACQ_REL)) {
      rebuildVisibleMenu(false);
    }
    updateUiWidgets();
    lv_timer_handler();
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

void ClockApp::runControlTask()
{
  while (1) {
    handleEncoder();
    handleButton();
    handlePowerState();
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

void ClockApp::runTimeTask()
{
  int activeIndex = __atomic_load_n(&_gifIndex, __ATOMIC_ACQUIRE);
  if (activeIndex < 0 || activeIndex >= CLOCKFACE_COUNT) {
    activeIndex = 0;
  }
  unsigned long lastDailyCheck = millis() - 1000UL;  // first check right away
  while (1) {
    int targetIndex = __atomic_load_n(&_gifIndex, __ATOMIC_ACQUIRE);
    if (targetIndex < 0 || targetIndex >= CLOCKFACE_COUNT) {
      targetIndex = activeIndex;
    }
    if (targetIndex != activeIndex) {
      unsigned long settleMs = (targetIndex == SETTINGS_FACE_INDEX) ? 450UL : 150UL;
      unsigned long waitStart = millis();
      while ((millis() - waitStart) < settleMs) {
        vTaskDelay(pdMS_TO_TICKS(25));
        int latest = __atomic_load_n(&_gifIndex, __ATOMIC_ACQUIRE);
        if (latest >= 0 && latest < CLOCKFACE_COUNT && latest != targetIndex) {
          targetIndex = latest;
          settleMs = (targetIndex == SETTINGS_FACE_INDEX) ? 450UL : 150UL;
          waitStart = millis();
        }
      }

      if (targetIndex != activeIndex) {
        const bool leavingDaysUntil = (activeIndex == ClockfaceRegistry::DAYS_UNTIL_INDEX);
        _clockfaces[activeIndex]->teardown();
        activeIndex = targetIndex;
        __atomic_store_n(&_buttonPressPending, false, __ATOMIC_RELEASE);
        _clockfaces[activeIndex]->setup(&_dateTime);
        if (activeIndex != SETTINGS_FACE_INDEX) {
          WifiConfig::saveSelectedFace(activeIndex);
        }
        // With nothing to show it stayed in the menu only while on screen.
        if (leavingDaysUntil && !__atomic_load_n(&_daysUntilShowing, __ATOMIC_ACQUIRE)) {
          refreshMenuLabels();
        }
      }
    }

    if (millis() - lastDailyCheck >= 1000UL) {
      lastDailyCheck = millis();
      runDailyCheck();
    }

    // setBrightness rewrites OE bits across the DMA buffers, so it must not
    // race with clockface drawing; apply it here on the drawing task.
    // Atomic read-and-clear so a request written by Task_Control between the
    // read and the reset can't be dropped.
    int brightness = __atomic_exchange_n(&_matrixBrightnessRequested, -1, __ATOMIC_ACQ_REL);
    if (brightness >= 0) {
      _dmaDisplay->setBrightness(brightness);
    }

    if (__atomic_exchange_n(&_buttonPressPending, false, __ATOMIC_ACQ_REL)) {
      _clockfaces[activeIndex]->onButtonPress();
    }

    _clockfaces[activeIndex]->update();
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

void ClockApp::pollEncoder()
{
  uint8_t rawAb = readEncoderAb() ^ _encoderMask;
  if (rawAb == _lastRawAb) {
    if (_rawStableCount < 2) {
      ++_rawStableCount;
    }
  } else {
    _lastRawAb = rawAb;
    _rawStableCount = 0;
  }

  // Require 3 consecutive matching 500 us reads (1.0 ms stability) before advancing state
  if (_rawStableCount < 2 || rawAb == _debouncedAb) {
    return;
  }

  _debouncedAb = rawAb;
  uint8_t state = _encoderState;
  int8_t step = ENCODER_STEP[state][rawAb];
  _encoderState = ENCODER_NEXT_STATE[state][rawAb];

  if (step != 0) {
    bool sleeping = __atomic_load_n(&_screenSleeping, __ATOMIC_ACQUIRE);
    bool dimmed   = __atomic_load_n(&_screenDimmed, __ATOMIC_ACQUIRE);
    portENTER_CRITICAL(&_encoderMux);
    if (sleeping) {
      // Both displays are dark: the first detent only wakes them, so the user
      // doesn't change clockface/brightness without seeing it happen.
      __atomic_store_n(&_wakeRequested, true, __ATOMIC_RELEASE);
    } else {
      _encoderDelta += step;
      if (dimmed) {
        __atomic_store_n(&_wakeRequested, true, __ATOMIC_RELEASE);
      }
    }
    portEXIT_CRITICAL(&_encoderMux);
  }
}

void ClockApp::handleEncoder()
{
  portENTER_CRITICAL(&_encoderMux);
  int delta = _encoderDelta;
  _encoderDelta = 0;
  portEXIT_CRITICAL(&_encoderMux);

  if (delta == 0) {
    return;
  }

  __atomic_store_n(&_lastActivityMillis, millis(), __ATOMIC_SEQ_CST);

  int curPage = __atomic_load_n(&page_index, __ATOMIC_ACQUIRE);
  if (curPage == 0) {
    int nextGif = -1;
    int nextPos = -1;
    portENTER_CRITICAL(&_menuMux);
    if (_visibleCount > 0) {
      int curGif = __atomic_load_n(&_gifIndex, __ATOMIC_ACQUIRE);
      int curPos = rollerPositionForFace(curGif);
      nextPos = ((curPos + delta) % _visibleCount + _visibleCount) % _visibleCount;
      nextGif = _visibleFaces[nextPos];
      __atomic_store_n(&_gifIndex, nextGif, __ATOMIC_RELEASE);
    }
    portEXIT_CRITICAL(&_menuMux);
    // Never call anything that can block (Serial, malloc, semaphores) inside
    // portENTER_CRITICAL: interrupts are masked, so a wait can neither yield nor
    // time out, and the interrupt watchdog resets the chip after 300 ms.
    if (nextGif >= 0) {
      Serial.printf("enc delta=%d -> gif_num=%d (pos=%d)\n", delta, nextGif, nextPos);
    }
  } else if (curPage == 1) {
    int nextBrightness = constrain(__atomic_load_n(&_brightness, __ATOMIC_ACQUIRE) + delta, 0, 100);
    __atomic_store_n(&_brightness, nextBrightness, __ATOMIC_RELEASE);
    requestMatrixBrightness(nextBrightness);
  }
}

void ClockApp::handleButton()
{
  bool raw = (digitalRead(BUTTON_PIN) != LOW); // true = released, false = pressed
  unsigned long now = millis();
  if (raw != _lastButtonRaw) {
    _lastButtonRaw = raw;
    _buttonChangeMillis = now;
  }

  if ((now - _buttonChangeMillis) < 30UL || raw == _debouncedButton) {
    return;
  }

  _debouncedButton = raw;
  if (!raw) {
    // Falling edge: dial pressed in
    __atomic_store_n(&_lastActivityMillis, now, __ATOMIC_SEQ_CST);
    bool sleeping = __atomic_load_n(&_screenSleeping, __ATOMIC_ACQUIRE);
    bool dimmed   = __atomic_load_n(&_screenDimmed, __ATOMIC_ACQUIRE);
    if (sleeping) {
      __atomic_store_n(&_wakeRequested, true, __ATOMIC_RELEASE);
    } else {
      if (dimmed) {
        __atomic_store_n(&_wakeRequested, true, __ATOMIC_RELEASE);
      }
      __atomic_store_n(&_buttonPressPending, true, __ATOMIC_RELEASE);
    }
  }
}

void ClockApp::requestMatrixBrightness(int percent)
{
  __atomic_store_n(&_matrixBrightnessRequested,
                   map(percent, 0, 100, 0, MAX_RAW_MATRIX_BRIGHTNESS), __ATOMIC_RELEASE);
}

void ClockApp::handlePowerState()
{
  if (__atomic_exchange_n(&_wakeRequested, false, __ATOMIC_ACQ_REL)) {
    __atomic_store_n(&_tftOnRequested, true, __ATOMIC_RELEASE);
    requestMatrixBrightness(__atomic_load_n(&_brightness, __ATOMIC_ACQUIRE));
    __atomic_store_n(&_lastActivityMillis, millis(), __ATOMIC_SEQ_CST);
    __atomic_store_n(&_screenSleeping, false, __ATOMIC_SEQ_CST);
    __atomic_store_n(&_screenDimmed, false, __ATOMIC_RELEASE);
    return;
  }

  uint16_t dimMin = WifiConfig::normalizeTimeoutMinutes(__atomic_load_n(&_dimMinutes, __ATOMIC_ACQUIRE));
  uint16_t offMin = WifiConfig::normalizeTimeoutMinutes(__atomic_load_n(&_offMinutes, __ATOMIC_ACQUIRE));
  unsigned long lastActivity = __atomic_load_n(&_lastActivityMillis, __ATOMIC_SEQ_CST);
  unsigned long now = millis();
  unsigned long idleTime = (static_cast<long>(now - lastActivity) > 0) ? (now - lastActivity) : 0UL;
  bool sleeping = __atomic_load_n(&_screenSleeping, __ATOMIC_ACQUIRE);
  bool dimmed   = __atomic_load_n(&_screenDimmed, __ATOMIC_ACQUIRE);

  if (!sleeping &&
      idleTime >= static_cast<unsigned long>(offMin) * 60000UL) {
    __atomic_store_n(&_screenSleeping, true, __ATOMIC_SEQ_CST);
    if (__atomic_load_n(&_lastActivityMillis, __ATOMIC_SEQ_CST) != lastActivity ||
        __atomic_load_n(&_wakeRequested, __ATOMIC_ACQUIRE)) {
      __atomic_store_n(&_screenSleeping, false, __ATOMIC_RELEASE);
      return;
    }
    __atomic_store_n(&_screenDimmed, false, __ATOMIC_RELEASE);
    __atomic_store_n(&_tftOnRequested, false, __ATOMIC_RELEASE);
    __atomic_store_n(&_matrixBrightnessRequested, 0, __ATOMIC_RELEASE);
  } else if (!sleeping && !dimmed &&
             idleTime >= static_cast<unsigned long>(dimMin) * 60000UL &&
             __atomic_load_n(&_brightness, __ATOMIC_ACQUIRE) > 5) {
    __atomic_store_n(&_screenDimmed, true, __ATOMIC_SEQ_CST);
    if (__atomic_load_n(&_lastActivityMillis, __ATOMIC_SEQ_CST) != lastActivity ||
        __atomic_load_n(&_wakeRequested, __ATOMIC_ACQUIRE)) {
      __atomic_store_n(&_screenDimmed, false, __ATOMIC_RELEASE);
      return;
    }
    requestMatrixBrightness(5);
  }
}

void ClockApp::updateUiWidgets()
{
  static int lastPage = -1;
  static int lastGif = -1;
  static int lastBrightness = -1;

  int curPage = __atomic_load_n(&page_index, __ATOMIC_ACQUIRE);
  int curGif = __atomic_load_n(&_gifIndex, __ATOMIC_ACQUIRE);
  int curBrightness = __atomic_load_n(&_brightness, __ATOMIC_ACQUIRE);

  if (curPage == 0) {
    portENTER_CRITICAL(&_menuMux);
    int targetPos = rollerPositionForFace(curGif);
    int lastPos = (lastGif >= 0) ? rollerPositionForFace(lastGif) : -1;
    portEXIT_CRITICAL(&_menuMux);
    bool needsSync = (curPage != lastPage) || (curGif != lastGif) ||
                     (static_cast<int>(lv_roller_get_selected(ui_Roller1)) != targetPos);
    if (needsSync) {
      if (curPage == lastPage && lastPos >= 0 && targetPos != lastPos) {
        // Re-center the infinite roller on its middle page before starting a new
        // animation so rapid turns cannot drift into LVGL's edge-page clamp/underflow.
        lv_roller_set_selected(ui_Roller1, lastPos, LV_ANIM_OFF);
      }
      lv_anim_enable_t anim = (curPage != lastPage) ? LV_ANIM_OFF : LV_ANIM_ON;
      lv_roller_set_selected(ui_Roller1, targetPos, anim);
      lastGif = curGif;
      lastPage = curPage;
    }
  } else if (curPage == 1 && (curPage != lastPage || curBrightness != lastBrightness)) {
    char temp[16] = "";
    lv_arc_set_value(ui_Arc1, curBrightness);
    snprintf(temp, sizeof(temp), "%d%%", curBrightness);
    lv_label_set_text(ui_Label1, temp);
    lastBrightness = curBrightness;
    lastPage = curPage;
  }
}

void ClockApp::flushDisplay(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p)
{
  uint32_t w = (area->x2 - area->x1 + 1);
  uint32_t h = (area->y2 - area->y1 + 1);

#if (LV_COLOR_16_SWAP != 0)
  _gfx->draw16bitBeRGBBitmap(area->x1, area->y1, (uint16_t *)&color_p->full, w, h);
#else
  _gfx->draw16bitRGBBitmap(area->x1, area->y1, (uint16_t *)&color_p->full, w, h);
#endif

  lv_disp_flush_ready(disp);
}

void ClockApp::setTftRotation(uint8_t rotation)
{
  if (rotation <= 3) {
    __atomic_store_n(&_tftRotation, rotation, __ATOMIC_RELEASE);
    __atomic_store_n(&_rotationDirty, true, __ATOMIC_RELEASE);
  }
}

void ClockApp::refreshMenuLabels()
{
  __atomic_store_n(&_rollerOptionsDirty, true, __ATOMIC_RELEASE);
}

void ClockApp::refreshDaysUntilShowing()
{
  TimeSnapshot snap = _dateTime.snapshot();
  Countdowns::Date today = {snap.year, snap.month, snap.day};
  Countdowns::Event events[Countdowns::MAX_EVENTS];
  size_t count = WifiConfig::loadCountdowns(events, Countdowns::MAX_EVENTS, today.year);
  __atomic_store_n(&_daysUntilShowing, Countdowns::anyShowing(events, count, today), __ATOMIC_RELEASE);
}

void ClockApp::runDailyCheck()
{
  TimeSnapshot snap = _dateTime.snapshot();
  Countdowns::Date today = {snap.year, snap.month, snap.day};
  if (!Countdowns::isKnownDate(today)) {
    return;
  }
  const int32_t day = Countdowns::dayNumber(today);
  if (day == _lastDailyCheckDay) {
    return;
  }
  _lastDailyCheckDay = day;

  Countdowns::Event events[Countdowns::MAX_EVENTS];
  size_t count = WifiConfig::loadCountdowns(events, Countdowns::MAX_EVENTS, today.year);
  // One-time events switch themselves off the day after they happen; the
  // Settings tab shows them unchecked, ready to be given a new date.
  if (Countdowns::deactivatePast(events, count, today)) {
    WifiConfig::saveCountdowns(events, count);
  }
  const bool showing = Countdowns::anyShowing(events, count, today);
  if (__atomic_exchange_n(&_daysUntilShowing, showing, __ATOMIC_ACQ_REL) != showing) {
    refreshMenuLabels();
  }
}

int ClockApp::rollerPositionForFace(int faceIndex) const
{
  for (int i = 0; i < _visibleCount; ++i) {
    if (_visibleFaces[i] == faceIndex) {
      return i;
    }
  }
  return 0;
}

void ClockApp::rebuildVisibleMenu(bool animateOff)
{
  (void)animateOff;
  String messagesName = WifiConfig::loadMessagesMenuName();

  uint32_t mask = WifiConfig::loadEnabledFacesMask();
  String rollerOpts;
  int nextFaces[CLOCKFACE_COUNT] = {0};
  int nextCount = 0;

  // Days Until leaves the menu on days it has nothing to show, but not while
  // it is the face on screen: it says so there until the dial moves away.
  const bool daysUntilShowing = __atomic_load_n(&_daysUntilShowing, __ATOMIC_ACQUIRE);
  const int shownFace = __atomic_load_n(&_gifIndex, __ATOMIC_ACQUIRE);
  auto inMenu = [&](int i) {
    if (!WifiConfig::isFaceEnabled(mask, i, SETTINGS_FACE_INDEX)) {
      return false;
    }
    return i != ClockfaceRegistry::DAYS_UNTIL_INDEX || daysUntilShowing || i == shownFace;
  };

  for (int i = 0; i < CLOCKFACE_COUNT; ++i) {
    if (inMenu(i)) {
      if (nextCount > 0) rollerOpts += "\n";
      const char *label = (i == ClockfaceRegistry::MESSAGES_INDEX)
                          ? messagesName.c_str()
                          : ClockfaceRegistry::defaultLabel(i);
      rollerOpts += label;
      nextFaces[nextCount++] = i;
    }
  }

  if (nextCount == 0) {
    rollerOpts = ClockfaceRegistry::defaultLabel(SETTINGS_FACE_INDEX);
    nextFaces[0] = SETTINGS_FACE_INDEX;
    nextCount = 1;
  }

  portENTER_CRITICAL(&_menuMux);
  for (int i = 0; i < nextCount; ++i) {
    _visibleFaces[i] = nextFaces[i];
  }
  _visibleCount = nextCount;
  int curGif = __atomic_load_n(&_gifIndex, __ATOMIC_ACQUIRE);
  if (!inMenu(curGif)) {
    curGif = _visibleFaces[0];
    __atomic_store_n(&_gifIndex, curGif, __ATOMIC_RELEASE);
  }
  int selectedPos = rollerPositionForFace(curGif);
  portEXIT_CRITICAL(&_menuMux);

  lv_roller_set_options(ui_Roller1, rollerOpts.c_str(), LV_ROLLER_MODE_INFINITE);
  lv_roller_set_selected(ui_Roller1, selectedPos, LV_ANIM_OFF);
}

void ClockApp::setPowerTimeouts(uint16_t dimMinutes, uint16_t offMinutes)
{
  __atomic_store_n(&_dimMinutes, WifiConfig::normalizeTimeoutMinutes(dimMinutes), __ATOMIC_RELEASE);
  __atomic_store_n(&_offMinutes, WifiConfig::normalizeTimeoutMinutes(offMinutes), __ATOMIC_RELEASE);
  __atomic_store_n(&_lastActivityMillis, millis(), __ATOMIC_SEQ_CST);
  if (__atomic_load_n(&_screenSleeping, __ATOMIC_ACQUIRE) ||
      __atomic_load_n(&_screenDimmed, __ATOMIC_ACQUIRE)) {
    __atomic_store_n(&_wakeRequested, true, __ATOMIC_RELEASE);
  }
}

void ClockApp::readTouchpad(lv_indev_drv_t *indev_driver, lv_indev_data_t *data)
{
  int touchX = 0, touchY = 0;

  if (!_touchEnabled) {
    // Startup: the I2C bus isn't up (or is being reset) and the boot screen
    // takes no input.
    data->state = LV_INDEV_STATE_REL;
    return;
  }

  if (read_touch(&touchX, &touchY) != 1) {
    _touchSuppressed = false;
    data->state = LV_INDEV_STATE_REL;
    return;
  }

  // Any touch counts as user activity so the idle dim/off timers restart.
  __atomic_store_n(&_lastActivityMillis, millis(), __ATOMIC_SEQ_CST);

  if (__atomic_load_n(&_screenSleeping, __ATOMIC_SEQ_CST) || _touchSuppressed) {
    // A tap on the dark screen only wakes it; swallow the press until the
    // finger lifts so it can't trigger whatever widget is under it.
    __atomic_store_n(&_wakeRequested, true, __ATOMIC_RELEASE);
    _touchSuppressed = true;
    data->state = LV_INDEV_STATE_REL;
    return;
  }

  touchX = constrain(touchX, 0, static_cast<int>(TFT_WIDTH - 1));
  touchY = constrain(touchY, 0, static_cast<int>(TFT_HEIGHT - 1));

  data->state = LV_INDEV_STATE_PR;
  switch (__atomic_load_n(&_tftRotation, __ATOMIC_ACQUIRE)) {
    case 0:
      data->point.x = (uint16_t)touchX;
      data->point.y = (uint16_t)touchY;
      break;
    case 1:
      data->point.x = (uint16_t)touchY;
      data->point.y = (uint16_t)((TFT_HEIGHT - 1) - touchX);
      break;
    case 2:
      data->point.x = (uint16_t)((TFT_WIDTH - 1) - touchX);
      data->point.y = (uint16_t)((TFT_HEIGHT - 1) - touchY);
      break;
    case 3:
    default:
      data->point.x = (uint16_t)((TFT_WIDTH - 1) - touchY);
      data->point.y = (uint16_t)touchX;
      break;
  }

  if (__atomic_load_n(&_screenDimmed, __ATOMIC_SEQ_CST)) {
    __atomic_store_n(&_wakeRequested, true, __ATOMIC_RELEASE);
  }
}

