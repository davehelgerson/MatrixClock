#include "HauntedHouseClockface.h"
#include "ClockfaceCommon.h"
#include "../core/WifiConfig.h"
#include <math.h>
#include <new>
#include <string.h>
#include <time.h>

namespace {
const float PI_F = 3.14159265f;

// Compile-time RGB888 -> RGB565 helper
constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b)
{
  return static_cast<uint16_t>(((r & 0xF8U) << 8) | ((g & 0xFCU) << 3) | (b >> 3));
}

// Safe clamp float -> uint8_t (prevents negative-to-unsigned UB & overflow)
inline uint8_t clampU8(float v)
{
  if (v <= 0.0f) return 0U;
  if (v >= 255.0f) return 255U;
  return static_cast<uint8_t>(v + 0.5f);
}

// Blend fg over bg by alpha (0 = bg, 255 = fg) in RGB565 space using exact shift divide-by-255
inline uint16_t blend565(uint16_t bg, uint16_t fg, uint8_t alpha)
{
  if (alpha == 0) return bg;
  if (alpha == 255) return fg;
  uint32_t inv = 255U - alpha;
  uint32_t br  = (bg >> 11) & 0x1FU;
  uint32_t bgG = (bg >> 5) & 0x3FU;
  uint32_t bb  = bg & 0x1FU;
  uint32_t fr  = (fg >> 11) & 0x1FU;
  uint32_t fgG = (fg >> 5) & 0x3FU;
  uint32_t fb  = fg & 0x1FU;

  uint32_t rv = br  * inv + fr  * alpha + 128U;
  uint32_t gv = bgG * inv + fgG * alpha + 128U;
  uint32_t bv = bb  * inv + fb  * alpha + 128U;
  uint32_t r = (rv + (rv >> 8)) >> 8;
  uint32_t g = (gv + (gv >> 8)) >> 8;
  uint32_t b = (bv + (bv >> 8)) >> 8;
  return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}

// Sky, moon & atmosphere palette
const uint16_t COLOR_BLACK         = 0x0000;
const uint16_t COLOR_MOON_BRIGHT   = rgb565(255, 250, 215);
const uint16_t COLOR_MOON_BODY     = rgb565(235, 224, 175);
const uint16_t COLOR_MOON_CRATER   = rgb565(188, 176, 130);
const uint16_t COLOR_MOON_DARK     = rgb565(20, 18, 34); // Subtle ghostly earthshine on unlit side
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

// Window & Giant Morphing Eye palette
const uint16_t COLOR_WIN_FRAME     = rgb565(14, 12, 22);
const uint16_t COLOR_WIN_SHUTTER   = rgb565(22, 18, 34);
const uint16_t COLOR_WIN_DARK      = rgb565(10, 8, 18);
const uint16_t COLOR_WIN_WARM_LOW  = rgb565(210, 96, 12);
const uint16_t COLOR_WIN_WARM_MID  = rgb565(255, 150, 24);
const uint16_t COLOR_WIN_WARM_HI   = rgb565(255, 206, 80);
const uint16_t COLOR_WIN_GREEN_LO  = rgb565(24, 155, 62);
const uint16_t COLOR_WIN_GREEN_HI  = rgb565(88, 245, 118);
const uint16_t COLOR_PEEK_EYE      = rgb565(255, 224, 48);
const uint16_t COLOR_EYE_SCLERA    = rgb565(255, 236, 130);
const uint16_t COLOR_EYE_VEIN      = rgb565(235, 160, 42);
const uint16_t COLOR_EYE_IRIS      = rgb565(220, 36, 28);
const uint16_t COLOR_EYE_GLINT     = rgb565(255, 255, 255);
const uint16_t COLOR_EYE_LID       = rgb565(22, 14, 34);

// Graveyard, ground & mist palette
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
const uint16_t COLOR_DIRT_CLOD     = rgb565(92, 64, 44);
const uint16_t COLOR_PATH_STONE    = rgb565(54, 50, 64);
const uint16_t COLOR_MIST          = rgb565(120, 142, 168);

// Character palettes
const uint16_t COLOR_BONE_WHITE    = rgb565(248, 248, 240);
const uint16_t COLOR_BONE_SHADE    = rgb565(172, 174, 184);
const uint16_t COLOR_ALERT_EXCL    = rgb565(255, 232, 64);
const uint16_t COLOR_GHOST_GLOW    = rgb565(175, 245, 255);
const uint16_t COLOR_GHOST_CORE    = rgb565(235, 255, 255);

// Witch & Raven
const uint16_t COLOR_WITCH_CLOAK   = rgb565(58, 24, 92);
const uint16_t COLOR_WITCH_BAND    = rgb565(196, 76, 248);
const uint16_t COLOR_WITCH_SKIN    = rgb565(96, 206, 82);
const uint16_t COLOR_BROOM_WOOD    = rgb565(150, 92, 42);
const uint16_t COLOR_BROOM_STRAW   = rgb565(238, 186, 68);
const uint16_t COLOR_MAGIC_SPARK   = rgb565(225, 125, 255);
const uint16_t COLOR_RAVEN_DARK    = rgb565(16, 18, 34);
const uint16_t COLOR_RAVEN_SHEEN   = rgb565(64, 82, 128);
const uint16_t COLOR_RAVEN_BEAK    = rgb565(168, 168, 186);

// Goblin
const uint16_t COLOR_GOBLIN_SKIN   = rgb565(78, 198, 56);
const uint16_t COLOR_GOBLIN_DARK   = rgb565(42, 124, 34);
const uint16_t COLOR_GOBLIN_TUNIC  = rgb565(118, 72, 34);
const uint16_t COLOR_GOBLIN_EYE    = rgb565(255, 220, 40);

// Zombie
const uint16_t COLOR_ZOMBIE_SKIN   = rgb565(114, 152, 92);
const uint16_t COLOR_ZOMBIE_DARK   = rgb565(68, 96, 58);
const uint16_t COLOR_ZOMBIE_SHIRT  = rgb565(52, 78, 96);
const uint16_t COLOR_ZOMBIE_PANTS  = rgb565(42, 46, 62);
const uint16_t COLOR_ZOMBIE_EYE    = rgb565(235, 255, 90);

// Trick-or-Treaters
const uint16_t COLOR_PUMPKIN_HI    = rgb565(255, 132, 20);
const uint16_t COLOR_PUMPKIN_LO    = rgb565(198, 78, 12);
const uint16_t COLOR_PUMPKIN_STEM  = rgb565(56, 176, 56);
const uint16_t COLOR_KID_SHEET     = rgb565(238, 240, 248);
const uint16_t COLOR_KID_CAPE      = rgb565(184, 26, 44);
const uint16_t COLOR_KID_HAT       = rgb565(82, 34, 128);
const uint16_t COLOR_KID_FACE      = rgb565(242, 196, 152);

// Giant Spider
const uint16_t COLOR_SPIDER_BODY   = rgb565(24, 16, 34);
const uint16_t COLOR_SPIDER_HI     = rgb565(94, 78, 120);
const uint16_t COLOR_SPIDER_LEG    = rgb565(116, 102, 138);
const uint16_t COLOR_SPIDER_MARK   = rgb565(235, 36, 44);
const uint16_t COLOR_SPIDER_SILK   = rgb565(184, 194, 212);

// Hellhound
const uint16_t COLOR_HOUND_DARK    = rgb565(58, 32, 40);
const uint16_t COLOR_HOUND_FUR     = rgb565(108, 70, 78);
const uint16_t COLOR_HOUND_FIRE    = rgb565(255, 76, 16);
const uint16_t COLOR_HOUND_EMBER   = rgb565(255, 186, 44);
const uint16_t COLOR_HOUND_EYE     = rgb565(255, 28, 28);
const uint16_t COLOR_HOWL_WAVE     = rgb565(185, 222, 250);

// Time overlay palette
const uint16_t COLOR_TIME_BG       = 0x0000;
const uint16_t COLOR_TIME_FG       = 0xFFFF;
// Bottom clock bar (same position as the Aquarium face): time pill at the left,
// date pill right-aligned on rows 55..61, below the raised graveyard.
const int16_t TIME_PILL_TOP_Y      = 55;
const int16_t DATE_RIGHT_EDGE_X    = 61;

// Key scene landmarks
const int16_t MOON_X     = 52;
const int16_t MOON_Y     = 11;
const int16_t DOOR_CX    = 23;
const int16_t GRAVE1_CX  = 44;
const int16_t GRAVE2_CX  = 57;
// The graveyard (ground right of the house, gravestones, mist, perches) is
// raised this many rows from its original layout so it, and the feet of
// creatures walking on it (one row below the grass line), stay clear of the
// bottom-right date pill (rows 55..61).
const int16_t GRAVEYARD_RAISE = 2;
// Graveyard grass line, and where the leaping hellhound touches down on it
const int16_t GRAVEYARD_GROUND_Y = 55 - GRAVEYARD_RAISE;
// Row walking creatures put their feet on, relative to the grass line under
// them (0 = on the grass row, 1 = one row down into the soil).
const int16_t CREATURE_FOOT_OFFSET = 0;
const int16_t CHIMNEY_X  = 31;
const int16_t CHIMNEY_Y  = 9;
const int16_t EYE_CX     = 23;
const int16_t EYE_CY     = 26;

uint16_t skyGradientColor(int16_t y)
{
  if (y < 0) y = 0;
  if (y > 54) y = 54;
  uint8_t r = static_cast<uint8_t>(4 + (14 * y) / 54);
  uint8_t g = static_cast<uint8_t>(2 + (8 * y) / 54);
  uint8_t b = static_cast<uint8_t>(18 + (22 * y) / 54);
  return rgb565(r, g, b);
}

// Compute real-world lunar phase in [0.0, 1.0):
// 0.00 = New Moon, 0.25 = First Quarter, 0.50 = Full Moon, 0.75 = Last Quarter.
// Uses UTC system time when NTP-synced, with an offline Gregorian calendar fallback
// from the RTC snapshot so it works accurately both online and offline.
float computeAstronomicalMoonPhase(const TimeSnapshot &snap)
{
  // Known exact New Moon epoch: 2024-01-11 11:57:00 UTC (Unix 1704974220)
  static const double REF_NEW_MOON_UNIX = 1704974220.0;
  static const double SYNODIC_MONTH_SEC = 29.530588853 * 86400.0;

  double unixSec = 0.0;
  time_t sysNow = time(nullptr);
  if (sysNow >= 1700000000L) {
    unixSec = static_cast<double>(sysNow);
  } else {
    // Offline fallback: Gregorian civil date to Unix days (Howard Hinnant algorithm)
    int y = snap.year;
    unsigned m = static_cast<unsigned>(snap.month);
    unsigned d = static_cast<unsigned>(snap.day);
    if (y < 2000) y = 2026;
    if (m < 1 || m > 12) m = 1;
    if (d < 1 || d > 31) d = 1;
    y -= (m <= 2) ? 1 : 0;
    int era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = static_cast<unsigned>(y - era * 400);
    unsigned doy = (153U * (m > 2U ? (m - 3U) : (m + 9U)) + 2U) / 5U + d - 1U;
    unsigned doe = yoe * 365U + yoe / 4U - yoe / 100U + doy;
    long days = static_cast<long>(era) * 146097L + static_cast<long>(doe) - 719468L;
    unixSec = static_cast<double>(days) * 86400.0 +
              static_cast<double>(snap.hour) * 3600.0 +
              static_cast<double>(snap.minute) * 60.0 +
              static_cast<double>(snap.second);
  }

  double cycles = (unixSec - REF_NEW_MOON_UNIX) / SYNODIC_MONTH_SEC;
  double frac = cycles - floor(cycles);
  if (frac < 0.0) frac += 1.0;
  return static_cast<float>(frac);
}
}  // namespace

HauntedHouseClockface::HauntedHouseClockface(Adafruit_GFX *display)
  : _display(display)
{
}

