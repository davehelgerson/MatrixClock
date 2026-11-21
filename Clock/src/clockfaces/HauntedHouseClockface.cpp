#include "HauntedHouseClockface.h"
#include <math.h>
#include <new>
#include <string.h>

namespace {
const float PI_F = 3.14159265f;

// Compile-time RGB888 -> RGB565 helper
constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b)
{
  return static_cast<uint16_t>(((r & 0xF8U) << 8) | ((g & 0xFCU) << 3) | (b >> 3));
}

// Blend fg over bg by alpha (0 = bg, 255 = fg) in RGB565 space
uint16_t blend565(uint16_t bg, uint16_t fg, uint8_t alpha)
{
  if (alpha == 0) return bg;
  if (alpha == 255) return fg;
  uint32_t inv = 255U - alpha;
  uint32_t br = (bg >> 11) & 0x1FU;
  uint32_t bgG = (bg >> 5) & 0x3FU;
  uint32_t bb = bg & 0x1FU;
  uint32_t fr = (fg >> 11) & 0x1FU;
  uint32_t fgG = (fg >> 5) & 0x3FU;
  uint32_t fb = fg & 0x1FU;

  uint32_t r = (br * inv + fr * alpha + 127U) / 255U;
  uint32_t g = (bgG * inv + fgG * alpha + 127U) / 255U;
  uint32_t b = (bb * inv + fb * alpha + 127U) / 255U;
  return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}

// Palette (carefully dimmed backgrounds so foreground silhouettes pop on HUB75 LEDs)
const uint16_t COLOR_BLACK         = 0x0000;
const uint16_t COLOR_MOON_BRIGHT   = rgb565(255, 250, 215);
const uint16_t COLOR_MOON_BODY     = rgb565(235, 224, 175);
const uint16_t COLOR_MOON_CRATER   = rgb565(188, 176, 130);
const uint16_t COLOR_MOON_HALO     = rgb565(34, 28, 52);
const uint16_t COLOR_CLOUD         = rgb565(28, 22, 46);
const uint16_t COLOR_CLOUD_LIT     = rgb565(92, 86, 108);
const uint16_t COLOR_STAR_DIM      = rgb565(56, 62, 88);
const uint16_t COLOR_STAR_BRIGHT   = rgb565(170, 180, 212);
const uint16_t COLOR_LIGHTNING     = rgb565(210, 232, 255);
const uint16_t COLOR_LIGHTNING_SKY = rgb565(95, 110, 155);
const uint16_t COLOR_BAT           = rgb565(8, 6, 14);
const uint16_t COLOR_BAT_EYE       = rgb565(200, 40, 40);

// Haunted house palette
const uint16_t COLOR_WALL_BASE     = rgb565(36, 32, 58);
const uint16_t COLOR_WALL_PLANK    = rgb565(24, 20, 42);
const uint16_t COLOR_WALL_SHADOW   = rgb565(18, 14, 32);
const uint16_t COLOR_WALL_TRIM     = rgb565(54, 48, 82);
const uint16_t COLOR_WALL_MOONRIM  = rgb565(78, 76, 108);
const uint16_t COLOR_ROOF_DARK     = rgb565(20, 16, 34);
const uint16_t COLOR_ROOF_SHINGLE  = rgb565(30, 24, 48);
const uint16_t COLOR_ROOF_MOONRIM  = rgb565(92, 92, 126);
const uint16_t COLOR_CHIMNEY       = rgb565(48, 38, 56);
const uint16_t COLOR_CHIMNEY_DARK  = rgb565(28, 22, 36);
const uint16_t COLOR_SMOKE         = rgb565(68, 66, 84);
const uint16_t COLOR_DOOR_WOOD     = rgb565(56, 32, 22);
const uint16_t COLOR_DOOR_DARK     = rgb565(28, 16, 12);
const uint16_t COLOR_DOOR_KNOB     = rgb565(225, 175, 52);
const uint16_t COLOR_DOOR_GLOW_OUT = rgb565(215, 118, 24);
const uint16_t COLOR_DOOR_GLOW_IN  = rgb565(255, 185, 65);
const uint16_t COLOR_PORCH_STEP    = rgb565(78, 74, 94);

// Window lighting palette
const uint16_t COLOR_WIN_FRAME     = rgb565(14, 12, 22);
const uint16_t COLOR_WIN_SHUTTER   = rgb565(22, 18, 34);
const uint16_t COLOR_WIN_DARK      = rgb565(10, 8, 18);
const uint16_t COLOR_WIN_WARM_LOW  = rgb565(210, 96, 12);
const uint16_t COLOR_WIN_WARM_MID  = rgb565(255, 150, 24);
const uint16_t COLOR_WIN_WARM_HI   = rgb565(255, 206, 80);
const uint16_t COLOR_WIN_GREEN_LO  = rgb565(24, 155, 62);
const uint16_t COLOR_WIN_GREEN_HI  = rgb565(88, 245, 118);
const uint16_t COLOR_PEEK_EYE      = rgb565(255, 224, 48);

// Graveyard, fence, ground & mist palette
const uint16_t COLOR_FENCE_IRON    = rgb565(42, 42, 56);
const uint16_t COLOR_FENCE_TIP     = rgb565(74, 76, 98);
const uint16_t COLOR_STONE_BODY    = rgb565(118, 126, 144);
const uint16_t COLOR_STONE_LIGHT   = rgb565(176, 186, 206);
const uint16_t COLOR_STONE_DARK    = rgb565(74, 80, 96);
const uint16_t COLOR_STONE_ETCH    = rgb565(48, 52, 66);
const uint16_t COLOR_STONE_MOSS    = rgb565(36, 74, 42);
const uint16_t COLOR_GRASS_TOP     = rgb565(28, 56, 30);
const uint16_t COLOR_GRASS_DARK    = rgb565(18, 36, 20);
const uint16_t COLOR_SOIL_BASE     = rgb565(18, 14, 22);
const uint16_t COLOR_SOIL_LIGHT    = rgb565(28, 22, 32);
const uint16_t COLOR_SOIL_DARK     = rgb565(10, 8, 14);
const uint16_t COLOR_PATH_STONE    = rgb565(54, 50, 64);
const uint16_t COLOR_MIST          = rgb565(120, 142, 168);

// Skeleton & ghost palette
const uint16_t COLOR_BONE_WHITE    = rgb565(248, 248, 240);
const uint16_t COLOR_BONE_SHADE    = rgb565(172, 174, 184);
const uint16_t COLOR_GHOST_GLOW    = rgb565(175, 245, 255);
const uint16_t COLOR_GHOST_CORE    = rgb565(235, 255, 255);

// Time overlay palette
const uint16_t COLOR_TIME_BG       = 0x0000;
const uint16_t COLOR_TIME_FG       = 0xFFFF;
const uint16_t COLOR_TIME_AMPM     = 0xFFFF;

// Compact 3x5 digits (matches ClockfaceCommon / AquariumClockface)
const uint8_t DIGITS_3X5[10][5] = {
  { 0x7, 0x5, 0x5, 0x5, 0x7 },
  { 0x2, 0x6, 0x2, 0x2, 0x7 },
  { 0x7, 0x1, 0x7, 0x4, 0x7 },
  { 0x7, 0x1, 0x7, 0x1, 0x7 },
  { 0x5, 0x5, 0x7, 0x1, 0x1 },
  { 0x7, 0x4, 0x7, 0x1, 0x7 },
  { 0x7, 0x4, 0x7, 0x5, 0x7 },
  { 0x7, 0x1, 0x1, 0x1, 0x1 },
  { 0x7, 0x5, 0x7, 0x5, 0x7 },
  { 0x7, 0x5, 0x7, 0x1, 0x7 }
};

// Key scene landmarks (zoomed in ~10-15% with ground lowered 5px)
const int16_t MOON_X     = 52;
const int16_t MOON_Y     = 11;
const int16_t DOOR_CX    = 23;
const int16_t GRAVE1_CX  = 44;
const int16_t GRAVE2_CX  = 57;
const int16_t CHIMNEY_X  = 31;
const int16_t CHIMNEY_Y  = 9;

float randFloat(float lo, float hi)
{
  float u = static_cast<float>(random(0, 10001)) / 10000.0f;
  return lo + u * (hi - lo);
}

uint16_t skyGradientColor(int16_t y)
{
  // Very dim deep midnight-indigo to twilight-violet gradient
  if (y < 0) y = 0;
  if (y > 54) y = 54;
  uint8_t r = static_cast<uint8_t>(4 + (14 * y) / 54);
  uint8_t g = static_cast<uint8_t>(2 + (8 * y) / 54);
  uint8_t b = static_cast<uint8_t>(18 + (22 * y) / 54);
  return rgb565(r, g, b);
}
}  // namespace

HauntedHouseClockface::HauntedHouseClockface(Adafruit_GFX *display)
  : _display(display)
{
}

