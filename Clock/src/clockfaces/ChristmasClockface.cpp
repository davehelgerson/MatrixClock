#include "ChristmasClockface.h"
#include "ClockfaceCommon.h"
#include "../core/WifiConfig.h"
#include <math.h>
#include <new>
#include <string.h>

namespace {
const float PI_F = 3.14159265f;

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b)
{
  return static_cast<uint16_t>(((r & 0xF8U) << 8) | ((g & 0xFCU) << 3) | (b >> 3));
}

inline uint8_t clampU8(float v)
{
  if (v <= 0.0f) return 0U;
  if (v >= 255.0f) return 255U;
  return static_cast<uint8_t>(v + 0.5f);
}

inline float smoothstep01(float t)
{
  if (t <= 0.0f) return 0.0f;
  if (t >= 1.0f) return 1.0f;
  return t * t * (3.0f - 2.0f * t);
}

// Blend fg over bg by alpha (0 = bg, 255 = fg) in RGB565 space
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

// Scene landmarks
const int16_t TREE_CX           = 9;
const int16_t FP_CX             = 53;
const int16_t FLOOR_WALK_Y      = 51;
const int16_t HEARTH_FLOOR_Y    = 49;
const int16_t SANTA_TREE_STOP_X = 22;

// Window glass & frame bounds (larger 24x22 glass pane for clear snowy night view)
const int16_t WIN_FRAME_L = 16;
const int16_t WIN_FRAME_R = 41;
const int16_t WIN_FRAME_T = 4;
const int16_t WIN_FRAME_B = 27;
const int16_t WIN_GLASS_L = 17;
const int16_t WIN_GLASS_R = 40;
const int16_t WIN_GLASS_T = 5;
const int16_t WIN_GLASS_B = 26;

// Bottom clock bar (same position & style as Aquarium and Haunted House)
const uint16_t COLOR_TIME_BG    = 0x0000;
const uint16_t COLOR_TIME_FG    = 0xFFFF;
const int16_t TIME_PILL_TOP_Y   = 55;
const int16_t DATE_RIGHT_EDGE_X = 61;

// Cozy dark-room palette (low-luminance wall/floor so tree, window, fireplace & Santa pop cleanly)
const uint16_t COLOR_BLACK          = 0x0000;
const uint16_t COLOR_CROWN_DARK     = rgb565(22, 12, 16);
const uint16_t COLOR_CROWN_HI       = rgb565(46, 28, 34);
const uint16_t COLOR_WALL_A         = rgb565(30, 18, 28);
const uint16_t COLOR_WALL_B         = rgb565(22, 13, 21);
const uint16_t COLOR_WALL_DIM_A     = rgb565(14, 10, 18);
const uint16_t COLOR_WALL_DIM_B     = rgb565(10, 7, 14);
const uint16_t COLOR_WAINSCOT_HI    = rgb565(34, 20, 14);
const uint16_t COLOR_WAINSCOT_LO    = rgb565(24, 14, 10);
const uint16_t COLOR_WAINSCOT_DIM_H = rgb565(18, 11, 9);
const uint16_t COLOR_WAINSCOT_DIM_L = rgb565(12, 8, 7);
const uint16_t COLOR_TRIM_DARK      = rgb565(14, 8, 8);
const uint16_t COLOR_FLOOR_A        = rgb565(38, 22, 14);
const uint16_t COLOR_FLOOR_B        = rgb565(28, 16, 10);
const uint16_t COLOR_FLOOR_SEAM     = rgb565(16, 9, 6);
const uint16_t COLOR_FLOOR_DIM_A    = rgb565(20, 12, 10);
const uint16_t COLOR_FLOOR_DIM_B    = rgb565(14, 9, 8);
const uint16_t COLOR_RUG_MAIN       = rgb565(148, 24, 34);
const uint16_t COLOR_RUG_BORDER     = rgb565(218, 166, 56);
const uint16_t COLOR_RUG_DARK       = rgb565(82, 14, 22);
const uint16_t COLOR_FIRELIGHT      = rgb565(255, 132, 32);

// Night window palette (bright ivory/cream frame contrasts sharply with dark wall & blue sky)
const uint16_t COLOR_WIN_WOOD       = rgb565(178, 166, 146);
const uint16_t COLOR_WIN_WOOD_HI    = rgb565(230, 220, 200);
const uint16_t COLOR_WIN_WOOD_DARK  = rgb565(116, 106, 92);
const uint16_t COLOR_WIN_MUNTIN     = rgb565(168, 158, 140);
const uint16_t COLOR_NIGHT_HILL     = rgb565(222, 236, 255);
const uint16_t COLOR_NIGHT_HILL_SH  = rgb565(132, 160, 204);
const uint16_t COLOR_NIGHT_PINE     = rgb565(14, 48, 44);
const uint16_t COLOR_MOON           = rgb565(255, 250, 192);
const uint16_t COLOR_STAR_DIM       = rgb565(86, 114, 168);
const uint16_t COLOR_STAR_BRIGHT    = rgb565(240, 246, 255);
const uint16_t COLOR_SNOW_BRIGHT    = rgb565(255, 255, 255);
const uint16_t COLOR_SNOW_DIM       = rgb565(172, 198, 236);

// Sleigh & reindeer palette
const uint16_t COLOR_DEER_BODY      = rgb565(168, 108, 56);
const uint16_t COLOR_DEER_ANTLER    = rgb565(224, 186, 126);
const uint16_t COLOR_RUDOLPH_NOSE   = rgb565(255, 24, 24);
const uint16_t COLOR_SLEIGH_RED     = rgb565(248, 30, 40);
const uint16_t COLOR_SLEIGH_GOLD    = rgb565(255, 220, 68);
const uint16_t COLOR_SLEIGH_SPARK   = rgb565(255, 242, 150);

// Fireplace & fire palette (rich terracotta brick, bright oak/cream mantel & pale stone hearth)
const uint16_t COLOR_BRICK_A        = rgb565(184, 66, 40);
const uint16_t COLOR_BRICK_B        = rgb565(146, 48, 30);
const uint16_t COLOR_BRICK_MORTAR   = rgb565(42, 22, 18);
const uint16_t COLOR_BRICK_DIM_A    = rgb565(108, 42, 32);
const uint16_t COLOR_BRICK_DIM_B    = rgb565(84, 32, 24);
const uint16_t COLOR_HEARTH_STONE   = rgb565(162, 156, 148);
const uint16_t COLOR_HEARTH_DARK    = rgb565(88, 82, 78);
const uint16_t COLOR_MANTEL_WOOD    = rgb565(168, 124, 78);
const uint16_t COLOR_MANTEL_HI      = rgb565(224, 184, 134);
const uint16_t COLOR_MANTEL_DARK    = rgb565(96, 66, 38);
const uint16_t COLOR_FIREBOX_DARK   = rgb565(6, 4, 6);
const uint16_t COLOR_FIREBOX_BACK   = rgb565(22, 12, 12);
const uint16_t COLOR_LOG_BARK       = rgb565(84, 46, 24);
const uint16_t COLOR_LOG_CHAR       = rgb565(34, 22, 18);
const uint16_t COLOR_LOG_EMBER      = rgb565(240, 82, 16);
const uint16_t COLOR_FLAME_CORE     = rgb565(255, 254, 200);
const uint16_t COLOR_FLAME_YELLOW   = rgb565(255, 212, 40);
const uint16_t COLOR_FLAME_ORANGE   = rgb565(255, 108, 16);
const uint16_t COLOR_FLAME_RED      = rgb565(216, 34, 12);
const uint16_t COLOR_SMOKE          = rgb565(148, 152, 166);
const uint16_t COLOR_MAGIC_GOLD     = rgb565(255, 236, 118);
const uint16_t COLOR_MAGIC_WHITE    = rgb565(255, 255, 236);

// Tree, garland, wreath & presents palette (vibrant emerald greens for strong pop against dark wall)
const uint16_t COLOR_PINE_DARK      = rgb565(16, 78, 28);
const uint16_t COLOR_PINE_MID       = rgb565(30, 136, 48);
const uint16_t COLOR_PINE_HI        = rgb565(62, 188, 74);
const uint16_t COLOR_TRUNK          = rgb565(112, 64, 30);
const uint16_t COLOR_TRUNK_DARK     = rgb565(68, 36, 16);
const uint16_t COLOR_STAR_GOLD      = rgb565(255, 220, 46);
const uint16_t COLOR_STAR_WHITE     = rgb565(255, 255, 220);
const uint16_t COLOR_GARLAND_GOLD   = rgb565(232, 186, 54);
const uint16_t COLOR_BERRY_RED      = rgb565(245, 30, 38);
const uint16_t COLOR_STOCKING_RED   = rgb565(236, 28, 38);
const uint16_t COLOR_STOCKING_GREEN = rgb565(34, 172, 66);
const uint16_t COLOR_WHITE_CUFF     = rgb565(250, 252, 255);

const uint16_t COLOR_GIFT_BLUE      = rgb565(42, 126, 238);
const uint16_t COLOR_GIFT_BLUE_SH   = rgb565(24, 80, 168);
const uint16_t COLOR_GIFT_GREEN     = rgb565(38, 178, 82);
const uint16_t COLOR_GIFT_GREEN_SH  = rgb565(22, 114, 52);
const uint16_t COLOR_GIFT_RED       = rgb565(242, 30, 44);
const uint16_t COLOR_GIFT_RED_SH    = rgb565(172, 18, 28);
const uint16_t COLOR_GIFT_RIBBON_G  = rgb565(255, 224, 62);
const uint16_t COLOR_GIFT_RIBBON_R  = rgb565(250, 48, 56);

// Santa Claus palette
const uint16_t COLOR_SANTA_RED      = rgb565(248, 26, 36);
const uint16_t COLOR_SANTA_RED_SH   = rgb565(176, 16, 26);
const uint16_t COLOR_SANTA_WHITE    = rgb565(255, 255, 255);
const uint16_t COLOR_SANTA_WHITE_SH = rgb565(202, 206, 222);
const uint16_t COLOR_SANTA_SKIN     = rgb565(255, 212, 176);
const uint16_t COLOR_SANTA_CHEEK    = rgb565(250, 132, 128);
const uint16_t COLOR_SANTA_BOOT     = rgb565(18, 16, 22);
const uint16_t COLOR_SANTA_BELT     = rgb565(22, 18, 22);
const uint16_t COLOR_SANTA_BUCKLE   = rgb565(255, 224, 52);
const uint16_t COLOR_SACK_MAIN      = rgb565(178, 122, 62);
const uint16_t COLOR_SACK_DARK      = rgb565(118, 74, 36);
const uint16_t COLOR_ALERT_EXCL     = rgb565(255, 236, 72);

// Window Snowman landmark & palette
const int16_t  SNOWMAN_CX           = 33;
const int16_t  SNOWMAN_BASE_Y       = 25;
const uint16_t COLOR_SNOWMAN_BODY   = rgb565(252, 254, 255);
const uint16_t COLOR_SNOWMAN_SHADE  = rgb565(176, 206, 240);
const uint16_t COLOR_SNOWMAN_HAT    = rgb565(20, 22, 32);
const uint16_t COLOR_SNOWMAN_SCARF  = rgb565(240, 30, 40);
const uint16_t COLOR_SNOWMAN_CARROT = rgb565(255, 136, 22);
const uint16_t COLOR_SNOWMAN_TWIG   = rgb565(132, 82, 44);

uint16_t nightSkyColor(int16_t y)
{
  int16_t dy = y - WIN_GLASS_T;
  if (dy < 0) dy = 0;
  int16_t span = WIN_GLASS_B - WIN_GLASS_T;
  if (dy > span) dy = span;
  uint8_t r = static_cast<uint8_t>(6 + (16 * dy) / span);
  uint8_t g = static_cast<uint8_t>(14 + (32 * dy) / span);
  uint8_t b = static_cast<uint8_t>(48 + (62 * dy) / span);
  return rgb565(r, g, b);
}
}  // namespace

ChristmasClockface::ChristmasClockface(Adafruit_GFX *display)
  : _display(display)
{
}

ChristmasClockface::~ChristmasClockface()
{
  delete[] _fb;
  _fb = nullptr;
  delete[] _prevFb;
  _prevFb = nullptr;
}