HauntedHouseClockface::~HauntedHouseClockface()
{
  delete[] _fb;
  _fb = nullptr;
  delete[] _prevFb;
  _prevFb = nullptr;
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
  _hasLastFrame = false;
  _animTime = 0.0f;
  _smokeSpawnTimer = 0.4f;
  _sparkSpawnTimer = 0.0f;
  // Individual creature schedules
  _batCooldown          = randFloat(25.0f, 45.0f);     // 25-45s
  _ravenCooldown        = randFloat(105.0f, 135.0f);   // 2 min +/- 15s
  _goblinCooldown       = randFloat(270.0f, 330.0f);   // 5 min +/- 30s
  _spiderCooldown       = randFloat(5340.0f, 5460.0f); // 1h 30m +/- 60s
  _hellhoundCooldown    = randFloat(540.0f, 660.0f);   // 10 min +/- 60s
  _witchCooldown        = randFloat(840.0f, 960.0f);   // 15 min +/- 60s
  _skeletonCooldown     = randFloat(1140.0f, 1260.0f); // 20 min +/- 60s
  _zombieCooldown       = randFloat(1740.0f, 1860.0f); // 30 min +/- 60s
  _trickOrTreatCooldown = randFloat(2640.0f, 2760.0f); // 45 min +/- 60s
  _ghostCooldown        = randFloat(1440.0f, 1560.0f); // 25 min +/- 60s
  _eyePending           = false;
  _demoMode = WifiConfig::loadDemoHauntedHouse();
  _demoStep = 0;
  _demoWait = DEMO_FIRST_DELAY_S;
  if (_demoMode) {
    // updateDemo() schedules everything; park the normal timers
    _batCooldown = _ravenCooldown = _goblinCooldown = _spiderCooldown = DEMO_NEVER;
    _hellhoundCooldown = _witchCooldown = _skeletonCooldown = DEMO_NEVER;
    _zombieCooldown = _trickOrTreatCooldown = _ghostCooldown = DEMO_NEVER;
  }
  _doorOpenAmount = 0.0f;
  _lastHour = -1;
  _lastMoonDay = -1;
  _lastMoonHour = -1;
  // Sydney (TZ index 11) is in the Southern Hemisphere where waxing/waning sides flip
  _southernHemisphere = (WifiConfig::loadTimeZoneIndex() == 11);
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

inline void HauntedHouseClockface::setFbPixelClipY(int16_t x, int16_t y, int16_t maxY, uint16_t color)
{
  if (y <= maxY) {
    setFbPixel(x, y, color);
  }
}

void HauntedHouseClockface::spawnSpark(float x, float y, float vy, float maxLife, uint16_t col)
{
  for (uint8_t i = 0; i < SPARK_COUNT; ++i) {
    if (!_sparks[i].active) {
      _sparks[i].active = true;
      _sparks[i].x = x;
      _sparks[i].y = y;
      _sparks[i].vy = vy;
      _sparks[i].life = 0.0f;
      _sparks[i].maxLife = maxLife;
      _sparks[i].color = col;
      return;
    }
  }
}

void HauntedHouseClockface::initScene()
{
  // Precompute sky gradient LUT once (avoids per-frame integer division)
  for (int16_t y = 0; y < SKY_ROWS; ++y) {
    _skyColors[y] = skyGradientColor(y);
  }

  // Ground contour: house at y=53 (leaving ~2px of dirt above the clock pill),
  // then the graveyard at GRAVEYARD_GROUND_Y. Columns 37..38 used to step down
  // between the two; they never sit lower than the graveyard.
  const int8_t stepY = (GRAVEYARD_GROUND_Y < 54) ? GRAVEYARD_GROUND_Y : 54;
  for (int x = 0; x < MATRIX_SIZE; ++x) {
    if (x <= 36) {
      _groundTop[x] = 53;
    } else if (x <= 38) {
      _groundTop[x] = stepY;
    } else {
      _groundTop[x] = GRAVEYARD_GROUND_Y;
    }
  }
  // Subtle earthen mounds beneath each of the two gravestones
  const int8_t moundY = 54 - GRAVEYARD_RAISE;
  _groundTop[43] = moundY; _groundTop[44] = moundY; _groundTop[45] = moundY;
  _groundTop[56] = moundY; _groundTop[57] = moundY; _groundTop[58] = moundY;

  const int8_t starX[STAR_COUNT] = { 2, 11, 17, 28, 37, 41, 44, 61 };
  const int8_t starY[STAR_COUNT] = { 3,  4,  2,  4,  8,  3, 19,  4 };
  for (uint8_t i = 0; i < STAR_COUNT; ++i) {
    _stars[i].x = starX[i];
    _stars[i].y = starY[i];
    _stars[i].phase = randFloat(0.0f, 2.0f * PI_F);
    _stars[i].speed = randFloat(1.4f, 3.0f);
  }

  _clouds[0].x = 34.0f;
  _clouds[0].y = 14;
  _clouds[0].speed = 1.15f;
  _clouds[0].width = 15;

  _clouds[1].x = 4.0f;
  _clouds[1].y = 22;
  _clouds[1].speed = 0.75f;
  _clouds[1].width = 12;

  for (uint8_t i = 0; i < SMOKE_COUNT; ++i) _smoke[i].active = false;
  for (uint8_t i = 0; i < SPARK_COUNT; ++i) _sparks[i].active = false;

  uint8_t darkIdx = static_cast<uint8_t>(random(0, WINDOW_COUNT));
  for (uint8_t i = 0; i < WINDOW_COUNT; ++i) {
    _windows[i].mode = (i == darkIdx) ? WIN_DARK : WIN_WARM;
    _windows[i].modeTimer = randFloat(6.0f, 16.0f);
    _windows[i].flickerPhase = randFloat(0.0f, 2.0f * PI_F);
    _windows[i].flickerSpeed = randFloat(4.0f, 7.5f);
  }

  for (uint8_t i = 0; i < BAT_COUNT; ++i) _bats[i].active = false;

  for (uint8_t i = 0; i < MIST_COUNT; ++i) {
    _mist[i].x = randFloat(38.0f, 62.0f);
    _mist[i].y = static_cast<int8_t>(53 - GRAVEYARD_RAISE + (i % 3));
    _mist[i].speed = randFloat(1.2f, 2.5f) * ((i & 1) ? 1.0f : -1.0f);
    _mist[i].length = static_cast<uint8_t>(3 + (i % 3));
  }

  _skeleton.phase = SKEL_HIDDEN;
  _skeleton.nextRouteIndex = 0;
  _skyEvent.type = SKY_NONE;
  _yardEvent.type = YARD_NONE;
  _houseEvent.type = HOUSE_NONE;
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

  // Avoid door conflict if trick-or-treaters are currently at the porch
  if (_yardEvent.type == YARD_TRICK_OR_T &&
      (_skeleton.route == ROUTE_DOOR_TO_RIGHT || _skeleton.route == ROUTE_RIGHT_TO_DOOR)) {
    _skeleton.route = ROUTE_RIGHT_TO_LEFT;
  }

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
    _skeleton.dir = -1;
    _skeleton.x = 68.0f;
    _skeleton.pauseAtX = randFloat(48.0f, 53.0f);
    _skeleton.phase = SKEL_WALKING;
    _skeleton.stateTimer = 0.0f;
  }
}

void HauntedHouseClockface::startSkyEvent(SkyEventType type)
{
  if (_skyEvent.type != SKY_NONE) return;

  _skyEvent.phase = 0.0f;
  _skyEvent.timer = 0.0f;
  _skyEvent.cawTimer = 0.0f;

  if (type == SKY_WITCH) {
    // 1) Witch flying across the moonlit sky on her broom
    _skyEvent.type = SKY_WITCH;
    _skyEvent.dir = (random(0, 2) == 0) ? 1 : -1;
    _skyEvent.x = (_skyEvent.dir > 0) ? -12.0f : 76.0f;
    _skyEvent.baseY = randFloat(9.0f, 15.0f);
    _skyEvent.y = _skyEvent.baseY;
    _skyEvent.vx = static_cast<float>(_skyEvent.dir) * randFloat(12.5f, 16.0f);
  } else if (type == SKY_RAVEN) {
    // 2) Raven swooping in to perch on one of the gravestones
    _skyEvent.type = SKY_RAVEN;
    _skyEvent.ravenPhase = RAVEN_FLY_IN;
    bool grave1 = (random(0, 2) == 0);
    _skyEvent.targetX = grave1 ? static_cast<float>(GRAVE1_CX) : static_cast<float>(GRAVE2_CX);
    _skyEvent.targetY = (grave1 ? 41.0f : 37.0f) - static_cast<float>(GRAVEYARD_RAISE);
    _skyEvent.dir = (random(0, 2) == 0) ? -1 : 1;
    _skyEvent.startX = (_skyEvent.dir > 0) ? -6.0f : 70.0f;
    _skyEvent.startY = randFloat(5.0f, 14.0f);
    _skyEvent.x = _skyEvent.startX;
    _skyEvent.y = _skyEvent.startY;
    _skyEvent.timer = 0.0f;
  }
}

void HauntedHouseClockface::startYardEvent(YardEventType type)
{
  if (_yardEvent.type != YARD_NONE) return;

  _yardEvent.subPhase = 0;
  _yardEvent.phase = 0.0f;
  _yardEvent.timer = 0.0f;
  _yardEvent.progress = 0.0f;

  if (type == YARD_GOBLIN) {
    // 3) Mischievous green Goblin scampering through the yard
    _yardEvent.type = YARD_GOBLIN;
    _yardEvent.dir = (random(0, 2) == 0) ? 1 : -1;
    _yardEvent.x = (_yardEvent.dir > 0) ? -6.0f : 70.0f;
    _yardEvent.vx = static_cast<float>(_yardEvent.dir) * randFloat(11.5f, 14.5f);
    _yardEvent.timer = randFloat(1.4f, 2.4f);
  } else if (type == YARD_ZOMBIE) {
    // 4) Zombie clawing its way out of a grave and shambling away
    _yardEvent.type = YARD_ZOMBIE;
    _yardEvent.graveX = (random(0, 2) == 0) ? GRAVE1_CX : GRAVE2_CX;
    _yardEvent.x = static_cast<float>(_yardEvent.graveX);
    _yardEvent.dir = (_yardEvent.graveX == GRAVE2_CX) ? -1 : ((random(0, 2) == 0) ? 1 : -1);
    _yardEvent.subPhase = 0; // 0=hand breaking out, 1=rising, 2=shambling
    _yardEvent.timer = 1.2f;
    _yardEvent.progress = 0.0f;
  } else if (type == YARD_TRICK_OR_T) {
    // 5) Pair of shoulder-height Trick-or-Treaters walking up to the front door
    _yardEvent.type = YARD_TRICK_OR_T;
    _yardEvent.dir = -1;
    _yardEvent.x = 69.0f;
    _yardEvent.subPhase = 0; // 0=walk to door, 1=knock/door opens, 2=get candy, 3=walk away
    _yardEvent.timer = 0.0f;
  } else if (type == YARD_HELLHOUND) {
    // 7) Hellhound leaps out from behind the house and howls at the moon!
    _yardEvent.type = YARD_HELLHOUND;
    _yardEvent.subPhase = 0; // 0=leap out, 1=howl at moon, 2=leap back behind house
    _yardEvent.dir = 1;
    _yardEvent.x = 32.0f;
    _yardEvent.y = 53.0f;
    _yardEvent.progress = 0.0f;
    _yardEvent.timer = 0.0f;
  }
}

void HauntedHouseClockface::startHouseEvent(HouseEventType type)
{
  if (_houseEvent.type != HOUSE_NONE) return;

  _houseEvent.phase = 0.0f;
  _houseEvent.timer = 0.0f;

  if (type == HOUSE_SPIDER) {
    // 6) Giant Spider creeping around the side edge of the house, dangling on silk,
    //    then crawling cleanly around the opposite wall edge
    _houseEvent.type = HOUSE_SPIDER;
    _houseEvent.spiderPhase = SPIDER_CRAWL_ROOF;
    _houseEvent.spiderDir = (random(0, 2) == 0) ? 1 : -1;
    _houseEvent.x = (_houseEvent.spiderDir > 0) ? -2.5f : 39.5f;
    _houseEvent.y = 26.0f;
    _houseEvent.anchorY = 24.0f;
    _houseEvent.dropX = randFloat(18.0f, 27.0f);
  } else if (type == HOUSE_EYE) {
    // 8) The 3 upper windows morph into a giant searching eye!
    _houseEvent.type = HOUSE_EYE;
    _houseEvent.eyePhase = EYE_MORPH_IN;
    _houseEvent.morph = 0.0f;
    _houseEvent.lookX = 0.0f;
    _houseEvent.lookY = 0.0f;
    _houseEvent.targetLookX = 0.0f;
    _houseEvent.targetLookY = 0.0f;
    _houseEvent.gazeTimer = 0.5f;
    _houseEvent.blinkTimer = 0.0f;
  }
}

void HauntedHouseClockface::triggerLightning()
{
  _lightning.active = true;
  _lightning.timer = 0.0f;
  _lightning.intensity = 0.0f;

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
  _ghost.y = 46.0f - static_cast<float>(GRAVEYARD_RAISE);
  _ghost.phase = 0.0f;
  _ghost.alpha = 0.0f;
}

void HauntedHouseClockface::updateDemo(float dt)
{
  // Wait for the stage to clear completely, then pause before the next act
  bool busy = (_skyEvent.type != SKY_NONE) ||
              (_yardEvent.type != YARD_NONE) ||
              (_houseEvent.type != HOUSE_NONE) ||
              (_skeleton.phase != SKEL_HIDDEN) ||
              _ghost.active || _lightning.active ||
              (_doorOpenAmount > 0.0f);
  for (uint8_t i = 0; i < BAT_COUNT && !busy; ++i) {
    busy = _bats[i].active;
  }
  if (busy) {
    _demoWait = DEMO_GAP_S;
    return;
  }

  _demoWait -= dt;
  if (_demoWait > 0.0f) return;

  switch (_demoStep) {
    case 0:  spawnBats(); break;
    case 1:  startSkyEvent(SKY_RAVEN); break;
    case 2:  startYardEvent(YARD_GOBLIN); break;
    case 3:  startSkeletonWalk(); break;
    case 4:  startSkyEvent(SKY_WITCH); break;
    case 5:  startYardEvent(YARD_HELLHOUND); break;
    case 6:  triggerLightning(); break;
    case 7:  spawnGhost(); break;
    case 8:  startYardEvent(YARD_ZOMBIE); break;
    case 9:  startHouseEvent(HOUSE_SPIDER); break;
    case 10: startYardEvent(YARD_TRICK_OR_T); break;
    default: startHouseEvent(HOUSE_EYE); break;
  }
  _demoStep = static_cast<uint8_t>((_demoStep + 1) % DEMO_STEP_COUNT);
  _demoWait = DEMO_GAP_S;
}

void HauntedHouseClockface::updateAtmosphere(float dt, int hour)
{
  // Advance twinkling star phases modulo 2*PI to avoid float precision drift over months of uptime
  const float twoPi = 2.0f * PI_F;
  for (uint8_t i = 0; i < STAR_COUNT; ++i) {
    _stars[i].phase += dt * _stars[i].speed;
    if (_stars[i].phase >= twoPi) _stars[i].phase -= twoPi;
  }

  for (uint8_t i = 0; i < CLOUD_COUNT; ++i) {
    _clouds[i].x += _clouds[i].speed * dt;
    if (_clouds[i].x > static_cast<float>(MATRIX_SIZE + 8)) {
      _clouds[i].x = -static_cast<float>(_clouds[i].width) - 6.0f;
    }
  }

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

  // Update sparkles / dirt clods / dust puffs
  for (uint8_t i = 0; i < SPARK_COUNT; ++i) {
    if (!_sparks[i].active) continue;
    _sparks[i].life += dt;
    if (_sparks[i].life >= _sparks[i].maxLife) {
      _sparks[i].active = false;
      continue;
    }
    _sparks[i].y += _sparks[i].vy * dt;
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
      _batCooldown = randFloat(25.0f, 45.0f); // Every 25-45 seconds
    }
  }

  for (uint8_t i = 0; i < MIST_COUNT; ++i) {
    _mist[i].x += _mist[i].speed * dt;
    if (_mist[i].x > 65.0f) _mist[i].x = 36.0f;
    else if (_mist[i].x < 35.0f) _mist[i].x = 64.0f;
  }

  // Hourly triggers: lightning every hour, giant eye every other hour (even hours)
  if (_lastHour == -1) {
    _lastHour = hour;
  } else if (hour != _lastHour) {
    _lastHour = hour;
    if (!_demoMode) {
      triggerLightning();
      if ((hour % 2) == 0) {
        _eyePending = true;
      }
    }
  }

  if (!_ghost.active) {
    _ghostCooldown -= dt;
    if (_ghostCooldown <= 0.0f) {
      spawnGhost();
      _ghostCooldown = randFloat(1440.0f, 1560.0f); // 25 min +/- 60s
    }
  }
}

void HauntedHouseClockface::updateWindows(float dt)
{
  // 20*PI is a common period for sin(p), sin(2.3*p), and sin(0.8*p) — seamless wrap forever
  const float maxFlickerPhase = 20.0f * PI_F;
  for (uint8_t i = 0; i < WINDOW_COUNT; ++i) {
    WindowState &w = _windows[i];
    w.flickerPhase += dt * w.flickerSpeed;
    if (w.flickerPhase >= maxFlickerPhase) w.flickerPhase -= maxFlickerPhase;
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
        w.mode = (i == 2 || i == 3) ? WIN_EYES : WIN_DARK;
        w.modeTimer = randFloat(3.5f, 6.5f);
      }
    }
  }
}