void HauntedHouseClockface::setup(CWDateTime *dateTime)
{
  _dateTime = dateTime;
  randomSeed(esp_random());

  if (!_fb) {
    _fb = new (std::nothrow) uint16_t[MATRIX_SIZE * MATRIX_SIZE];
  }
  if (!_prevFb) {
    _prevFb = new (std::nothrow) uint16_t[MATRIX_SIZE * MATRIX_SIZE];
  }
  if (_fb) {
    memset(_fb, 0, MATRIX_SIZE * MATRIX_SIZE * sizeof(uint16_t));
  }
  if (_prevFb) {
    memset(_prevFb, 0, MATRIX_SIZE * MATRIX_SIZE * sizeof(uint16_t));
  }

  _lastFrameMillis = 0;
  _animTime = 0.0f;
  _smokeSpawnTimer = 0.4f;
  _batCooldown = randFloat(7.0f, 13.0f);
  _lightningCooldown = randFloat(16.0f, 28.0f);
  _ghostCooldown = randFloat(22.0f, 38.0f);
  _skeletonCooldown = 3.0f; // First walk starts promptly so the user sees it right away
  _doorOpenAmount = 0.0f;
  _lastMinute = -1;
  _lastHour = -1;
  _forceFullFlush = true;

  initScene();

  if (_display) {
    _display->fillRect(0, 0, MATRIX_SIZE, MATRIX_SIZE, COLOR_BLACK);
  }
  update();
}

void HauntedHouseClockface::teardown()
{
  delete[] _fb;
  _fb = nullptr;
  delete[] _prevFb;
  _prevFb = nullptr;
  if (_display) {
    _display->fillRect(0, 0, MATRIX_SIZE, MATRIX_SIZE, COLOR_BLACK);
  }
}

inline void HauntedHouseClockface::setFbPixel(int16_t x, int16_t y, uint16_t color)
{
  if (x >= 0 && x < MATRIX_SIZE && y >= 0 && y < MATRIX_SIZE) {
    _fb[y * MATRIX_SIZE + x] = color;
  }
}

inline void HauntedHouseClockface::blendFbPixel(int16_t x, int16_t y, uint16_t color, uint8_t alpha)
{
  if (x >= 0 && x < MATRIX_SIZE && y >= 0 && y < MATRIX_SIZE) {
    int idx = y * MATRIX_SIZE + x;
    _fb[idx] = blend565(_fb[idx], color, alpha);
  }
}

void HauntedHouseClockface::initScene()
{
  // Ground contour lowered 5px: house at y=53 (leaving ~2px of dirt above the clock pill),
  // sloping gently into the graveyard at y=54..55
  for (int x = 0; x < MATRIX_SIZE; ++x) {
    if (x <= 36) {
      _groundTop[x] = 53;
    } else if (x <= 38) {
      _groundTop[x] = 54;
    } else {
      _groundTop[x] = 55;
    }
  }
  // Subtle earthen mounds beneath each of the two gravestones
  _groundTop[43] = 54; _groundTop[44] = 54; _groundTop[45] = 54;
  _groundTop[56] = 54; _groundTop[57] = 54; _groundTop[58] = 54;

  // Deterministic open-sky star positions (clear of moon & taller zoomed-in roof)
  const int8_t starX[STAR_COUNT] = { 2, 11, 17, 28, 37, 41, 44, 61 };
  const int8_t starY[STAR_COUNT] = { 3,  4,  2,  4,  8,  3, 19,  4 };
  for (uint8_t i = 0; i < STAR_COUNT; ++i) {
    _stars[i].x = starX[i];
    _stars[i].y = starY[i];
    _stars[i].phase = randFloat(0.0f, 2.0f * PI_F);
    _stars[i].speed = randFloat(1.4f, 3.0f);
  }

  // Slowly drifting thin night cloud wisps
  _clouds[0].x = 34.0f;
  _clouds[0].y = 14;
  _clouds[0].speed = 1.15f;
  _clouds[0].width = 15;

  _clouds[1].x = 4.0f;
  _clouds[1].y = 22;
  _clouds[1].speed = 0.75f;
  _clouds[1].width = 12;

  for (uint8_t i = 0; i < SMOKE_COUNT; ++i) {
    _smoke[i].active = false;
  }

  // Initialize the 6 house windows with warm candlelit glow (with 1 randomly dark for mystery)
  uint8_t darkIdx = static_cast<uint8_t>(random(0, WINDOW_COUNT));
  for (uint8_t i = 0; i < WINDOW_COUNT; ++i) {
    _windows[i].mode = (i == darkIdx) ? WIN_DARK : WIN_WARM;
    _windows[i].modeTimer = randFloat(6.0f, 16.0f);
    _windows[i].flickerPhase = randFloat(0.0f, 2.0f * PI_F);
    _windows[i].flickerSpeed = randFloat(4.0f, 7.5f);
  }

  for (uint8_t i = 0; i < BAT_COUNT; ++i) {
    _bats[i].active = false;
  }

  // Low creeping mist wisps over the graveyard on the right
  for (uint8_t i = 0; i < MIST_COUNT; ++i) {
    _mist[i].x = randFloat(38.0f, 62.0f);
    _mist[i].y = static_cast<int8_t>(53 + (i % 3));
    _mist[i].speed = randFloat(1.2f, 2.5f) * ((i & 1) ? 1.0f : -1.0f);
    _mist[i].length = static_cast<uint8_t>(3 + (i % 3));
  }

  _skeleton.phase = SKEL_HIDDEN;
  _skeleton.nextRouteIndex = 0;
  _ghost.active = false;
  _lightning.active = false;
  _lightning.intensity = 0.0f;
}

void HauntedHouseClockface::startSkeletonWalk()
{
  if (_skeleton.phase != SKEL_HIDDEN) return;

  _skeleton.route = static_cast<SkeletonRoute>(_skeleton.nextRouteIndex % 3);
  _skeleton.nextRouteIndex = static_cast<uint8_t>((_skeleton.nextRouteIndex + 1) % 3);
  _skeleton.speed = randFloat(6.8f, 8.2f);
  _skeleton.animPhase = 0.0f;
  _skeleton.hasPaused = false;

  if (_skeleton.route == ROUTE_DOOR_TO_RIGHT) {
    _skeleton.dir = 1;
    _skeleton.x = static_cast<float>(DOOR_CX);
    _skeleton.pauseAtX = randFloat(47.0f, 52.0f);
    _skeleton.phase = SKEL_DOOR_OPEN;
    _skeleton.stateTimer = 0.65f;
  } else if (_skeleton.route == ROUTE_RIGHT_TO_LEFT) {
    _skeleton.dir = -1;
    _skeleton.x = 68.0f;
    _skeleton.pauseAtX = randFloat(48.0f, 53.0f);
    _skeleton.phase = SKEL_WALKING;
    _skeleton.stateTimer = 0.0f;
  } else {
    // ROUTE_RIGHT_TO_DOOR: strolls in through the graveyard and enters the haunted house
    _skeleton.dir = -1;
    _skeleton.x = 68.0f;
    _skeleton.pauseAtX = randFloat(48.0f, 53.0f);
    _skeleton.phase = SKEL_WALKING;
    _skeleton.stateTimer = 0.0f;
  }
}

void HauntedHouseClockface::triggerLightning()
{
  _lightning.active = true;
  _lightning.timer = 0.0f;
  _lightning.intensity = 0.0f;

  // Build a jagged fork bolt in the open sky between house and moon (x = 37..47)
  int16_t bx = static_cast<int16_t>(random(37, 46));
  int16_t by = 0;
  _lightning.boltX[0] = static_cast<int8_t>(bx);
  _lightning.boltY[0] = static_cast<int8_t>(by);
  for (uint8_t i = 1; i <= BOLT_SEGS; ++i) {
    bx += static_cast<int16_t>(random(-3, 4));
    if (bx < 34) bx = 34;
    if (bx > 50) bx = 50;
    by += static_cast<int16_t>(random(5, 8));
    if (by > 48) by = 48;
    _lightning.boltX[i] = static_cast<int8_t>(bx);
    _lightning.boltY[i] = static_cast<int8_t>(by);
  }
}

void HauntedHouseClockface::spawnBats()
{
  int8_t dir = (random(0, 2) == 0) ? 1 : -1;
  uint8_t count = static_cast<uint8_t>(random(1, BAT_COUNT + 1));
  for (uint8_t i = 0; i < count; ++i) {
    _bats[i].active = true;
    _bats[i].dir = dir;
    _bats[i].x = (dir > 0) ? (-4.0f - static_cast<float>(i) * 9.0f)
                           : (68.0f + static_cast<float>(i) * 9.0f);
    _bats[i].baseY = randFloat(6.0f, 18.0f);
    _bats[i].y = _bats[i].baseY;
    _bats[i].vx = static_cast<float>(dir) * randFloat(15.0f, 21.0f);
    _bats[i].phase = randFloat(0.0f, 2.0f * PI_F);
  }
}