void ChristmasClockface::setup(CWDateTime *dateTime)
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
  _fireIntensity = 1.0f;
  _fireFlicker = 0.0f;
  _fpExpand = 0.0f;

  _santaPhase = SANTA_IDLE;
  _phaseTimer = 0.0f;
  _sleighX = 0.0f;
  _santaX = static_cast<float>(FP_CX);
  _santaY = static_cast<float>(HEARTH_FLOOR_Y);
  _santaWalkPhase = 0.0f;
  _santaDir = -1;
  _santaVisible = false;
  _santaHasSack = true;
  _giftDelivered = false;
  _landingPuffDone = false;

  _snowmanPhase = SNOWMAN_IDLE;
  _snowmanTimer = 0.0f;
  _snowmanRise = 0.0f;
  _snowmanDancePhase = 0.0f;
  _snowmanCooldown = randFloat(150.0f, 270.0f);
  _snowmanTriggerOnWalk = false;
  _santaPausedForSnowman = false;
  _santaWatchTimer = 0.0f;

  _emberSpawnTimer = 0.15f;
  _smokeSpawnTimer = 0.0f;
  _sparkSpawnTimer = 0.0f;

  _lastHour = -1;
  _santaVisitPending = false;
  _demoMode = WifiConfig::loadDemoChristmas();
  _demoStep = 0;
  _demoWait = DEMO_FIRST_DELAY_S;
  // Trigger Santa's animation right at startup for testing (in normal mode;
  // in demo mode updateDemo() starts it after DEMO_FIRST_DELAY_S and repeats)
  _startupTriggerPending = !_demoMode;
  _startupTriggerDelay = STARTUP_DELAY_S;
  _forceFullFlush = true;

  initScene();

  if (_display) {
    _display->fillRect(0, 0, MATRIX_SIZE, MATRIX_SIZE, COLOR_BLACK);
  }
  update();
}

void ChristmasClockface::teardown()
{
  delete[] _fb;
  _fb = nullptr;
  delete[] _prevFb;
  _prevFb = nullptr;
  if (_display) {
    _display->fillRect(0, 0, MATRIX_SIZE, MATRIX_SIZE, COLOR_BLACK);
  }
}

inline void ChristmasClockface::setFbPixel(int16_t x, int16_t y, uint16_t color)
{
  if (x >= 0 && x < MATRIX_SIZE && y >= 0 && y < MATRIX_SIZE) {
    _fb[y * MATRIX_SIZE + x] = color;
  }
}

inline void ChristmasClockface::blendFbPixel(int16_t x, int16_t y, uint16_t color, uint8_t alpha)
{
  if (x >= 0 && x < MATRIX_SIZE && y >= 0 && y < MATRIX_SIZE) {
    int idx = y * MATRIX_SIZE + x;
    _fb[idx] = blend565(_fb[idx], color, alpha);
  }
}

inline void ChristmasClockface::setWindowPixel(int16_t x, int16_t y, uint16_t color)
{
  if (x >= WIN_GLASS_L && x <= WIN_GLASS_R && y >= WIN_GLASS_T && y <= WIN_GLASS_B) {
    _fb[y * MATRIX_SIZE + x] = color;
  }
}

inline void ChristmasClockface::blendWindowPixel(int16_t x, int16_t y, uint16_t color, uint8_t alpha)
{
  if (x >= WIN_GLASS_L && x <= WIN_GLASS_R && y >= WIN_GLASS_T && y <= WIN_GLASS_B) {
    int idx = y * MATRIX_SIZE + x;
    _fb[idx] = blend565(_fb[idx], color, alpha);
  }
}

void ChristmasClockface::initScene()
{
  // Window snowflakes
  for (uint8_t i = 0; i < SNOW_COUNT; ++i) {
    _snow[i].x = randFloat(static_cast<float>(WIN_GLASS_L), static_cast<float>(WIN_GLASS_R));
    _snow[i].y = randFloat(static_cast<float>(WIN_GLASS_T), static_cast<float>(WIN_GLASS_B));
    _snow[i].vx = randFloat(-1.6f, -0.4f);
    _snow[i].vy = randFloat(2.4f, 5.2f);
    _snow[i].phase = randFloat(0.0f, 2.0f * PI_F);
    _snow[i].bright = (i % 3 != 0);
  }

  // Night sky stars visible through the larger window (x = 17..40, y = 5..26)
  const int8_t starCoords[STAR_COUNT][2] = {
    {19, 7}, {23, 8}, {26, 6}, {31, 7}, {33, 10}, {21, 12}
  };
  for (uint8_t i = 0; i < STAR_COUNT; ++i) {
    _stars[i].x = starCoords[i][0];
    _stars[i].y = starCoords[i][1];
    _stars[i].phase = randFloat(0.0f, 2.0f * PI_F);
    _stars[i].speed = randFloat(1.6f, 3.2f);
  }

  for (uint8_t i = 0; i < WIN_PUFF_COUNT; ++i) _winPuffs[i].active = false;
  for (uint8_t i = 0; i < EMBER_COUNT; ++i) _embers[i].active = false;
  for (uint8_t i = 0; i < SPARK_COUNT; ++i) _sparks[i].active = false;
  for (uint8_t i = 0; i < SMOKE_COUNT; ++i) _smoke[i].active = false;

  // Twinkling ornaments / fairy lights on the Christmas tree (centered at TREE_CX = 9)
  const struct { int8_t x; int8_t y; uint16_t col; } LIGHT_DEFS[TREE_LIGHT_COUNT] = {
    {  9, 17, rgb565(255, 52, 52)  },
    {  7, 22, rgb565(255, 224, 64) },
    { 11, 23, rgb565(72, 220, 255) },
    {  6, 27, rgb565(255, 96, 224) },
    { 10, 28, rgb565(255, 248, 190)},
    { 13, 27, rgb565(255, 52, 52)  },
    {  5, 33, rgb565(72, 220, 255) },
    {  9, 34, rgb565(255, 224, 64) },
    { 14, 34, rgb565(255, 96, 224) },
    {  4, 40, rgb565(255, 52, 52)  },
    {  9, 41, rgb565(255, 248, 190)},
    { 15, 41, rgb565(72, 220, 255) }
  };
  for (uint8_t i = 0; i < TREE_LIGHT_COUNT; ++i) {
    _treeLights[i].x = LIGHT_DEFS[i].x;
    _treeLights[i].y = LIGHT_DEFS[i].y;
    _treeLights[i].color = LIGHT_DEFS[i].col;
    _treeLights[i].phase = randFloat(0.0f, 2.0f * PI_F);
    _treeLights[i].speed = randFloat(2.0f, 4.2f);
  }
}

ChristmasClockface::FireplaceGeom ChristmasClockface::computeFireplaceGeom() const
{
  float e = smoothstep01(_fpExpand);
  int16_t boxHalfW = static_cast<int16_t>(roundf(4.0f + 2.0f * e)); // 4 -> 6 (width 9 -> 13)
  int16_t boxTop   = static_cast<int16_t>(roundf(39.0f - 9.0f * e)); // 39 -> 30 (height 11 -> 20 for taller Santa)
  int16_t surrTop  = static_cast<int16_t>(roundf(31.0f - 7.0f * e)); // 31 -> 24

  FireplaceGeom fp;
  fp.boxL         = FP_CX - boxHalfW;
  fp.boxR         = FP_CX + boxHalfW;
  fp.boxTop       = boxTop;
  fp.boxBottom    = HEARTH_FLOOR_Y;
  fp.surroundL    = fp.boxL - 3;
  fp.surroundR    = fp.boxR + 3;
  fp.surroundTop  = surrTop;
  fp.mantelL      = fp.surroundL - 1;
  fp.mantelR      = fp.surroundR + 1;
  fp.mantelTop    = surrTop - 3;
  fp.mantelBottom = surrTop - 1;
  fp.chimL        = fp.surroundL + 2;
  fp.chimR        = fp.surroundR - 2;
  fp.wreathY      = static_cast<int16_t>(roundf(16.0f - 5.0f * e));
  return fp;
}

void ChristmasClockface::startSantaVisit(bool triggerSnowmanMidWalk)
{
  if (_santaPhase != SANTA_IDLE) return;
  _santaPhase = SANTA_SLEIGH;
  _phaseTimer = 0.0f;
  _sleighX = static_cast<float>(WIN_GLASS_L - 13);
  _santaVisible = false;
  _santaHasSack = true;
  _giftDelivered = false;
  _landingPuffDone = false;
  _santaDir = -1;
  _santaX = static_cast<float>(FP_CX);
  _santaY = static_cast<float>(HEARTH_FLOOR_Y);
  _santaWalkPhase = 0.0f;
  _snowmanTriggerOnWalk = triggerSnowmanMidWalk;
}

void ChristmasClockface::startSnowman()
{
  if (_snowmanPhase != SNOWMAN_IDLE) return;
  _snowmanPhase = SNOWMAN_EMERGE;
  _snowmanTimer = 0.0f;
  _snowmanRise = 0.0f;
  _snowmanDancePhase = 0.0f;
  // Burst of snow puffs as the snowman starts emerging from the drift
  for (int k = 0; k < 4; ++k) {
    spawnWinSnowPuff(static_cast<float>(SNOWMAN_CX) + randFloat(-2.5f, 2.5f),
                     static_cast<float>(SNOWMAN_BASE_Y - 1));
  }
}

void ChristmasClockface::spawnWinSnowPuff(float x, float y)
{
  for (uint8_t i = 0; i < WIN_PUFF_COUNT; ++i) {
    if (!_winPuffs[i].active) {
      _winPuffs[i].active = true;
      _winPuffs[i].x = x;
      _winPuffs[i].y = y;
      _winPuffs[i].vx = randFloat(-5.0f, 5.0f);
      _winPuffs[i].vy = -randFloat(3.5f, 8.0f);
      _winPuffs[i].life = 0.0f;
      _winPuffs[i].maxLife = randFloat(0.45f, 0.85f);
      return;
    }
  }
}

void ChristmasClockface::spawnEmber(const FireplaceGeom &fp)
{
  for (uint8_t i = 0; i < EMBER_COUNT; ++i) {
    if (!_embers[i].active) {
      _embers[i].active = true;
      _embers[i].x = randFloat(static_cast<float>(fp.boxL + 1), static_cast<float>(fp.boxR - 1));
      _embers[i].y = static_cast<float>(fp.boxBottom - 2);
      _embers[i].vx = randFloat(-1.5f, 1.5f);
      _embers[i].vy = -randFloat(5.5f, 10.5f);
      _embers[i].life = 0.0f;
      _embers[i].maxLife = randFloat(0.6f, 1.2f);
      return;
    }
  }
}

void ChristmasClockface::spawnSmoke(float x, float y)
{
  for (uint8_t i = 0; i < SMOKE_COUNT; ++i) {
    if (!_smoke[i].active) {
      _smoke[i].active = true;
      _smoke[i].x = x + randFloat(-1.5f, 1.5f);
      _smoke[i].y = y;
      _smoke[i].vx = randFloat(-1.0f, 1.0f);
      _smoke[i].vy = -randFloat(4.5f, 7.5f);
      _smoke[i].life = 0.0f;
      _smoke[i].maxLife = randFloat(0.9f, 1.5f);
      return;
    }
  }
}

void ChristmasClockface::spawnSpark(float x, float y, float vx, float vy, float maxLife, uint16_t color)
{
  for (uint8_t i = 0; i < SPARK_COUNT; ++i) {
    if (!_sparks[i].active) {
      _sparks[i].active = true;
      _sparks[i].x = x;
      _sparks[i].y = y;
      _sparks[i].vx = vx;
      _sparks[i].vy = vy;
      _sparks[i].life = 0.0f;
      _sparks[i].maxLife = maxLife;
      _sparks[i].color = color;
      return;
    }
  }
}

void ChristmasClockface::updateSnowAndStars(float dt)
{
  const float twoPi = 2.0f * PI_F;
  for (uint8_t i = 0; i < STAR_COUNT; ++i) {
    _stars[i].phase += dt * _stars[i].speed;
    if (_stars[i].phase >= twoPi) _stars[i].phase -= twoPi;
  }

  for (uint8_t i = 0; i < TREE_LIGHT_COUNT; ++i) {
    _treeLights[i].phase += dt * _treeLights[i].speed;
    if (_treeLights[i].phase >= twoPi) _treeLights[i].phase -= twoPi;
  }

  for (uint8_t i = 0; i < SNOW_COUNT; ++i) {
    _snow[i].phase += dt * 2.2f;
    if (_snow[i].phase >= twoPi) _snow[i].phase -= twoPi;
    _snow[i].x += (_snow[i].vx + sinf(_snow[i].phase) * 0.9f) * dt;
    _snow[i].y += _snow[i].vy * dt;

    if (_snow[i].y > static_cast<float>(WIN_GLASS_B + 1)) {
      _snow[i].y = static_cast<float>(WIN_GLASS_T) - randFloat(0.0f, 1.5f);
      _snow[i].x = randFloat(static_cast<float>(WIN_GLASS_L), static_cast<float>(WIN_GLASS_R + 2));
    }
    if (_snow[i].x < static_cast<float>(WIN_GLASS_L - 1)) {
      _snow[i].x = static_cast<float>(WIN_GLASS_R);
    } else if (_snow[i].x > static_cast<float>(WIN_GLASS_R + 1)) {
      _snow[i].x = static_cast<float>(WIN_GLASS_L);
    }
  }
}