void HauntedHouseClockface::updateSkeleton(float dt)
{
  // Check if the Giant House Eye is wide open and scaring the skeleton!
  bool giantEyeOpen = (_houseEvent.type == HOUSE_EYE &&
                       _houseEvent.eyePhase == EYE_LOOKING &&
                       _houseEvent.morph >= 0.85f);
  bool skeletonOnScreen = (_skeleton.x >= 4.0f && _skeleton.x <= 60.0f);
  if (giantEyeOpen && skeletonOnScreen &&
      (_skeleton.phase == SKEL_WALKING || _skeleton.phase == SKEL_PAUSING)) {
    _skeleton.phase = SKEL_SCARED;
    _skeleton.stateTimer = 0.55f;
    // Face the house in shock before fleeing away from it!
    _skeleton.dir = (_skeleton.x >= static_cast<float>(EYE_CX)) ? -1 : 1;
    return;
  }

  if (_skeleton.phase == SKEL_HIDDEN) {
    // Only close the front door if trick-or-treaters aren't currently holding it open
    bool totHoldingDoor = (_yardEvent.type == YARD_TRICK_OR_T &&
                           (_yardEvent.subPhase == 1 || _yardEvent.subPhase == 2));
    if (!totHoldingDoor && _doorOpenAmount > 0.0f) {
      _doorOpenAmount -= dt * 2.5f;
      if (_doorOpenAmount < 0.0f) _doorOpenAmount = 0.0f;
    }

    // Skeleton walks every 20 min +/- 60s
    _skeletonCooldown -= dt;
    if (_skeletonCooldown <= 0.0f) {
      startSkeletonWalk();
      _skeletonCooldown = randFloat(1140.0f, 1260.0f);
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

    if (_skeleton.route == ROUTE_DOOR_TO_RIGHT && _skeleton.x > static_cast<float>(DOOR_CX + 8)) {
      _doorOpenAmount -= dt * 2.2f;
      if (_doorOpenAmount < 0.0f) _doorOpenAmount = 0.0f;
    }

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
  } else if (_skeleton.phase == SKEL_SCARED) {
    // Brief spooked jump in place before bolting away
    _skeleton.stateTimer -= dt;
    if (_skeleton.stateTimer <= 0.0f) {
      // Bolt away from the haunted house!
      _skeleton.dir = (_skeleton.x >= static_cast<float>(DOOR_CX)) ? 1 : -1;
      _skeleton.phase = SKEL_RUNNING_AWAY;
    }
  } else if (_skeleton.phase == SKEL_RUNNING_AWAY) {
    // Frantic panic sprint away from the giant eye!
    const float fleeSpeed = 22.0f;
    _skeleton.x += static_cast<float>(_skeleton.dir) * fleeSpeed * dt;
    _skeleton.animPhase += dt * 16.5f;

    // Kick up little dust puffs behind fleeing feet
    _sparkSpawnTimer -= dt;
    if (_sparkSpawnTimer <= 0.0f) {
      _sparkSpawnTimer = 0.12f;
      float dustX = _skeleton.x - static_cast<float>(_skeleton.dir) * 2.0f;
      int16_t dustCol = static_cast<int16_t>(roundf(dustX));
      if (dustCol < 0) dustCol = 0;
      if (dustCol >= MATRIX_SIZE) dustCol = MATRIX_SIZE - 1;
      float dustY = static_cast<float>(_groundTop[dustCol] + CREATURE_FOOT_OFFSET);
      spawnSpark(dustX, dustY, -3.5f, 0.35f, COLOR_BONE_SHADE);
    }

    if (_skeleton.x > 71.0f || _skeleton.x < -9.0f) {
      _skeleton.phase = SKEL_HIDDEN;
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

void HauntedHouseClockface::updateSkyEvent(float dt)
{
  // Advance independent Witch (15m +/- 60s) and Raven (2m +/- 15s) timers (clamped at 0)
  if (_witchCooldown > 0.0f) {
    _witchCooldown -= dt;
    if (_witchCooldown < 0.0f) _witchCooldown = 0.0f;
  }
  if (_ravenCooldown > 0.0f) {
    _ravenCooldown -= dt;
    if (_ravenCooldown < 0.0f) _ravenCooldown = 0.0f;
  }

  if (_skyEvent.type == SKY_NONE) {
    if (_witchCooldown <= 0.0f) {
      startSkyEvent(SKY_WITCH);
      _witchCooldown = randFloat(840.0f, 960.0f);
    } else if (_ravenCooldown <= 0.0f) {
      startSkyEvent(SKY_RAVEN);
      _ravenCooldown = randFloat(105.0f, 135.0f);
    }
    return;
  }

  _skyEvent.phase += dt;

  if (_skyEvent.type == SKY_WITCH) {
    _skyEvent.x += _skyEvent.vx * dt;
    _skyEvent.y = _skyEvent.baseY + sinf(_skyEvent.phase * 2.6f) * 2.0f;

    // Magic broomstick dust sparkles
    _sparkSpawnTimer -= dt;
    if (_sparkSpawnTimer <= 0.0f && _skyEvent.x > 0.0f && _skyEvent.x < 63.0f) {
      _sparkSpawnTimer = 0.14f;
      float tailX = _skyEvent.x - static_cast<float>(_skyEvent.dir) * 6.0f;
      float tailY = _skyEvent.y + randFloat(-1.0f, 1.5f);
      uint16_t col = (random(0, 2) == 0) ? COLOR_MAGIC_SPARK : COLOR_BROOM_STRAW;
      spawnSpark(tailX, tailY, randFloat(1.0f, 3.0f), randFloat(0.4f, 0.8f), col);
    }

    if ((_skyEvent.dir > 0 && _skyEvent.x > 78.0f) ||
        (_skyEvent.dir < 0 && _skyEvent.x < -14.0f)) {
      _skyEvent.type = SKY_NONE;
    }
  } else if (_skyEvent.type == SKY_RAVEN) {
    if (_skyEvent.ravenPhase == RAVEN_FLY_IN) {
      _skyEvent.timer += dt;
      float dur = 2.0f;
      float t = _skyEvent.timer / dur;
      if (t >= 1.0f) {
        _skyEvent.x = _skyEvent.targetX;
        _skyEvent.y = _skyEvent.targetY;
        _skyEvent.ravenPhase = RAVEN_PERCHED;
        _skyEvent.timer = randFloat(4.2f, 6.2f);
        _skyEvent.cawTimer = randFloat(1.0f, 2.0f);
      } else {
        // Smooth swooping arc onto the gravestone
        float ease = 1.0f - (1.0f - t) * (1.0f - t);
        _skyEvent.x = _skyEvent.startX + (_skyEvent.targetX - _skyEvent.startX) * ease;
        _skyEvent.y = _skyEvent.startY + (_skyEvent.targetY - _skyEvent.startY) * ease
                      - sinf(t * PI_F) * 5.0f;
        _skyEvent.dir = (_skyEvent.targetX >= _skyEvent.startX) ? 1 : -1;
      }
    } else if (_skyEvent.ravenPhase == RAVEN_PERCHED) {
      _skyEvent.timer -= dt;
      _skyEvent.cawTimer -= dt;
      if (_skyEvent.cawTimer <= -0.45f) {
        _skyEvent.cawTimer = randFloat(1.4f, 2.5f);
        if (random(0, 2) == 0) _skyEvent.dir = -_skyEvent.dir;
      }
      if (_skyEvent.timer <= 0.0f) {
        _skyEvent.ravenPhase = RAVEN_FLY_OUT;
        _skyEvent.startX = _skyEvent.x;
        _skyEvent.startY = _skyEvent.y;
        _skyEvent.dir = (random(0, 2) == 0) ? 1 : -1;
        _skyEvent.timer = 0.0f;
      }
    } else {
      // RAVEN_FLY_OUT: flap upward & away
      _skyEvent.timer += dt;
      _skyEvent.x += static_cast<float>(_skyEvent.dir) * 18.0f * dt;
      _skyEvent.y -= 13.0f * dt;
      if (_skyEvent.y < -6.0f || _skyEvent.x < -8.0f || _skyEvent.x > 72.0f) {
        _skyEvent.type = SKY_NONE;
      }
    }
  }
}

void HauntedHouseClockface::updateYardEvent(float dt)
{
  // Advance independent yard timers (clamped at 0 so due events wait cleanly for the yard slot)
  if (_trickOrTreatCooldown > 0.0f) {
    _trickOrTreatCooldown -= dt;
    if (_trickOrTreatCooldown < 0.0f) _trickOrTreatCooldown = 0.0f;
  }
  if (_zombieCooldown > 0.0f) {
    _zombieCooldown -= dt;
    if (_zombieCooldown < 0.0f) _zombieCooldown = 0.0f;
  }
  if (_hellhoundCooldown > 0.0f) {
    _hellhoundCooldown -= dt;
    if (_hellhoundCooldown < 0.0f) _hellhoundCooldown = 0.0f;
  }
  if (_goblinCooldown > 0.0f) {
    _goblinCooldown -= dt;
    if (_goblinCooldown < 0.0f) _goblinCooldown = 0.0f;
  }

  if (_yardEvent.type == YARD_NONE) {
    bool skelUsingDoor = (_skeleton.phase == SKEL_DOOR_OPEN || _skeleton.phase == SKEL_DOOR_CLOSE);
    if (_trickOrTreatCooldown <= 0.0f && !skelUsingDoor) {
      startYardEvent(YARD_TRICK_OR_T);
      _trickOrTreatCooldown = randFloat(2640.0f, 2760.0f); // 45 min +/- 60s
    } else if (_zombieCooldown <= 0.0f) {
      startYardEvent(YARD_ZOMBIE);
      _zombieCooldown = randFloat(1740.0f, 1860.0f);       // 30 min +/- 60s
    } else if (_hellhoundCooldown <= 0.0f) {
      startYardEvent(YARD_HELLHOUND);
      _hellhoundCooldown = randFloat(540.0f, 660.0f);      // 10 min +/- 60s
    } else if (_goblinCooldown <= 0.0f) {
      startYardEvent(YARD_GOBLIN);
      _goblinCooldown = randFloat(270.0f, 330.0f);         // 5 min +/- 30s
    }
    return;
  }

  _yardEvent.phase += dt;

  if (_yardEvent.type == YARD_GOBLIN) {
    // Quick mischievous scamper with a brief crouched pause in the yard
    if (_yardEvent.subPhase == 0) {
      _yardEvent.x += _yardEvent.vx * dt;
      _yardEvent.timer -= dt;
      if (_yardEvent.timer <= 0.0f && _yardEvent.x > 14.0f && _yardEvent.x < 52.0f) {
        _yardEvent.subPhase = 1;
        _yardEvent.timer = randFloat(0.9f, 1.5f);
      }
    } else if (_yardEvent.subPhase == 1) {
      _yardEvent.timer -= dt;
      if (_yardEvent.timer <= 0.0f) {
        _yardEvent.subPhase = 2;
      }
    } else {
      _yardEvent.x += _yardEvent.vx * 1.15f * dt;
    }

    if ((_yardEvent.dir > 0 && _yardEvent.x > 72.0f) ||
        (_yardEvent.dir < 0 && _yardEvent.x < -8.0f)) {
      _yardEvent.type = YARD_NONE;
    }
  } else if (_yardEvent.type == YARD_ZOMBIE) {
    if (_yardEvent.subPhase == 0) {
      // Hand bursts out of the grave mound with flying dirt clods
      _yardEvent.timer -= dt;
      _sparkSpawnTimer -= dt;
      if (_sparkSpawnTimer <= 0.0f) {
        _sparkSpawnTimer = 0.25f;
        // Clods fly up from the grave mound's grass line
        spawnSpark(_yardEvent.x + randFloat(-2.0f, 2.0f),
                   static_cast<float>(_groundTop[_yardEvent.graveX]), -6.0f, 0.45f, COLOR_DIRT_CLOD);
      }
      if (_yardEvent.timer <= 0.0f) {
        _yardEvent.subPhase = 1;
        _yardEvent.progress = 0.0f;
      }
    } else if (_yardEvent.subPhase == 1) {
      // Slowly hauls itself straight up out of the dirt
      _yardEvent.progress += dt / 2.2f;
      if (_yardEvent.progress >= 1.0f) {
        _yardEvent.progress = 1.0f;
        _yardEvent.subPhase = 2;
      }
    } else {
      // Shambles slowly across the graveyard & yard
      _yardEvent.x += static_cast<float>(_yardEvent.dir) * 3.8f * dt;
      if (_yardEvent.x > 71.0f || _yardEvent.x < -8.0f) {
        _yardEvent.type = YARD_NONE;
      }
    }
  } else if (_yardEvent.type == YARD_TRICK_OR_T) {
    // 2 shoulder-height kids walk up to the haunted front door, knock, get candy, and leave!
    if (_yardEvent.subPhase == 0) {
      _yardEvent.x -= 6.5f * dt;
      if (_yardEvent.x <= static_cast<float>(DOOR_CX + 2)) {
        _yardEvent.x = static_cast<float>(DOOR_CX + 2);
        _yardEvent.subPhase = 1;
        _yardEvent.timer = 0.7f;
      }
    } else if (_yardEvent.subPhase == 1) {
      // Knocking & door creaking open
      _doorOpenAmount += dt * 2.4f;
      if (_doorOpenAmount > 1.0f) _doorOpenAmount = 1.0f;
      _yardEvent.timer -= dt;
      if (_yardEvent.timer <= 0.0f) {
        _yardEvent.subPhase = 2;
        _yardEvent.timer = 1.6f;
      }
    } else if (_yardEvent.subPhase == 2) {
      // Happy bounce receiving candy at open doorway
      _doorOpenAmount = 1.0f;
      _yardEvent.timer -= dt;
      if (_yardEvent.timer <= 0.0f) {
        _yardEvent.subPhase = 3;
        _yardEvent.dir = 1;
      }
    } else {
      // Door closes as they walk back right with their candy buckets
      if (_skeleton.phase != SKEL_DOOR_OPEN) {
        _doorOpenAmount -= dt * 2.2f;
        if (_doorOpenAmount < 0.0f) _doorOpenAmount = 0.0f;
      }
      _yardEvent.x += 7.2f * dt;
      if (_yardEvent.x > 74.0f) {
        _yardEvent.type = YARD_NONE;
      }
    }
  } else if (_yardEvent.type == YARD_HELLHOUND) {
    if (_yardEvent.subPhase == 0) {
      // Dramatic leap out from behind the right wall of the house (x=31 -> x=39)
      _yardEvent.progress += dt / 0.65f;
      if (_yardEvent.progress >= 1.0f) {
        _yardEvent.progress = 1.0f;
        _yardEvent.x = 39.0f;
        _yardEvent.y = static_cast<float>(GRAVEYARD_GROUND_Y); // Lands on the graveyard grass
        _yardEvent.subPhase = 1;
        _yardEvent.timer = 3.0f;
      } else {
        float t = _yardEvent.progress;
        _yardEvent.x = 31.0f + 8.0f * t;
        _yardEvent.y = static_cast<float>(GRAVEYARD_GROUND_Y) - sinf(t * PI_F) * 7.5f;
      }
    } else if (_yardEvent.subPhase == 1) {
      // Sits back and howls at the full moon!
      _yardEvent.timer -= dt;
      if (_yardEvent.timer <= 0.0f) {
        _yardEvent.subPhase = 2;
        _yardEvent.dir = -1;
        _yardEvent.progress = 0.0f;
      }
    } else {
      // Bounds back behind the haunted house
      _yardEvent.progress += dt / 0.65f;
      if (_yardEvent.progress >= 1.0f) {
        _yardEvent.type = YARD_NONE;
      } else {
        float t = _yardEvent.progress;
        _yardEvent.x = 39.0f - 8.5f * t;
        _yardEvent.y = static_cast<float>(GRAVEYARD_GROUND_Y) - sinf(t * PI_F) * 6.5f;
      }
    }
  }
}

void HauntedHouseClockface::updateHouseEvent(float dt)
{
  if (_spiderCooldown > 0.0f) {
    _spiderCooldown -= dt;
    if (_spiderCooldown < 0.0f) _spiderCooldown = 0.0f;
  }

  if (_houseEvent.type == HOUSE_NONE) {
    if (_eyePending) {
      _eyePending = false;
      startHouseEvent(HOUSE_EYE); // Every other hour
    } else if (_spiderCooldown <= 0.0f) {
      startHouseEvent(HOUSE_SPIDER);
      _spiderCooldown = randFloat(5340.0f, 5460.0f); // 1h 30m +/- 60s
    }
    return;
  }

  _houseEvent.phase += dt;

  if (_houseEvent.type == HOUSE_SPIDER) {
    if (_houseEvent.spiderPhase == SPIDER_CRAWL_ROOF) {
      // Creep around the house corner and crawl along the upper facade under the eaves
      _houseEvent.x += static_cast<float>(_houseEvent.spiderDir) * 6.0f * dt;
      _houseEvent.y = 26.0f + sinf(_houseEvent.phase * 3.0f) * 0.4f;
      bool reachedDrop = (_houseEvent.spiderDir > 0 && _houseEvent.x >= _houseEvent.dropX) ||
                         (_houseEvent.spiderDir < 0 && _houseEvent.x <= _houseEvent.dropX);
      if (reachedDrop) {
        _houseEvent.x = _houseEvent.dropX;
        _houseEvent.y = 26.0f;
        _houseEvent.anchorY = 24.0f;
        _houseEvent.spiderPhase = SPIDER_DROP_SILK;
      }
    } else if (_houseEvent.spiderPhase == SPIDER_DROP_SILK) {
      // Lower straight down the front wall on a silver silk thread
      _houseEvent.y += 9.5f * dt;
      if (_houseEvent.y >= 41.0f) {
        _houseEvent.y = 41.0f;
        _houseEvent.spiderPhase = SPIDER_DANGLE;
        _houseEvent.timer = 2.0f;
      }
    } else if (_houseEvent.spiderPhase == SPIDER_DANGLE) {
      _houseEvent.timer -= dt;
      if (_houseEvent.timer <= 0.0f) {
        _houseEvent.spiderPhase = SPIDER_CLIMB_UP;
      }
    } else if (_houseEvent.spiderPhase == SPIDER_CLIMB_UP) {
      _houseEvent.y -= 10.5f * dt;
      if (_houseEvent.y <= 26.0f) {
        _houseEvent.y = 26.0f;
        _houseEvent.spiderPhase = SPIDER_EXIT;
      }
    } else {
      // Crawl across the wall and wrap cleanly around the opposite corner of the house
      _houseEvent.x += static_cast<float>(_houseEvent.spiderDir) * 7.0f * dt;
      if (_houseEvent.y < 32.0f) {
        _houseEvent.y += 1.4f * dt;
      }
      if ((_houseEvent.spiderDir > 0 && _houseEvent.x > 40.5f) ||
          (_houseEvent.spiderDir < 0 && _houseEvent.x < -3.5f)) {
        _houseEvent.type = HOUSE_NONE;
      }
    }
  } else if (_houseEvent.type == HOUSE_EYE) {
    if (_houseEvent.eyePhase == EYE_MORPH_IN) {
      _houseEvent.morph += dt / 1.15f;
      if (_houseEvent.morph >= 1.0f) {
        _houseEvent.morph = 1.0f;
        _houseEvent.eyePhase = EYE_LOOKING;
        _houseEvent.timer = 5.4f;
        _houseEvent.gazeTimer = 0.2f;
        _houseEvent.blinkTimer = 0.0f;
      }
    } else if (_houseEvent.eyePhase == EYE_LOOKING) {
      _houseEvent.timer -= dt;
      if (_houseEvent.blinkTimer > 0.0f) {
        _houseEvent.blinkTimer -= dt;
      }

      // If the skeleton is visible, lock the giant eye's pupil directly onto it!
      if (_skeleton.phase == SKEL_WALKING || _skeleton.phase == SKEL_PAUSING ||
          _skeleton.phase == SKEL_SCARED || _skeleton.phase == SKEL_RUNNING_AWAY) {
        float dx = (_skeleton.x - static_cast<float>(EYE_CX)) / 24.0f;
        if (dx < -1.0f) dx = -1.0f;
        if (dx > 1.0f) dx = 1.0f;
        _houseEvent.targetLookX = dx;
        _houseEvent.targetLookY = 0.85f;
      } else {
        _houseEvent.gazeTimer -= dt;
        if (_houseEvent.gazeTimer <= 0.0f) {
          _houseEvent.gazeTimer = randFloat(0.75f, 1.35f);
          _houseEvent.targetLookX = randFloat(-1.0f, 1.0f);
          _houseEvent.targetLookY = randFloat(-0.6f, 0.85f);
          if (random(0, 4) == 0) {
            _houseEvent.blinkTimer = 0.16f;
          }
        }
      }

      // Smooth rapid eye saccade toward target
      float step = 9.0f * dt;
      if (step > 1.0f) step = 1.0f;
      _houseEvent.lookX += (_houseEvent.targetLookX - _houseEvent.lookX) * step;
      _houseEvent.lookY += (_houseEvent.targetLookY - _houseEvent.lookY) * step;

      if (_houseEvent.timer <= 0.0f) {
        _houseEvent.eyePhase = EYE_MORPH_OUT;
      }
    } else {
      // Morph back into the 3 normal upper windows
      _houseEvent.morph -= dt / 1.15f;
      if (_houseEvent.morph <= 0.0f) {
        _houseEvent.morph = 0.0f;
        _houseEvent.type = HOUSE_NONE;
      }
    }
  }
}

void HauntedHouseClockface::updateGhost(float dt)
{
  if (!_ghost.active) return;

  _ghost.phase += dt;
  _ghost.y -= 4.2f * dt;
  _ghost.x = _ghost.baseX + sinf(_ghost.phase * 2.6f) * 2.2f;

  if (_ghost.phase < 1.0f) {
    _ghost.alpha = _ghost.phase;
  } else if (_ghost.y < 18.0f) {
    _ghost.alpha = (_ghost.y - 6.0f) / 12.0f;
  } else {
    _ghost.alpha = 1.0f;
  }
  if (_ghost.alpha < 0.0f) _ghost.alpha = 0.0f;
  if (_ghost.alpha > 1.0f) _ghost.alpha = 1.0f;

  if (_ghost.y < 5.0f) _ghost.active = false;
}

void HauntedHouseClockface::updateLightning(float dt)
{
  // Lightning triggers strictly on every hour rollover via updateAtmosphere()
  if (!_lightning.active) {
    return;
  }

  _lightning.timer += dt;
  float t = _lightning.timer;
  if (t < 0.09f) {
    _lightning.intensity = 0.72f;
  } else if (t < 0.16f) {
    _lightning.intensity = 0.12f;
  } else if (t < 0.28f) {
    _lightning.intensity = 1.0f;
  } else if (t < 0.58f) {
    _lightning.intensity = 1.0f - (t - 0.28f) / 0.30f;
    if (_lightning.intensity < 0.0f) _lightning.intensity = 0.0f;
  } else {
    _lightning.active = false;
    _lightning.intensity = 0.0f;
  }
}

void HauntedHouseClockface::updateMoonPhase(const TimeSnapshot &snap)
{
  if (snap.day == _lastMoonDay && snap.hour == _lastMoonHour) {
    return;
  }
  _lastMoonDay = snap.day;
  _lastMoonHour = snap.hour;
  _moonPhase = computeAstronomicalMoonPhase(snap);
  rebuildMoonSprite();
}

void HauntedHouseClockface::rebuildMoonSprite()
{
  // Precompute the 15x15 3D-lit lunar disc + halo once per hour (zero sqrtf/sinf/cosf per frame!)
  const float moonR = 5.55f;
  const float theta = _moonPhase * 2.0f * PI_F;
  const float sx = (_southernHemisphere ? -1.0f : 1.0f) * sinf(theta);
  const float sz = -cosf(theta);
  const float illum = 0.5f * (1.0f - cosf(theta));
  const uint8_t haloAlpha = clampU8(30.0f + illum * 115.0f);

  auto isCrater = [](int16_t dx, int16_t dy) -> bool {
    return (dx == -3 && dy == -1) || (dx == -2 && dy == 0) || (dx == -1 && dy == 0) ||
           (dx == 2 && dy == 1)   || (dx == 3 && dy == 2)  ||
           (dx == 1 && dy == 3)   || (dx == -2 && dy == 3);
  };

  for (int16_t dy = -7; dy <= 7; ++dy) {
    int16_t rowOff = (dy + 7) * MOON_DIAM;
    for (int16_t dx = -7; dx <= 7; ++dx) {
      int16_t idx = rowOff + (dx + 7);
      int16_t d2 = dx * dx + dy * dy;
      if (d2 <= 30) {
        float nx = static_cast<float>(dx) / moonR;
        float ny = static_cast<float>(dy) / moonR;
        float nzSq = 1.0f - nx * nx - ny * ny;
        float nz = (nzSq > 0.0f) ? sqrtf(nzSq) : 0.0f;

        float dot = nx * sx + nz * sz;
        uint16_t litCol = isCrater(dx, dy)
                          ? COLOR_MOON_CRATER
                          : ((dx <= -1 && dy <= -1) ? COLOR_MOON_BRIGHT : COLOR_MOON_BODY);

        if (dot >= 0.10f) {
          _moonDisc[idx] = litCol;
        } else if (dot <= -0.10f) {
          _moonDisc[idx] = COLOR_MOON_DARK;
        } else {
          uint8_t a = clampU8(((dot + 0.10f) / 0.20f) * 255.0f);
          _moonDisc[idx] = blend565(COLOR_MOON_DARK, litCol, a);
        }
        _moonHaloAlpha[idx] = 255U;
      } else if (d2 <= 48) {
        _moonDisc[idx] = COLOR_MOON_HALO;
        _moonHaloAlpha[idx] = haloAlpha;
      } else {
        _moonDisc[idx] = 0;
        _moonHaloAlpha[idx] = 0U;
      }
    }
  }
}

void HauntedHouseClockface::renderSkyAndMoon()
{
  uint8_t flashAlpha = clampU8(_lightning.intensity * 150.0f);

  // Fill only sky rows (y=0..SKY_ROWS-1); renderGround() fills all rows below groundTop
  for (int16_t y = 0; y < SKY_ROWS; ++y) {
    uint16_t col = _skyColors[y];
    if (flashAlpha > 0) {
      col = blend565(col, COLOR_LIGHTNING_SKY, flashAlpha);
    }
    int row = y * MATRIX_SIZE;
    for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
      _fb[row + x] = col;
    }
  }

  for (uint8_t i = 0; i < STAR_COUNT; ++i) {
    const Star &s = _stars[i];
    uint8_t a = clampU8((0.5f + 0.5f * sinf(s.phase)) * 255.0f);
    setFbPixel(s.x, s.y, blend565(COLOR_STAR_DIM, COLOR_STAR_BRIGHT, a));
  }

  // Blit precomputed moon + halo sprite (zero trig/sqrt per frame)
  for (int16_t dy = -7; dy <= 7; ++dy) {
    int16_t rowOff = (dy + 7) * MOON_DIAM;
    int16_t py = MOON_Y + dy;
    for (int16_t dx = -7; dx <= 7; ++dx) {
      int16_t idx = rowOff + (dx + 7);
      uint8_t a = _moonHaloAlpha[idx];
      if (a == 255U) {
        setFbPixel(MOON_X + dx, py, _moonDisc[idx]);
      } else if (a > 0U) {
        blendFbPixel(MOON_X + dx, py, _moonDisc[idx], a);
      }
    }
  }
}

void HauntedHouseClockface::renderLightningBolt()
{
  if (!_lightning.active || _lightning.intensity < 0.35f) return;

  uint8_t coreAlpha = clampU8(_lightning.intensity * 255.0f);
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

void HauntedHouseClockface::renderSmokeAndSparks()
{
  for (uint8_t i = 0; i < SMOKE_COUNT; ++i) {
    if (!_smoke[i].active || _smoke[i].maxLife <= 0.0f) continue;
    float frac = _smoke[i].life / _smoke[i].maxLife;
    uint8_t alpha = clampU8((1.0f - frac) * 150.0f);
    int16_t sx = static_cast<int16_t>(roundf(_smoke[i].x));
    int16_t sy = static_cast<int16_t>(roundf(_smoke[i].y));
    blendFbPixel(sx, sy, COLOR_SMOKE, alpha);
    if (frac > 0.35f) {
      blendFbPixel(sx + 1, sy, COLOR_SMOKE, static_cast<uint8_t>((static_cast<uint16_t>(alpha) * 2U) / 3U));
    }
  }

  for (uint8_t i = 0; i < SPARK_COUNT; ++i) {
    if (!_sparks[i].active || _sparks[i].maxLife <= 0.0f) continue;
    float frac = _sparks[i].life / _sparks[i].maxLife;
    uint8_t alpha = clampU8((1.0f - frac) * 230.0f);
    int16_t px = static_cast<int16_t>(roundf(_sparks[i].x));
    int16_t py = static_cast<int16_t>(roundf(_sparks[i].y));
    blendFbPixel(px, py, _sparks[i].color, alpha);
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
      paneCol = blend565(COLOR_WIN_WARM_LOW, COLOR_WIN_WARM_MID, clampU8((flick / 0.45f) * 255.0f));
    } else {
      paneCol = blend565(COLOR_WIN_WARM_MID, COLOR_WIN_WARM_HI, clampU8(((flick - 0.45f) / 0.55f) * 255.0f));
    }
  } else if (ws.mode == WIN_GREEN) {
    float pulse = 0.5f + 0.5f * sinf(ws.flickerPhase * 0.8f);
    paneCol = blend565(COLOR_WIN_GREEN_LO, COLOR_WIN_GREEN_HI, clampU8(pulse * 255.0f));
  }
  uint16_t bottomPaneCol = (ws.mode == WIN_WARM) ? blend565(paneCol, COLOR_WIN_WARM_HI, 70) : paneCol;

  int16_t midX = x + w / 2;
  int16_t midY = y + h / 2;
  for (int16_t py = y; py < y + h; ++py) {
    uint16_t rowPaneCol = (py >= y + h - 2) ? bottomPaneCol : paneCol;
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
        setFbPixel(px, py, rowPaneCol);
      }
    }
  }

  if (ws.mode == WIN_EYES && w >= 5 && h >= 5) {
    bool blink = (fmodf(_animTime + ws.flickerPhase, 3.2f) > 3.0f);
    if (!blink) {
      setFbPixel(x + 1, y + h - 2, COLOR_PEEK_EYE);
      setFbPixel(x + 3, y + h - 2, COLOR_PEEK_EYE);
    }
  }

  for (int16_t px = x - 1; px <= x + w; ++px) {
    setFbPixel(px, y + h, COLOR_WIN_FRAME);
  }
}

void HauntedHouseClockface::renderHouse()
{
  uint8_t flashA = clampU8(_lightning.intensity * 100.0f);
  uint16_t wallBase    = blend565(COLOR_WALL_BASE,    COLOR_LIGHTNING, flashA / 2);
  uint16_t wallPlank   = blend565(COLOR_WALL_PLANK,   COLOR_LIGHTNING, flashA / 3);
  uint16_t wallTrim    = blend565(COLOR_WALL_TRIM,    COLOR_LIGHTNING, flashA / 2);
  uint16_t wallMoon    = blend565(COLOR_WALL_MOONRIM, COLOR_LIGHTNING, flashA);
  uint16_t roofDark    = blend565(COLOR_ROOF_DARK,    COLOR_LIGHTNING, flashA / 3);
  uint16_t roofShingle = blend565(COLOR_ROOF_SHINGLE, COLOR_LIGHTNING, flashA / 2);
  uint16_t roofMoon    = blend565(COLOR_ROOF_MOONRIM, COLOR_LIGHTNING, flashA);

  // 1. Crooked Chimney
  for (int16_t x = 29; x <= 34; ++x) {
    setFbPixel(x, 10, COLOR_CHIMNEY);
    setFbPixel(x, 11, COLOR_CHIMNEY_DARK);
  }
  for (int16_t y = 12; y <= 21; ++y) {
    int16_t lean = (y <= 15) ? 1 : 0;
    for (int16_t x = 29 + lean; x <= 32 + lean; ++x) {
      uint16_t col = ((x + y) & 1) ? COLOR_CHIMNEY : COLOR_CHIMNEY_DARK;
      if (x == 32 + lean) col = blend565(col, roofMoon, 95);
      setFbPixel(x, y, col);
    }
  }

  // 2. Main House Walls (x=11..35, y=24..52)
  for (int16_t y = 24; y <= 52; ++y) {
    bool isPlankLine = ((y - 24) % 3 == 0);
    for (int16_t x = 11; x <= 35; ++x) {
      uint16_t col = isPlankLine ? wallPlank : wallBase;
      if (x == 11) col = wallTrim;
      else if (x == 35) col = wallMoon;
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
  setFbPixel(23, 7, wallMoon);
  setFbPixel(23, 8, roofMoon);
  setFbPixel(23, 9, roofMoon);

  // 4. Left Witch-Hat Turret / Spire (x=2..10, wall y=21..52, spire y=8..20)
  for (int16_t y = 21; y <= 52; ++y) {
    bool isPlankLine = ((y - 21) % 3 == 0);
    for (int16_t x = 2; x <= 10; ++x) {
      uint16_t col = isPlankLine ? wallPlank : wallBase;
      if (x == 2) col = wallTrim;
      else if (x == 10) col = COLOR_WALL_SHADOW;
      setFbPixel(x, y, col);
    }
  }
  setFbPixel(6, 5, wallMoon);
  setFbPixel(6, 6, roofMoon);
  setFbPixel(6, 7, roofMoon);
  for (int16_t y = 8; y <= 20; ++y) {
    int16_t dy = y - 8;
    int16_t halfW = (dy * 5) / 11;
    if (y >= 19) halfW = 5;
    int16_t lx = 6 - halfW;
    int16_t rx = 6 + halfW;
    for (int16_t x = lx; x <= rx; ++x) {
      uint16_t col = ((x + y) & 1) ? roofDark : roofShingle;
      if (x == rx) col = roofMoon;
      setFbPixel(x, y, col);
    }
  }

  // 5. House Windows (when the Giant Eye morph is active, the 3 upper main-house windows
  //    — attic, 2nd-floor left, 2nd-floor right — morph into the giant eye!)
  bool eyeMorphActive = (_houseEvent.type == HOUSE_EYE && _houseEvent.morph > 0.01f);

  // Turret window + lower arrow-slit
  drawWindow(4, 24, 5, 7, true, true, _windows[0]);
  for (int16_t y = 41; y <= 45; ++y) {
    setFbPixel(5, y, COLOR_WIN_FRAME);
    setFbPixel(6, y, COLOR_WIN_DARK);
    setFbPixel(7, y, COLOR_WIN_FRAME);
  }

  if (!eyeMorphActive) {
    // Attic gable arched 5x6 window (Window 1)
    drawWindow(21, 16, 5, 6, true, true, _windows[1]);
    // 2nd floor left 5x6 paned window (Window 2) + shutters
    for (int16_t y = 26; y <= 31; ++y) {
      setFbPixel(12, y, COLOR_WIN_SHUTTER);
      setFbPixel(18, y, COLOR_WIN_SHUTTER);
    }
    drawWindow(13, 26, 5, 6, false, true, _windows[2]);
    // 2nd floor right 5x6 paned window (Window 3) + shutters
    for (int16_t y = 26; y <= 31; ++y) {
      setFbPixel(28, y, COLOR_WIN_SHUTTER);
      setFbPixel(34, y, COLOR_WIN_SHUTTER);
    }
    drawWindow(29, 26, 5, 6, false, true, _windows[3]);
  }

  // 1st floor windows (always stay normal)
  drawWindow(13, 41, 4, 6, false, false, _windows[4]);
  drawWindow(30, 41, 4, 6, false, false, _windows[5]);

  // 6. Front Porch, Pediment, Pillars & Creaking Arched Front Door (centered at x=23)
  for (int16_t x = 21; x <= 25; ++x) setFbPixel(x, 36, roofMoon);
  for (int16_t x = 18; x <= 28; ++x) {
    setFbPixel(x, 37, roofMoon);
    setFbPixel(x, 38, roofDark);
  }
  for (int16_t y = 39; y <= 52; ++y) {
    setFbPixel(19, y, wallTrim);
    setFbPixel(27, y, wallMoon);
  }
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
        if (y == 45 && x > 20 && x < 26) col = COLOR_DOOR_DARK;
        setFbPixel(x, y, col);
      }
    }
  }
  if (!doorAjar) {
    setFbPixel(25, 47, COLOR_DOOR_KNOB);
  } else {
    for (int16_t y = 41; y <= 52; ++y) {
      setFbPixel(20, y, COLOR_DOOR_WOOD);
      setFbPixel(21, y, COLOR_DOOR_DARK);
    }
  }
  for (int16_t x = 18; x <= 28; ++x) {
    setFbPixel(x, 53, COLOR_PORCH_STEP);
  }
}