void HauntedHouseClockface::spawnGhost()
{
  if (_ghost.active) return;
  _ghost.active = true;
  _ghost.baseX = (random(0, 2) == 0) ? static_cast<float>(GRAVE1_CX)
                                     : static_cast<float>(GRAVE2_CX);
  _ghost.x = _ghost.baseX;
  _ghost.y = 46.0f;
  _ghost.phase = 0.0f;
  _ghost.alpha = 0.0f;
}

void HauntedHouseClockface::updateAtmosphere(float dt, int minute, int hour)
{
  (void)minute;

  // Drifting clouds
  for (uint8_t i = 0; i < CLOUD_COUNT; ++i) {
    _clouds[i].x += _clouds[i].speed * dt;
    if (_clouds[i].x > static_cast<float>(MATRIX_SIZE + 8)) {
      _clouds[i].x = -static_cast<float>(_clouds[i].width) - 6.0f;
    }
  }

  // Rising chimney smoke wisps
  _smokeSpawnTimer -= dt;
  if (_smokeSpawnTimer <= 0.0f) {
    _smokeSpawnTimer = randFloat(0.65f, 1.25f);
    for (uint8_t i = 0; i < SMOKE_COUNT; ++i) {
      if (!_smoke[i].active) {
        _smoke[i].active = true;
        _smoke[i].x = static_cast<float>(CHIMNEY_X) + randFloat(-0.5f, 0.8f);
        _smoke[i].y = static_cast<float>(CHIMNEY_Y);
        _smoke[i].vx = randFloat(1.4f, 2.6f);
        _smoke[i].vy = -randFloat(2.8f, 4.4f);
        _smoke[i].life = 0.0f;
        _smoke[i].maxLife = randFloat(2.4f, 3.6f);
        break;
      }
    }
  }
  for (uint8_t i = 0; i < SMOKE_COUNT; ++i) {
    if (!_smoke[i].active) continue;
    _smoke[i].life += dt;
    if (_smoke[i].life >= _smoke[i].maxLife) {
      _smoke[i].active = false;
      continue;
    }
    _smoke[i].x += _smoke[i].vx * dt;
    _smoke[i].y += _smoke[i].vy * dt;
  }

  // Swooping bats
  bool anyBatActive = false;
  for (uint8_t i = 0; i < BAT_COUNT; ++i) {
    if (!_bats[i].active) continue;
    anyBatActive = true;
    _bats[i].phase += dt * 11.0f;
    _bats[i].x += _bats[i].vx * dt;
    _bats[i].y = _bats[i].baseY + sinf(_bats[i].phase * 0.45f) * 2.5f;
    if ((_bats[i].dir > 0 && _bats[i].x > 70.0f) ||
        (_bats[i].dir < 0 && _bats[i].x < -6.0f)) {
      _bats[i].active = false;
    }
  }
  if (!anyBatActive) {
    _batCooldown -= dt;
    if (_batCooldown <= 0.0f) {
      spawnBats();
      _batCooldown = randFloat(14.0f, 24.0f);
    }
  }

  // Low creeping mist in the graveyard
  for (uint8_t i = 0; i < MIST_COUNT; ++i) {
    _mist[i].x += _mist[i].speed * dt;
    if (_mist[i].x > 65.0f) {
      _mist[i].x = 36.0f;
    } else if (_mist[i].x < 35.0f) {
      _mist[i].x = 64.0f;
    }
  }

  // Hour rollover triggers lightning + rising graveyard ghost
  if (_lastHour == -1) {
    _lastHour = hour;
  } else if (hour != _lastHour) {
    _lastHour = hour;
    triggerLightning();
    spawnGhost();
  }

  // Periodic ghost cameo
  if (!_ghost.active) {
    _ghostCooldown -= dt;
    if (_ghostCooldown <= 0.0f) {
      spawnGhost();
      _ghostCooldown = randFloat(75.0f, 130.0f);
    }
  }
}

void HauntedHouseClockface::updateWindows(float dt)
{
  for (uint8_t i = 0; i < WINDOW_COUNT; ++i) {
    WindowState &w = _windows[i];
    w.flickerPhase += dt * w.flickerSpeed;
    w.modeTimer -= dt;
    if (w.modeTimer <= 0.0f) {
      int r = static_cast<int>(random(0, 100));
      if (r < 62) {
        w.mode = WIN_WARM;
        w.modeTimer = randFloat(9.0f, 22.0f);
      } else if (r < 80) {
        w.mode = WIN_DARK;
        w.modeTimer = randFloat(5.0f, 11.0f);
      } else if (r < 92) {
        w.mode = WIN_GREEN;
        w.modeTimer = randFloat(4.0f, 8.0f);
      } else {
        // Pair of peeking glowing eyes in a dark window (on larger 2nd-floor windows 2 & 3)
        w.mode = (i == 2 || i == 3) ? WIN_EYES : WIN_DARK;
        w.modeTimer = randFloat(3.5f, 6.5f);
      }
    }
  }
}

void HauntedHouseClockface::updateSkeleton(float dt, int minute)
{
  bool minuteChanged = false;
  if (_lastMinute == -1) {
    _lastMinute = minute;
  } else if (minute != _lastMinute) {
    _lastMinute = minute;
    minuteChanged = true;
  }

  if (_skeleton.phase == SKEL_HIDDEN) {
    if (_doorOpenAmount > 0.0f) {
      _doorOpenAmount -= dt * 2.5f;
      if (_doorOpenAmount < 0.0f) _doorOpenAmount = 0.0f;
    }

    _skeletonCooldown -= dt;
    if (minuteChanged || _skeletonCooldown <= 0.0f) {
      startSkeletonWalk();
      _skeletonCooldown = 48.0f;
    }
    return;
  }

  if (_skeleton.phase == SKEL_DOOR_OPEN) {
    _doorOpenAmount += dt * 2.5f;
    if (_doorOpenAmount > 1.0f) _doorOpenAmount = 1.0f;
    _skeleton.stateTimer -= dt;
    if (_skeleton.stateTimer <= 0.0f) {
      if (_skeleton.route == ROUTE_DOOR_TO_RIGHT) {
        _skeleton.phase = SKEL_WALKING;
      } else {
        _skeleton.phase = SKEL_DOOR_CLOSE;
        _skeleton.stateTimer = 0.55f;
      }
    }
  } else if (_skeleton.phase == SKEL_WALKING) {
    _skeleton.x += static_cast<float>(_skeleton.dir) * _skeleton.speed * dt;
    _skeleton.animPhase += dt * 6.5f;

    // Close front door once skeleton has stepped well away from the porch
    if (_skeleton.route == ROUTE_DOOR_TO_RIGHT && _skeleton.x > static_cast<float>(DOOR_CX + 8)) {
      _doorOpenAmount -= dt * 2.2f;
      if (_doorOpenAmount < 0.0f) _doorOpenAmount = 0.0f;
    }

    // Brief spooky pause in the graveyard to look around
    if (!_skeleton.hasPaused) {
      bool reachedPause = (_skeleton.dir > 0 && _skeleton.x >= _skeleton.pauseAtX) ||
                          (_skeleton.dir < 0 && _skeleton.x <= _skeleton.pauseAtX);
      if (reachedPause) {
        _skeleton.hasPaused = true;
        _skeleton.phase = SKEL_PAUSING;
        _skeleton.stateTimer = randFloat(1.0f, 1.7f);
        return;
      }
    }

    // Check route completion
    if (_skeleton.route == ROUTE_DOOR_TO_RIGHT && _skeleton.x > 70.0f) {
      _skeleton.phase = SKEL_HIDDEN;
    } else if (_skeleton.route == ROUTE_RIGHT_TO_LEFT && _skeleton.x < -8.0f) {
      _skeleton.phase = SKEL_HIDDEN;
    } else if (_skeleton.route == ROUTE_RIGHT_TO_DOOR && _skeleton.x <= static_cast<float>(DOOR_CX)) {
      _skeleton.x = static_cast<float>(DOOR_CX);
      _skeleton.phase = SKEL_DOOR_OPEN;
      _skeleton.stateTimer = 0.55f;
    }
  } else if (_skeleton.phase == SKEL_PAUSING) {
    _skeleton.stateTimer -= dt;
    if (_skeleton.stateTimer <= 0.0f) {
      _skeleton.phase = SKEL_WALKING;
    }
  } else if (_skeleton.phase == SKEL_DOOR_CLOSE) {
    _doorOpenAmount -= dt * 2.2f;
    if (_doorOpenAmount < 0.0f) _doorOpenAmount = 0.0f;
    _skeleton.stateTimer -= dt;
    if (_skeleton.stateTimer <= 0.0f) {
      _doorOpenAmount = 0.0f;
      _skeleton.phase = SKEL_HIDDEN;
    }
  }
}

