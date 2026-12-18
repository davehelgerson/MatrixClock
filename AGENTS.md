# AGENTS.md

Lean operational guide for AI coding agents working in MatrixClock. See [ARCHITECTURE.md](ARCHITECTURE.md) for task/hardware ownership and [README.md](README.md) for user-facing features.

## Build & Verify

- Build firmware: `pio run` (target environment: `matouch_esp32s3` in `platformio.ini`).
- Flash / monitor (only when hardware is attached and requested): `pio run -t upload`, `pio device monitor`.
- There is no host unit-test suite; verify every C/C++ change with `pio run`.

## Guardrails

- **Never touch vendored libraries** in `lib/lvgl/` or `lib/GFX_Library_for_Arduino/`.
- **Respect task ownership:**
  - Never call LVGL or `_gfx` from `Task_Time` (Core 1) or background tasks; signal `Task_TFT` via `ClockApp` state flags.
  - Never draw to `_dmaDisplay` from `Task_TFT` or `Task_Control`.
- **I2C safety:** Wrap any `Wire` access in `I2CBus::Guard` and bail out if `!I2CBus::ready()`. Do not call `Wire.begin()` directly (pins 8/9 are matrix `CLK_PIN`/`LAT_PIN`).
- **WiFi safety:** Wrap any `WiFi.mode` / `softAP` / `begin` / `disconnect` in `WifiRadio::Guard`. Background WiFi tasks must yield when `WifiRadio::settingsActive()` is true.
- **Avoid blocking `Task_TFT` or `Task_Time`:** Long network calls or busy-waits belong in a dedicated background task (see `JokeClockface`), not inside `IClockface::update()` or LVGL callbacks (prevents watchdog resets and UI freezes).
- **Stack, overflow & bounds safety:**
  - Keep large arrays, sprites, and buffers as class members or allocated once in `setup()`, not on the stack inside `IClockface::update()` or LVGL callbacks (`Task_Time` has 20 KB, `Task_TFT` 10 KB, `Task_Control` 4 KB, monitored via `Diagnostics::watchTask()` in `/diag`).
  - Keep matrix coordinates within `0..63`, `ClockfaceRegistry::COUNT <= 32` (`uint32_t` bitmask), and user/NVS strings bounded (use `WifiConfig::toDisplayAscii(src, maxLen)` and bounded copies).
  - Use unsigned subtraction (`millis() - last >= interval`) for timers so 49-day `millis()` wraparound is safe.
- **NVS & migrations:** Preserve `ClockfaceRegistry::SCHEMA_V1_SETTINGS_INDEX` and `WifiConfig::migrateFaceIndicesIfNeeded()` when adding faces so existing NVS preferences migrate cleanly.

## Recipe: Adding a New Clockface

1. Create `Clock/src/clockfaces/<Name>Clockface.h` and `.cpp` implementing `IClockface` (`setup`, `update`, `teardown`).
2. Add a `FACE_<NAME>` entry in `Clock/src/core/ClockfaceRegistry.h` **before `FACE_SETTINGS`** (keep `FACE_SETTINGS` last so `SELECTABLE_COUNT` and `SETTINGS_INDEX` remain accurate; total `COUNT <= 32`), and add its label to `defaultLabel()`. Both the round dial roller (`ClockApp::rebuildVisibleMenu()`) and the Settings **Faces** tab read from `ClockfaceRegistry` automatically—no `lib/ui` edits are needed (if a face has dynamic visibility or custom naming like `FACE_DAYS_UNTIL` or `FACE_MESSAGES`, keep `ClockApp::rebuildVisibleMenu()` and `WifiClockface` in sync).
3. Instantiate it in `ClockApp::initClockfaces()` (`Clock/src/app/ClockApp.cpp`).
4. If face indices shift, update `WifiConfig::migrateFaceIndicesIfNeeded()` (`Clock/src/core/WifiConfig.cpp`) so saved selected/enabled face masks stay valid.
5. **Demo Mode (optional):** If the face supports Demo Mode (like `Aquarium`, `Haunted House`, `Christmas`, `Snoopy`, and `Dandy's World`), add a `WifiConfig::loadDemo*()` getter, extend `WifiConfig::saveDemoModes()`, and wire the toggle into `WifiClockface` (HTML checkbox + save handler).
6. Run `pio run` to verify compilation.