void HauntedHouseClockface::renderHouseEye()
{
  if (_houseEvent.type != HOUSE_EYE || _houseEvent.morph <= 0.01f) return;

  float m = _houseEvent.morph;

  // Stage A (0..0.55): the 3 upper glowing windows pull inward and fuse at (EYE_CX, EYE_CY)
  if (m < 0.55f) {
    float t = m / 0.55f;
    float ease = t * t * (3.0f - 2.0f * t);
    auto drawSlidingBlob = [this](float cx, float cy, float rx, float ry, uint16_t col) {
      int16_t ix = static_cast<int16_t>(roundf(cx));
      int16_t iy = static_cast<int16_t>(roundf(cy));
      int16_t irx = static_cast<int16_t>(ceilf(rx));
      int16_t iry = static_cast<int16_t>(ceilf(ry));
      for (int16_t dy = -iry; dy <= iry; ++dy) {
        for (int16_t dx = -irx; dx <= irx; ++dx) {
          float nx = static_cast<float>(dx) / rx;
          float ny = static_cast<float>(dy) / ry;
          if (nx * nx + ny * ny <= 1.0f) {
            setFbPixel(ix + dx, iy + dy, col);
          }
        }
      }
    };

    uint16_t glow = blend565(COLOR_WIN_WARM_MID, COLOR_EYE_SCLERA, clampU8(ease * 255.0f));
    // Attic window (23, 19) -> (23, 26)
    drawSlidingBlob(23.0f, 19.0f + 7.0f * ease, 2.4f + 1.5f * ease, 2.8f - 0.6f * ease, glow);
    // 2nd-left window (15, 28.5) -> (20, 26)
    drawSlidingBlob(15.0f + 5.0f * ease, 28.5f - 2.5f * ease, 2.6f + 1.4f * ease, 2.8f - 0.6f * ease, glow);
    // 2nd-right window (31, 28.5) -> (26, 26)
    drawSlidingBlob(31.0f - 5.0f * ease, 28.5f - 2.5f * ease, 2.6f + 1.4f * ease, 2.8f - 0.6f * ease, glow);
    return;
  }

  // Stage B (0.55..1.0): Giant almond-shaped glowing monster eye opens wide & looks around!
  float open = (m - 0.55f) / 0.45f;
  if (_houseEvent.blinkTimer > 0.0f) {
    open = 0.15f; // Quick eerie blink
  }
  const float maxHalfW = 9.5f;
  const float maxHalfH = 5.2f * open;

  // Pupil offset controlled by lookX/lookY
  float pupilCx = static_cast<float>(EYE_CX) + _houseEvent.lookX * 3.6f;
  float pupilCy = static_cast<float>(EYE_CY) + _houseEvent.lookY * 1.6f;

  for (int16_t dy = -6; dy <= 6; ++dy) {
    for (int16_t dx = -10; dx <= 10; ++dx) {
      float ax = fabsf(static_cast<float>(dx)) / maxHalfW;
      if (ax > 1.0f) continue;
      // Pointed almond eye curve: height tapers smoothly to sharp corners at +/-maxHalfW
      float lidY = maxHalfH * (1.0f - ax * ax);
      float ady = fabsf(static_cast<float>(dy));
      if (ady <= lidY + 1.0f) {
        int16_t px = EYE_CX + dx;
        int16_t py = EYE_CY + dy;
        if (ady > lidY) {
          // Dark fleshy/shadowed eyelid rim
          setFbPixel(px, py, COLOR_EYE_LID);
        } else {
          // Inside sclera + crimson iris + black cat-slit/round pupil + specular glint
          float pdx = static_cast<float>(px) - pupilCx;
          float pdy = static_cast<float>(py) - pupilCy;
          float pDistSq = pdx * pdx + pdy * pdy;
          if (open > 0.35f && (pdx * pdx * 2.2f + pdy * pdy * 0.75f) <= 3.6f) {
            setFbPixel(px, py, COLOR_BLACK); // Piercing vertical slit pupil
          } else if (open > 0.35f && pDistSq <= 10.5f) {
            setFbPixel(px, py, COLOR_EYE_IRIS); // Fiery red iris
          } else {
            // Glowing yellow sclera with subtle edge shading/veins
            uint16_t col = (ax > 0.72f || ady > lidY - 0.9f) ? COLOR_EYE_VEIN : COLOR_EYE_SCLERA;
            setFbPixel(px, py, col);
          }
        }
      }
    }
  }
  // Crisp white eye-catch glint
  if (open > 0.5f) {
    setFbPixel(static_cast<int16_t>(roundf(pupilCx)) - 1,
               static_cast<int16_t>(roundf(pupilCy)) - 1, COLOR_EYE_GLINT);
  }
}