void HauntedHouseClockface::updateGhost(float dt)
{
  if (!_ghost.active) return;

  _ghost.phase += dt;
  _ghost.y -= 4.2f * dt;
  _ghost.x = _ghost.baseX + sinf(_ghost.phase * 2.6f) * 2.2f;

  // Smooth fade-in as it rises from behind the gravestone, fade-out in the upper sky
  if (_ghost.phase < 1.0f) {
    _ghost.alpha = _ghost.phase;
  } else if (_ghost.y < 18.0f) {
    _ghost.alpha = (_ghost.y - 6.0f) / 12.0f;
  } else {
    _ghost.alpha = 1.0f;
  }
  if (_ghost.alpha < 0.0f) _ghost.alpha = 0.0f;
  if (_ghost.alpha > 1.0f) _ghost.alpha = 1.0f;

  if (_ghost.y < 5.0f) {
    _ghost.active = false;
  }
}

void HauntedHouseClockface::updateLightning(float dt)
{
  if (!_lightning.active) {
    _lightningCooldown -= dt;
    if (_lightningCooldown <= 0.0f) {
      triggerLightning();
      _lightningCooldown = randFloat(26.0f, 46.0f);
    }
    return;
  }

  _lightning.timer += dt;
  float t = _lightning.timer;
  // Realistic quick double-flash with soft afterglow fade
  if (t < 0.09f) {
    _lightning.intensity = 0.72f;
  } else if (t < 0.16f) {
    _lightning.intensity = 0.12f;
  } else if (t < 0.28f) {
    _lightning.intensity = 1.0f;
  } else if (t < 0.58f) {
    _lightning.intensity = 1.0f - (t - 0.28f) / 0.30f;
  } else {
    _lightning.active = false;
    _lightning.intensity = 0.0f;
  }
}

void HauntedHouseClockface::renderSkyAndMoon()
{
  uint8_t flashAlpha = static_cast<uint8_t>(_lightning.intensity * 150.0f);

  // Night sky gradient (brightens during lightning flash)
  for (int16_t y = 0; y < MATRIX_SIZE; ++y) {
    uint16_t col = skyGradientColor(y);
    if (flashAlpha > 0 && y < 55) {
      col = blend565(col, COLOR_LIGHTNING_SKY, flashAlpha);
    }
    int row = y * MATRIX_SIZE;
    for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
      _fb[row + x] = col;
    }
  }

  // Twinkling stars
  for (uint8_t i = 0; i < STAR_COUNT; ++i) {
    const Star &s = _stars[i];
    float tw = 0.5f + 0.5f * sinf(_animTime * s.speed + s.phase);
    uint8_t a = static_cast<uint8_t>(tw * 255.0f);
    uint16_t col = blend565(COLOR_STAR_DIM, COLOR_STAR_BRIGHT, a);
    setFbPixel(s.x, s.y, col);
  }

  // Larger full moon (~12px diameter) + soft dim glow halo in the upper-right sky
  for (int16_t dy = -7; dy <= 7; ++dy) {
    for (int16_t dx = -7; dx <= 7; ++dx) {
      int16_t d2 = dx * dx + dy * dy;
      if (d2 <= 30) {
        uint16_t col = (dx <= -1 && dy <= -1) ? COLOR_MOON_BRIGHT : COLOR_MOON_BODY;
        setFbPixel(MOON_X + dx, MOON_Y + dy, col);
      } else if (d2 <= 48) {
        blendFbPixel(MOON_X + dx, MOON_Y + dy, COLOR_MOON_HALO, 135);
      }
    }
  }
  // Subtle lunar craters
  setFbPixel(MOON_X - 3, MOON_Y - 1, COLOR_MOON_CRATER);
  setFbPixel(MOON_X - 2, MOON_Y,     COLOR_MOON_CRATER);
  setFbPixel(MOON_X - 1, MOON_Y,     COLOR_MOON_CRATER);
  setFbPixel(MOON_X + 2, MOON_Y + 1, COLOR_MOON_CRATER);
  setFbPixel(MOON_X + 3, MOON_Y + 2, COLOR_MOON_CRATER);
  setFbPixel(MOON_X + 1, MOON_Y + 3, COLOR_MOON_CRATER);
  setFbPixel(MOON_X - 2, MOON_Y + 3, COLOR_MOON_CRATER);
}

void HauntedHouseClockface::renderLightningBolt()
{
  if (!_lightning.active || _lightning.intensity < 0.35f) return;

  uint8_t coreAlpha = static_cast<uint8_t>(_lightning.intensity * 255.0f);
  for (uint8_t i = 0; i < BOLT_SEGS; ++i) {
    int16_t x0 = _lightning.boltX[i];
    int16_t y0 = _lightning.boltY[i];
    int16_t x1 = _lightning.boltX[i + 1];
    int16_t y1 = _lightning.boltY[i + 1];

    int16_t steps = abs(y1 - y0);
    if (abs(x1 - x0) > steps) steps = abs(x1 - x0);
    if (steps < 1) steps = 1;
    for (int16_t s = 0; s <= steps; ++s) {
      int16_t px = x0 + ((x1 - x0) * s) / steps;
      int16_t py = y0 + ((y1 - y0) * s) / steps;
      blendFbPixel(px, py, COLOR_LIGHTNING, coreAlpha);
      blendFbPixel(px - 1, py, COLOR_LIGHTNING_SKY, static_cast<uint8_t>(coreAlpha / 2));
      blendFbPixel(px + 1, py, COLOR_LIGHTNING_SKY, static_cast<uint8_t>(coreAlpha / 2));
    }
  }
}

void HauntedHouseClockface::renderCloudsAndBats()
{
  // Thin eerie cloud wisps that softly veil the moon as they pass
  for (uint8_t i = 0; i < CLOUD_COUNT; ++i) {
    int16_t cx = static_cast<int16_t>(roundf(_clouds[i].x));
    int16_t cy = _clouds[i].y;
    int16_t w = _clouds[i].width;
    for (int16_t dx = 0; dx < w; ++dx) {
      int16_t px = cx + dx;
      if (px < 0 || px >= MATRIX_SIZE) continue;
      int16_t rows = (dx >= 2 && dx <= w - 3) ? 2 : 1;
      for (int16_t dy = 0; dy < rows; ++dy) {
        int16_t py = cy + dy;
        int16_t mdx = px - MOON_X;
        int16_t mdy = py - MOON_Y;
        bool overMoon = (mdx * mdx + mdy * mdy) <= 32;
        uint16_t col = overMoon ? COLOR_CLOUD_LIT : COLOR_CLOUD;
        blendFbPixel(px, py, col, overMoon ? 165 : 185);
      }
    }
  }

  // Tiny flapping pixel bats silhouetted across the moonlit sky
  for (uint8_t i = 0; i < BAT_COUNT; ++i) {
    if (!_bats[i].active) continue;
    int16_t bx = static_cast<int16_t>(roundf(_bats[i].x));
    int16_t by = static_cast<int16_t>(roundf(_bats[i].y));
    bool wingsUp = sinf(_bats[i].phase) > 0.0f;

    setFbPixel(bx, by, COLOR_BAT);
    setFbPixel(bx + _bats[i].dir, by, COLOR_BAT_EYE);
    if (wingsUp) {
      setFbPixel(bx - 1, by - 1, COLOR_BAT);
      setFbPixel(bx - 2, by - 2, COLOR_BAT);
      setFbPixel(bx + 1, by - 1, COLOR_BAT);
      setFbPixel(bx + 2, by - 2, COLOR_BAT);
    } else {
      setFbPixel(bx - 1, by,     COLOR_BAT);
      setFbPixel(bx - 2, by + 1, COLOR_BAT);
      setFbPixel(bx + 1, by,     COLOR_BAT);
      setFbPixel(bx + 2, by + 1, COLOR_BAT);
    }
  }
}

void HauntedHouseClockface::renderSmoke()
{
  for (uint8_t i = 0; i < SMOKE_COUNT; ++i) {
    if (!_smoke[i].active) continue;
    float frac = _smoke[i].life / _smoke[i].maxLife;
    uint8_t alpha = static_cast<uint8_t>((1.0f - frac) * 150.0f);
    int16_t sx = static_cast<int16_t>(roundf(_smoke[i].x));
    int16_t sy = static_cast<int16_t>(roundf(_smoke[i].y));
    blendFbPixel(sx, sy, COLOR_SMOKE, alpha);
    if (frac > 0.35f) {
      blendFbPixel(sx + 1, sy, COLOR_SMOKE, static_cast<uint8_t>(alpha * 2 / 3));
    }
  }
}

void HauntedHouseClockface::renderFence()
{
  uint16_t ironCol = COLOR_FENCE_IRON;
  uint16_t tipCol = COLOR_FENCE_TIP;
  if (_lightning.intensity > 0.1f) {
    uint8_t fa = static_cast<uint8_t>(_lightning.intensity * 110.0f);
    ironCol = blend565(ironCol, COLOR_LIGHTNING, fa);
    tipCol = blend565(tipCol, COLOR_LIGHTNING, fa);
  }

  // Horizontal wrought-iron rails spanning the graveyard behind the headstones
  for (int16_t x = 35; x < MATRIX_SIZE; ++x) {
    setFbPixel(x, 47, ironCol);
    setFbPixel(x, 52, ironCol);
  }
  // Pointed vertical iron pickets every 4px
  for (int16_t x = 37; x < MATRIX_SIZE; x += 4) {
    setFbPixel(x, 44, tipCol);
    for (int16_t y = 45; y <= _groundTop[x]; ++y) {
      setFbPixel(x, y, ironCol);
    }
  }
}