void ChristmasClockface::updateParticles(float dt, const FireplaceGeom &fp)
{
  // Rising fire embers when the fire is burning
  if (_fireIntensity > 0.25f) {
    _emberSpawnTimer -= dt;
    if (_emberSpawnTimer <= 0.0f) {
      _emberSpawnTimer = randFloat(0.18f, 0.42f);
      spawnEmber(fp);
    }
  }
  for (uint8_t i = 0; i < EMBER_COUNT; ++i) {
    if (!_embers[i].active) continue;
    _embers[i].life += dt;
    if (_embers[i].life >= _embers[i].maxLife || _embers[i].y < static_cast<float>(fp.boxTop)) {
      _embers[i].active = false;
      continue;
    }
    _embers[i].x += _embers[i].vx * dt;
    _embers[i].y += _embers[i].vy * dt;
  }

  // Rising extinguishing smoke puffs inside firebox
  for (uint8_t i = 0; i < SMOKE_COUNT; ++i) {
    if (!_smoke[i].active) continue;
    _smoke[i].life += dt;
    if (_smoke[i].life >= _smoke[i].maxLife || _smoke[i].y < static_cast<float>(fp.boxTop)) {
      _smoke[i].active = false;
      continue;
    }
    _smoke[i].x += _smoke[i].vx * dt;
    _smoke[i].y += _smoke[i].vy * dt;
  }

  // Magic sparkles & chimney dust
  for (uint8_t i = 0; i < SPARK_COUNT; ++i) {
    if (!_sparks[i].active) continue;
    _sparks[i].life += dt;
    if (_sparks[i].life >= _sparks[i].maxLife) {
      _sparks[i].active = false;
      continue;
    }
    _sparks[i].x += _sparks[i].vx * dt;
    _sparks[i].y += _sparks[i].vy * dt;
  }
}

void ChristmasClockface::updateSnowman(float dt)
{
  // Update window snow burst puffs
  for (uint8_t i = 0; i < WIN_PUFF_COUNT; ++i) {
    if (!_winPuffs[i].active) continue;
    _winPuffs[i].life += dt;
    if (_winPuffs[i].life >= _winPuffs[i].maxLife) {
      _winPuffs[i].active = false;
      continue;
    }
    _winPuffs[i].x += _winPuffs[i].vx * dt;
    _winPuffs[i].y += _winPuffs[i].vy * dt;
    _winPuffs[i].vy += 12.0f * dt; // Gravity drops snow specks back down
  }

  // Normal mode periodic schedule
  if (!_demoMode && _snowmanPhase == SNOWMAN_IDLE) {
    _snowmanCooldown -= dt;
    if (_snowmanCooldown <= 0.0f) {
      startSnowman();
      _snowmanCooldown = randFloat(150.0f, 270.0f);
    }
  }

  switch (_snowmanPhase) {
    case SNOWMAN_IDLE:
      _snowmanRise = 0.0f;
      break;

    case SNOWMAN_EMERGE: {
      _snowmanTimer += dt;
      float t = _snowmanTimer / 1.4f;
      if (t > 1.0f) t = 1.0f;
      _snowmanRise = smoothstep01(t);
      if (t >= 1.0f) {
        _snowmanRise = 1.0f;
        _snowmanPhase = SNOWMAN_DANCE;
        _snowmanTimer = 0.0f;
        _snowmanDancePhase = 0.0f;
      }
      break;
    }

    case SNOWMAN_DANCE: {
      _snowmanTimer += dt;
      _snowmanDancePhase += dt * 7.2f;
      if (_snowmanTimer >= 5.0f) {
        _snowmanPhase = SNOWMAN_SINK;
        _snowmanTimer = 0.0f;
        for (int k = 0; k < 3; ++k) {
          spawnWinSnowPuff(static_cast<float>(SNOWMAN_CX) + randFloat(-2.0f, 2.0f),
                           static_cast<float>(SNOWMAN_BASE_Y - 1));
        }
      }
      break;
    }

    case SNOWMAN_SINK: {
      _snowmanTimer += dt;
      float t = _snowmanTimer / 1.4f;
      if (t > 1.0f) t = 1.0f;
      _snowmanRise = 1.0f - smoothstep01(t);
      if (t >= 1.0f) {
        _snowmanRise = 0.0f;
        _snowmanPhase = SNOWMAN_IDLE;
        _snowmanTimer = 0.0f;
      }
      break;
    }
  }
}

void ChristmasClockface::updateDemo(float dt)
{
  if (_santaPhase != SANTA_IDLE || _snowmanPhase != SNOWMAN_IDLE) {
    _demoWait = DEMO_GAP_S;
    return;
  }
  _demoWait -= dt;
  if (_demoWait <= 0.0f) {
    if (_demoStep == 0) {
      // Showcase Santa visit with snowman popping up mid-walk so Santa pauses to watch!
      startSantaVisit(true);
    } else {
      // Showcase solo snowman dance in the window
      startSnowman();
    }
    _demoStep = static_cast<uint8_t>((_demoStep + 1) % DEMO_STEP_COUNT);
    _demoWait = DEMO_GAP_S;
  }
}

void ChristmasClockface::updateSantaSequence(float dt, int hour)
{
  // Track top-of-hour transitions for normal mode
  if (_lastHour == -1) {
    _lastHour = hour;
  } else if (hour != _lastHour) {
    _lastHour = hour;
    if (!_demoMode) {
      if (_santaPhase == SANTA_IDLE) {
        startSantaVisit(false);
      } else {
        _santaVisitPending = true;
      }
    }
  }

  // Startup trigger for testing (runs once shortly after entering the face,
  // including a mid-walk snowman cameo to demonstrate pause-and-watch behavior)
  if (_startupTriggerPending && _santaPhase == SANTA_IDLE) {
    _startupTriggerDelay -= dt;
    if (_startupTriggerDelay <= 0.0f) {
      _startupTriggerPending = false;
      startSantaVisit(true);
    }
  }

  if (_santaPhase == SANTA_IDLE && _santaVisitPending) {
    _santaVisitPending = false;
    startSantaVisit(false);
  }

  // If the snowman is out in the window while Santa is visible in the room
  // (walking, looking around, crouching, or standing in the open hearth),
  // pause Santa and have him look up/out the window at the dancing snowman!
  const bool snowmanOut = (_snowmanPhase != SNOWMAN_IDLE);
  bool santaCanWatch = _santaVisible && (
      _santaPhase == SANTA_WALK_TO_TREE ||
      _santaPhase == SANTA_LOOK_AROUND ||
      _santaPhase == SANTA_CROUCH ||
      _santaPhase == SANTA_WALK_TO_FP ||
      (_santaPhase == SANTA_DESCEND && _santaY >= static_cast<float>(HEARTH_FLOOR_Y) - 0.5f) ||
      (_santaPhase == SANTA_ASCEND && _santaY >= static_cast<float>(HEARTH_FLOOR_Y) - 4.0f));

  if (snowmanOut && santaCanWatch) {
    _santaPausedForSnowman = true;
    _santaWatchTimer += dt;
    return;
  }
  _santaPausedForSnowman = false;
  _santaWatchTimer = 0.0f;

  switch (_santaPhase) {
    case SANTA_IDLE:
      _fireIntensity = 1.0f;
      _fpExpand = 0.0f;
      _santaVisible = false;
      break;

    case SANTA_SLEIGH: {
      // If the snowman is dancing while Santa's sleigh is in view in the window,
      // pause the sleigh hovering in mid-air to watch the snowman!
      bool sleighInWindow = (_sleighX >= static_cast<float>(WIN_GLASS_L - 2) &&
                             _sleighX <= static_cast<float>(WIN_GLASS_R + 1));
      if (snowmanOut && sleighInWindow) {
        break;
      }
      // Sleigh & reindeer glide left-to-right across the snowy window
      _sleighX += 11.5f * dt;
      if (_sleighX > static_cast<float>(WIN_GLASS_R + 12)) {
        _santaPhase = SANTA_WAIT_AFTER_SLEIGH;
        _phaseTimer = SLEIGH_TO_FIRE_DELAY_S;
      }
      break;
    }

    case SANTA_WAIT_AFTER_SLEIGH: {
      // Wait 10 seconds after Santa's sleigh passes before extinguishing fire
      _phaseTimer -= dt;
      if (_phaseTimer <= 0.0f) {
        _santaPhase = SANTA_FIRE_OUT;
        _phaseTimer = 0.0f;
        _smokeSpawnTimer = 0.05f;
      }
      break;
    }

    case SANTA_FIRE_OUT: {
      // Fire dies down and goes out over ~1.8s with wisps of smoke
      _phaseTimer += dt;
      float t = _phaseTimer / 1.8f;
      if (t > 1.0f) t = 1.0f;
      _fireIntensity = 1.0f - t;

      _smokeSpawnTimer -= dt;
      if (_smokeSpawnTimer <= 0.0f && t > 0.25f) {
        _smokeSpawnTimer = 0.28f;
        spawnSmoke(static_cast<float>(FP_CX), static_cast<float>(HEARTH_FLOOR_Y - 2));
      }

      if (t >= 1.0f) {
        _fireIntensity = 0.0f;
        _santaPhase = SANTA_FP_EXPAND;
        _phaseTimer = 0.0f;
        _sparkSpawnTimer = 0.05f;
      }
      break;
    }

    case SANTA_FP_EXPAND: {
      // Fireplace magically expands taller & wider to make room for Santa
      _phaseTimer += dt;
      float t = _phaseTimer / 1.8f;
      if (t > 1.0f) t = 1.0f;
      _fpExpand = t;

      _sparkSpawnTimer -= dt;
      if (_sparkSpawnTimer <= 0.0f) {
        _sparkSpawnTimer = 0.14f;
        FireplaceGeom fp = computeFireplaceGeom();
        float sx = (random(0, 2) == 0)
                   ? static_cast<float>(fp.surroundL)
                   : static_cast<float>(fp.surroundR);
        float sy = randFloat(static_cast<float>(fp.mantelTop), static_cast<float>(fp.boxBottom - 2));
        spawnSpark(sx, sy, randFloat(-2.5f, 2.5f), -randFloat(3.0f, 6.0f),
                   randFloat(0.45f, 0.8f),
                   (random(0, 2) == 0) ? COLOR_MAGIC_GOLD : COLOR_MAGIC_WHITE);
      }

      if (t >= 1.0f) {
        _fpExpand = 1.0f;
        _santaPhase = SANTA_DESCEND;
        _phaseTimer = 0.0f;
        _santaVisible = true;
        _santaHasSack = true;
        _santaDir = -1;
        _santaX = static_cast<float>(FP_CX);
        _santaY = 29.0f; // Starts tucked up inside the expanded chimney (boxTop = 30)
        _landingPuffDone = false;
      }
      break;
    }

    case SANTA_DESCEND: {
      // Santa slides smoothly down the expanded chimney onto the hearth
      _phaseTimer += dt;
      const float slideDur = 1.6f;
      const float settleDur = 0.55f;
      if (_phaseTimer < slideDur) {
        float t = smoothstep01(_phaseTimer / slideDur);
        _santaY = 29.0f + (static_cast<float>(HEARTH_FLOOR_Y) - 29.0f) * t;
      } else {
        _santaY = static_cast<float>(HEARTH_FLOOR_Y);
        if (!_landingPuffDone) {
          _landingPuffDone = true;
          // Little chimney soot & magic dust puff on landing
          for (int k = 0; k < 5; ++k) {
            spawnSpark(static_cast<float>(FP_CX) + randFloat(-3.0f, 3.0f),
                       static_cast<float>(HEARTH_FLOOR_Y - 1),
                       randFloat(-6.0f, 6.0f), -randFloat(2.0f, 5.5f),
                       randFloat(0.45f, 0.75f),
                       (k & 1) ? COLOR_SMOKE : COLOR_MAGIC_GOLD);
          }
        }
        if (_phaseTimer >= slideDur + settleDur) {
          _santaY = static_cast<float>(FLOOR_WALK_Y);
          _santaDir = -1;
          _santaWalkPhase = 0.0f;
          _santaPhase = SANTA_WALK_TO_TREE;
          _phaseTimer = 0.0f;
        }
      }
      break;
    }

    case SANTA_WALK_TO_TREE: {
      // Santa walks across the living room rug to the Christmas tree on the left
      _santaDir = -1;
      _santaY = static_cast<float>(FLOOR_WALK_Y);
      _santaX -= 9.2f * dt;
      _santaWalkPhase += dt * 7.5f;
      if (_snowmanTriggerOnWalk && _santaX <= 38.0f && _snowmanPhase == SNOWMAN_IDLE) {
        _snowmanTriggerOnWalk = false;
        startSnowman();
      }
      if (_santaX <= static_cast<float>(SANTA_TREE_STOP_X)) {
        _santaX = static_cast<float>(SANTA_TREE_STOP_X);
        _santaPhase = SANTA_LOOK_AROUND;
        _phaseTimer = 0.0f;
      }
      break;
    }

    case SANTA_LOOK_AROUND: {
      // Santa pauses by the tree and looks left and right around the room
      _phaseTimer += dt;
      if (_phaseTimer < 0.65f) {
        _santaDir = -1; // Looks at the tree
      } else if (_phaseTimer < 1.55f) {
        _santaDir = 1;  // Looks right across the room
      } else if (_phaseTimer < 2.25f) {
        _santaDir = -1; // Glances back left
      } else if (_phaseTimer < 2.75f) {
        _santaDir = 1;  // One more quick check right
      } else {
        _santaDir = -1; // Faces tree and crouches
        _santaPhase = SANTA_CROUCH;
        _phaseTimer = 0.0f;
      }
      break;
    }

    case SANTA_CROUCH: {
      // Santa crouches by the tree and places a bright gift under the boughs
      _santaDir = -1;
      _phaseTimer += dt;
      if (!_giftDelivered && _phaseTimer >= 1.2f) {
        _giftDelivered = true;
        _santaHasSack = false;
        for (int k = 0; k < 6; ++k) {
          spawnSpark(16.5f + randFloat(-2.0f, 2.0f), 47.0f + randFloat(-1.5f, 1.0f),
                     randFloat(-5.0f, 5.0f), -randFloat(3.5f, 7.5f),
                     randFloat(0.55f, 0.9f),
                     (k & 1) ? COLOR_MAGIC_GOLD : COLOR_MAGIC_WHITE);
        }
      }
      if (_phaseTimer >= 2.7f) {
        _santaDir = 1;
        _santaWalkPhase = 0.0f;
        _santaPhase = SANTA_WALK_TO_FP;
        _phaseTimer = 0.0f;
      }
      break;
    }

    case SANTA_WALK_TO_FP: {
      // Santa walks back across the room to the expanded fireplace
      _santaDir = 1;
      _santaY = static_cast<float>(FLOOR_WALK_Y);
      _santaX += 9.2f * dt;
      _santaWalkPhase += dt * 7.5f;
      if (_santaX >= static_cast<float>(FP_CX)) {
        _santaX = static_cast<float>(FP_CX);
        _santaY = static_cast<float>(HEARTH_FLOOR_Y);
        _santaDir = -1; // Turn toward room for a quick farewell wave
        _santaPhase = SANTA_ASCEND;
        _phaseTimer = 0.0f;
        _sparkSpawnTimer = 0.1f;
      }
      break;
    }

    case SANTA_ASCEND: {
      // Santa gives a quick wave, then magically rises back up the chimney
      _phaseTimer += dt;
      const float waveDur = 0.65f;
      const float riseDur = 1.65f;
      if (_phaseTimer < waveDur) {
        _santaY = static_cast<float>(HEARTH_FLOOR_Y);
      } else {
        float t = (_phaseTimer - waveDur) / riseDur;
        if (t > 1.0f) t = 1.0f;
        float ease = smoothstep01(t);
        _santaY = static_cast<float>(HEARTH_FLOOR_Y) -
                  (static_cast<float>(HEARTH_FLOOR_Y) - 28.0f) * ease;

        _sparkSpawnTimer -= dt;
        if (_sparkSpawnTimer <= 0.0f && t < 0.92f) {
          _sparkSpawnTimer = 0.12f;
          spawnSpark(static_cast<float>(FP_CX) + randFloat(-3.0f, 3.0f),
                     _santaY - 1.0f,
                     randFloat(-2.5f, 2.5f), randFloat(2.0f, 5.0f),
                     randFloat(0.45f, 0.75f),
                     (random(0, 2) == 0) ? COLOR_MAGIC_GOLD : COLOR_MAGIC_WHITE);
        }

        if (t >= 1.0f) {
          _santaVisible = false;
          _santaPhase = SANTA_FP_REVERT;
          _phaseTimer = 0.0f;
          _sparkSpawnTimer = 0.05f;
        }
      }
      break;
    }

    case SANTA_FP_REVERT: {
      // Fireplace smoothly shrinks back to its original cozy size
      _phaseTimer += dt;
      float t = _phaseTimer / 1.8f;
      if (t > 1.0f) t = 1.0f;
      _fpExpand = 1.0f - t;

      _sparkSpawnTimer -= dt;
      if (_sparkSpawnTimer <= 0.0f) {
        _sparkSpawnTimer = 0.16f;
        FireplaceGeom fp = computeFireplaceGeom();
        float sx = (random(0, 2) == 0)
                   ? static_cast<float>(fp.surroundL)
                   : static_cast<float>(fp.surroundR);
        float sy = randFloat(static_cast<float>(fp.mantelTop), static_cast<float>(fp.boxBottom - 2));
        spawnSpark(sx, sy, randFloat(-2.0f, 2.0f), -randFloat(2.5f, 5.0f),
                   randFloat(0.4f, 0.7f), COLOR_MAGIC_GOLD);
      }

      if (t >= 1.0f) {
        _fpExpand = 0.0f;
        _santaPhase = SANTA_FIRE_START;
        _phaseTimer = 0.0f;
        // Initial ignition sparks on the logs
        for (int k = 0; k < 4; ++k) {
          spawnSpark(static_cast<float>(FP_CX) + randFloat(-2.5f, 2.5f),
                     static_cast<float>(HEARTH_FLOOR_Y - 2),
                     randFloat(-3.0f, 3.0f), -randFloat(4.0f, 8.0f),
                     randFloat(0.4f, 0.65f), COLOR_FLAME_YELLOW);
        }
      }
      break;
    }

    case SANTA_FIRE_START: {
      // Fire catches and swells back to a cozy warm blaze
      _phaseTimer += dt;
      float t = _phaseTimer / 1.8f;
      if (t > 1.0f) t = 1.0f;
      _fireIntensity = smoothstep01(t);
      if (t >= 1.0f) {
        _fireIntensity = 1.0f;
        _santaPhase = SANTA_IDLE;
        _phaseTimer = 0.0f;
      }
      break;
    }
  }
}

