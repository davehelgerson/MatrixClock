# Architecture

MatrixClock is an ESP32-S3 PlatformIO firmware (`src_dir = Clock` in `platformio.ini`, environment `matouch_esp32s3`) driving a 64x64 HUB75 RGB LED matrix and a 240x240 round SPI TFT with capacitive touch and a rotary encoder.

## Module Layout

- `Clock/Clock.ino`: Calls `clockApp.begin()` and deletes the Arduino `loop()` task.
- `Clock/src/app/`: `ClockApp` (FreeRTOS tasks, encoder polling, idle dim/sleep, LVGL glue) and `BootScreen`.
- `Clock/src/clockfaces/`: `IClockface` implementations (`20` total in `ClockfaceRegistry`, including `WifiClockface` for Settings) and shared drawing helpers (`ClockfaceCommon`).
- `Clock/src/core/`: `ClockfaceRegistry`, `CWDateTime` (NTP + PCF8563 RTC), `WifiConfig` (NVS persistence), `WifiRadio` (WiFi arbitration), `Countdowns`, `Diagnostics` (RTC-memory heartbeat + NVS crash forensics), `EventBus`, `Locator`, and sprite/game primitives.
- `Clock/src/hardware/`: `pin_config.h`, `I2CBus` (mutex + bus recovery), and `touch` (`CST816S`).
- `Clock/src/fonts/`, `Clock/src/sprites/`, `Clock/src/assets/`: Bitmap fonts and pixel-art assets.
- `lib/ui/`: SquareLine Studio LVGL UI for the 240x240 round TFT (`ui_img` / `ui_*` screens).
- `lib/lvgl/`, `lib/GFX_Library_for_Arduino/`: Vendored third-party display/UI libraries.

## Concurrency & Hardware Ownership

`ClockApp::begin()` creates three FreeRTOS tasks and an `esp_timer` encoder poller (`pollEncoder()`):

| Task | Core | Stack | Priority | Owns / Responsibilities |
| --- | --- | --- | --- | --- |
| `Task_TFT` | 0 | 10240 | 2 | SPI `GC9A01` (`_gfx`), LVGL `lv_timer_handler()`, `BootScreen`, `CST816S` touch reads, menu roller updates |
| `Task_Control` | 0 | 4096 | 1 | Encoder delta processing (`_encoderMux`), dial push-button debounce (`handleButton`), idle dim/sleep state, wake requests |
| `Task_Time` | 1 | 20480 | 1 | HUB75 I2S DMA (`_dmaDisplay`), `CWDateTime`, active `IClockface` (`setup`/`update`/`teardown`), daily check |

### Cross-Task Rules

- **Display isolation:** Only `Task_TFT` touches `_gfx` / LVGL; only `Task_Time` touches `_dmaDisplay`. Cross-task updates (brightness, TFT power, rotation, roller rebuilds) pass through `volatile` flags/values on `ClockApp`.
- **Shared I2C (`Wire`):** `CST816S` touch (Core 0) and `PCF8563` RTC (Core 1) share `Wire` on `TOUCH_SDA` (38) / `TOUCH_SCL` (39). Always hold `I2CBus::Guard` and check `I2CBus::ready()` before using `Wire`. Never call `Wire.begin()` outside `I2CBus::start()` (default pins 8/9 collide with matrix `CLK_PIN`/`LAT_PIN`).
- **WiFi arbitration:** `WifiRadio::Guard` serializes WiFi mode changes between `WifiClockface` (SoftAP + captive portal on `Task_Time`) and background tasks (such as `JokeClockface` fetching on Core 0). Background tasks must check `WifiRadio::settingsActive()` under `WifiRadio::Guard` and compare `WifiRadio::settingsGeneration()` before/after work.

## Clockface Lifecycle & Persistence

- `ClockfaceRegistry::FaceIndex` (`Clock/src/core/ClockfaceRegistry.h`) is the single source of truth for face indices, `COUNT`, `SELECTABLE_COUNT`, `SETTINGS_INDEX`, and `defaultLabel()`.
- `ClockApp::initClockfaces()` instantiates each `IClockface` into `_clockfaces[FACE_*]`.
- Switching faces calls `teardown()` on the previous face and `setup(& _dateTime)` on the new face, then `update()` every frame on `Task_Time`.
- `WifiConfig` stores settings in ESP32 NVS (`Preferences`), including WiFi credentials, TFT & LED matrix rotation, HUB75 matrix timing/drive/depth, dim/off timeouts, timezone/DST, custom messages, Magic 8 Ball answers & hold duration, `Days Until` events, enabled-faces bitmask (`uint32_t`, max 32 faces), selected face, and demo-mode flags.