void HauntedHouseClockface::renderSpider()
{
  if (_houseEvent.type != HOUSE_SPIDER) return;

  int16_t cx = static_cast<int16_t>(roundf(_houseEvent.x));
  int16_t cy = static_cast<int16_t>(roundf(_houseEvent.y));
  bool dangling = (_houseEvent.spiderPhase == SPIDER_DROP_SILK ||
                   _houseEvent.spiderPhase == SPIDER_DANGLE ||
                   _houseEvent.spiderPhase == SPIDER_CLIMB_UP);
  if (dangling) {
    int16_t topY = static_cast<int16_t>(roundf(_houseEvent.anchorY));
    for (int16_t y = topY; y < cy - 2; ++y) {
      blendFbPixel(cx, y, COLOR_SPIDER_SILK, 175);
    }
  }

  // Clip spider strictly to the house walls (x=2..35, y=21..52) so it visibly
  // crawls around the side edges of the house instead of floating in open sky
  auto setSpiderPixel = [this](int16_t px, int16_t py, uint16_t col) {
    if (px < 2 || px > 35 || py > 52) return;
    int16_t minY = (px <= 10) ? 21 : 23;
    if (py < minY) return;
    setFbPixel(px, py, col);
  };

  int8_t legAlt = (static_cast<int>(_houseEvent.phase * 10.0f) & 1) ? 1 : 0;

  // 8 articulated legs (4 per side)
  const int8_t legDy[4] = { -2, -1, 1, 2 };
  for (int i = 0; i < 4; ++i) {
    int8_t shift = ((i + legAlt) & 1) ? -1 : 1;
    // Left legs
    setSpiderPixel(cx - 2, cy + legDy[i], COLOR_SPIDER_LEG);
    setSpiderPixel(cx - 3, cy + legDy[i] + shift, COLOR_SPIDER_LEG);
    setSpiderPixel(cx - 4, cy + legDy[i] + shift + (i >= 2 ? 1 : 0), COLOR_SPIDER_HI);
    // Right legs
    setSpiderPixel(cx + 2, cy + legDy[i], COLOR_SPIDER_LEG);
    setSpiderPixel(cx + 3, cy + legDy[i] - shift, COLOR_SPIDER_LEG);
    setSpiderPixel(cx + 4, cy + legDy[i] - shift + (i >= 2 ? 1 : 0), COLOR_SPIDER_HI);
  }

  // Plump dark body + purple sheen + crimson hourglass mark + glowing red eyes
  for (int16_t dy = -2; dy <= 1; ++dy) {
    for (int16_t dx = -1; dx <= 1; ++dx) {
      setSpiderPixel(cx + dx, cy + dy, (dy == -2 && dx == 0) ? COLOR_SPIDER_HI : COLOR_SPIDER_BODY);
    }
  }
  setSpiderPixel(cx, cy - 1, COLOR_SPIDER_MARK);
  setSpiderPixel(cx - 1, cy + 2, COLOR_HOUND_EYE);
  setSpiderPixel(cx + 1, cy + 2, COLOR_HOUND_EYE);
}