void HauntedHouseClockface::drawWindow(int16_t x, int16_t y, int16_t w, int16_t h,
                                       bool arched, bool hasCrossMuntin,
                                       const WindowState &ws)
{
  uint16_t paneCol = COLOR_WIN_DARK;
  if (ws.mode == WIN_WARM) {
    float flick = 0.5f + 0.35f * sinf(ws.flickerPhase) + 0.15f * sinf(ws.flickerPhase * 2.3f + 1.1f);
    if (flick < 0.45f) {
      paneCol = blend565(COLOR_WIN_WARM_LOW, COLOR_WIN_WARM_MID, static_cast<uint8_t>(flick / 0.45f * 255.0f));
    } else {
      paneCol = blend565(COLOR_WIN_WARM_MID, COLOR_WIN_WARM_HI, static_cast<uint8_t>((flick - 0.45f) / 0.55f * 255.0f));
    }
  } else if (ws.mode == WIN_GREEN) {
    float pulse = 0.5f + 0.5f * sinf(ws.flickerPhase * 0.8f);
    paneCol = blend565(COLOR_WIN_GREEN_LO, COLOR_WIN_GREEN_HI, static_cast<uint8_t>(pulse * 255.0f));
  }

  int16_t midX = x + w / 2;
  int16_t midY = y + h / 2;
  for (int16_t py = y; py < y + h; ++py) {
    for (int16_t px = x; px < x + w; ++px) {
      if (arched && py == y && (px == x || px == x + w - 1)) {
        setFbPixel(px, py, COLOR_WIN_FRAME);
        continue;
      }
      if (hasCrossMuntin && (px == midX || py == midY)) {
        setFbPixel(px, py, COLOR_WIN_FRAME);
      } else if (!hasCrossMuntin && h >= 5 && py == midY) {
        setFbPixel(px, py, COLOR_WIN_FRAME);
      } else {
        uint16_t col = paneCol;
        if (ws.mode == WIN_WARM && py >= y + h - 2) {
          col = blend565(paneCol, COLOR_WIN_WARM_HI, 70);
        }
        setFbPixel(px, py, col);
      }
    }
  }

  // Peeking blinking eyes inside a dark window
  if (ws.mode == WIN_EYES && w >= 5 && h >= 5) {
    bool blink = (fmodf(_animTime + ws.flickerPhase, 3.2f) > 3.0f);
    if (!blink) {
      setFbPixel(x + 1, y + h - 2, COLOR_PEEK_EYE);
      setFbPixel(x + 3, y + h - 2, COLOR_PEEK_EYE);
    }
  }

  // Dark stone/wood sill beneath window
  for (int16_t px = x - 1; px <= x + w; ++px) {
    setFbPixel(px, y + h, COLOR_WIN_FRAME);
  }
}

void HauntedHouseClockface::renderHouse()
{
  uint8_t flashA = static_cast<uint8_t>(_lightning.intensity * 100.0f);
  uint16_t wallBase    = blend565(COLOR_WALL_BASE,    COLOR_LIGHTNING, flashA / 2);
  uint16_t wallPlank   = blend565(COLOR_WALL_PLANK,   COLOR_LIGHTNING, flashA / 3);
  uint16_t wallTrim    = blend565(COLOR_WALL_TRIM,    COLOR_LIGHTNING, flashA / 2);
  uint16_t wallMoon    = blend565(COLOR_WALL_MOONRIM, COLOR_LIGHTNING, flashA);
  uint16_t roofDark    = blend565(COLOR_ROOF_DARK,    COLOR_LIGHTNING, flashA / 3);
  uint16_t roofShingle = blend565(COLOR_ROOF_SHINGLE, COLOR_LIGHTNING, flashA / 2);
  uint16_t roofMoon    = blend565(COLOR_ROOF_MOONRIM, COLOR_LIGHTNING, flashA);

  // 1. Crooked Chimney (behind main gable roof, right side x=29..34, y=10..21)
  for (int16_t x = 29; x <= 34; ++x) {
    setFbPixel(x, 10, COLOR_CHIMNEY);
    setFbPixel(x, 11, COLOR_CHIMNEY_DARK);
  }
  for (int16_t y = 12; y <= 21; ++y) {
    int16_t lean = (y <= 15) ? 1 : 0; // Crooked gothic lean
    for (int16_t x = 29 + lean; x <= 32 + lean; ++x) {
      uint16_t col = ((x + y) & 1) ? COLOR_CHIMNEY : COLOR_CHIMNEY_DARK;
      if (x == 32 + lean) col = blend565(col, roofMoon, 95);
      setFbPixel(x, y, col);
    }
  }

  // 2. Main House Walls (x=11..35, y=24..52 — zoomed ~12% wider & taller)
  for (int16_t y = 24; y <= 52; ++y) {
    bool isPlankLine = ((y - 24) % 3 == 0);
    for (int16_t x = 11; x <= 35; ++x) {
      uint16_t col = isPlankLine ? wallPlank : wallBase;
      if (x == 11) col = wallTrim;
      else if (x == 35) col = wallMoon; // Moonlit right wall edge
      else if (x == 12) col = COLOR_WALL_SHADOW;
      setFbPixel(x, y, col);
    }
  }

  // 3. Steep Gabled Roof (peak at x=23, y=10; eaves at x=9..37, y=23)
  for (int16_t y = 10; y <= 23; ++y) {
    int16_t dy = y - 10;
    int16_t halfW = (dy * 14) / 13;
    int16_t leftX = 23 - halfW;
    int16_t rightX = 23 + halfW;
    int16_t innerHalf = (dy > 2) ? ((dy - 2) * 11) / 11 : -1;

    for (int16_t x = leftX; x <= rightX; ++x) {
      if (innerHalf >= 0 && x >= 23 - innerHalf && x <= 23 + innerHalf) {
        setFbPixel(x, y, ((y % 3) == 0) ? wallPlank : wallBase);
      } else if (x == rightX) {
        setFbPixel(x, y, roofMoon);
      } else if (x == leftX || x == rightX - 1) {
        setFbPixel(x, y, roofShingle);
      } else {
        setFbPixel(x, y, ((x + y) & 1) ? roofDark : roofShingle);
      }
    }
  }
  // Roof peak finial
  setFbPixel(23, 7, wallMoon);
  setFbPixel(23, 8, roofMoon);
  setFbPixel(23, 9, roofMoon);

  // 4. Left Witch-Hat Turret / Spire (x=2..10, wall y=21..52, spire y=8..20)
  for (int16_t y = 21; y <= 52; ++y) {
    bool isPlankLine = ((y - 21) % 3 == 0);
    for (int16_t x = 2; x <= 10; ++x) {
      uint16_t col = isPlankLine ? wallPlank : wallBase;
      if (x == 2) col = wallTrim;
      else if (x == 10) col = COLOR_WALL_SHADOW; // Shadow crease joining main house
      setFbPixel(x, y, col);
    }
  }
  // Turret finial / lightning rod
  setFbPixel(6, 5, wallMoon);
  setFbPixel(6, 6, roofMoon);
  setFbPixel(6, 7, roofMoon);
  // Conical spire roof
  for (int16_t y = 8; y <= 20; ++y) {
    int16_t dy = y - 8;
    int16_t halfW = (dy * 5) / 11;
    if (y >= 19) halfW = 5; // Eaves flare (x=1..11)
    int16_t lx = 6 - halfW;
    int16_t rx = 6 + halfW;
    for (int16_t x = lx; x <= rx; ++x) {
      uint16_t col = ((x + y) & 1) ? roofDark : roofShingle;
      if (x == rx) col = roofMoon;
      setFbPixel(x, y, col);
    }
  }

  // 5. Six Detailed Haunted Windows (with shutters on the 2nd floor)
  // Window 0: Turret Gothic arched 5x7 window (x=4..8, y=24..30)
  drawWindow(4, 24, 5, 7, true, true, _windows[0]);
  // Decorative lower turret narrow slit sill (unlit accent detail)
  for (int16_t y = 41; y <= 45; ++y) {
    setFbPixel(5, y, COLOR_WIN_FRAME);
    setFbPixel(6, y, COLOR_WIN_DARK);
    setFbPixel(7, y, COLOR_WIN_FRAME);
  }
  // Window 1: Attic gable arched 5x6 window (x=21..25, y=16..21)
  drawWindow(21, 16, 5, 6, true, true, _windows[1]);
  // Window 2: 2nd floor left 5x6 paned window (x=13..17, y=26..31) + shutters
  for (int16_t y = 26; y <= 31; ++y) {
    setFbPixel(12, y, COLOR_WIN_SHUTTER);
    setFbPixel(18, y, COLOR_WIN_SHUTTER);
  }
  drawWindow(13, 26, 5, 6, false, true, _windows[2]);
  // Window 3: 2nd floor right 5x6 paned window (x=29..33, y=26..31) + shutters
  for (int16_t y = 26; y <= 31; ++y) {
    setFbPixel(28, y, COLOR_WIN_SHUTTER);
    setFbPixel(34, y, COLOR_WIN_SHUTTER);
  }
  drawWindow(29, 26, 5, 6, false, true, _windows[3]);
  // Window 4: 1st floor left 4x6 window (x=13..16, y=41..46)
  drawWindow(13, 41, 4, 6, false, false, _windows[4]);
  // Window 5: 1st floor right 4x6 window (x=30..33, y=41..46)
  drawWindow(30, 41, 4, 6, false, false, _windows[5]);

  // 6. Front Porch, Pediment, Pillars & Creaking Arched Front Door (centered at x=23)
  // Small gabled porch overhang
  for (int16_t x = 21; x <= 25; ++x) setFbPixel(x, 36, roofMoon);
  for (int16_t x = 18; x <= 28; ++x) {
    setFbPixel(x, 37, roofMoon);
    setFbPixel(x, 38, roofDark);
  }
  // Porch columns
  for (int16_t y = 39; y <= 52; ++y) {
    setFbPixel(19, y, wallTrim);
    setFbPixel(27, y, wallMoon);
  }
  // Arched Front Door (x=20..26, y=40..52)
  bool doorAjar = (_doorOpenAmount > 0.25f);
  for (int16_t y = 40; y <= 52; ++y) {
    for (int16_t x = 20; x <= 26; ++x) {
      if (y == 40 && (x == 20 || x == 21 || x == 25 || x == 26)) {
        setFbPixel(x, y, COLOR_WIN_FRAME);
        continue;
      }
      if (y == 41 && (x == 20 || x == 26)) {
        setFbPixel(x, y, COLOR_WIN_FRAME);
        continue;
      }
      if (doorAjar) {
        bool center = (x >= 22 && x <= 25 && y >= 42 && y <= 51);
        setFbPixel(x, y, center ? COLOR_DOOR_GLOW_IN : COLOR_DOOR_GLOW_OUT);
      } else {
        uint16_t col = ((x == 20 || x == 23 || x == 26) ? COLOR_DOOR_DARK : COLOR_DOOR_WOOD);
        if (y == 45 && x > 20 && x < 26) col = COLOR_DOOR_DARK; // Cross brace detail
        setFbPixel(x, y, col);
      }
    }
  }
  if (!doorAjar) {
    setFbPixel(25, 47, COLOR_DOOR_KNOB);
  } else {
    // Swung-open wooden door leaf along left jamb
    for (int16_t y = 41; y <= 52; ++y) {
      setFbPixel(20, y, COLOR_DOOR_WOOD);
      setFbPixel(21, y, COLOR_DOOR_DARK);
    }
  }
  // Wide stone porch step
  for (int16_t x = 18; x <= 28; ++x) {
    setFbPixel(x, 53, COLOR_PORCH_STEP);
  }
}