void ChristmasClockface::renderRoom(const FireplaceGeom &fp)
{
  const float glowLevel = _fireIntensity * (0.86f + 0.14f * _fireFlicker);
  const uint8_t warmMix = clampU8(glowLevel * 255.0f);

  const uint16_t wallA = blend565(COLOR_WALL_DIM_A, COLOR_WALL_A, warmMix);
  const uint16_t wallB = blend565(COLOR_WALL_DIM_B, COLOR_WALL_B, warmMix);
  const uint16_t wainHi = blend565(COLOR_WAINSCOT_DIM_H, COLOR_WAINSCOT_HI, warmMix);
  const uint16_t wainLo = blend565(COLOR_WAINSCOT_DIM_L, COLOR_WAINSCOT_LO, warmMix);
  const uint16_t floorA = blend565(COLOR_FLOOR_DIM_A, COLOR_FLOOR_A, warmMix);
  const uint16_t floorB = blend565(COLOR_FLOOR_DIM_B, COLOR_FLOOR_B, warmMix);

  // 1. Crown molding (y = 0..2)
  for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
    setFbPixel(x, 0, COLOR_CROWN_DARK);
    setFbPixel(x, 1, COLOR_CROWN_HI);
    setFbPixel(x, 2, COLOR_TRIM_DARK);
  }

  // 2. Dark cozy striped wallpaper (y = 3..36) with restrained firelight glow near hearth
  const float fireCx = static_cast<float>(FP_CX);
  const float fireCy = static_cast<float>(fp.boxBottom - 4);
  for (int16_t y = 3; y <= 36; ++y) {
    float dy = static_cast<float>(y) - fireCy;
    for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
      uint16_t base = ((x >> 1) & 1) ? wallA : wallB;
      if (glowLevel > 0.02f) {
        float dx = static_cast<float>(x) - fireCx;
        float distSq = dx * dx + dy * dy;
        if (distSq < 520.0f) {
          float falloff = 1.0f - (distSq / 520.0f);
          uint8_t a = clampU8(falloff * falloff * glowLevel * 44.0f);
          base = blend565(base, COLOR_FIRELIGHT, a);
        }
      }
      setFbPixel(x, y, base);
    }
  }

  // 3. Chair rail (y = 37..38) & Wood wainscoting (y = 39..47) & Baseboard (y = 48)
  for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
    setFbPixel(x, 37, COLOR_CROWN_HI);
    setFbPixel(x, 38, COLOR_TRIM_DARK);
    for (int16_t y = 39; y <= 47; ++y) {
      uint16_t col = ((x % 4) == 0) ? COLOR_TRIM_DARK : (((x % 4) == 1) ? wainHi : wainLo);
      if (glowLevel > 0.02f && x > 32) {
        float dx = static_cast<float>(x) - fireCx;
        float dy = static_cast<float>(y) - fireCy;
        float distSq = dx * dx + dy * dy;
        if (distSq < 460.0f) {
          float falloff = 1.0f - (distSq / 460.0f);
          col = blend565(col, COLOR_FIRELIGHT, clampU8(falloff * glowLevel * 48.0f));
        }
      }
      setFbPixel(x, y, col);
    }
    setFbPixel(x, 48, COLOR_TRIM_DARK);
  }

  // 4. Hardwood floor (y = 49..63) with localized hearth firelight bounce
  for (int16_t y = 49; y < MATRIX_SIZE; ++y) {
    bool isSeam = ((y - 49) % 3 == 2);
    uint16_t plankCol = (((y - 49) / 3) & 1) ? floorA : floorB;
    for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
      uint16_t col = isSeam ? COLOR_FLOOR_SEAM : plankCol;
      if (!isSeam && ((x + ((y / 3) * 11)) % 19 == 0)) {
        col = COLOR_FLOOR_SEAM;
      }
      if (glowLevel > 0.02f) {
        float dx = static_cast<float>(x) - fireCx;
        float dy = (static_cast<float>(y) - 50.0f) * 2.2f;
        float distSq = dx * dx + dy * dy;
        if (distSq < 420.0f) {
          float falloff = 1.0f - (distSq / 420.0f);
          col = blend565(col, COLOR_FIRELIGHT, clampU8(falloff * falloff * glowLevel * 74.0f));
        }
      }
      setFbPixel(x, y, col);
    }
  }

  // 5. Cozy braided living-room rug (x = 21..42, y = 50..53)
  uint16_t rugMain   = blend565(COLOR_RUG_DARK, COLOR_RUG_MAIN, clampU8(130.0f + glowLevel * 125.0f));
  uint16_t rugBorder = blend565(COLOR_FLOOR_DIM_A, COLOR_RUG_BORDER, clampU8(140.0f + glowLevel * 115.0f));
  for (int16_t y = 50; y <= 53; ++y) {
    int16_t inset = (y == 50 || y == 53) ? 1 : 0;
    for (int16_t x = 21 + inset; x <= 42 - inset; ++x) {
      bool edge = (y == 50 || y == 53 || x == 21 + inset || x == 42 - inset);
      uint16_t col = edge ? rugBorder : (((x + y) & 1) ? rugMain : COLOR_RUG_DARK);
      setFbPixel(x, y, col);
    }
  }
}