void HauntedHouseClockface::renderGravestones()
{
  uint8_t flashA = clampU8(_lightning.intensity * 90.0f);
  uint16_t stoneBody  = blend565(COLOR_STONE_BODY,  COLOR_LIGHTNING, flashA);
  uint16_t stoneLight = blend565(COLOR_STONE_LIGHT, COLOR_LIGHTNING, flashA);
  uint16_t stoneDark  = blend565(COLOR_STONE_DARK,  COLOR_LIGHTNING, flashA / 2);

  // Stone coordinates below are the original layout; the whole graveyard is
  // drawn GRAVEYARD_RAISE rows higher so it clears the date pill.
  auto setStonePixel = [this](int16_t x, int16_t y, uint16_t color) {
    setFbPixel(x, y - GRAVEYARD_RAISE, color);
  };

  // --- Gravestone 1 (Left: classic rounded-arch tombstone at x=40..48, y=42..54 before GRAVEYARD_RAISE) ---
  for (int16_t x = 42; x <= 46; ++x) {
    setStonePixel(x, 42, (x == 46) ? stoneLight : ((x == 42) ? stoneDark : stoneBody));
  }
  for (int16_t x = 41; x <= 47; ++x) {
    setStonePixel(x, 43, (x == 47) ? stoneLight : ((x == 41) ? stoneDark : stoneBody));
  }
  for (int16_t y = 44; y <= 53; ++y) {
    for (int16_t x = 40; x <= 48; ++x) {
      uint16_t col = stoneBody;
      if (x == 40) col = stoneDark;
      else if (x == 48) col = stoneLight;
      setStonePixel(x, y, col);
    }
  }
  setStonePixel(41, 44, COLOR_STONE_ETCH);
  setStonePixel(44, 45, COLOR_STONE_ETCH);
  setStonePixel(43, 46, COLOR_STONE_ETCH);
  setStonePixel(44, 46, COLOR_STONE_ETCH);
  setStonePixel(45, 46, COLOR_STONE_ETCH);
  setStonePixel(44, 47, COLOR_STONE_ETCH);
  setStonePixel(44, 48, COLOR_STONE_ETCH);
  for (int16_t x = 42; x <= 46; ++x) setStonePixel(x, 50, COLOR_STONE_ETCH);
  for (int16_t x = 43; x <= 45; ++x) setStonePixel(x, 52, COLOR_STONE_ETCH);
  setStonePixel(41, 52, COLOR_STONE_MOSS);
  for (int16_t x = 39; x <= 49; ++x) {
    setStonePixel(x, 54, (x == 40 || x == 46 || x == 47) ? COLOR_STONE_MOSS : stoneDark);
  }

  // --- Gravestone 2 (Right: tall Gothic cross headstone at x=53..61, y=38..54 before GRAVEYARD_RAISE) ---
  setStonePixel(57, 38, stoneLight);
  setStonePixel(57, 39, stoneBody);
  setStonePixel(55, 40, stoneDark);
  setStonePixel(56, 40, stoneBody);
  setStonePixel(57, 40, stoneBody);
  setStonePixel(58, 40, stoneBody);
  setStonePixel(59, 40, stoneLight);
  setStonePixel(57, 41, stoneBody);
  setStonePixel(57, 42, stoneBody);
  setStonePixel(57, 43, stoneBody);
  for (int16_t x = 55; x <= 59; ++x) {
    setStonePixel(x, 44, (x == 55) ? stoneDark : ((x == 59) ? stoneLight : stoneBody));
  }
  for (int16_t x = 54; x <= 60; ++x) {
    setStonePixel(x, 45, (x == 54) ? stoneDark : ((x == 60) ? stoneLight : stoneBody));
  }
  for (int16_t y = 46; y <= 53; ++y) {
    for (int16_t x = 53; x <= 61; ++x) {
      uint16_t col = stoneBody;
      if (x == 53) col = stoneDark;
      else if (x == 61) col = stoneLight;
      setStonePixel(x, y, col);
    }
  }
  for (int16_t x = 55; x <= 59; ++x) setStonePixel(x, 48, COLOR_STONE_ETCH);
  for (int16_t x = 55; x <= 59; ++x) setStonePixel(x, 50, COLOR_STONE_ETCH);
  for (int16_t x = 56; x <= 58; ++x) setStonePixel(x, 52, COLOR_STONE_ETCH);
  setStonePixel(54, 51, COLOR_STONE_MOSS);
  setStonePixel(54, 52, COLOR_STONE_MOSS);
  for (int16_t x = 52; x <= 62; ++x) {
    setStonePixel(x, 54, (x == 53 || x == 59 || x == 60) ? COLOR_STONE_MOSS : stoneDark);
  }
}

void HauntedHouseClockface::drawWitch(int16_t cx, int16_t cy, int8_t d, float phase)
{
  bool capeFlutter = (static_cast<int>(phase * 8.0f) & 1) != 0;

  // Long wooden broomstick (dx = -5..+5) + fanned golden straw bristles at rear
  for (int16_t dx = -4; dx <= 5; ++dx) {
    setFbPixel(cx + d * dx, cy + 2, COLOR_BROOM_WOOD);
  }
  setFbPixel(cx - d * 5, cy + 1, COLOR_BROOM_STRAW);
  setFbPixel(cx - d * 5, cy + 2, COLOR_BROOM_STRAW);
  setFbPixel(cx - d * 5, cy + 3, COLOR_BROOM_STRAW);
  setFbPixel(cx - d * 6, cy + 1, COLOR_BROOM_STRAW);
  setFbPixel(cx - d * 6, cy + 2, COLOR_BROOM_WOOD);
  setFbPixel(cx - d * 6, cy + 3, COLOR_BROOM_STRAW);

  // Witch cloak & trailing cape
  setFbPixel(cx - d * 3, cy + (capeFlutter ? 0 : 1), COLOR_WITCH_CLOAK);
  setFbPixel(cx - d * 2, cy,     COLOR_WITCH_CLOAK);
  setFbPixel(cx - d * 2, cy + 1, COLOR_WITCH_CLOAK);
  setFbPixel(cx - d * 1, cy,     COLOR_WITCH_CLOAK);
  setFbPixel(cx - d * 1, cy + 1, COLOR_WITCH_CLOAK);
  setFbPixel(cx,         cy,     COLOR_WITCH_CLOAK);
  setFbPixel(cx,         cy + 1, COLOR_WITCH_CLOAK);
  setFbPixel(cx + d * 1, cy + 1, COLOR_WITCH_CLOAK); // Hands gripping broom

  // Green witch face
  setFbPixel(cx + d * 1, cy - 1, COLOR_WITCH_SKIN);
  setFbPixel(cx + d * 2, cy - 1, COLOR_WITCH_SKIN);

  // Iconic pointed witch hat with purple band
  for (int16_t dx = -1; dx <= 3; ++dx) {
    setFbPixel(cx + d * dx, cy - 2, COLOR_WITCH_CLOAK); // Hat brim
  }
  setFbPixel(cx,         cy - 3, COLOR_WITCH_BAND);
  setFbPixel(cx + d * 1, cy - 3, COLOR_WITCH_BAND);
  setFbPixel(cx,         cy - 4, COLOR_WITCH_CLOAK);
  setFbPixel(cx + d * 1, cy - 4, COLOR_WITCH_CLOAK);
  setFbPixel(cx - d * 1, cy - 5, COLOR_WITCH_CLOAK); // Bent pointed tip!
}

void HauntedHouseClockface::drawRaven(int16_t cx, int16_t cy, int8_t d,
                                      bool flying, bool wingsUp, bool cawing)
{
  if (flying) {
    // Sleek raven in flight (larger & richer sheen than tiny bats)
    setFbPixel(cx - d * 2, cy,     COLOR_RAVEN_DARK);
    setFbPixel(cx - d * 1, cy,     COLOR_RAVEN_SHEEN);
    setFbPixel(cx,         cy,     COLOR_RAVEN_DARK);
    setFbPixel(cx + d * 1, cy,     COLOR_RAVEN_DARK);
    setFbPixel(cx + d * 2, cy,     COLOR_RAVEN_BEAK);
    if (wingsUp) {
      setFbPixel(cx - d * 1, cy - 1, COLOR_RAVEN_SHEEN);
      setFbPixel(cx,         cy - 1, COLOR_RAVEN_DARK);
      setFbPixel(cx - d * 2, cy - 2, COLOR_RAVEN_SHEEN);
      setFbPixel(cx + d * 1, cy - 2, COLOR_RAVEN_SHEEN);
    } else {
      setFbPixel(cx - d * 1, cy + 1, COLOR_RAVEN_SHEEN);
      setFbPixel(cx,         cy + 1, COLOR_RAVEN_DARK);
      setFbPixel(cx - d * 2, cy + 2, COLOR_RAVEN_SHEEN);
      setFbPixel(cx + d * 1, cy + 2, COLOR_RAVEN_SHEEN);
    }
    return;
  }

  // Perched raven silhouette sitting on top of the gravestone (feet at cy)
  setFbPixel(cx,         cy,     COLOR_RAVEN_BEAK);  // Claws gripping stone
  setFbPixel(cx - d * 2, cy,     COLOR_RAVEN_DARK);  // Tail feathers
  setFbPixel(cx - d * 1, cy - 1, COLOR_RAVEN_DARK);
  setFbPixel(cx,         cy - 1, COLOR_RAVEN_SHEEN);
  setFbPixel(cx + d * 1, cy - 1, COLOR_RAVEN_DARK);
  setFbPixel(cx - d * 1, cy - 2, COLOR_RAVEN_SHEEN); // Wing shoulder
  setFbPixel(cx,         cy - 2, COLOR_RAVEN_DARK);
  setFbPixel(cx + d * 1, cy - 2, COLOR_RAVEN_DARK);
  // Head + glinting eye + sharp beak
  setFbPixel(cx,         cy - 3, COLOR_RAVEN_DARK);
  setFbPixel(cx + d * 1, cy - 3, COLOR_EYE_GLINT);
  setFbPixel(cx + d * 2, cy - 3, COLOR_RAVEN_BEAK);
  if (cawing) {
    setFbPixel(cx + d * 2, cy - 2, COLOR_RAVEN_BEAK); // Open lower beak
    setFbPixel(cx + d * 4, cy - 4, COLOR_MIST);       // Tiny caw sound tick
  }
}

void HauntedHouseClockface::renderSkyEvent()
{
  if (_skyEvent.type == SKY_WITCH) {
    drawWitch(static_cast<int16_t>(roundf(_skyEvent.x)),
              static_cast<int16_t>(roundf(_skyEvent.y)),
              _skyEvent.dir, _skyEvent.phase);
  } else if (_skyEvent.type == SKY_RAVEN) {
    bool flying = (_skyEvent.ravenPhase != RAVEN_PERCHED);
    bool wingsUp = sinf(_skyEvent.phase * 13.0f) > 0.0f;
    bool cawing = (!flying && _skyEvent.cawTimer <= 0.0f && _skyEvent.cawTimer > -0.35f);
    drawRaven(static_cast<int16_t>(roundf(_skyEvent.x)),
              static_cast<int16_t>(roundf(_skyEvent.y)),
              _skyEvent.dir, flying, wingsUp, cawing);
  }
}

void HauntedHouseClockface::renderGhost()
{
  if (!_ghost.active || _ghost.alpha <= 0.02f) return;

  int16_t gx = static_cast<int16_t>(roundf(_ghost.x));
  int16_t gy = static_cast<int16_t>(roundf(_ghost.y));
  uint8_t aBody = clampU8(_ghost.alpha * 185.0f);
  uint8_t aCore = clampU8(_ghost.alpha * 225.0f);
  bool tailWave = (static_cast<int>(_ghost.phase * 6.0f) & 1) != 0;

  for (int16_t dx = -1; dx <= 1; ++dx) blendFbPixel(gx + dx, gy - 4, COLOR_GHOST_GLOW, aBody);
  for (int16_t dx = -2; dx <= 2; ++dx) {
    blendFbPixel(gx + dx, gy - 3, (dx >= -1 && dx <= 1) ? COLOR_GHOST_CORE : COLOR_GHOST_GLOW, aCore);
  }
  for (int16_t dy = -2; dy <= 1; ++dy) {
    for (int16_t dx = -3; dx <= 3; ++dx) {
      bool core = (dx >= -1 && dx <= 1 && dy <= 0);
      blendFbPixel(gx + dx, gy + dy, core ? COLOR_GHOST_CORE : COLOR_GHOST_GLOW, core ? aCore : aBody);
    }
  }
  if (_ghost.alpha > 0.35f) {
    blendFbPixel(gx - 1, gy - 2, COLOR_BLACK, aCore);
    blendFbPixel(gx + 1, gy - 2, COLOR_BLACK, aCore);
    blendFbPixel(gx,     gy,     COLOR_BLACK, static_cast<uint8_t>(aCore * 3 / 4));
  }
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
        col = (h < 5) ? COLOR_GRASS_TOP : COLOR_GRASS_DARK;
      } else if (h == 0) {
        col = COLOR_SOIL_LIGHT;
      } else if (h == 1 || h == 2) {
        col = COLOR_SOIL_DARK;
      }
      _fb[y * MATRIX_SIZE + x] = col;
    }
  }

  const int16_t tuftX[] = { 1, 37, 50, 51, 63 };
  for (uint8_t i = 0; i < sizeof(tuftX) / sizeof(tuftX[0]); ++i) {
    int16_t tx = tuftX[i];
    setFbPixel(tx, _groundTop[tx] - 1, COLOR_GRASS_TOP);
  }

  setFbPixel(22, 54, COLOR_PATH_STONE); setFbPixel(23, 54, COLOR_PATH_STONE); setFbPixel(24, 54, COLOR_PATH_STONE);
  setFbPixel(28, 54, COLOR_PATH_STONE); setFbPixel(29, 54, COLOR_PATH_STONE);
  setFbPixel(34, 55, COLOR_PATH_STONE); setFbPixel(35, 55, COLOR_PATH_STONE);
  // Graveyard path stones (raised with the graveyard ground)
  const int16_t graveyardPathY = 56 - GRAVEYARD_RAISE;
  setFbPixel(42, graveyardPathY, COLOR_PATH_STONE); setFbPixel(43, graveyardPathY, COLOR_PATH_STONE);
  setFbPixel(50, graveyardPathY, COLOR_PATH_STONE); setFbPixel(51, graveyardPathY, COLOR_PATH_STONE);
}

void HauntedHouseClockface::drawGoblin(int16_t cx, int16_t footY, int8_t d, uint8_t frame, bool paused)
{
  int16_t bob = (!paused && (frame & 1)) ? -1 : 0;
  int16_t by = footY + bob;

  // Stubby scampering legs
  if (paused || (frame & 1) == 0) {
    setFbPixel(cx - d * 1, footY - 1, COLOR_GOBLIN_DARK);
    setFbPixel(cx - d * 1, footY,     COLOR_GOBLIN_SKIN);
    setFbPixel(cx + d * 1, footY - 1, COLOR_GOBLIN_SKIN);
    setFbPixel(cx + d * 2, footY,     COLOR_GOBLIN_SKIN);
  } else {
    setFbPixel(cx - d * 2, footY,     COLOR_GOBLIN_DARK);
    setFbPixel(cx - d * 1, footY - 1, COLOR_GOBLIN_DARK);
    setFbPixel(cx + d * 1, footY - 1, COLOR_GOBLIN_SKIN);
    setFbPixel(cx + d * 1, footY,     COLOR_GOBLIN_SKIN);
  }

  // Hunched ragged brown tunic (y = by-4 .. by-2)
  for (int16_t dy = -4; dy <= -2; ++dy) {
    setFbPixel(cx - d * 1, by + dy, COLOR_GOBLIN_TUNIC);
    setFbPixel(cx,         by + dy, COLOR_GOBLIN_TUNIC);
    setFbPixel(cx + d * 1, by + dy, (dy == -2) ? COLOR_DOOR_DARK : COLOR_GOBLIN_TUNIC);
  }

  // Pointy-eared green goblin head (y = by-7 .. by-5)
  setFbPixel(cx - d * 2, by - 7, COLOR_GOBLIN_SKIN); // Back pointy ear
  setFbPixel(cx - d * 1, by - 6, COLOR_GOBLIN_DARK);
  setFbPixel(cx,         by - 7, COLOR_GOBLIN_SKIN);
  setFbPixel(cx + d * 1, by - 7, COLOR_GOBLIN_SKIN);
  setFbPixel(cx,         by - 6, COLOR_GOBLIN_SKIN);
  setFbPixel(cx + d * 1, by - 6, COLOR_GOBLIN_EYE);  // Mischievous glowing eye
  setFbPixel(cx + d * 2, by - 6, COLOR_GOBLIN_SKIN); // Pointed nose
  setFbPixel(cx,         by - 5, COLOR_GOBLIN_DARK);
  setFbPixel(cx + d * 1, by - 5, COLOR_GOBLIN_SKIN);

  // Raised tiny wooden club waved in front
  int16_t clubLift = (paused && ((static_cast<int>(_animTime * 8.0f) & 1) != 0)) ? -1 : 0;
  setFbPixel(cx + d * 2, by - 4 + clubLift, COLOR_GOBLIN_SKIN);
  setFbPixel(cx + d * 3, by - 5 + clubLift, COLOR_BROOM_WOOD);
  setFbPixel(cx + d * 3, by - 6 + clubLift, COLOR_BROOM_WOOD);
}