void HauntedHouseClockface::renderGravestones()
{
  uint8_t flashA = static_cast<uint8_t>(_lightning.intensity * 90.0f);
  uint16_t stoneBody  = blend565(COLOR_STONE_BODY,  COLOR_LIGHTNING, flashA);
  uint16_t stoneLight = blend565(COLOR_STONE_LIGHT, COLOR_LIGHTNING, flashA);
  uint16_t stoneDark  = blend565(COLOR_STONE_DARK,  COLOR_LIGHTNING, flashA / 2);

  // --- Gravestone 1 (Left: classic rounded-arch tombstone at x=40..48, y=42..54) ---
  // Rounded top arch
  for (int16_t x = 42; x <= 46; ++x) {
    setFbPixel(x, 42, (x == 46) ? stoneLight : ((x == 42) ? stoneDark : stoneBody));
  }
  for (int16_t x = 41; x <= 47; ++x) {
    setFbPixel(x, 43, (x == 47) ? stoneLight : ((x == 41) ? stoneDark : stoneBody));
  }
  // Main stone slab (9px wide x 10px tall)
  for (int16_t y = 44; y <= 53; ++y) {
    for (int16_t x = 40; x <= 48; ++x) {
      uint16_t col = stoneBody;
      if (x == 40) col = stoneDark;
      else if (x == 48) col = stoneLight;
      setFbPixel(x, y, col);
    }
  }
  // Weathered notch + chiseled cross & epitaph lines
  setFbPixel(41, 44, COLOR_STONE_ETCH);
  setFbPixel(44, 45, COLOR_STONE_ETCH);
  setFbPixel(43, 46, COLOR_STONE_ETCH);
  setFbPixel(44, 46, COLOR_STONE_ETCH);
  setFbPixel(45, 46, COLOR_STONE_ETCH);
  setFbPixel(44, 47, COLOR_STONE_ETCH);
  setFbPixel(44, 48, COLOR_STONE_ETCH);
  for (int16_t x = 42; x <= 46; ++x) setFbPixel(x, 50, COLOR_STONE_ETCH);
  for (int16_t x = 43; x <= 45; ++x) setFbPixel(x, 52, COLOR_STONE_ETCH);
  setFbPixel(41, 52, COLOR_STONE_MOSS);
  // Wide mossy base plinth
  for (int16_t x = 39; x <= 49; ++x) {
    setFbPixel(x, 54, (x == 40 || x == 46 || x == 47) ? COLOR_STONE_MOSS : stoneDark);
  }

  // --- Gravestone 2 (Right: tall Gothic cross headstone at x=53..61, y=38..54) ---
  // Sculpted top stone cross
  setFbPixel(57, 38, stoneLight);
  setFbPixel(57, 39, stoneBody);
  setFbPixel(55, 40, stoneDark);
  setFbPixel(56, 40, stoneBody);
  setFbPixel(57, 40, stoneBody);
  setFbPixel(58, 40, stoneBody);
  setFbPixel(59, 40, stoneLight);
  setFbPixel(57, 41, stoneBody);
  setFbPixel(57, 42, stoneBody);
  setFbPixel(57, 43, stoneBody);
  // Stepped Gothic shoulders
  for (int16_t x = 55; x <= 59; ++x) {
    setFbPixel(x, 44, (x == 55) ? stoneDark : ((x == 59) ? stoneLight : stoneBody));
  }
  for (int16_t x = 54; x <= 60; ++x) {
    setFbPixel(x, 45, (x == 54) ? stoneDark : ((x == 60) ? stoneLight : stoneBody));
  }
  // Pedestal slab
  for (int16_t y = 46; y <= 53; ++y) {
    for (int16_t x = 53; x <= 61; ++x) {
      uint16_t col = stoneBody;
      if (x == 53) col = stoneDark;
      else if (x == 61) col = stoneLight;
      setFbPixel(x, y, col);
    }
  }
  // Chiseled epitaph lines & moss patch
  for (int16_t x = 55; x <= 59; ++x) setFbPixel(x, 48, COLOR_STONE_ETCH);
  for (int16_t x = 55; x <= 59; ++x) setFbPixel(x, 50, COLOR_STONE_ETCH);
  for (int16_t x = 56; x <= 58; ++x) setFbPixel(x, 52, COLOR_STONE_ETCH);
  setFbPixel(54, 51, COLOR_STONE_MOSS);
  setFbPixel(54, 52, COLOR_STONE_MOSS);
  // Wide mossy base plinth
  for (int16_t x = 52; x <= 62; ++x) {
    setFbPixel(x, 54, (x == 53 || x == 59 || x == 60) ? COLOR_STONE_MOSS : stoneDark);
  }
}

void HauntedHouseClockface::renderGhost()
{
  if (!_ghost.active || _ghost.alpha <= 0.02f) return;

  int16_t gx = static_cast<int16_t>(roundf(_ghost.x));
  int16_t gy = static_cast<int16_t>(roundf(_ghost.y));
  uint8_t aBody = static_cast<uint8_t>(_ghost.alpha * 185.0f);
  uint8_t aCore = static_cast<uint8_t>(_ghost.alpha * 225.0f);
  bool tailWave = (static_cast<int>(_ghost.phase * 6.0f) & 1) != 0;

  // Classic 7x8 translucent glowing pixel ghost
  for (int16_t dx = -1; dx <= 1; ++dx) {
    blendFbPixel(gx + dx, gy - 4, COLOR_GHOST_GLOW, aBody);
  }
  for (int16_t dx = -2; dx <= 2; ++dx) {
    blendFbPixel(gx + dx, gy - 3, (dx >= -1 && dx <= 1) ? COLOR_GHOST_CORE : COLOR_GHOST_GLOW, aCore);
  }
  for (int16_t dy = -2; dy <= 1; ++dy) {
    for (int16_t dx = -3; dx <= 3; ++dx) {
      bool core = (dx >= -1 && dx <= 1 && dy <= 0);
      blendFbPixel(gx + dx, gy + dy, core ? COLOR_GHOST_CORE : COLOR_GHOST_GLOW, core ? aCore : aBody);
    }
  }
  // Dark spooky eyes & tiny 'O' mouth
  if (_ghost.alpha > 0.35f) {
    blendFbPixel(gx - 1, gy - 2, COLOR_BLACK, aCore);
    blendFbPixel(gx + 1, gy - 2, COLOR_BLACK, aCore);
    blendFbPixel(gx,     gy,     COLOR_BLACK, static_cast<uint8_t>(aCore * 3 / 4));
  }
  // Fluttering wispy hem
  int16_t off = tailWave ? 1 : 0;
  blendFbPixel(gx - 3 + off, gy + 2, COLOR_GHOST_GLOW, static_cast<uint8_t>(aBody * 3 / 4));
  blendFbPixel(gx - 1 + off, gy + 2, COLOR_GHOST_GLOW, static_cast<uint8_t>(aBody * 3 / 4));
  blendFbPixel(gx + 1 - off, gy + 2, COLOR_GHOST_GLOW, static_cast<uint8_t>(aBody * 3 / 4));
  blendFbPixel(gx + 3 - off, gy + 2, COLOR_GHOST_GLOW, static_cast<uint8_t>(aBody * 3 / 4));
}