void ChristmasClockface::renderSleighInWindow()
{
  if (_santaPhase != SANTA_SLEIGH) return;

  int16_t sx = static_cast<int16_t>(roundf(_sleighX));
  // Glide across the wide upper sky panes (above the horizontal muntin at y = 15)
  int16_t sy = 10 + static_cast<int16_t>(roundf(sinf(_animTime * 4.5f) * 0.9f));
  bool stride = (static_cast<int>(_animTime * 9.0f) & 1) != 0;

  // Magical golden stardust trail behind the sleigh
  for (int16_t k = 1; k <= 3; ++k) {
    int16_t tx = sx - 4 - k * 2;
    int16_t ty = sy + ((k + (stride ? 1 : 0)) & 1);
    uint8_t a = static_cast<uint8_t>(210 - k * 50);
    blendWindowPixel(tx, ty, COLOR_SLEIGH_SPARK, a);
  }

  // Sleigh runners (gold)
  for (int16_t dx = -3; dx <= 1; ++dx) {
    setWindowPixel(sx + dx, sy + 2, COLOR_SLEIGH_GOLD);
  }
  setWindowPixel(sx + 2, sy + 1, COLOR_SLEIGH_GOLD); // Curved front runner tip

  // Crimson sleigh body
  for (int16_t dx = -3; dx <= 1; ++dx) {
    setWindowPixel(sx + dx, sy + 1, COLOR_SLEIGH_RED);
  }
  setWindowPixel(sx - 3, sy, COLOR_SLEIGH_RED);
  setWindowPixel(sx - 2, sy, COLOR_SACK_MAIN);   // Toy sack
  setWindowPixel(sx - 1, sy, COLOR_SLEIGH_RED);
  setWindowPixel(sx,     sy, COLOR_SLEIGH_RED);
  setWindowPixel(sx + 1, sy, COLOR_SLEIGH_GOLD); // Front trim

  // Miniature Santa in sleigh
  setWindowPixel(sx - 1, sy - 1, COLOR_SANTA_WHITE); // Beard/trim
  setWindowPixel(sx - 1, sy - 2, COLOR_SANTA_RED);   // Santa hat
  setWindowPixel(sx - 2, sy - 2, COLOR_SANTA_WHITE); // Pom-pom

  // Harness / reins connecting sleigh to reindeer
  for (int16_t dx = 2; dx <= 8; ++dx) {
    blendWindowPixel(sx + dx, sy, COLOR_SLEIGH_GOLD, 165);
  }

  // Rear reindeer (dx = 4..6)
  setWindowPixel(sx + 4, sy,     COLOR_DEER_BODY);
  setWindowPixel(sx + 5, sy,     COLOR_DEER_BODY);
  setWindowPixel(sx + 6, sy - 1, COLOR_DEER_BODY);
  setWindowPixel(sx + 6, sy - 2, COLOR_DEER_ANTLER);
  setWindowPixel(sx + 4, sy + 1, stride ? COLOR_DEER_BODY : COLOR_DEER_ANTLER);
  setWindowPixel(sx + 6, sy + 1, stride ? COLOR_DEER_ANTLER : COLOR_DEER_BODY);

  // Lead reindeer — Rudolph! (dx = 8..11)
  setWindowPixel(sx + 8,  sy,     COLOR_DEER_BODY);
  setWindowPixel(sx + 9,  sy,     COLOR_DEER_BODY);
  setWindowPixel(sx + 10, sy - 1, COLOR_DEER_BODY);
  setWindowPixel(sx + 10, sy - 2, COLOR_DEER_ANTLER);
  setWindowPixel(sx + 8,  sy + 1, stride ? COLOR_DEER_ANTLER : COLOR_DEER_BODY);
  setWindowPixel(sx + 10, sy + 1, stride ? COLOR_DEER_BODY : COLOR_DEER_ANTLER);
  // Glowing red nose!
  setWindowPixel(sx + 11, sy - 1, COLOR_RUDOLPH_NOSE);
  blendWindowPixel(sx + 12, sy - 1, COLOR_RUDOLPH_NOSE, 110);
}

void ChristmasClockface::renderSnowmanInWindow()
{
  // Render window snow burst puffs
  for (uint8_t i = 0; i < WIN_PUFF_COUNT; ++i) {
    if (!_winPuffs[i].active) continue;
    float frac = 1.0f - (_winPuffs[i].life / _winPuffs[i].maxLife);
    blendWindowPixel(static_cast<int16_t>(roundf(_winPuffs[i].x)),
                     static_cast<int16_t>(roundf(_winPuffs[i].y)),
                     COLOR_SNOW_BRIGHT, clampU8(frac * 240.0f));
  }

  if (_snowmanPhase == SNOWMAN_IDLE || _snowmanRise <= 0.01f) return;

  // Snowman rises smoothly up out of the snowbank (clipped at y <= SNOWMAN_BASE_Y)
  const int16_t snowClipY = SNOWMAN_BASE_Y;
  int16_t baseY = snowClipY + static_cast<int16_t>(roundf((1.0f - _snowmanRise) * 10.0f));
  int16_t cx = SNOWMAN_CX;

  // Dance motion: cheerful hop, side-to-side shimmy, waving twig arms & fluttering scarf
  int8_t swayX = 0;
  int16_t hopY = 0;
  uint8_t armPose = 0;
  if (_snowmanPhase == SNOWMAN_DANCE) {
    int beat = static_cast<int>(_snowmanDancePhase) & 7;
    if (beat == 1 || beat == 2) swayX = -1;
    else if (beat == 5 || beat == 6) swayX = 1;
    if (beat == 1 || beat == 3 || beat == 5 || beat == 7) hopY = -1;
    armPose = static_cast<uint8_t>(beat & 3);
  }
  cx += swayX;
  const int16_t by = baseY + hopY;

  auto spx = [this, snowClipY](int16_t x, int16_t y, uint16_t col) {
    if (y <= snowClipY) {
      setWindowPixel(x, y, col);
    }
  };

  // Bottom snowball (5px wide, y = by - 2 .. by)
  for (int16_t dx = -2; dx <= 2; ++dx) {
    spx(cx + dx, by,     (dx <= -1) ? COLOR_SNOWMAN_SHADE : COLOR_SNOWMAN_BODY);
    spx(cx + dx, by - 1, (dx == -2) ? COLOR_SNOWMAN_SHADE : COLOR_SNOWMAN_BODY);
  }
  spx(cx - 1, by - 2, COLOR_SNOWMAN_SHADE);
  spx(cx,     by - 2, COLOR_SNOWMAN_BODY);
  spx(cx + 1, by - 2, COLOR_SNOWMAN_BODY);

  // Middle snowball (3px wide, y = by - 5 .. by - 3) with coal buttons
  for (int16_t y = by - 4; y <= by - 3; ++y) {
    spx(cx - 1, y, COLOR_SNOWMAN_SHADE);
    spx(cx,     y, COLOR_SNOWMAN_BODY);
    spx(cx + 1, y, COLOR_SNOWMAN_BODY);
  }
  spx(cx, by - 3, COLOR_SNOWMAN_HAT); // Coal button
  spx(cx, by - 4, COLOR_SNOWMAN_HAT); // Coal button

  // Waving twig arms!
  int8_t leftArmDy  = (armPose == 0 || armPose == 1) ? -1 : 1;
  int8_t rightArmDy = (armPose == 2 || armPose == 1) ? -1 : 1;
  spx(cx - 2, by - 4,              COLOR_SNOWMAN_TWIG);
  spx(cx - 3, by - 4 + leftArmDy,  COLOR_SNOWMAN_TWIG);
  spx(cx + 2, by - 4,              COLOR_SNOWMAN_TWIG);
  spx(cx + 3, by - 4 + rightArmDy, COLOR_SNOWMAN_TWIG);

  // Bright red winter scarf & fluttering tail (y = by - 5)
  spx(cx - 1, by - 5, COLOR_SNOWMAN_SCARF);
  spx(cx,     by - 5, COLOR_SNOWMAN_SCARF);
  spx(cx + 1, by - 5, COLOR_SNOWMAN_SCARF);
  spx(cx + 2, by - 5 + ((armPose & 1) ? 0 : 1), COLOR_SNOWMAN_SCARF); // Scarf tail

  // Head snowball (3px wide, y = by - 7 .. by - 6) with coal eyes & orange carrot nose
  spx(cx - 1, by - 6, COLOR_SNOWMAN_SHADE);
  spx(cx,     by - 6, COLOR_SNOWMAN_BODY);
  spx(cx + 1, by - 6, COLOR_SNOWMAN_BODY);
  spx(cx - 1, by - 7, COLOR_SNOWMAN_BODY);
  spx(cx,     by - 7, COLOR_SNOWMAN_BODY);
  spx(cx + 1, by - 7, COLOR_SNOWMAN_BODY);
  // Eyes & carrot nose (turns slightly with dance sway)
  int8_t faceDir = (swayX < 0) ? -1 : 1;
  spx(cx - 1, by - 7, COLOR_SNOWMAN_HAT);
  spx(cx + 1, by - 7, COLOR_SNOWMAN_HAT);
  spx(cx + faceDir * 1, by - 6, COLOR_SNOWMAN_CARROT);
  spx(cx + faceDir * 2, by - 6, COLOR_SNOWMAN_CARROT);

  // Cute black top hat with red ribbon band (y = by - 9 .. by - 8)
  for (int16_t dx = -2; dx <= 2; ++dx) {
    spx(cx + dx, by - 8, COLOR_SNOWMAN_HAT);
  }
  spx(cx - 1, by - 9, COLOR_SNOWMAN_HAT);
  spx(cx,     by - 9, COLOR_SNOWMAN_SCARF);
  spx(cx + 1, by - 9, COLOR_SNOWMAN_HAT);
}

void ChristmasClockface::renderWindow()
{
  // 1. Night sky gradient inside larger 24x22 glass pane
  for (int16_t y = WIN_GLASS_T; y <= WIN_GLASS_B; ++y) {
    uint16_t col = nightSkyColor(y);
    for (int16_t x = WIN_GLASS_L; x <= WIN_GLASS_R; ++x) {
      setFbPixel(x, y, col);
    }
  }

  // 2. Twinkling stars & crescent moon
  for (uint8_t i = 0; i < STAR_COUNT; ++i) {
    float tw = 0.5f + 0.5f * sinf(_stars[i].phase);
    uint16_t col = blend565(COLOR_STAR_DIM, COLOR_STAR_BRIGHT, clampU8(tw * 255.0f));
    setWindowPixel(_stars[i].x, _stars[i].y, col);
  }
  // Crescent moon in upper right of window
  setWindowPixel(36, 7, COLOR_MOON);
  setWindowPixel(37, 7, COLOR_MOON);
  setWindowPixel(38, 8, COLOR_MOON);
  setWindowPixel(37, 8, COLOR_MOON);
  setWindowPixel(37, 9, COLOR_MOON);
  setWindowPixel(38, 9, COLOR_MOON);
  setWindowPixel(36, 10, COLOR_MOON);
  setWindowPixel(37, 10, COLOR_MOON);

  // 3. Distant snowy hills & winter pine silhouettes along bottom of glass (y = 21..26)
  for (int16_t x = WIN_GLASS_L; x <= WIN_GLASS_R; ++x) {
    int16_t hillTop = 23;
    if (x <= 22) hillTop = 21;
    else if (x <= 26 || x >= 36) hillTop = 22;
    for (int16_t y = hillTop; y <= WIN_GLASS_B; ++y) {
      uint16_t col = (y <= hillTop + 1) ? COLOR_NIGHT_HILL : COLOR_NIGHT_HILL_SH;
      setWindowPixel(x, y, col);
    }
  }
  // Silhouette winter pine trees with snowy tips (leaving lower-right snowdrift clear for snowman)
  const struct { int16_t x; int16_t baseY; } PINES[3] = {
    {19, 21}, {24, 22}, {38, 22}
  };
  for (int i = 0; i < 3; ++i) {
    int16_t px = PINES[i].x;
    int16_t by = PINES[i].baseY;
    setWindowPixel(px,     by - 3, COLOR_NIGHT_HILL); // Snow-dusted tip
    setWindowPixel(px - 1, by - 2, COLOR_NIGHT_PINE);
    setWindowPixel(px,     by - 2, COLOR_NIGHT_PINE);
    setWindowPixel(px + 1, by - 2, COLOR_NIGHT_PINE);
    setWindowPixel(px - 1, by - 1, COLOR_NIGHT_PINE);
    setWindowPixel(px,     by - 1, COLOR_NIGHT_PINE);
    setWindowPixel(px + 1, by - 1, COLOR_NIGHT_PINE);
    setWindowPixel(px,     by,     COLOR_NIGHT_PINE);
  }

  // 4. Santa's sleigh & dancing snowman outside the window
  renderSleighInWindow();
  renderSnowmanInWindow();

  // 5. Falling snowflakes outside
  for (uint8_t i = 0; i < SNOW_COUNT; ++i) {
    int16_t sx = static_cast<int16_t>(roundf(_snow[i].x));
    int16_t sy = static_cast<int16_t>(roundf(_snow[i].y));
    if (_snow[i].bright) {
      setWindowPixel(sx, sy, COLOR_SNOW_BRIGHT);
    } else {
      blendWindowPixel(sx, sy, COLOR_SNOW_DIM, 195);
    }
  }

  // 6. Subtle frost/snow tucked in bottom corners of the glass
  blendWindowPixel(WIN_GLASS_L,     WIN_GLASS_B, COLOR_SNOW_BRIGHT, 180);
  blendWindowPixel(WIN_GLASS_L + 1, WIN_GLASS_B, COLOR_SNOW_DIM,    120);
  blendWindowPixel(WIN_GLASS_R,     WIN_GLASS_B, COLOR_SNOW_BRIGHT, 180);
  blendWindowPixel(WIN_GLASS_R - 1, WIN_GLASS_B, COLOR_SNOW_DIM,    120);

  // 7. Window cross muntins (drawn over sky/snow/sleigh so scene is truly outside)
  const int16_t midX = 28;
  const int16_t midY = 15;
  for (int16_t y = WIN_GLASS_T; y <= WIN_GLASS_B; ++y) {
    setFbPixel(midX, y, COLOR_WIN_MUNTIN);
  }
  for (int16_t x = WIN_GLASS_L; x <= WIN_GLASS_R; ++x) {
    setFbPixel(x, midY, COLOR_WIN_MUNTIN);
  }

  // 8. Dark outer recessed shadow so bright cream frame pops cleanly off the wall
  for (int16_t x = WIN_FRAME_L - 1; x <= WIN_FRAME_R + 1; ++x) {
    setFbPixel(x, WIN_FRAME_T - 1, COLOR_BLACK);
  }
  for (int16_t y = WIN_FRAME_T; y <= WIN_FRAME_B; ++y) {
    setFbPixel(WIN_FRAME_L - 1, y, COLOR_BLACK);
    setFbPixel(WIN_FRAME_R + 1, y, COLOR_BLACK);
  }

  // 9. Crisp 1px bright cream/ivory window frame & wider sill
  for (int16_t x = WIN_FRAME_L; x <= WIN_FRAME_R; ++x) {
    setFbPixel(x, WIN_FRAME_T, COLOR_WIN_WOOD_HI);
    setFbPixel(x, WIN_FRAME_B, COLOR_WIN_WOOD);
  }
  for (int16_t y = WIN_FRAME_T; y <= WIN_FRAME_B; ++y) {
    setFbPixel(WIN_FRAME_L, y, COLOR_WIN_WOOD_HI);
    setFbPixel(WIN_FRAME_R, y, COLOR_WIN_WOOD_DARK);
  }
  // Wider windowsill & crisp underside shadow
  for (int16_t x = WIN_FRAME_L - 1; x <= WIN_FRAME_R + 1; ++x) {
    setFbPixel(x, WIN_FRAME_B + 1, COLOR_WIN_WOOD_HI);
    setFbPixel(x, WIN_FRAME_B + 2, COLOR_BLACK);
  }
}