void HauntedHouseClockface::drawZombie(int16_t cx, int16_t footY, int8_t d, uint8_t frame, int16_t clipMaxY)
{
  // Limping stride legs
  if ((frame & 1) == 0) {
    setFbPixelClipY(cx + d * 1, footY - 3, clipMaxY, COLOR_ZOMBIE_PANTS);
    setFbPixelClipY(cx + d * 1, footY - 2, clipMaxY, COLOR_ZOMBIE_PANTS);
    setFbPixelClipY(cx + d * 2, footY - 1, clipMaxY, COLOR_ZOMBIE_PANTS);
    setFbPixelClipY(cx + d * 2, footY,     clipMaxY, COLOR_ZOMBIE_DARK);
    setFbPixelClipY(cx - d * 1, footY - 3, clipMaxY, COLOR_ZOMBIE_PANTS);
    setFbPixelClipY(cx - d * 1, footY - 2, clipMaxY, COLOR_ZOMBIE_PANTS);
    setFbPixelClipY(cx - d * 2, footY - 1, clipMaxY, COLOR_ZOMBIE_PANTS);
    setFbPixelClipY(cx - d * 2, footY,     clipMaxY, COLOR_ZOMBIE_PANTS);
  } else {
    setFbPixelClipY(cx,         footY - 3, clipMaxY, COLOR_ZOMBIE_PANTS);
    setFbPixelClipY(cx + d * 1, footY - 2, clipMaxY, COLOR_ZOMBIE_PANTS);
    setFbPixelClipY(cx + d * 1, footY - 1, clipMaxY, COLOR_ZOMBIE_PANTS);
    setFbPixelClipY(cx + d * 1, footY,     clipMaxY, COLOR_ZOMBIE_DARK);
    setFbPixelClipY(cx - d * 1, footY - 3, clipMaxY, COLOR_ZOMBIE_PANTS);
    setFbPixelClipY(cx - d * 1, footY - 2, clipMaxY, COLOR_ZOMBIE_PANTS);
    setFbPixelClipY(cx - d * 1, footY - 1, clipMaxY, COLOR_ZOMBIE_PANTS);
    setFbPixelClipY(cx - d * 1, footY,     clipMaxY, COLOR_ZOMBIE_PANTS);
  }

  // Tattered shirt torso (y = footY-8 .. footY-4)
  for (int16_t dy = -8; dy <= -4; ++dy) {
    setFbPixelClipY(cx - d * 1, footY + dy, clipMaxY, COLOR_ZOMBIE_PANTS);
    setFbPixelClipY(cx,         footY + dy, clipMaxY, COLOR_ZOMBIE_SHIRT);
    setFbPixelClipY(cx + d * 1, footY + dy, clipMaxY, (dy == -5) ? COLOR_ZOMBIE_SKIN : COLOR_ZOMBIE_SHIRT);
  }

  // Classic stiff outstretched zombie arms reaching forward!
  setFbPixelClipY(cx + d * 2, footY - 7, clipMaxY, COLOR_ZOMBIE_SHIRT);
  setFbPixelClipY(cx + d * 3, footY - 7, clipMaxY, COLOR_ZOMBIE_SKIN);
  setFbPixelClipY(cx + d * 4, footY - 7, clipMaxY, COLOR_ZOMBIE_SKIN);
  setFbPixelClipY(cx + d * 2, footY - 6, clipMaxY, COLOR_ZOMBIE_DARK);
  setFbPixelClipY(cx + d * 3, footY - 6, clipMaxY, COLOR_ZOMBIE_DARK);

  // Decayed zombie head (y = footY-12 .. footY-9)
  setFbPixelClipY(cx - d * 1, footY - 12, clipMaxY, COLOR_DOOR_DARK); // Messy dark hair
  setFbPixelClipY(cx,         footY - 12, clipMaxY, COLOR_DOOR_DARK);
  setFbPixelClipY(cx + d * 1, footY - 12, clipMaxY, COLOR_ZOMBIE_DARK);
  setFbPixelClipY(cx - d * 1, footY - 11, clipMaxY, COLOR_ZOMBIE_DARK);
  setFbPixelClipY(cx,         footY - 11, clipMaxY, COLOR_ZOMBIE_SKIN);
  setFbPixelClipY(cx + d * 1, footY - 11, clipMaxY, COLOR_ZOMBIE_EYE); // Glowing undead eye
  setFbPixelClipY(cx + d * 2, footY - 11, clipMaxY, COLOR_ZOMBIE_SKIN);
  setFbPixelClipY(cx,         footY - 10, clipMaxY, COLOR_ZOMBIE_SKIN);
  setFbPixelClipY(cx + d * 1, footY - 10, clipMaxY, COLOR_ZOMBIE_SKIN);
  setFbPixelClipY(cx + d * 2, footY - 10, clipMaxY, COLOR_ZOMBIE_DARK);
  setFbPixelClipY(cx,         footY - 9,  clipMaxY, COLOR_ZOMBIE_DARK);
  setFbPixelClipY(cx + d * 1, footY - 9,  clipMaxY, COLOR_ZOMBIE_SKIN);
}

void HauntedHouseClockface::drawTrickOrTreater(int16_t cx, int16_t footY, int8_t d,
                                               uint8_t frame, bool isPumpkinKid, int16_t bounceY)
{
  // Exactly shoulder height of the 14px skeleton (~9px tall: y = footY-8 .. footY)
  int16_t y = footY + bounceY;

  // Little walking feet
  if ((frame & 1) == 0) {
    setFbPixel(cx - d * 1, footY, COLOR_HOUND_DARK);
    setFbPixel(cx + d * 1, footY, COLOR_HOUND_DARK);
  } else {
    setFbPixel(cx, footY, COLOR_HOUND_DARK);
  }

  if (isPumpkinKid) {
    // Kid 1: Cute Pumpkin costume + green stem cap + white ghost-treat bag
    setFbPixel(cx,         y - 8, COLOR_PUMPKIN_STEM); // Stem hat
    setFbPixel(cx - 1,     y - 7, COLOR_PUMPKIN_LO);
    setFbPixel(cx,         y - 7, COLOR_PUMPKIN_HI);
    setFbPixel(cx + 1,     y - 7, COLOR_PUMPKIN_HI);
    setFbPixel(cx - 1,     y - 6, COLOR_KID_FACE);
    setFbPixel(cx,         y - 6, COLOR_KID_FACE);
    setFbPixel(cx + d * 1, y - 6, COLOR_BLACK);        // Eye
    // Round orange pumpkin costume body (y-5 .. y-2)
    for (int16_t dy = -5; dy <= -2; ++dy) {
      for (int16_t dx = -2; dx <= 2; ++dx) {
        if ((dy == -5 || dy == -2) && (dx == -2 || dx == 2)) continue;
        setFbPixel(cx + dx, y + dy, (dx == -2 || dx == 0) ? COLOR_PUMPKIN_LO : COLOR_PUMPKIN_HI);
      }
    }
    setFbPixel(cx - 1, y - 1, COLOR_ZOMBIE_PANTS);
    setFbPixel(cx + 1, y - 1, COLOR_ZOMBIE_PANTS);
    // Carried white candy bag
    setFbPixel(cx + d * 3, y - 3, COLOR_KID_SHEET);
    setFbPixel(cx + d * 3, y - 2, COLOR_KID_SHEET);
  } else {
    // Kid 2: Little Witch/Vampire costume with pointed purple hat, red cape & glowing pumpkin bucket
    setFbPixel(cx,         y - 8, COLOR_KID_HAT);  // Pointed hat tip
    setFbPixel(cx - 1,     y - 7, COLOR_KID_HAT);
    setFbPixel(cx,         y - 7, COLOR_KID_HAT);
    setFbPixel(cx + 1,     y - 7, COLOR_KID_HAT);
    setFbPixel(cx - 1,     y - 6, COLOR_KID_FACE);
    setFbPixel(cx,         y - 6, COLOR_KID_FACE);
    setFbPixel(cx + d * 1, y - 6, COLOR_BLACK);
    // Red-lined cape + dark outfit
    for (int16_t dy = -5; dy <= -2; ++dy) {
      setFbPixel(cx - d * 2, y + dy, COLOR_KID_CAPE);
      setFbPixel(cx - d * 1, y + dy, COLOR_KID_CAPE);
      setFbPixel(cx,         y + dy, COLOR_WITCH_CLOAK);
      setFbPixel(cx + d * 1, y + dy, COLOR_WITCH_CLOAK);
    }
    setFbPixel(cx - d * 1, y - 1, COLOR_ZOMBIE_PANTS);
    setFbPixel(cx + d * 1, y - 1, COLOR_ZOMBIE_PANTS);
    // Glowing orange pumpkin candy bucket
    setFbPixel(cx + d * 2, y - 4, COLOR_KID_FACE);
    setFbPixel(cx + d * 3, y - 3, COLOR_PUMPKIN_HI);
    setFbPixel(cx + d * 3, y - 2, COLOR_PUMPKIN_HI);
    setFbPixel(cx + d * 4, y - 3, COLOR_PUMPKIN_LO);
    setFbPixel(cx + d * 4, y - 2, COLOR_PUMPKIN_HI);
  }
}

void HauntedHouseClockface::drawHellhound(int16_t cx, int16_t footY, int8_t d,
                                          bool howling, bool leaping, float phase)
{
  bool fireFlicker = (static_cast<int>(phase * 12.0f) & 1) != 0;
  uint16_t flame1 = fireFlicker ? COLOR_HOUND_FIRE : COLOR_HOUND_EMBER;
  uint16_t flame2 = fireFlicker ? COLOR_HOUND_EMBER : COLOR_HOUND_FIRE;

  if (howling) {
    // Sitting back on haunches, head tilted UP howling toward the full moon!
    // Hind legs & tail
    setFbPixel(cx - d * 3, footY,     COLOR_HOUND_FUR);
    setFbPixel(cx - d * 2, footY,     COLOR_HOUND_DARK);
    setFbPixel(cx - d * 2, footY - 1, COLOR_HOUND_DARK);
    setFbPixel(cx - d * 3, footY - 2, COLOR_HOUND_FUR);
    setFbPixel(cx - d * 4, footY - 3, flame1); // Fiery tail tip
    // Angled sitting torso
    for (int16_t dy = -3; dy <= -1; ++dy) {
      setFbPixel(cx - d * 1, footY + dy, COLOR_HOUND_DARK);
      setFbPixel(cx,         footY + dy, COLOR_HOUND_FUR);
    }
    setFbPixel(cx + d * 1, footY - 3, COLOR_HOUND_DARK);
    setFbPixel(cx + d * 1, footY - 2, COLOR_HOUND_DARK);
    // Front legs braced straight down
    setFbPixel(cx + d * 1, footY - 1, COLOR_HOUND_FUR);
    setFbPixel(cx + d * 1, footY,     COLOR_HOUND_FUR);
    setFbPixel(cx + d * 2, footY,     COLOR_HOUND_DARK);
    // Fiery hellhound mane/collar
    setFbPixel(cx - d * 1, footY - 4, flame1);
    setFbPixel(cx,         footY - 4, flame2);
    setFbPixel(cx + d * 1, footY - 4, COLOR_HOUND_DARK);
    // Head tilted UP toward the moon (52, 11) with open howling jaws!
    setFbPixel(cx,         footY - 5, COLOR_HOUND_DARK);
    setFbPixel(cx + d * 1, footY - 5, COLOR_HOUND_FUR);
    setFbPixel(cx,         footY - 6, COLOR_HOUND_FUR); // Pointed ear
    setFbPixel(cx + d * 1, footY - 6, COLOR_HOUND_EYE); // Glowing red eye
    setFbPixel(cx + d * 2, footY - 6, COLOR_HOUND_FUR); // Raised upper snout
    setFbPixel(cx + d * 3, footY - 7, COLOR_HOUND_FUR);
    setFbPixel(cx + d * 2, footY - 5, flame1);          // Glowing open mouth
    setFbPixel(cx + d * 3, footY - 5, COLOR_HOUND_DARK);// Lower jaw

    // Expanding ghostly silver howl sound-wave arcs drifting up toward the moon
    int waveStep = static_cast<int>(phase * 4.5f) % 4;
    for (int w = 0; w < 2; ++w) {
      int dist = ((waveStep + w * 2) % 4) * 3 + 3;
      int16_t wx = cx + d * (3 + dist);
      int16_t wy = footY - 7 - dist;
      uint8_t wa = static_cast<uint8_t>(180 - dist * 10);
      blendFbPixel(wx,     wy,     COLOR_HOWL_WAVE, wa);
      blendFbPixel(wx - 1, wy - 1, COLOR_HOWL_WAVE, wa);
      blendFbPixel(wx + 1, wy + 1, COLOR_HOWL_WAVE, wa);
    }
    return;
  }

  // Leaping / bounding silhouette
  int16_t legSpread = leaping ? 1 : 0;
  // Sleek horizontal wolf body
  for (int16_t dx = -3; dx <= 2; ++dx) {
    setFbPixel(cx + d * dx, footY - 3, (dx == 0 || dx == 1) ? COLOR_HOUND_FUR : COLOR_HOUND_DARK);
    setFbPixel(cx + d * dx, footY - 2, COLOR_HOUND_DARK);
  }
  // Fiery ruff & trailing ember tail
  setFbPixel(cx + d * 1, footY - 4, flame1);
  setFbPixel(cx + d * 2, footY - 4, flame2);
  setFbPixel(cx - d * 4, footY - 4, COLOR_HOUND_FUR);
  setFbPixel(cx - d * 5, footY - 4, flame1);
  // Head & glowing red eye
  setFbPixel(cx + d * 2, footY - 5, COLOR_HOUND_FUR); // Ears
  setFbPixel(cx + d * 3, footY - 4, COLOR_HOUND_EYE);
  setFbPixel(cx + d * 3, footY - 3, COLOR_HOUND_DARK);
  setFbPixel(cx + d * 4, footY - 3, COLOR_HOUND_FUR); // Snout
  // Extended leaping legs
  setFbPixel(cx + d * (2 + legSpread), footY - 1, COLOR_HOUND_FUR);
  setFbPixel(cx + d * (3 + legSpread), footY,     COLOR_HOUND_FUR);
  setFbPixel(cx - d * (2 + legSpread), footY - 1, COLOR_HOUND_DARK);
  setFbPixel(cx - d * (3 + legSpread), footY,     COLOR_HOUND_FUR);
}