void HauntedHouseClockface::renderGround()
{
  for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
    int16_t top = _groundTop[x];
    for (int16_t y = top; y < MATRIX_SIZE; ++y) {
      uint8_t h = static_cast<uint8_t>(((x * 37) ^ (y * 17) ^ ((x * y) >> 2)) & 0x07);
      uint16_t col = COLOR_SOIL_BASE;
      if (y == top) {
        // 1px grass strip so there are ~2 clean rows of dirt above the clock readout
        col = (h < 5) ? COLOR_GRASS_TOP : COLOR_GRASS_DARK;
      } else if (h == 0) {
        col = COLOR_SOIL_LIGHT;
      } else if (h == 1 || h == 2) {
        col = COLOR_SOIL_DARK;
      }
      _fb[y * MATRIX_SIZE + x] = col;
    }
  }

  // Scattered tiny dead-grass blades poking 1px above the lawn
  const int16_t tuftX[] = { 1, 37, 50, 51, 63 };
  for (uint8_t i = 0; i < sizeof(tuftX) / sizeof(tuftX[0]); ++i) {
    int16_t tx = tuftX[i];
    setFbPixel(tx, _groundTop[tx] - 1, COLOR_GRASS_TOP);
  }

  // Subtle stepping-stone walkway leading from the front porch toward the graveyard
  setFbPixel(22, 54, COLOR_PATH_STONE); setFbPixel(23, 54, COLOR_PATH_STONE); setFbPixel(24, 54, COLOR_PATH_STONE);
  setFbPixel(28, 54, COLOR_PATH_STONE); setFbPixel(29, 54, COLOR_PATH_STONE);
  setFbPixel(34, 55, COLOR_PATH_STONE); setFbPixel(35, 55, COLOR_PATH_STONE);
  setFbPixel(42, 56, COLOR_PATH_STONE); setFbPixel(43, 56, COLOR_PATH_STONE);
  setFbPixel(50, 56, COLOR_PATH_STONE); setFbPixel(51, 56, COLOR_PATH_STONE);
}

void HauntedHouseClockface::renderSkeleton()
{
  if (_skeleton.phase != SKEL_WALKING && _skeleton.phase != SKEL_PAUSING) {
    return;
  }

  int16_t cx = static_cast<int16_t>(roundf(_skeleton.x));
  int16_t clampedX = cx;
  if (clampedX < 0) clampedX = 0;
  if (clampedX >= MATRIX_SIZE) clampedX = MATRIX_SIZE - 1;
  int16_t footY = _groundTop[clampedX] + 1; // Walks at y=54 (house) .. y=56 (graveyard)
  int8_t d = _skeleton.dir;

  // 4-frame stride cycle when walking; idle stance with mid-pause look-back
  uint8_t frame = 1;
  int16_t bobY = 0;
  if (_skeleton.phase == SKEL_WALKING) {
    frame = static_cast<uint8_t>(static_cast<uint32_t>(_skeleton.animPhase) & 3U);
    bobY = (frame == 1 || frame == 3) ? -1 : 0;
  } else {
    if (_skeleton.stateTimer > 0.45f && _skeleton.stateTimer < 0.95f) {
      d = -d;
    }
  }

  int16_t bodyY = footY + bobY;

  // Ground shadow directly beneath feet
  for (int16_t dx = -2; dx <= 2; ++dx) {
    blendFbPixel(cx + dx, footY + 1, COLOR_BLACK, 150);
  }

  // --- Taller Articulated Bony Legs (4px tall: y = footY-3 .. footY) ---
  if (frame == 0) {
    // Wide stride A
    setFbPixel(cx + d * 1, footY - 3, COLOR_BONE_WHITE);
    setFbPixel(cx + d * 2, footY - 2, COLOR_BONE_WHITE);
    setFbPixel(cx + d * 2, footY - 1, COLOR_BONE_WHITE);
    setFbPixel(cx + d * 2, footY,     COLOR_BONE_WHITE);
    setFbPixel(cx + d * 3, footY,     COLOR_BONE_SHADE);

    setFbPixel(cx - d * 1, footY - 3, COLOR_BONE_SHADE);
    setFbPixel(cx - d * 2, footY - 2, COLOR_BONE_SHADE);
    setFbPixel(cx - d * 2, footY - 1, COLOR_BONE_SHADE);
    setFbPixel(cx - d * 3, footY,     COLOR_BONE_SHADE);
  } else if (frame == 2) {
    // Wide stride B (legs swapped)
    setFbPixel(cx + d * 1, footY - 3, COLOR_BONE_SHADE);
    setFbPixel(cx + d * 2, footY - 2, COLOR_BONE_SHADE);
    setFbPixel(cx + d * 2, footY - 1, COLOR_BONE_SHADE);
    setFbPixel(cx + d * 2, footY,     COLOR_BONE_SHADE);

    setFbPixel(cx - d * 1, footY - 3, COLOR_BONE_WHITE);
    setFbPixel(cx - d * 2, footY - 2, COLOR_BONE_WHITE);
    setFbPixel(cx - d * 2, footY - 1, COLOR_BONE_WHITE);
    setFbPixel(cx - d * 2, footY,     COLOR_BONE_WHITE);
    setFbPixel(cx - d * 1, footY,     COLOR_BONE_SHADE);
  } else {
    // Passing / standing frame
    setFbPixel(cx + d * 1, footY - 3, COLOR_BONE_WHITE);
    setFbPixel(cx + d * 1, footY - 2, COLOR_BONE_WHITE);
    setFbPixel(cx + d * 1, footY - 1, COLOR_BONE_WHITE);
    setFbPixel(cx + d * 1, footY,     COLOR_BONE_WHITE);
    setFbPixel(cx + d * 2, footY,     COLOR_BONE_SHADE);

    setFbPixel(cx - d * 1, footY - 3, COLOR_BONE_SHADE);
    setFbPixel(cx - d * 1, footY - 2, COLOR_BONE_SHADE);
    setFbPixel(cx - d * 1, footY - 1, COLOR_BONE_SHADE);
    setFbPixel(cx - d * 1, footY,     COLOR_BONE_SHADE);
  }

  // --- Pelvis, Spine & Ribcage (y = bodyY-8 .. bodyY-4) ---
  // Pelvis
  setFbPixel(cx - d * 1, bodyY - 4, COLOR_BONE_SHADE);
  setFbPixel(cx,         bodyY - 4, COLOR_BONE_WHITE);
  setFbPixel(cx + d * 1, bodyY - 4, COLOR_BONE_WHITE);

  // Waist spine (1px thin for unmistakable skeletal silhouette)
  setFbPixel(cx,         bodyY - 5, COLOR_BONE_SHADE);

  // Lower ribs
  setFbPixel(cx - d * 1, bodyY - 6, COLOR_BONE_SHADE);
  setFbPixel(cx,         bodyY - 6, COLOR_BONE_WHITE);
  setFbPixel(cx + d * 1, bodyY - 6, COLOR_BONE_WHITE);

  // Upper rib gap + spine
  setFbPixel(cx,         bodyY - 7, COLOR_BONE_WHITE);

  // Collarbone / shoulders
  setFbPixel(cx - d * 1, bodyY - 8, COLOR_BONE_SHADE);
  setFbPixel(cx,         bodyY - 8, COLOR_BONE_WHITE);
  setFbPixel(cx + d * 1, bodyY - 8, COLOR_BONE_WHITE);

  // Neck vertebra
  setFbPixel(cx,         bodyY - 9, COLOR_BONE_SHADE);

  // --- Swinging Bony Arms (separated from torso so ribs stay crisp) ---
  if (frame == 0) {
    setFbPixel(cx + d * 2, bodyY - 7, COLOR_BONE_WHITE);
    setFbPixel(cx + d * 3, bodyY - 6, COLOR_BONE_WHITE);
    setFbPixel(cx + d * 3, bodyY - 5, COLOR_BONE_WHITE);
    setFbPixel(cx - d * 2, bodyY - 7, COLOR_BONE_SHADE);
    setFbPixel(cx - d * 3, bodyY - 6, COLOR_BONE_SHADE);
  } else if (frame == 2) {
    setFbPixel(cx + d * 2, bodyY - 7, COLOR_BONE_SHADE);
    setFbPixel(cx + d * 2, bodyY - 6, COLOR_BONE_SHADE);
    setFbPixel(cx - d * 2, bodyY - 7, COLOR_BONE_WHITE);
    setFbPixel(cx - d * 3, bodyY - 6, COLOR_BONE_WHITE);
    setFbPixel(cx - d * 3, bodyY - 5, COLOR_BONE_WHITE);
  } else {
    setFbPixel(cx + d * 2, bodyY - 7, COLOR_BONE_WHITE);
    setFbPixel(cx + d * 2, bodyY - 5, COLOR_BONE_WHITE);
    setFbPixel(cx - d * 2, bodyY - 7, COLOR_BONE_SHADE);
    setFbPixel(cx - d * 2, bodyY - 5, COLOR_BONE_SHADE);
  }

  // --- Detailed 4x4 Profile Skull (y = bodyY-13 .. bodyY-10) ---
  // Top cranium dome
  setFbPixel(cx - d * 1, bodyY - 13, COLOR_BONE_SHADE);
  setFbPixel(cx,         bodyY - 13, COLOR_BONE_WHITE);
  setFbPixel(cx + d * 1, bodyY - 13, COLOR_BONE_WHITE);
  // Brow & hollow black eye socket
  setFbPixel(cx - d * 1, bodyY - 12, COLOR_BONE_SHADE);
  setFbPixel(cx,         bodyY - 12, COLOR_BONE_WHITE);
  setFbPixel(cx + d * 1, bodyY - 12, COLOR_BLACK);       // Dark hollow eye socket
  setFbPixel(cx + d * 2, bodyY - 12, COLOR_BONE_WHITE);  // Brow / nose bridge
  // Cheekbone & upper jaw
  setFbPixel(cx - d * 1, bodyY - 11, COLOR_BONE_SHADE);
  setFbPixel(cx,         bodyY - 11, COLOR_BONE_WHITE);
  setFbPixel(cx + d * 1, bodyY - 11, COLOR_BONE_WHITE);
  setFbPixel(cx + d * 2, bodyY - 11, COLOR_BONE_WHITE);
  // Jaw / teeth
  setFbPixel(cx,         bodyY - 10, COLOR_BONE_SHADE);
  setFbPixel(cx + d * 1, bodyY - 10, COLOR_BONE_WHITE);
  setFbPixel(cx + d * 2, bodyY - 10, COLOR_BONE_SHADE);
}