void ChristmasClockface::drawStocking(int16_t x, int16_t y, uint16_t bodyColor, int8_t toeDir)
{
  // White fur cuff
  setFbPixel(x,     y, COLOR_WHITE_CUFF);
  setFbPixel(x + 1, y, COLOR_WHITE_CUFF);
  // Stocking leg
  setFbPixel(x,     y + 1, bodyColor);
  setFbPixel(x + 1, y + 1, bodyColor);
  setFbPixel(x,     y + 2, bodyColor);
  setFbPixel(x + 1, y + 2, bodyColor);
  // Foot & toe
  setFbPixel(x,     y + 3, bodyColor);
  setFbPixel(x + 1, y + 3, bodyColor);
  setFbPixel((toeDir > 0) ? (x + 2) : (x - 1), y + 3, bodyColor);
}

void ChristmasClockface::renderFireplace(const FireplaceGeom &fp)
{
  const float glowLevel = _fireIntensity * (0.86f + 0.14f * _fireFlicker);
  const uint8_t warmMix = clampU8(glowLevel * 255.0f);
  const uint16_t brickA = blend565(COLOR_BRICK_DIM_A, COLOR_BRICK_A, warmMix);
  const uint16_t brickB = blend565(COLOR_BRICK_DIM_B, COLOR_BRICK_B, warmMix);

  auto brickColor = [brickA, brickB](int16_t x, int16_t y) -> uint16_t {
    if ((y % 3) == 0) return COLOR_BRICK_MORTAR;
    int16_t row = y / 3;
    int16_t offset = (row & 1) ? 2 : 0;
    if (((x + offset) % 4) == 0) return COLOR_BRICK_MORTAR;
    return (((x + offset) / 4 + row) & 1) ? brickA : brickB;
  };

  // 1. Chimney breast above mantel (y = 3 .. mantelTop - 1) with dark 1px outer border
  for (int16_t y = 3; y < fp.mantelTop; ++y) {
    setFbPixel(fp.chimL - 1, y, COLOR_BLACK);
    setFbPixel(fp.chimR + 1, y, COLOR_BLACK);
    for (int16_t x = fp.chimL; x <= fp.chimR; ++x) {
      uint16_t col = brickColor(x, y);
      if (x == fp.chimL) col = blend565(col, COLOR_MANTEL_HI, 35);
      else if (x == fp.chimR) col = blend565(col, COLOR_BLACK, 70);
      setFbPixel(x, y, col);
    }
  }

  // 2. Festive Christmas wreath hanging on the chimney breast
  const int16_t wcx = FP_CX;
  const int16_t wcy = fp.wreathY;
  for (int16_t dy = -4; dy <= 4; ++dy) {
    for (int16_t dx = -4; dx <= 4; ++dx) {
      int16_t d2 = dx * dx + dy * dy;
      if (d2 >= 5 && d2 <= 17) {
        uint16_t col = ((dx + dy) & 1) ? COLOR_PINE_MID : COLOR_PINE_HI;
        if (dy > 2) col = COLOR_PINE_DARK;
        setFbPixel(wcx + dx, wcy + dy, col);
      }
    }
  }
  // Red ribbon bow & holly berries on wreath
  setFbPixel(wcx,     wcy + 3, COLOR_BERRY_RED);
  setFbPixel(wcx - 1, wcy + 4, COLOR_BERRY_RED);
  setFbPixel(wcx + 1, wcy + 4, COLOR_BERRY_RED);
  setFbPixel(wcx - 2, wcy - 2, COLOR_BERRY_RED);
  setFbPixel(wcx + 2, wcy - 1, COLOR_STAR_GOLD);
  setFbPixel(wcx - 3, wcy + 1, COLOR_STAR_GOLD);
  setFbPixel(wcx + 3, wcy + 1, COLOR_BERRY_RED);

  // 3. Brick fireplace surround (y = surroundTop .. boxBottom) with dark 1px outer border
  for (int16_t y = fp.surroundTop; y <= fp.boxBottom; ++y) {
    setFbPixel(fp.surroundL - 1, y, COLOR_BLACK);
    setFbPixel(fp.surroundR + 1, y, COLOR_BLACK);
    for (int16_t x = fp.surroundL; x <= fp.surroundR; ++x) {
      if (x >= fp.boxL && x <= fp.boxR && y >= fp.boxTop && y <= fp.boxBottom) {
        continue; // Firebox interior drawn separately
      }
      uint16_t col = brickColor(x, y);
      if (x == fp.surroundL) col = blend565(col, COLOR_MANTEL_HI, 40);
      else if (x == fp.surroundR) col = blend565(col, COLOR_BLACK, 80);
      // Warm glow on bricks immediately bordering the firebox
      if (glowLevel > 0.05f &&
          x >= fp.boxL - 2 && x <= fp.boxR + 2 &&
          y >= fp.boxTop - 2) {
        col = blend565(col, COLOR_FIRELIGHT, clampU8(glowLevel * 65.0f));
      }
      setFbPixel(x, y, col);
    }
  }

  // Dark soot-lined arch border along top of firebox opening
  for (int16_t x = fp.boxL; x <= fp.boxR; ++x) {
    setFbPixel(x, fp.boxTop - 1, COLOR_HEARTH_DARK);
  }

  // 4. Firebox dark interior
  uint16_t boxBack = blend565(COLOR_FIREBOX_DARK, COLOR_FIREBOX_BACK, clampU8(glowLevel * 180.0f));
  for (int16_t y = fp.boxTop; y <= fp.boxBottom; ++y) {
    for (int16_t x = fp.boxL; x <= fp.boxR; ++x) {
      uint16_t col = boxBack;
      if (y == fp.boxTop || x == fp.boxL || x == fp.boxR) {
        col = COLOR_FIREBOX_DARK;
      } else if (glowLevel > 0.04f) {
        float ny = static_cast<float>(y - fp.boxTop) / static_cast<float>(fp.boxBottom - fp.boxTop + 1);
        col = blend565(col, COLOR_FLAME_RED, clampU8(ny * glowLevel * 95.0f));
      }
      setFbPixel(x, y, col);
    }
  }

  // 5. Mantel shelf (with pine garland & berries on top edge)
  for (int16_t x = fp.mantelL; x <= fp.mantelR; ++x) {
    setFbPixel(x, fp.mantelTop,     COLOR_MANTEL_HI);
    setFbPixel(x, fp.mantelTop + 1, COLOR_MANTEL_WOOD);
    setFbPixel(x, fp.mantelBottom,  COLOR_MANTEL_DARK);
    // Festive pine garland resting on the mantel
    if (x > fp.mantelL && x < fp.mantelR) {
      uint16_t gCol = ((x & 1) == 0) ? COLOR_PINE_MID : COLOR_PINE_HI;
      if ((x % 5) == 0) gCol = COLOR_BERRY_RED;
      else if ((x % 7) == 0) gCol = COLOR_STAR_GOLD;
      setFbPixel(x, fp.mantelTop - 1, gCol);
    }
  }

  // 6. Two cute Christmas stockings hanging from the mantel sides (clear of firebox)
  drawStocking(fp.surroundL, fp.surroundTop, COLOR_STOCKING_RED, 1);
  drawStocking(fp.surroundR - 1, fp.surroundTop, COLOR_STOCKING_GREEN, -1);

  // 7. Raised stone hearth slab (y = 50..51)
  for (int16_t x = fp.mantelL; x <= fp.mantelR; ++x) {
    uint16_t topCol = COLOR_HEARTH_STONE;
    if (glowLevel > 0.05f && x >= fp.boxL - 1 && x <= fp.boxR + 1) {
      topCol = blend565(topCol, COLOR_FIRELIGHT, clampU8(glowLevel * 90.0f));
    }
    setFbPixel(x, 50, topCol);
    setFbPixel(x, 51, COLOR_HEARTH_DARK);
  }
}

void ChristmasClockface::renderFire(const FireplaceGeom &fp)
{
  // Crossed wooden logs resting on the firebox floor
  uint16_t logMain = (_fireIntensity > 0.1f) ? COLOR_LOG_BARK : COLOR_LOG_CHAR;
  uint16_t logEmber = blend565(COLOR_LOG_CHAR, COLOR_LOG_EMBER, clampU8(_fireIntensity * 255.0f));
  for (int16_t dx = -3; dx <= 3; ++dx) {
    int16_t lx = FP_CX + dx;
    if (lx < fp.boxL || lx > fp.boxR) continue;
    setFbPixel(lx, fp.boxBottom,     (abs(dx) <= 1) ? logEmber : COLOR_LOG_CHAR);
    setFbPixel(lx, fp.boxBottom - 1, (abs(dx) <= 2) ? logMain : COLOR_LOG_CHAR);
  }
  // Diagonal log ends for depth
  if (FP_CX - 2 >= fp.boxL) setFbPixel(FP_CX - 2, fp.boxBottom - 2, logMain);
  if (FP_CX + 2 <= fp.boxR) setFbPixel(FP_CX + 2, fp.boxBottom - 2, logMain);

  if (_fireIntensity <= 0.02f) return;

  // Animated multi-layered flickering flames scaled smoothly by _fireIntensity
  const float maxFlameH = 8.5f * _fireIntensity;
  const int16_t fireL = fp.boxL + 1;
  const int16_t fireR = fp.boxR - 1;
  const float halfSpan = static_cast<float>(fireR - fireL) * 0.5f;

  for (int16_t x = fireL; x <= fireR; ++x) {
    float nx = (halfSpan > 0.1f)
               ? (static_cast<float>(x - FP_CX) / halfSpan)
               : 0.0f;
    float arch = 1.0f - 0.65f * nx * nx;
    float wave = 0.72f +
                 0.18f * sinf(_animTime * 11.5f + static_cast<float>(x) * 1.4f) +
                 0.12f * sinf(_animTime * 17.3f - static_cast<float>(x) * 2.1f);
    float colH = maxFlameH * arch * wave;
    int16_t topY = fp.boxBottom - 1 - static_cast<int16_t>(roundf(colH));
    if (topY < fp.boxTop + 1) topY = fp.boxTop + 1;

    for (int16_t y = fp.boxBottom - 1; y >= topY; --y) {
      float hFrac = (colH > 0.5f)
                    ? (static_cast<float>(fp.boxBottom - 1 - y) / colH)
                    : 1.0f;
      uint16_t col;
      if (hFrac < 0.25f && fabsf(nx) < 0.48f && _fireIntensity > 0.45f) {
        col = COLOR_FLAME_CORE;
      } else if (hFrac < 0.52f && fabsf(nx) < 0.72f) {
        col = COLOR_FLAME_YELLOW;
      } else if (hFrac < 0.80f) {
        col = COLOR_FLAME_ORANGE;
      } else {
        col = COLOR_FLAME_RED;
      }
      setFbPixel(x, y, col);
    }
  }
}