void HauntedHouseClockface::renderYardEvent()
{
  if (_yardEvent.type == YARD_NONE) return;

  int16_t cx = static_cast<int16_t>(roundf(_yardEvent.x));
  int16_t clampedX = cx;
  if (clampedX < 0) clampedX = 0;
  if (clampedX >= MATRIX_SIZE) clampedX = MATRIX_SIZE - 1;
  int16_t groundY = _groundTop[clampedX] + CREATURE_FOOT_OFFSET;

  if (_yardEvent.type == YARD_GOBLIN) {
    uint8_t frame = static_cast<uint8_t>(static_cast<uint32_t>(_yardEvent.phase * 10.0f) & 3U);
    bool paused = (_yardEvent.subPhase == 1);
    drawGoblin(cx, groundY, _yardEvent.dir, frame, paused);
  } else if (_yardEvent.type == YARD_ZOMBIE) {
    if (_yardEvent.subPhase == 0) {
      // Decayed zombie hand bursting out of the grave soil!
      int16_t twitch = (static_cast<int>(_yardEvent.phase * 9.0f) & 1);
      setFbPixel(cx,     groundY - 1, COLOR_ZOMBIE_DARK);
      setFbPixel(cx,     groundY - 2, COLOR_ZOMBIE_SKIN);
      setFbPixel(cx - 1, groundY - 3 + twitch, COLOR_ZOMBIE_SKIN);
      setFbPixel(cx,     groundY - 3,          COLOR_ZOMBIE_SKIN);
      setFbPixel(cx + 1, groundY - 3 + (1 - twitch), COLOR_ZOMBIE_DARK);
      // Fresh disturbed dirt mound
      setFbPixel(cx - 2, groundY, COLOR_DIRT_CLOD);
      setFbPixel(cx - 1, groundY, COLOR_DIRT_CLOD);
      setFbPixel(cx + 1, groundY, COLOR_DIRT_CLOD);
      setFbPixel(cx + 2, groundY, COLOR_DIRT_CLOD);
    } else if (_yardEvent.subPhase == 1) {
      // Zombie slowly emerging vertically from below the grass line (clipped at groundY)
      int16_t buriedOffset = static_cast<int16_t>(roundf((1.0f - _yardEvent.progress) * 13.0f));
      drawZombie(cx, groundY + buriedOffset, _yardEvent.dir, 1, groundY);
      setFbPixel(cx - 2, groundY, COLOR_DIRT_CLOD);
      setFbPixel(cx + 2, groundY, COLOR_DIRT_CLOD);
    } else {
      uint8_t frame = static_cast<uint8_t>(static_cast<uint32_t>(_yardEvent.phase * 4.5f) & 3U);
      drawZombie(cx, groundY, _yardEvent.dir, frame, MATRIX_SIZE - 1);
    }
  } else if (_yardEvent.type == YARD_TRICK_OR_T) {
    uint8_t frame = (_yardEvent.subPhase == 0 || _yardEvent.subPhase == 3)
                    ? static_cast<uint8_t>(static_cast<uint32_t>(_yardEvent.phase * 7.0f) & 3U)
                    : 0;
    int16_t bounce1 = (_yardEvent.subPhase == 2 && ((static_cast<int>(_yardEvent.phase * 7.0f) & 1) != 0)) ? -1 : 0;
    int16_t bounce2 = (_yardEvent.subPhase == 2 && ((static_cast<int>(_yardEvent.phase * 7.0f + 1.0f) & 1) != 0)) ? -1 : 0;
    // Two trick-or-treaters walking side-by-side (spaced 8px apart)
    int16_t k2x = cx + 8;
    int16_t k2Clamped = (k2x < 0) ? 0 : ((k2x >= MATRIX_SIZE) ? MATRIX_SIZE - 1 : k2x);
    int16_t k2Y = _groundTop[k2Clamped] + CREATURE_FOOT_OFFSET;
    drawTrickOrTreater(cx,  groundY, _yardEvent.dir, frame, true,  bounce1);
    drawTrickOrTreater(k2x, k2Y,     _yardEvent.dir, frame, false, bounce2);
  } else if (_yardEvent.type == YARD_HELLHOUND) {
    bool howling = (_yardEvent.subPhase == 1);
    bool leaping = (_yardEvent.subPhase == 0 || _yardEvent.subPhase == 2);
    int16_t hy = static_cast<int16_t>(roundf(_yardEvent.y));
    drawHellhound(cx, hy, _yardEvent.dir, howling, leaping, _yardEvent.phase);
  }
}

void HauntedHouseClockface::renderSkeleton()
{
  if (_skeleton.phase != SKEL_WALKING &&
      _skeleton.phase != SKEL_PAUSING &&
      _skeleton.phase != SKEL_SCARED &&
      _skeleton.phase != SKEL_RUNNING_AWAY) {
    return;
  }

  int16_t cx = static_cast<int16_t>(roundf(_skeleton.x));
  int16_t clampedX = cx;
  if (clampedX < 0) clampedX = 0;
  if (clampedX >= MATRIX_SIZE) clampedX = MATRIX_SIZE - 1;
  int16_t footY = _groundTop[clampedX] + CREATURE_FOOT_OFFSET;
  int8_t d = _skeleton.dir;

  bool scared = (_skeleton.phase == SKEL_SCARED);
  bool running = (_skeleton.phase == SKEL_RUNNING_AWAY);

  uint8_t frame = 1;
  int16_t bobY = 0;
  if (scared) {
    // Jumps 3px straight into the air in fright!
    float jumpArc = sinf((_skeleton.stateTimer / 0.55f) * PI_F);
    bobY = -static_cast<int16_t>(roundf(jumpArc * 3.2f));
    frame = 0;
  } else if (_skeleton.phase == SKEL_WALKING || running) {
    frame = static_cast<uint8_t>(static_cast<uint32_t>(_skeleton.animPhase) & 3U);
    bobY = (frame == 1 || frame == 3) ? -1 : 0;
  } else {
    if (_skeleton.stateTimer > 0.45f && _skeleton.stateTimer < 0.95f) {
      d = -d;
    }
  }

  int16_t legY = scared ? (footY + bobY) : footY;
  int16_t bodyY = footY + bobY;

  for (int16_t dx = -2; dx <= 2; ++dx) {
    blendFbPixel(cx + dx, footY + 1, COLOR_BLACK, 150);
  }

  // --- Articulated Bony Legs (4px tall) ---
  if (frame == 0) {
    setFbPixel(cx + d * 1, legY - 3, COLOR_BONE_WHITE);
    setFbPixel(cx + d * 2, legY - 2, COLOR_BONE_WHITE);
    setFbPixel(cx + d * 2, legY - 1, COLOR_BONE_WHITE);
    setFbPixel(cx + d * 2, legY,     COLOR_BONE_WHITE);
    setFbPixel(cx + d * 3, legY,     COLOR_BONE_SHADE);

    setFbPixel(cx - d * 1, legY - 3, COLOR_BONE_SHADE);
    setFbPixel(cx - d * 2, legY - 2, COLOR_BONE_SHADE);
    setFbPixel(cx - d * 2, legY - 1, COLOR_BONE_SHADE);
    setFbPixel(cx - d * 3, legY,     COLOR_BONE_SHADE);
  } else if (frame == 2) {
    setFbPixel(cx + d * 1, legY - 3, COLOR_BONE_SHADE);
    setFbPixel(cx + d * 2, legY - 2, COLOR_BONE_SHADE);
    setFbPixel(cx + d * 2, legY - 1, COLOR_BONE_SHADE);
    setFbPixel(cx + d * 2, legY,     COLOR_BONE_SHADE);

    setFbPixel(cx - d * 1, legY - 3, COLOR_BONE_WHITE);
    setFbPixel(cx - d * 2, legY - 2, COLOR_BONE_WHITE);
    setFbPixel(cx - d * 2, legY - 1, COLOR_BONE_WHITE);
    setFbPixel(cx - d * 2, legY,     COLOR_BONE_WHITE);
    setFbPixel(cx - d * 1, legY,     COLOR_BONE_SHADE);
  } else {
    setFbPixel(cx + d * 1, legY - 3, COLOR_BONE_WHITE);
    setFbPixel(cx + d * 1, legY - 2, COLOR_BONE_WHITE);
    setFbPixel(cx + d * 1, legY - 1, COLOR_BONE_WHITE);
    setFbPixel(cx + d * 1, legY,     COLOR_BONE_WHITE);
    setFbPixel(cx + d * 2, legY,     COLOR_BONE_SHADE);

    setFbPixel(cx - d * 1, legY - 3, COLOR_BONE_SHADE);
    setFbPixel(cx - d * 1, legY - 2, COLOR_BONE_SHADE);
    setFbPixel(cx - d * 1, legY - 1, COLOR_BONE_SHADE);
    setFbPixel(cx - d * 1, legY,     COLOR_BONE_SHADE);
  }

  // --- Pelvis, Spine & Ribcage ---
  setFbPixel(cx - d * 1, bodyY - 4, COLOR_BONE_SHADE);
  setFbPixel(cx,         bodyY - 4, COLOR_BONE_WHITE);
  setFbPixel(cx + d * 1, bodyY - 4, COLOR_BONE_WHITE);
  setFbPixel(cx,         bodyY - 5, COLOR_BONE_SHADE);
  setFbPixel(cx - d * 1, bodyY - 6, COLOR_BONE_SHADE);
  setFbPixel(cx,         bodyY - 6, COLOR_BONE_WHITE);
  setFbPixel(cx + d * 1, bodyY - 6, COLOR_BONE_WHITE);
  setFbPixel(cx,         bodyY - 7, COLOR_BONE_WHITE);
  setFbPixel(cx - d * 1, bodyY - 8, COLOR_BONE_SHADE);
  setFbPixel(cx,         bodyY - 8, COLOR_BONE_WHITE);
  setFbPixel(cx + d * 1, bodyY - 8, COLOR_BONE_WHITE);
  setFbPixel(cx,         bodyY - 9, COLOR_BONE_SHADE);

  // --- Bony Arms (thrown straight up in terror when scared/fleeing!) ---
  if (scared || running) {
    setFbPixel(cx + d * 2, bodyY - 9,  COLOR_BONE_WHITE);
    setFbPixel(cx + d * 3, bodyY - 10, COLOR_BONE_WHITE);
    setFbPixel(cx + d * 3, bodyY - 11, COLOR_BONE_WHITE);
    setFbPixel(cx - d * 2, bodyY - 9,  COLOR_BONE_SHADE);
    setFbPixel(cx - d * 3, bodyY - 10, COLOR_BONE_SHADE);
    setFbPixel(cx - d * 3, bodyY - 11, COLOR_BONE_SHADE);
  } else if (frame == 0) {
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

  // --- Detailed 4x4 Profile Skull ---
  setFbPixel(cx - d * 1, bodyY - 13, COLOR_BONE_SHADE);
  setFbPixel(cx,         bodyY - 13, COLOR_BONE_WHITE);
  setFbPixel(cx + d * 1, bodyY - 13, COLOR_BONE_WHITE);
  setFbPixel(cx - d * 1, bodyY - 12, COLOR_BONE_SHADE);
  setFbPixel(cx,         bodyY - 12, COLOR_BONE_WHITE);
  setFbPixel(cx + d * 1, bodyY - 12, COLOR_BLACK);
  setFbPixel(cx + d * 2, bodyY - 12, COLOR_BONE_WHITE);
  setFbPixel(cx - d * 1, bodyY - 11, COLOR_BONE_SHADE);
  setFbPixel(cx,         bodyY - 11, COLOR_BONE_WHITE);
  setFbPixel(cx + d * 1, bodyY - 11, COLOR_BONE_WHITE);
  setFbPixel(cx + d * 2, bodyY - 11, COLOR_BONE_WHITE);
  setFbPixel(cx,         bodyY - 10, COLOR_BONE_SHADE);
  setFbPixel(cx + d * 1, bodyY - 10, COLOR_BONE_WHITE);
  setFbPixel(cx + d * 2, bodyY - 10, COLOR_BONE_SHADE);

  // Bright yellow "!" fright mark above skull when spooked by the Giant Eye!
  if (scared) {
    setFbPixel(cx, bodyY - 15, COLOR_ALERT_EXCL);
    setFbPixel(cx, bodyY - 17, COLOR_ALERT_EXCL);
    setFbPixel(cx, bodyY - 18, COLOR_ALERT_EXCL);
    setFbPixel(cx, bodyY - 19, COLOR_ALERT_EXCL);
  }
}

void HauntedHouseClockface::renderMist()
{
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

void HauntedHouseClockface::update()
{
  if (!_display || !_dateTime || !_fb || !_prevFb) return;

  unsigned long now = millis();
  if (_hasLastFrame && (now - _lastFrameMillis) < FRAME_INTERVAL_MS) {
    return;
  }
  float dt = (!_hasLastFrame)
             ? (static_cast<float>(FRAME_INTERVAL_MS) / 1000.0f)
             : static_cast<float>(now - _lastFrameMillis) / 1000.0f;
  if (dt > 0.1f) dt = 0.1f;
  _lastFrameMillis = now;
  _hasLastFrame = true;
  _animTime += dt;
  // Wrap at 32.0s (exact multiple of 3.2s eye-blink & 0.25s goblin club cycles) to prevent float drift
  if (_animTime >= 32.0f) _animTime -= 32.0f;

  TimeSnapshot snap = _dateTime->snapshot();

  updateMoonPhase(snap);
  if (_demoMode) updateDemo(dt);
  updateAtmosphere(dt, snap.hour);
  updateWindows(dt);
  updateHouseEvent(dt);
  updateSkeleton(dt);
  updateSkyEvent(dt);
  updateYardEvent(dt);
  updateGhost(dt);
  updateLightning(dt);

  renderSkyAndMoon();
  renderLightningBolt();
  renderCloudsAndBats();
  renderSmokeAndSparks();
  renderGround();
  // When the hellhound is leaping out from / back behind the house, draw it behind the house wall!
  bool houndBehindHouse = (_yardEvent.type == YARD_HELLHOUND && _yardEvent.subPhase != 1);
  if (houndBehindHouse) {
    renderYardEvent();
  }
  renderHouse();
  renderHouseEye();
  renderSpider();
  renderGravestones();
  renderSkyEvent();
  renderGhost();
  if (!houndBehindHouse) {
    renderYardEvent();
  }
  renderSkeleton();
  renderMist();
  drawFbCompactTimePill(_fb, MATRIX_SIZE, MATRIX_SIZE,
                        snap.hour, snap.minute, snap.isAM,
                        TIME_PILL_TOP_Y, COLOR_TIME_BG, COLOR_TIME_FG);
  drawFbShortDatePill(_fb, MATRIX_SIZE, MATRIX_SIZE,
                      snap.month, snap.day, DATE_RIGHT_EDGE_X,
                      TIME_PILL_TOP_Y, COLOR_TIME_BG, COLOR_TIME_FG);

  flushFbDiff(_display, _fb, _prevFb, MATRIX_SIZE, MATRIX_SIZE, _forceFullFlush);
  _forceFullFlush = false;
}