void HauntedHouseClockface::renderMist()
{
  // Very subtle creeping mist along the graveyard ground
  for (uint8_t i = 0; i < MIST_COUNT; ++i) {
    int16_t mx = static_cast<int16_t>(roundf(_mist[i].x));
    int16_t my = _mist[i].y;
    for (uint8_t k = 0; k < _mist[i].length; ++k) {
      int16_t px = mx + k;
      if (px < 37 || px >= MATRIX_SIZE) continue;
      uint8_t a = (k == 0 || k == _mist[i].length - 1) ? 34 : 58;
      blendFbPixel(px, my, COLOR_MIST, a);
    }
  }
}

void HauntedHouseClockface::renderTime(const TimeSnapshot &snap)
{
  int h12 = snap.hour % 12;
  if (h12 == 0) h12 = 12;
  int minute = snap.minute;
  bool isAM = snap.isAM;

  // Tight black pill nestled at the bottom-left (y=56..62), leaving ~2 rows of dirt below the grass
  int16_t boxRight = (h12 >= 10) ? 30 : 26;
  for (int16_t py = 56; py <= 62; ++py) {
    for (int16_t px = 2; px <= boxRight; ++px) {
      setFbPixel(px, py, COLOR_TIME_BG);
    }
  }

  auto drawDigit = [this](uint8_t d, int16_t x, int16_t y, uint16_t col) {
    if (d > 9) return;
    for (uint8_t r = 0; r < 5; ++r) {
      for (uint8_t c = 0; c < 3; ++c) {
        if (DIGITS_3X5[d][r] & (0x4 >> c)) {
          setFbPixel(x + c, y + r, col);
        }
      }
    }
  };

  int16_t x = 3;
  const int16_t y = 57;
  if (h12 >= 10) {
    drawDigit(static_cast<uint8_t>(h12 / 10), x, y, COLOR_TIME_FG);
    x += 4;
  }
  drawDigit(static_cast<uint8_t>(h12 % 10), x, y, COLOR_TIME_FG);
  x += 4;
  setFbPixel(x, y + 1, COLOR_TIME_FG);
  setFbPixel(x, y + 3, COLOR_TIME_FG);
  x += 2;
  drawDigit(static_cast<uint8_t>(minute / 10), x, y, COLOR_TIME_FG);
  x += 4;
  drawDigit(static_cast<uint8_t>(minute % 10), x, y, COLOR_TIME_FG);
  x += 5;

  // 7x5 AM/PM
  if (isAM) {
    setFbPixel(x + 1, y,     COLOR_TIME_AMPM);
    setFbPixel(x,     y + 1, COLOR_TIME_AMPM); setFbPixel(x + 2, y + 1, COLOR_TIME_AMPM);
    setFbPixel(x,     y + 2, COLOR_TIME_AMPM); setFbPixel(x + 1, y + 2, COLOR_TIME_AMPM); setFbPixel(x + 2, y + 2, COLOR_TIME_AMPM);
    setFbPixel(x,     y + 3, COLOR_TIME_AMPM); setFbPixel(x + 2, y + 3, COLOR_TIME_AMPM);
    setFbPixel(x,     y + 4, COLOR_TIME_AMPM); setFbPixel(x + 2, y + 4, COLOR_TIME_AMPM);
  } else {
    setFbPixel(x,     y,     COLOR_TIME_AMPM); setFbPixel(x + 1, y,     COLOR_TIME_AMPM);
    setFbPixel(x,     y + 1, COLOR_TIME_AMPM); setFbPixel(x + 2, y + 1, COLOR_TIME_AMPM);
    setFbPixel(x,     y + 2, COLOR_TIME_AMPM); setFbPixel(x + 1, y + 2, COLOR_TIME_AMPM);
    setFbPixel(x,     y + 3, COLOR_TIME_AMPM);
    setFbPixel(x,     y + 4, COLOR_TIME_AMPM);
  }
  int16_t mx = x + 4;
  setFbPixel(mx,     y,     COLOR_TIME_AMPM); setFbPixel(mx + 2, y,     COLOR_TIME_AMPM);
  setFbPixel(mx,     y + 1, COLOR_TIME_AMPM); setFbPixel(mx + 1, y + 1, COLOR_TIME_AMPM); setFbPixel(mx + 2, y + 1, COLOR_TIME_AMPM);
  setFbPixel(mx,     y + 2, COLOR_TIME_AMPM); setFbPixel(mx + 2, y + 2, COLOR_TIME_AMPM);
  setFbPixel(mx,     y + 3, COLOR_TIME_AMPM); setFbPixel(mx + 2, y + 3, COLOR_TIME_AMPM);
  setFbPixel(mx,     y + 4, COLOR_TIME_AMPM); setFbPixel(mx + 2, y + 4, COLOR_TIME_AMPM);
}

void HauntedHouseClockface::flushFramebuffer()
{
  for (int16_t y = 0; y < MATRIX_SIZE; ++y) {
    int row = y * MATRIX_SIZE;
    for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
      int idx = row + x;
      uint16_t col = _fb[idx];
      if (_forceFullFlush || col != _prevFb[idx]) {
        _display->drawPixel(x, y, col);
        _prevFb[idx] = col;
      }
    }
  }
  _forceFullFlush = false;
}

void HauntedHouseClockface::update()
{
  if (!_display || !_dateTime || !_fb || !_prevFb) return;

  unsigned long now = millis();
  if (_lastFrameMillis != 0 && (now - _lastFrameMillis) < FRAME_INTERVAL_MS) {
    return;
  }
  float dt = (_lastFrameMillis == 0)
             ? (static_cast<float>(FRAME_INTERVAL_MS) / 1000.0f)
             : static_cast<float>(now - _lastFrameMillis) / 1000.0f;
  if (dt > 0.1f) dt = 0.1f;
  _lastFrameMillis = now;
  _animTime += dt;

  TimeSnapshot snap = _dateTime->snapshot();

  updateAtmosphere(dt, snap.minute, snap.hour);
  updateWindows(dt);
  updateSkeleton(dt, snap.minute);
  updateGhost(dt);
  updateLightning(dt);

  renderSkyAndMoon();
  renderLightningBolt();
  renderCloudsAndBats();
  renderSmoke();
  renderFence();
  renderGround();
  renderHouse();
  renderGravestones();
  renderGhost();
  renderSkeleton();
  renderMist();
  renderTime(snap);

  flushFramebuffer();
}