void ChristmasClockface::drawGiftBox(int16_t x, int16_t y, int16_t w, int16_t h,
                                     uint16_t boxColor, uint16_t shadeColor, uint16_t ribbonColor)
{
  int16_t midX = x + w / 2;
  int16_t midY = y + h / 2;
  for (int16_t py = y; py < y + h; ++py) {
    for (int16_t px = x; px < x + w; ++px) {
      uint16_t col = (px == x + w - 1 || py == y + h - 1) ? shadeColor : boxColor;
      if (px == midX || py == midY) col = ribbonColor;
      setFbPixel(px, py, col);
    }
  }
  // Tiny bow on top
  setFbPixel(midX - 1, y - 1, ribbonColor);
  setFbPixel(midX + 1, y - 1, ribbonColor);
}

void ChristmasClockface::renderTreeAndPresents()
{
  const float glowLevel = _fireIntensity * (0.86f + 0.14f * _fireFlicker);

  // 1. Tree skirt & wooden trunk
  for (int16_t x = TREE_CX - 5; x <= TREE_CX + 5; ++x) {
    setFbPixel(x, 48, (abs(x - TREE_CX) == 5) ? COLOR_GARLAND_GOLD : COLOR_RUG_MAIN);
    setFbPixel(x, 49, (abs(x - TREE_CX) >= 4) ? COLOR_GARLAND_GOLD : COLOR_RUG_DARK);
  }
  for (int16_t y = 45; y <= 48; ++y) {
    setFbPixel(TREE_CX - 1, y, COLOR_TRUNK_DARK);
    setFbPixel(TREE_CX,     y, COLOR_TRUNK);
    setFbPixel(TREE_CX + 1, y, COLOR_TRUNK);
  }

  // 2. Layered evergreen boughs (4 overlapping tiers from y = 14 to y = 44)
  struct Tier { int16_t yTop; int16_t yBot; int16_t wTop; int16_t wBot; };
  const Tier TIERS[4] = {
    { 14, 21, 0, 4 },
    { 20, 28, 2, 5 },
    { 29, 37, 4, 7 },
    { 36, 44, 4, 8 }
  };

  for (int t = 0; t < 4; ++t) {
    int16_t spanY = TIERS[t].yBot - TIERS[t].yTop;
    for (int16_t y = TIERS[t].yTop; y <= TIERS[t].yBot; ++y) {
      int16_t halfW = TIERS[t].wTop + ((y - TIERS[t].yTop) * (TIERS[t].wBot - TIERS[t].wTop)) / spanY;
      for (int16_t dx = -halfW; dx <= halfW; ++dx) {
        int16_t px = TREE_CX + dx;
        uint16_t col = COLOR_PINE_MID;
        if (dx < -halfW / 2 || y == TIERS[t].yBot) {
          col = COLOR_PINE_DARK;
        } else if (dx >= halfW - 1 || ((px + y) % 5 == 0)) {
          col = COLOR_PINE_HI;
        }
        // Subtle warm firelight rim on the right edge facing the fireplace
        if (glowLevel > 0.08f && dx == halfW) {
          col = blend565(col, COLOR_FIRELIGHT, clampU8(glowLevel * 55.0f));
        }
        setFbPixel(px, y, col);
      }
    }
  }

  // 3. Subtle draped golden garland strands across the boughs
  for (int16_t dx = -2; dx <= 2; ++dx) {
    blendFbPixel(TREE_CX + dx, 20 + (dx + 2) / 2, COLOR_GARLAND_GOLD, 160);
  }
  for (int16_t dx = -4; dx <= 4; ++dx) {
    blendFbPixel(TREE_CX + dx, 29 + (dx + 4) / 3, COLOR_GARLAND_GOLD, 150);
  }
  for (int16_t dx = -6; dx <= 6; ++dx) {
    blendFbPixel(TREE_CX + dx, 37 + (dx + 6) / 4, COLOR_GARLAND_GOLD, 150);
  }

  // 4. Twinkling colorful ornaments & fairy lights
  for (uint8_t i = 0; i < TREE_LIGHT_COUNT; ++i) {
    float tw = 0.45f + 0.55f * sinf(_treeLights[i].phase);
    uint16_t col = blend565(COLOR_PINE_DARK, _treeLights[i].color, clampU8(tw * 255.0f));
    setFbPixel(_treeLights[i].x, _treeLights[i].y, col);
  }

  // 5. Glowing golden star topper (centered at x = 10, y = 12)
  float starPulse = 0.65f + 0.35f * sinf(_animTime * 3.8f);
  uint16_t starCore = blend565(COLOR_STAR_GOLD, COLOR_STAR_WHITE, clampU8(starPulse * 210.0f));
  uint16_t starArms = blend565(COLOR_GARLAND_GOLD, COLOR_STAR_GOLD, clampU8(starPulse * 255.0f));
  blendFbPixel(TREE_CX, 9, COLOR_STAR_GOLD, clampU8(starPulse * 90.0f));
  setFbPixel(TREE_CX,     10, starArms);
  setFbPixel(TREE_CX,     11, starCore);
  setFbPixel(TREE_CX - 2, 12, starArms);
  setFbPixel(TREE_CX - 1, 12, starCore);
  setFbPixel(TREE_CX,     12, COLOR_STAR_WHITE);
  setFbPixel(TREE_CX + 1, 12, starCore);
  setFbPixel(TREE_CX + 2, 12, starArms);
  setFbPixel(TREE_CX,     13, starCore);
  setFbPixel(TREE_CX - 1, 13, starArms);
  setFbPixel(TREE_CX + 1, 13, starArms);

  // 6. Wrapped presents under the tree
  drawGiftBox(2, 47, 4, 4, COLOR_GIFT_BLUE,  COLOR_GIFT_BLUE_SH,  COLOR_GIFT_RIBBON_G);
  drawGiftBox(11, 48, 4, 3, COLOR_GIFT_GREEN, COLOR_GIFT_GREEN_SH, COLOR_GIFT_RIBBON_R);

  // Special shiny red-and-gold present placed by Santa when he crouches!
  if (_giftDelivered) {
    drawGiftBox(15, 47, 4, 4, COLOR_GIFT_RED, COLOR_GIFT_RED_SH, COLOR_GIFT_RIBBON_G);
  }
}

void ChristmasClockface::drawSantaSprite(int16_t cx, int16_t footY, int8_t d,
                                         SantaPose pose, float walkPhase, bool withSack,
                                         int16_t clipMinY, int16_t clipMaxY)
{
  auto px = [this, clipMinY, clipMaxY](int16_t x, int16_t y, uint16_t col) {
    if (y >= clipMinY && y <= clipMaxY) {
      setFbPixel(x, y, col);
    }
  };

  if (pose == POSE_CROUCH) {
    // Santa crouching beside the tree, leaning forward to place a present (~15px tall)
    // Sturdy boots & bent knees (y = footY - 2 .. footY)
    px(cx - d * 1, footY,     COLOR_SANTA_BOOT);
    px(cx,         footY,     COLOR_SANTA_BOOT);
    px(cx + d * 2, footY,     COLOR_SANTA_BOOT);
    px(cx - d * 1, footY - 1, COLOR_SANTA_BOOT);
    px(cx,         footY - 1, COLOR_SANTA_RED);
    px(cx + d * 1, footY - 1, COLOR_SANTA_RED);
    px(cx + d * 2, footY - 1, COLOR_SANTA_BOOT);
    px(cx - d * 1, footY - 2, COLOR_SANTA_RED_SH);
    px(cx,         footY - 2, COLOR_SANTA_RED);
    px(cx + d * 1, footY - 2, COLOR_SANTA_RED);
    px(cx + d * 2, footY - 2, COLOR_SANTA_RED);

    // Lowered plump coat, white fur hem & black belt with gold buckle
    for (int16_t dx = -2; dx <= 2; ++dx) {
      px(cx + d * dx, footY - 3, COLOR_SANTA_WHITE);
    }
    for (int16_t dx = -2; dx <= 2; ++dx) {
      px(cx + d * dx, footY - 4, (dx == 1) ? COLOR_SANTA_BUCKLE : COLOR_SANTA_BELT);
    }
    for (int16_t y = footY - 8; y <= footY - 5; ++y) {
      px(cx - d * 2, y, COLOR_SANTA_RED_SH);
      px(cx - d * 1, y, COLOR_SANTA_RED);
      px(cx,         y, COLOR_SANTA_RED);
      px(cx + d * 1, y, COLOR_SANTA_RED);
      px(cx + d * 2, y, (y == footY - 6 || y == footY - 7) ? COLOR_SANTA_WHITE : COLOR_SANTA_RED);
    }

    // Reaching arm & white cuff extending forward toward the tree gift!
    px(cx + d * 3, footY - 5, COLOR_SANTA_RED);
    px(cx + d * 3, footY - 4, COLOR_SANTA_WHITE);
    px(cx + d * 4, footY - 4, COLOR_SANTA_RED); // Red mitten placing present

    // Toy sack resting on his back if not yet emptied
    if (withSack) {
      px(cx - d * 3, footY - 7, COLOR_SACK_DARK);
      px(cx - d * 3, footY - 6, COLOR_SACK_MAIN);
      px(cx - d * 3, footY - 5, COLOR_SACK_MAIN);
      px(cx - d * 3, footY - 4, COLOR_SACK_DARK);
      px(cx - d * 4, footY - 6, COLOR_SACK_DARK);
      px(cx - d * 4, footY - 5, COLOR_SACK_DARK);
    }

    // Head, rosy face, fluffy beard & Santa hat tilted forward
    px(cx,         footY - 9,  COLOR_SANTA_WHITE);
    px(cx + d * 1, footY - 9,  COLOR_SANTA_WHITE);
    px(cx + d * 2, footY - 9,  COLOR_SANTA_WHITE);
    px(cx + d * 3, footY - 9,  COLOR_SANTA_WHITE_SH);

    px(cx,         footY - 10, COLOR_SANTA_WHITE_SH);
    px(cx + d * 1, footY - 10, COLOR_SANTA_SKIN);
    px(cx + d * 2, footY - 10, COLOR_SANTA_CHEEK);
    px(cx + d * 3, footY - 10, COLOR_SANTA_WHITE);

    px(cx,         footY - 11, COLOR_SANTA_WHITE);
    px(cx + d * 1, footY - 11, COLOR_SANTA_SKIN);
    px(cx + d * 2, footY - 11, COLOR_BLACK); // Eye looking down at gift

    for (int16_t dx = -1; dx <= 2; ++dx) {
      px(cx + d * dx, footY - 12, COLOR_SANTA_WHITE); // Hat brim
    }
    px(cx - d * 1, footY - 13, COLOR_SANTA_RED);
    px(cx,         footY - 13, COLOR_SANTA_RED);
    px(cx + d * 1, footY - 13, COLOR_SANTA_RED);
    px(cx - d * 2, footY - 13, COLOR_SANTA_WHITE); // Pom-pom
    px(cx - d * 1, footY - 14, COLOR_SANTA_RED_SH);
    px(cx,         footY - 14, COLOR_SANTA_RED);
    return;
  }

  // Standing, walking, waving, or window-watching Santa (17px tall: y = footY - 16 .. footY)
  int8_t stride = 0;
  int16_t bobY = 0;
  if (pose == POSE_WALK) {
    int frame = static_cast<int>(walkPhase) & 3;
    if (frame == 0) stride = 1;
    else if (frame == 2) stride = -1;
    if (frame == 0 || frame == 2) bobY = -1;
  }

  // 1. Tall black boots & red trousers (y = footY - 3 .. footY)
  if (stride != 0) {
    px(cx + d * (1 * stride), footY,     COLOR_SANTA_BOOT);
    px(cx + d * (2 * stride), footY,     COLOR_SANTA_BOOT);
    px(cx + d * (1 * stride), footY - 1, COLOR_SANTA_BOOT);
    px(cx - d * (1 * stride), footY,     COLOR_SANTA_BOOT);
    px(cx - d * (2 * stride), footY,     COLOR_SANTA_BOOT);
    px(cx - d * (1 * stride), footY - 1, COLOR_SANTA_BOOT);
    px(cx + d * (1 * stride), footY - 2, COLOR_SANTA_RED);
    px(cx + d * (1 * stride), footY - 3, COLOR_SANTA_RED);
    px(cx - d * (1 * stride), footY - 2, COLOR_SANTA_RED_SH);
    px(cx - d * (1 * stride), footY - 3, COLOR_SANTA_RED_SH);
  } else {
    px(cx - d * 1, footY,     COLOR_SANTA_BOOT);
    px(cx + d * 1, footY,     COLOR_SANTA_BOOT);
    px(cx + d * 2, footY,     COLOR_SANTA_BOOT);
    px(cx - d * 1, footY - 1, COLOR_SANTA_BOOT);
    px(cx + d * 1, footY - 1, COLOR_SANTA_BOOT);
    px(cx - d * 1, footY - 2, COLOR_SANTA_RED_SH);
    px(cx,         footY - 2, COLOR_SANTA_RED_SH);
    px(cx + d * 1, footY - 2, COLOR_SANTA_RED);
    px(cx - d * 1, footY - 3, COLOR_SANTA_RED_SH);
    px(cx,         footY - 3, COLOR_SANTA_RED);
    px(cx + d * 1, footY - 3, COLOR_SANTA_RED);
  }

  const int16_t by = footY + bobY;

  // 2. Toy sack slung over Santa's back shoulder
  if (withSack) {
    px(cx - d * 3, by - 11, COLOR_SACK_MAIN);
    px(cx - d * 2, by - 11, COLOR_SACK_MAIN);
    px(cx - d * 4, by - 10, COLOR_SACK_DARK);
    px(cx - d * 3, by - 10, COLOR_SACK_MAIN);
    px(cx - d * 2, by - 10, COLOR_SACK_MAIN);
    px(cx - d * 4, by - 9,  COLOR_SACK_DARK);
    px(cx - d * 3, by - 9,  COLOR_SACK_MAIN);
    px(cx - d * 2, by - 9,  COLOR_SACK_MAIN);
    px(cx - d * 4, by - 8,  COLOR_SACK_DARK);
    px(cx - d * 3, by - 8,  COLOR_SACK_MAIN);
    px(cx - d * 3, by - 7,  COLOR_SACK_DARK);
    px(cx - d * 2, by - 12, COLOR_SANTA_BUCKLE); // Sack tie
  }

  // 3. White fur coat hem (by - 4) & lower red coat (by - 5)
  for (int16_t dx = -2; dx <= 2; ++dx) {
    px(cx + d * dx, by - 4, (dx == -2) ? COLOR_SANTA_WHITE_SH : COLOR_SANTA_WHITE);
    px(cx + d * dx, by - 5, (dx == -2) ? COLOR_SANTA_RED_SH : COLOR_SANTA_RED);
  }

  // 4. Black belt with bright gold buckle (by - 6)
  for (int16_t dx = -2; dx <= 2; ++dx) {
    uint16_t bCol = (dx == 1) ? COLOR_SANTA_BUCKLE : COLOR_SANTA_BELT;
    px(cx + d * dx, by - 6, bCol);
  }

  // 5. Taller jolly red coat torso (by - 10 .. by - 7) with white button strip
  for (int16_t y = by - 10; y <= by - 7; ++y) {
    px(cx - d * 2, y, COLOR_SANTA_RED_SH);
    px(cx - d * 1, y, COLOR_SANTA_RED);
    px(cx,         y, COLOR_SANTA_RED);
    px(cx + d * 1, y, (y == by - 8 || y == by - 9) ? COLOR_SANTA_WHITE : COLOR_SANTA_RED);
    px(cx + d * 2, y, COLOR_SANTA_RED);
  }

  // Swinging, waving, or surprised window-watching arm
  if (pose == POSE_WAVE) {
    px(cx + d * 2, by - 10, COLOR_SANTA_RED);
    px(cx + d * 3, by - 11, COLOR_SANTA_WHITE);
    px(cx + d * 3, by - 12, COLOR_SANTA_RED); // Raised waving mitten!
  } else if (pose == POSE_LOOK_WINDOW) {
    px(cx + d * 2, by - 9,  COLOR_SANTA_RED);
    px(cx + d * 3, by - 10, COLOR_SANTA_WHITE);
    px(cx + d * 3, by - 11, COLOR_SANTA_RED); // Raised hand gesturing toward snowman
  } else {
    int16_t armDx = (stride > 0) ? 3 : ((stride < 0) ? -2 : 2);
    px(cx + d * armDx, by - 7, COLOR_SANTA_WHITE);
  }

  // 6. Fluffy white beard & rosy Santa face (by - 13 .. by - 11)
  if (pose == POSE_LOOK_WINDOW) {
    // Head tilted upward looking up out the window at the dancing snowman
    px(cx - d * 1, by - 11, COLOR_SANTA_WHITE_SH);
    px(cx,         by - 11, COLOR_SANTA_WHITE);
    px(cx + d * 1, by - 11, COLOR_SANTA_WHITE);
    px(cx + d * 2, by - 11, COLOR_SANTA_WHITE);

    px(cx - d * 1, by - 12, COLOR_SANTA_WHITE_SH);
    px(cx,         by - 12, COLOR_SANTA_WHITE);
    px(cx + d * 1, by - 12, COLOR_SANTA_CHEEK);
    px(cx + d * 2, by - 12, COLOR_SANTA_SKIN);

    px(cx - d * 1, by - 13, COLOR_SANTA_WHITE);
    px(cx,         by - 13, COLOR_SANTA_SKIN);
    px(cx + d * 1, by - 13, COLOR_BLACK);       // Upturned eye watching window
    px(cx + d * 2, by - 13, COLOR_SANTA_SKIN);  // Upturned nose

    // Hat tilted slightly back as Santa looks up
    for (int16_t dx = -2; dx <= 1; ++dx) {
      px(cx + d * dx, by - 14, COLOR_SANTA_WHITE);
    }
    px(cx - d * 2, by - 15, COLOR_SANTA_RED_SH);
    px(cx - d * 1, by - 15, COLOR_SANTA_RED);
    px(cx,         by - 15, COLOR_SANTA_RED);
    px(cx - d * 2, by - 16, COLOR_SANTA_RED);
    px(cx - d * 1, by - 16, COLOR_SANTA_RED);
    px(cx - d * 3, by - 15, COLOR_SANTA_WHITE); // Pom-pom

    // Brief cheerful "!" reaction when Santa first spots the snowman!
    if (_santaWatchTimer < 0.75f) {
      px(cx + d * 1, by - 18, COLOR_ALERT_EXCL);
      px(cx + d * 1, by - 20, COLOR_ALERT_EXCL);
      px(cx + d * 1, by - 21, COLOR_ALERT_EXCL);
    }
    return;
  }

  px(cx - d * 1, by - 11, COLOR_SANTA_WHITE_SH);
  px(cx,         by - 11, COLOR_SANTA_WHITE);
  px(cx + d * 1, by - 11, COLOR_SANTA_WHITE);
  px(cx + d * 2, by - 11, COLOR_SANTA_WHITE);

  px(cx - d * 1, by - 12, COLOR_SANTA_WHITE_SH);
  px(cx,         by - 12, COLOR_SANTA_WHITE);
  px(cx + d * 1, by - 12, COLOR_SANTA_CHEEK);
  px(cx + d * 2, by - 12, COLOR_SANTA_WHITE);

  px(cx - d * 1, by - 13, COLOR_SANTA_WHITE);
  px(cx,         by - 13, COLOR_SANTA_SKIN);
  px(cx + d * 1, by - 13, COLOR_BLACK);       // Bright eye
  px(cx + d * 2, by - 13, COLOR_SANTA_SKIN);  // Nose

  // 7. White fur hat trim & tall drooping red Santa hat with pom-pom (by - 16 .. by - 14)
  for (int16_t dx = -1; dx <= 2; ++dx) {
    px(cx + d * dx, by - 14, COLOR_SANTA_WHITE);
  }
  px(cx - d * 1, by - 15, COLOR_SANTA_RED_SH);
  px(cx,         by - 15, COLOR_SANTA_RED);
  px(cx + d * 1, by - 15, COLOR_SANTA_RED);
  px(cx - d * 1, by - 16, COLOR_SANTA_RED);
  px(cx,         by - 16, COLOR_SANTA_RED);
  // Drooping hat tip & pom-pom bouncing slightly behind head
  int16_t pomY = by - 15 + ((stride != 0) ? 1 : 0);
  px(cx - d * 2, by - 15, COLOR_SANTA_RED_SH);
  px(cx - d * 3, pomY,    COLOR_SANTA_WHITE);
}

void ChristmasClockface::renderSanta(const FireplaceGeom &fp)
{
  if (!_santaVisible) return;

  int16_t sx = static_cast<int16_t>(roundf(_santaX));
  int16_t sy = static_cast<int16_t>(roundf(_santaY));

  SantaPose pose = POSE_STAND;
  int8_t renderDir = _santaDir;
  int16_t clipMinY = 0;
  int16_t clipMaxY = MATRIX_SIZE - 1;

  if (_santaPhase == SANTA_DESCEND || _santaPhase == SANTA_ASCEND) {
    // Clip strictly to the expanded firebox interior so Santa enters/exits up the chimney
    clipMinY = fp.boxTop;
    clipMaxY = fp.boxBottom;
  }

  if (_santaPausedForSnowman) {
    // Pause and face toward the window snowman (SNOWMAN_CX = 33) looking up!
    pose = POSE_LOOK_WINDOW;
    renderDir = (sx < SNOWMAN_CX) ? 1 : -1;
  } else if (_santaPhase == SANTA_DESCEND || _santaPhase == SANTA_ASCEND) {
    if (_santaPhase == SANTA_ASCEND && _phaseTimer < 0.65f) {
      pose = POSE_WAVE;
    } else {
      pose = POSE_STAND;
    }
  } else if (_santaPhase == SANTA_WALK_TO_TREE || _santaPhase == SANTA_WALK_TO_FP) {
    pose = POSE_WALK;
  } else if (_santaPhase == SANTA_CROUCH) {
    pose = POSE_CROUCH;
  } else {
    pose = POSE_STAND;
  }

  drawSantaSprite(sx, sy, renderDir, pose, _santaWalkPhase, _santaHasSack, clipMinY, clipMaxY);
}

void ChristmasClockface::renderParticles()
{
  // Rising orange/gold embers in the firebox
  for (uint8_t i = 0; i < EMBER_COUNT; ++i) {
    if (!_embers[i].active) continue;
    float frac = 1.0f - (_embers[i].life / _embers[i].maxLife);
    uint16_t col = (frac > 0.5f) ? COLOR_FLAME_YELLOW : COLOR_FLAME_ORANGE;
    blendFbPixel(static_cast<int16_t>(roundf(_embers[i].x)),
                 static_cast<int16_t>(roundf(_embers[i].y)),
                 col, clampU8(frac * 255.0f));
  }

  // Extinguishing smoke wisps
  for (uint8_t i = 0; i < SMOKE_COUNT; ++i) {
    if (!_smoke[i].active) continue;
    float frac = 1.0f - (_smoke[i].life / _smoke[i].maxLife);
    int16_t sx = static_cast<int16_t>(roundf(_smoke[i].x));
    int16_t sy = static_cast<int16_t>(roundf(_smoke[i].y));
    uint8_t a = clampU8(frac * 155.0f);
    blendFbPixel(sx,     sy, COLOR_SMOKE, a);
    blendFbPixel(sx + 1, sy, COLOR_SMOKE, a / 2);
  }

  // Magical sparkles (expansion, landing, gift placement, chimney lift)
  for (uint8_t i = 0; i < SPARK_COUNT; ++i) {
    if (!_sparks[i].active) continue;
    float frac = 1.0f - (_sparks[i].life / _sparks[i].maxLife);
    blendFbPixel(static_cast<int16_t>(roundf(_sparks[i].x)),
                 static_cast<int16_t>(roundf(_sparks[i].y)),
                 _sparks[i].color, clampU8(frac * 255.0f));
  }
}

void ChristmasClockface::update()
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
  if (_animTime >= 64.0f) _animTime -= 64.0f;

  // Smooth organic firelight flicker
  _fireFlicker = 0.5f + 0.3f * sinf(_animTime * 9.2f) + 0.2f * sinf(_animTime * 15.7f);

  TimeSnapshot snap = _dateTime->snapshot();

  updateSnowAndStars(dt);
  if (_demoMode) updateDemo(dt);
  updateSnowman(dt);
  updateSantaSequence(dt, snap.hour);
  FireplaceGeom fp = computeFireplaceGeom();
  updateParticles(dt, fp);

  renderRoom(fp);
  renderWindow();
  renderFireplace(fp);
  renderFire(fp);
  renderTreeAndPresents();
  renderSanta(fp);
  renderParticles();

  drawFbCompactTimePill(_fb, MATRIX_SIZE, MATRIX_SIZE,
                        snap.hour, snap.minute, snap.isAM,
                        TIME_PILL_TOP_Y, COLOR_TIME_BG, COLOR_TIME_FG);
  drawFbShortDatePill(_fb, MATRIX_SIZE, MATRIX_SIZE,
                      snap.month, snap.day, DATE_RIGHT_EDGE_X,
                      TIME_PILL_TOP_Y, COLOR_TIME_BG, COLOR_TIME_FG);

  flushFbDiff(_display, _fb, _prevFb, MATRIX_SIZE, MATRIX_SIZE, _forceFullFlush);
  _forceFullFlush = false;
}
