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

// Scene landmarks (zoomed-in living room filling full y = 0..53 height)
const int16_t TREE_CX           = 8;
const int16_t FP_CX             = 53;
const int16_t FLOOR_WALK_Y      = 51;
const int16_t HEARTH_FLOOR_Y    = 49;
const int16_t SANTA_TREE_STOP_X = 23;

// Window glass & frame bounds (zoomed-in 23x26 glass pane starting near top of display)
const int16_t WIN_FRAME_L = 16;
const int16_t WIN_FRAME_R = 40;
const int16_t WIN_FRAME_T = 1;
const int16_t WIN_FRAME_B = 28;
const int16_t WIN_GLASS_L = 17;
const int16_t WIN_GLASS_R = 39;
const int16_t WIN_GLASS_T = 2;
const int16_t WIN_GLASS_B = 27;

// Bottom clock bar (same position & style as Aquarium and Haunted House)
const uint16_t COLOR_TIME_BG    = 0x0000;
const uint16_t COLOR_TIME_FG    = 0xFFFF;
const int16_t TIME_PILL_TOP_Y   = 55;
const int16_t DATE_RIGHT_EDGE_X = 61;

// Cozy dark-room palette (low-luminance wall/floor so tree, window, fireplace & Santa pop cleanly)
const uint16_t COLOR_BLACK          = 0x0000;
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

// Night window palette (bright ivory/cream frame; cool moonlit snow hills so warm-white snowman pops)
const uint16_t COLOR_WIN_WOOD       = rgb565(178, 166, 146);
const uint16_t COLOR_WIN_WOOD_HI    = rgb565(230, 220, 200);
const uint16_t COLOR_WIN_WOOD_DARK  = rgb565(116, 106, 92);
const uint16_t COLOR_WIN_MUNTIN     = rgb565(168, 158, 140);
const uint16_t COLOR_NIGHT_HILL     = rgb565(86, 116, 166);
const uint16_t COLOR_NIGHT_HILL_SH  = rgb565(46, 68, 112);
const uint16_t COLOR_NIGHT_PINE     = rgb565(10, 38, 34);
const uint16_t COLOR_MOON           = rgb565(255, 250, 192);
const uint16_t COLOR_STAR_DIM       = rgb565(76, 102, 152);
const uint16_t COLOR_STAR_BRIGHT    = rgb565(235, 242, 255);
const uint16_t COLOR_SNOW_BRIGHT    = rgb565(184, 210, 246);
const uint16_t COLOR_SNOW_DIM       = rgb565(108, 136, 182);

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

// Window Snowman landmark & palette (clean warm-white snowman, 2 dots bigger, no silhouette outline)
const int16_t  SNOWMAN_CX           = 34;
const int16_t  SNOWMAN_BASE_Y       = 27;
const uint16_t COLOR_SNOWMAN_BODY   = rgb565(255, 252, 242);
const uint16_t COLOR_SNOWMAN_SHADE  = rgb565(214, 218, 230);
const uint16_t COLOR_SNOWMAN_HAT    = rgb565(16, 18, 26);
const uint16_t COLOR_SNOWMAN_HAT_HI = rgb565(74, 80, 98);
const uint16_t COLOR_SNOWMAN_SCARF  = rgb565(252, 28, 38);
const uint16_t COLOR_SNOWMAN_CARROT = rgb565(255, 132, 12);
const uint16_t COLOR_SNOWMAN_TWIG   = rgb565(164, 102, 52);

// Rudolph window-peeking landmark & palette (lower-left pane, clear of snowman in lower-right pane)
const int16_t  RUDOLPH_CX           = 22;
const int16_t  RUDOLPH_BASE_Y       = 27;
const uint16_t COLOR_RUDOLPH_FUR    = rgb565(168, 102, 52);
const uint16_t COLOR_RUDOLPH_DARK   = rgb565(108, 60, 28);
const uint16_t COLOR_RUDOLPH_MUZZLE = rgb565(228, 194, 146);
const uint16_t COLOR_RUDOLPH_ANTLER = rgb565(218, 178, 114);
const uint16_t COLOR_RUDOLPH_GLOW   = rgb565(255, 68, 56);

// Grinch palette
const uint16_t COLOR_GRINCH_GREEN   = rgb565(98, 218, 46);
const uint16_t COLOR_GRINCH_DARK    = rgb565(50, 132, 24);
const uint16_t COLOR_GRINCH_LIGHT   = rgb565(158, 244, 78);
const uint16_t COLOR_GRINCH_EYE     = rgb565(255, 230, 32);

// Elf on the Shelf & Kids pajamas palettes
const uint16_t COLOR_ELF_RED        = rgb565(248, 28, 42);
const uint16_t COLOR_ELF_RED_SH     = rgb565(178, 16, 26);
const uint16_t COLOR_KID1_PJ        = rgb565(58, 174, 255);
const uint16_t COLOR_KID1_PJ_SH     = rgb565(30, 112, 206);
const uint16_t COLOR_KID1_HAIR      = rgb565(118, 68, 32);
const uint16_t COLOR_KID2_PJ        = rgb565(248, 86, 166);
const uint16_t COLOR_KID2_PJ_SH     = rgb565(178, 40, 108);
const uint16_t COLOR_KID2_HAIR      = rgb565(248, 208, 76);

// Maple the Cat palette (sleek black cat with bright green eyes & festive red collar)
const uint16_t COLOR_CAT_BLACK      = rgb565(16, 16, 24);
const uint16_t COLOR_CAT_SHEEN      = rgb565(78, 84, 104);
const uint16_t COLOR_CAT_EYE        = rgb565(42, 250, 78);
const uint16_t COLOR_CAT_COLLAR     = rgb565(236, 28, 38);
const uint16_t COLOR_CAT_BELL       = rgb565(255, 220, 52);

// Gingerbread Man palette
const uint16_t COLOR_GINGER_BODY    = rgb565(198, 122, 54);
const uint16_t COLOR_GINGER_EDGE    = rgb565(138, 76, 28);
const uint16_t COLOR_GINGER_ICING   = rgb565(255, 252, 244);

// Carolers & Northern Lights (Aurora Borealis) palette
const uint16_t COLOR_CAROL_NAVY     = rgb565(36, 62, 134);
const uint16_t COLOR_CAROL_GREEN    = rgb565(28, 148, 66);
const uint16_t COLOR_CAROL_PLUM     = rgb565(156, 36, 86);
const uint16_t COLOR_LANTERN_CORE   = rgb565(255, 248, 178);
const uint16_t COLOR_LANTERN_GLOW   = rgb565(255, 192, 64);
const uint16_t COLOR_NOTE_GOLD      = rgb565(255, 236, 118);
const uint16_t COLOR_AURORA_GREEN   = rgb565(36, 242, 134);
const uint16_t COLOR_AURORA_TEAL    = rgb565(42, 214, 238);
const uint16_t COLOR_AURORA_VIOLET  = rgb565(172, 74, 244);

uint16_t nightSkyColor(int16_t y)
{
  int16_t dy = y - WIN_GLASS_T;
  if (dy < 0) dy = 0;
  int16_t span = WIN_GLASS_B - WIN_GLASS_T;
  if (dy > span) dy = span;
  uint8_t r = static_cast<uint8_t>(4 + (10 * dy) / span);
  uint8_t g = static_cast<uint8_t>(10 + (20 * dy) / span);
  uint8_t b = static_cast<uint8_t>(36 + (44 * dy) / span);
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

  _grinchPhase = GRINCH_IDLE;
  _grinchTimer = 0.0f;
  _grinchX = 68.0f;
  _grinchWalkPhase = 0.0f;
  _grinchDir = -1;
  _grinchHasGift = false;
  _grinchScheduled = false;
  _grinchDelayTimer = 0.0f;
  _grinchPausedForSnowman = false;
  _grinchWatchTimer = 0.0f;

  _kidsPhase = KIDS_IDLE;
  _kidsTimer = 0.0f;
  _kidsX = 68.0f;
  _kidsAnimPhase = 0.0f;
  _kidsDir = -1;
  _kidsPending = false;
  _kidsPausedForSnowman = false;
  _kidsWatchTimer = 0.0f;

  _elfHideT = 0.0f;
  _elfMischief = ELF_M_IDLE;
  _elfTimer = 0.0f;
  _elfX = 46.0f;
  _elfY = 24.0f;
  _elfAnimPhase = 0.0f;
  _elfDir = -1;
  _elfMischiefPending = false;
  _elfPausedForSnowman = false;

  _catPhase = CAT_IDLE;
  _catTimer = 0.0f;
  _catX = 68.0f;
  _catAnimPhase = 0.0f;
  _catDir = -1;
  _catCooldown = randFloat(150.0f, 270.0f);
  _catPausedForSnowman = false;

  _gingerPhase = GINGER_IDLE;
  _gingerTimer = 0.0f;
  _gingerX = 68.0f;
  _gingerAnimPhase = 0.0f;
  _gingerDir = -1;
  _gingerCooldown = randFloat(180.0f, 330.0f);
  _gingerPausedForSnowman = false;

  _carolersPhase = CAROLERS_IDLE;
  _carolersTimer = 0.0f;
  _carolersX = 6.0f;
  _carolersAnimPhase = 0.0f;
  _noteSpawnTimer = 0.0f;
  _carolersCooldown = randFloat(170.0f, 320.0f);

  _auroraActive = false;
  _auroraTimer = 0.0f;
  _auroraCooldown = randFloat(160.0f, 340.0f);
  _shootingStarActive = false;
  _shootingStarFired = false;
  _shootX = 0.0f;
  _shootY = 0.0f;

  _rudolphThisVisit = false;
  _rudolphNextVisit = true; // First Santa sequence includes Rudolph; then every other hour
  _rudolphRise = 0.0f;
  _rudolphBlinkTimer = randFloat(1.8f, 3.2f);

  _emberSpawnTimer = 0.15f;
  _smokeSpawnTimer = 0.0f;
  _sparkSpawnTimer = 0.0f;

  _lastHour = -1;
  _lastMinute = -1;
  _santaVisitPending = false;
  _demoMode = WifiConfig::loadDemoChristmas();
  _demoStep = 0;
  _demoWait = DEMO_FIRST_DELAY_S;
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

  // Night sky stars visible through the zoomed-in window (x = 17..39, y = 2..27)
  const int8_t starCoords[STAR_COUNT][2] = {
    {19, 4}, {23, 6}, {26, 3}, {30, 5}, {32, 9}, {21, 10}
  };
  for (uint8_t i = 0; i < STAR_COUNT; ++i) {
    _stars[i].x = starCoords[i][0];
    _stars[i].y = starCoords[i][1];
    _stars[i].phase = randFloat(0.0f, 2.0f * PI_F);
    _stars[i].speed = randFloat(1.6f, 3.2f);
  }

  for (uint8_t i = 0; i < WIN_PUFF_COUNT; ++i) _winPuffs[i].active = false;
  for (uint8_t i = 0; i < NOTE_COUNT; ++i) _notes[i].active = false;
  for (uint8_t i = 0; i < EMBER_COUNT; ++i) _embers[i].active = false;
  for (uint8_t i = 0; i < SPARK_COUNT; ++i) _sparks[i].active = false;
  for (uint8_t i = 0; i < SMOKE_COUNT; ++i) _smoke[i].active = false;

  // Twinkling ornaments / fairy lights on the taller Christmas tree (centered at TREE_CX = 8)
  const struct { int8_t x; int8_t y; uint16_t col; } LIGHT_DEFS[TREE_LIGHT_COUNT] = {
    {  8, 12, rgb565(255, 52, 52)  },
    {  6, 17, rgb565(255, 224, 64) },
    { 10, 18, rgb565(72, 220, 255) },
    {  5, 23, rgb565(255, 96, 224) },
    {  9, 24, rgb565(255, 248, 190)},
    { 12, 23, rgb565(255, 52, 52)  },
    {  4, 30, rgb565(72, 220, 255) },
    {  8, 32, rgb565(255, 224, 64) },
    { 13, 32, rgb565(255, 96, 224) },
    {  3, 39, rgb565(255, 52, 52)  },
    {  8, 41, rgb565(255, 248, 190)},
    { 14, 41, rgb565(72, 220, 255) }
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
  int16_t boxHalfW = static_cast<int16_t>(roundf(5.0f + 2.0f * e));  // 5 -> 7 (width 11 -> 15)
  int16_t boxTop   = static_cast<int16_t>(roundf(36.0f - 10.0f * e)); // 36 -> 26 (height 14 -> 24)
  int16_t surrTop  = static_cast<int16_t>(roundf(27.0f - 8.0f * e));  // 27 -> 19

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
  fp.wreathY      = static_cast<int16_t>(roundf(12.0f - 5.0f * e));
  return fp;
}

bool ChristmasClockface::isFloorBusy() const
{
  return (_santaPhase != SANTA_IDLE) ||
         (_kidsPhase != KIDS_IDLE) ||
         (_grinchPhase != GRINCH_IDLE) ||
         (_elfMischief != ELF_M_IDLE) ||
         (_catPhase != CAT_IDLE) ||
         (_gingerPhase != GINGER_IDLE);
}

bool ChristmasClockface::isWindowForegroundBusy() const
{
  return (_snowmanPhase != SNOWMAN_IDLE) ||
         (_carolersPhase != CAROLERS_IDLE) ||
         (_rudolphRise > 0.01f);
}

void ChristmasClockface::startElfMischief()
{
  if (_elfMischief != ELF_M_IDLE || isFloorBusy()) return;
  FireplaceGeom fp = computeFireplaceGeom();
  _elfMischief = ELF_M_HOP_DOWN;
  _elfTimer = 0.0f;
  _elfX = static_cast<float>(fp.surroundL + 1);
  _elfY = static_cast<float>(fp.mantelTop);
  _elfAnimPhase = 0.0f;
  _elfDir = -1;
  _elfPausedForSnowman = false;
}

void ChristmasClockface::startCat()
{
  if (_catPhase != CAT_IDLE || isFloorBusy()) return;
  _catPhase = CAT_WALK_TO_TREE;
  _catTimer = 0.0f;
  _catX = 68.0f;
  _catAnimPhase = 0.0f;
  _catDir = -1;
  _catPausedForSnowman = false;
}

void ChristmasClockface::startGingerbread()
{
  if (_gingerPhase != GINGER_IDLE || isFloorBusy()) return;
  _gingerPhase = GINGER_MARCH_OUT;
  _gingerTimer = 0.0f;
  _gingerX = 68.0f;
  _gingerAnimPhase = 0.0f;
  _gingerDir = -1;
  _gingerPausedForSnowman = false;
}

void ChristmasClockface::startCarolers()
{
  if (_carolersPhase != CAROLERS_IDLE || isWindowForegroundBusy()) return;
  _carolersPhase = CAROLERS_WALK_IN;
  _carolersTimer = 0.0f;
  _carolersX = 6.0f;
  _carolersAnimPhase = 0.0f;
  _noteSpawnTimer = 0.2f;
}

void ChristmasClockface::startAurora()
{
  if (_auroraActive) return;
  _auroraActive = true;
  _auroraTimer = 0.0f;
  _shootingStarActive = false;
  _shootingStarFired = false;
}

void ChristmasClockface::spawnMusicNote(float x, float y)
{
  for (uint8_t i = 0; i < NOTE_COUNT; ++i) {
    if (!_notes[i].active) {
      _notes[i].active = true;
      _notes[i].x = x + randFloat(-2.0f, 2.0f);
      _notes[i].y = y;
      _notes[i].vy = -randFloat(3.8f, 5.5f);
      _notes[i].phase = randFloat(0.0f, 2.0f * PI_F);
      _notes[i].life = 0.0f;
      _notes[i].maxLife = randFloat(1.8f, 2.6f);
      return;
    }
  }
}

void ChristmasClockface::startSantaVisit(bool triggerSnowmanMidWalk)
{
  if (_santaPhase != SANTA_IDLE || isFloorBusy()) return;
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
  // Rudolph peeks in the window every other hour while Santa is in the house
  _rudolphThisVisit = _rudolphNextVisit;
  _rudolphNextVisit = !_rudolphNextVisit;
  // In normal mode, schedule the Grinch to arrive 30 minutes after Santa
  if (!_demoMode) {
    _grinchScheduled = true;
    _grinchDelayTimer = GRINCH_AFTER_SANTA_DELAY_S;
  } else {
    _grinchScheduled = false;
    _grinchDelayTimer = 0.0f;
  }
}

void ChristmasClockface::startKids()
{
  if (_kidsPhase != KIDS_IDLE || isFloorBusy()) return;
  _kidsPhase = KIDS_RUN_IN;
  _kidsTimer = 0.0f;
  _kidsX = 66.0f;
  _kidsAnimPhase = 0.0f;
  _kidsDir = -1;
  _kidsPausedForSnowman = false;
  _kidsWatchTimer = 0.0f;
}

void ChristmasClockface::startGrinch()
{
  if (_grinchPhase != GRINCH_IDLE || !_giftDelivered || isFloorBusy()) return;
  _grinchPhase = GRINCH_SNEAK_IN;
  _grinchTimer = 0.0f;
  _grinchX = 67.0f;
  _grinchWalkPhase = 0.0f;
  _grinchDir = -1;
  _grinchHasGift = false;
  _grinchPausedForSnowman = false;
  _grinchWatchTimer = 0.0f;
  _grinchScheduled = false;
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
  if (maxLife <= 0.0f) return;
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

  // Normal mode periodic schedule (avoid colliding with carolers in the window)
  if (!_demoMode && _snowmanPhase == SNOWMAN_IDLE && _carolersPhase == CAROLERS_IDLE) {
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

void ChristmasClockface::updateRudolph(float dt)
{
  // Rudolph peeks in the lower-left window pane while Santa is inside the house
  bool santaInHouse = _rudolphThisVisit && _santaVisible && (
      _santaPhase == SANTA_WALK_TO_TREE ||
      _santaPhase == SANTA_LOOK_AROUND ||
      _santaPhase == SANTA_CROUCH ||
      _santaPhase == SANTA_WALK_TO_FP ||
      (_santaPhase == SANTA_DESCEND && _santaY >= static_cast<float>(HEARTH_FLOOR_Y) - 4.0f) ||
      (_santaPhase == SANTA_ASCEND && _phaseTimer < 0.65f));

  if (santaInHouse) {
    _rudolphRise += dt * 1.45f;
    if (_rudolphRise > 1.0f) _rudolphRise = 1.0f;
  } else {
    _rudolphRise -= dt * 1.6f;
    if (_rudolphRise < 0.0f) _rudolphRise = 0.0f;
  }

  _rudolphBlinkTimer -= dt;
  if (_rudolphBlinkTimer <= -0.14f) {
    _rudolphBlinkTimer = randFloat(2.2f, 4.0f);
  }
}

void ChristmasClockface::updateCarolers(float dt)
{
  // Update floating golden musical notes in the window sky
  for (uint8_t i = 0; i < NOTE_COUNT; ++i) {
    if (!_notes[i].active) continue;
    _notes[i].life += dt;
    if (_notes[i].life >= _notes[i].maxLife || _notes[i].y < static_cast<float>(WIN_GLASS_T)) {
      _notes[i].active = false;
      continue;
    }
    _notes[i].phase += dt * 4.5f;
    _notes[i].y += _notes[i].vy * dt;
  }

  // Random ambient trigger in normal mode
  if (!_demoMode && _carolersPhase == CAROLERS_IDLE) {
    _carolersCooldown -= dt;
    if (_carolersCooldown <= 0.0f) {
      if (!isWindowForegroundBusy()) {
        startCarolers();
        _carolersCooldown = randFloat(240.0f, 420.0f);
      } else {
        _carolersCooldown = 10.0f;
      }
    }
  }

  switch (_carolersPhase) {
    case CAROLERS_IDLE:
      break;

    case CAROLERS_WALK_IN: {
      _carolersX += 7.5f * dt;
      _carolersAnimPhase += dt * 7.0f;
      if (_carolersX >= 22.0f) {
        _carolersX = 22.0f;
        _carolersPhase = CAROLERS_SING;
        _carolersTimer = 0.0f;
        _noteSpawnTimer = 0.15f;
      }
      break;
    }

    case CAROLERS_SING: {
      _carolersTimer += dt;
      _carolersAnimPhase += dt * 3.8f;
      _noteSpawnTimer -= dt;
      if (_noteSpawnTimer <= 0.0f) {
        _noteSpawnTimer = randFloat(0.65f, 1.05f);
        spawnMusicNote(_carolersX + randFloat(1.0f, 10.0f), 17.0f);
      }
      if (_carolersTimer >= 5.5f) {
        _carolersPhase = CAROLERS_WALK_OUT;
        _carolersTimer = 0.0f;
      }
      break;
    }

    case CAROLERS_WALK_OUT: {
      _carolersX += 8.2f * dt;
      _carolersAnimPhase += dt * 7.2f;
      if (_carolersX > 48.0f) {
        _carolersPhase = CAROLERS_IDLE;
        _carolersTimer = 0.0f;
      }
      break;
    }
  }
}

void ChristmasClockface::updateAurora(float dt)
{
  if (!_demoMode && !_auroraActive) {
    _auroraCooldown -= dt;
    if (_auroraCooldown <= 0.0f) {
      startAurora();
      _auroraCooldown = randFloat(270.0f, 480.0f);
    }
  }

  if (!_auroraActive) return;

  _auroraTimer += dt;
  // Fire a bright diagonal shooting star partway through the Northern Lights show
  if (!_shootingStarFired && _auroraTimer >= 4.2f) {
    _shootingStarFired = true;
    _shootingStarActive = true;
    _shootX = static_cast<float>(WIN_GLASS_L + 1);
    _shootY = static_cast<float>(WIN_GLASS_T + 2);
  }
  if (_shootingStarActive) {
    _shootX += 26.0f * dt;
    _shootY += 10.5f * dt;
    if (_shootX > static_cast<float>(WIN_GLASS_R + 6) ||
        _shootY > static_cast<float>(WIN_GLASS_B)) {
      _shootingStarActive = false;
    }
  }

  if (_auroraTimer >= 11.0f) {
    _auroraActive = false;
    _auroraTimer = 0.0f;
    _shootingStarActive = false;
  }
}

void ChristmasClockface::updateKids(float dt)
{
  if (_kidsPending && !isFloorBusy()) {
    _kidsPending = false;
    startKids();
  }

  if (_kidsPhase == KIDS_IDLE) {
    _kidsPausedForSnowman = false;
    _kidsWatchTimer = 0.0f;
    return;
  }

  // If the snowman is dancing in the window while the kids are in the room,
  // pause both kids and have them look up out the window at the snowman!
  const bool snowmanOut = (_snowmanPhase != SNOWMAN_IDLE);
  if (snowmanOut && _kidsX >= 10.0f && _kidsX <= 58.0f) {
    _kidsPausedForSnowman = true;
    _kidsWatchTimer += dt;
    return;
  }
  _kidsPausedForSnowman = false;
  _kidsWatchTimer = 0.0f;

  switch (_kidsPhase) {
    case KIDS_IDLE:
      break;

    case KIDS_RUN_IN: {
      _kidsDir = -1;
      _kidsX -= 15.5f * dt;
      _kidsAnimPhase += dt * 11.5f;
      if (_kidsX <= 24.0f) {
        _kidsX = 24.0f;
        _kidsPhase = KIDS_JUMP;
        _kidsTimer = 0.0f;
        _kidsAnimPhase = 0.0f;
      }
      break;
    }

    case KIDS_JUMP: {
      // Excitedly jump up and down by the Christmas tree!
      _kidsDir = -1;
      _kidsTimer += dt;
      _kidsAnimPhase += dt * 9.5f;
      if (_kidsTimer >= 3.8f) {
        _kidsDir = 1;
        _kidsPhase = KIDS_RUN_OUT;
        _kidsTimer = 0.0f;
        _kidsAnimPhase = 0.0f;
      }
      break;
    }

    case KIDS_RUN_OUT: {
      _kidsDir = 1;
      _kidsX += 16.5f * dt;
      _kidsAnimPhase += dt * 12.0f;
      if (_kidsX > 70.0f) {
        _kidsPhase = KIDS_IDLE;
        _kidsTimer = 0.0f;
      }
      break;
    }
  }
}

void ChristmasClockface::updateElf(float dt, const FireplaceGeom &fp)
{
  // Trigger pending :45 Elf mischief once the floor is clear
  if (_elfMischiefPending && !isFloorBusy()) {
    _elfMischiefPending = false;
    startElfMischief();
  }

  // Elf hides inside the red Christmas stocking whenever the Grinch is in the room!
  if (_grinchPhase != GRINCH_IDLE) {
    _elfMischief = ELF_M_IDLE;
    _elfHideT += dt * 2.6f;
    if (_elfHideT > 1.0f) _elfHideT = 1.0f;
    return;
  } else {
    _elfHideT -= dt * 2.0f;
    if (_elfHideT < 0.0f) _elfHideT = 0.0f;
  }

  if (_elfMischief == ELF_M_IDLE) {
    _elfPausedForSnowman = false;
    return;
  }

  // Pause on the floor and wave up at the Snowman if he pops up during Elf mischief!
  if (_snowmanPhase != SNOWMAN_IDLE &&
      (_elfMischief == ELF_M_RUN_TO_TREE || _elfMischief == ELF_M_PLAY || _elfMischief == ELF_M_SCRAMBLE_BACK)) {
    _elfPausedForSnowman = true;
    return;
  }
  _elfPausedForSnowman = false;

  const float seatX = static_cast<float>(fp.surroundL + 1);
  const float seatY = static_cast<float>(fp.mantelTop);

  switch (_elfMischief) {
    case ELF_M_IDLE:
      break;

    case ELF_M_HOP_DOWN: {
      _elfTimer += dt;
      float t = _elfTimer / 0.7f;
      if (t > 1.0f) t = 1.0f;
      float e = smoothstep01(t);
      _elfX = seatX + (40.0f - seatX) * e;
      _elfY = seatY + (static_cast<float>(FLOOR_WALK_Y) - seatY) * e - sinf(e * PI_F) * 4.5f;
      if (t >= 1.0f) {
        _elfX = 40.0f;
        _elfY = static_cast<float>(FLOOR_WALK_Y);
        _elfDir = -1;
        _elfTimer = 0.0f;
        _elfAnimPhase = 0.0f;
        _elfMischief = ELF_M_RUN_TO_TREE;
        for (int k = 0; k < 3; ++k) {
          spawnSpark(40.0f + randFloat(-2.0f, 2.0f), static_cast<float>(FLOOR_WALK_Y - 1),
                     randFloat(-4.0f, 4.0f), -randFloat(2.0f, 5.0f), 0.45f, COLOR_MAGIC_GOLD);
        }
      }
      break;
    }

    case ELF_M_RUN_TO_TREE: {
      _elfDir = -1;
      _elfY = static_cast<float>(FLOOR_WALK_Y);
      _elfX -= 11.5f * dt;
      _elfAnimPhase += dt * 11.0f;
      if (_elfX <= 23.0f) {
        _elfX = 23.0f;
        _elfTimer = 0.0f;
        _elfAnimPhase = 0.0f;
        _elfMischief = ELF_M_PLAY;
      }
      break;
    }

    case ELF_M_PLAY: {
      // Inspect tree briefly, then tumble/cartwheel across the rug & get startled!
      _elfTimer += dt;
      _elfAnimPhase += dt * 9.0f;
      if (_elfTimer < 0.9f) {
        _elfDir = -1; // Peeks excitedly at the tree
      } else if (_elfTimer < 2.6f) {
        // Playful tumbling cartwheel across the center of the rug!
        _elfDir = 1;
        _elfX += 5.2f * dt;
        if (_elfX > 32.0f) _elfX = 32.0f;
        if (static_cast<int>(_elfTimer * 10.0f) != static_cast<int>((_elfTimer - dt) * 10.0f) &&
            random(0, 3) == 0) {
          spawnSpark(_elfX, static_cast<float>(FLOOR_WALK_Y - 4),
                     randFloat(-3.0f, 3.0f), -randFloat(2.0f, 5.0f), 0.45f, COLOR_MAGIC_GOLD);
        }
      } else if (_elfTimer < 3.2f) {
        // Startled "!" — hears footsteps upstairs!
        _elfDir = -1;
      } else {
        _elfDir = 1;
        _elfTimer = 0.0f;
        _elfAnimPhase = 0.0f;
        _elfMischief = ELF_M_SCRAMBLE_BACK;
      }
      break;
    }

    case ELF_M_SCRAMBLE_BACK: {
      _elfDir = 1;
      _elfY = static_cast<float>(FLOOR_WALK_Y);
      _elfX += 14.5f * dt;
      _elfAnimPhase += dt * 13.0f;
      if (_elfX >= 41.0f) {
        _elfX = 41.0f;
        _elfTimer = 0.0f;
        _elfMischief = ELF_M_HOP_UP;
      }
      break;
    }

    case ELF_M_HOP_UP: {
      _elfTimer += dt;
      float t = _elfTimer / 0.7f;
      if (t > 1.0f) t = 1.0f;
      float e = smoothstep01(t);
      _elfX = 41.0f + (seatX - 41.0f) * e;
      _elfY = static_cast<float>(FLOOR_WALK_Y) + (seatY - static_cast<float>(FLOOR_WALK_Y)) * e -
              sinf(e * PI_F) * 5.0f;
      if (t >= 1.0f) {
        _elfX = seatX;
        _elfY = seatY;
        _elfTimer = 0.0f;
        _elfMischief = ELF_M_IDLE;
      }
      break;
    }
  }
}

void ChristmasClockface::updateCat(float dt)
{
  // Random ambient trigger in normal mode
  if (!_demoMode && _catPhase == CAT_IDLE) {
    _catCooldown -= dt;
    if (_catCooldown <= 0.0f) {
      if (!isFloorBusy()) {
        startCat();
        _catCooldown = randFloat(210.0f, 360.0f);
      } else {
        _catCooldown = 12.0f;
      }
    }
  }

  if (_catPhase == CAT_IDLE) {
    _catPausedForSnowman = false;
    return;
  }

  // Pause and stare curiously up at the dancing snowman if he pops up!
  if (_snowmanPhase != SNOWMAN_IDLE && _catX >= 12.0f && _catX <= 58.0f) {
    _catPausedForSnowman = true;
    return;
  }
  _catPausedForSnowman = false;

  switch (_catPhase) {
    case CAT_IDLE:
      break;

    case CAT_WALK_TO_TREE: {
      _catDir = -1;
      _catX -= 11.0f * dt;
      _catAnimPhase += dt * 8.5f;
      if (_catX <= 22.0f) {
        _catX = 22.0f;
        _catPhase = CAT_BAT_ORNAMENT;
        _catTimer = 0.0f;
        _catAnimPhase = 0.0f;
      }
      break;
    }

    case CAT_BAT_ORNAMENT: {
      // Maple sits beside the tree and bats playfully at a low twinkling ornament!
      _catDir = -1;
      float prevT = _catTimer;
      _catTimer += dt;
      _catAnimPhase += dt * 7.0f;
      if ((prevT < 0.7f && _catTimer >= 0.7f) || (prevT < 1.8f && _catTimer >= 1.8f)) {
        spawnSpark(15.0f, 41.0f, randFloat(-3.0f, 3.0f), -randFloat(2.0f, 5.0f),
                   0.5f, COLOR_MAGIC_GOLD);
      }
      if (_catTimer >= 2.7f) {
        _catDir = 1;
        _catPhase = CAT_WALK_TO_RUG;
        _catTimer = 0.0f;
        _catAnimPhase = 0.0f;
      }
      break;
    }

    case CAT_WALK_TO_RUG: {
      _catDir = 1;
      _catX += 10.5f * dt;
      _catAnimPhase += dt * 8.0f;
      if (_catX >= 35.0f) {
        _catX = 35.0f;
        _catPhase = CAT_NAP;
        _catTimer = 0.0f;
      }
      break;
    }

    case CAT_NAP: {
      // Curls up for a cozy warm nap on the braided rug in front of the fire!
      _catDir = 1;
      _catTimer += dt;
      if (_catTimer >= 3.6f) {
        _catPhase = CAT_STRETCH;
        _catTimer = 0.0f;
      }
      break;
    }

    case CAT_STRETCH: {
      // Big arched-back cat stretch before heading out
      _catDir = 1;
      _catTimer += dt;
      if (_catTimer >= 1.15f) {
        _catPhase = CAT_WALK_OUT;
        _catTimer = 0.0f;
        _catAnimPhase = 0.0f;
      }
      break;
    }

    case CAT_WALK_OUT: {
      _catDir = 1;
      _catX += 12.5f * dt;
      _catAnimPhase += dt * 9.0f;
      if (_catX > 70.0f) {
        _catPhase = CAT_IDLE;
        _catTimer = 0.0f;
      }
      break;
    }
  }
}

void ChristmasClockface::updateGingerbread(float dt)
{
  // Random ambient trigger in normal mode
  if (!_demoMode && _gingerPhase == GINGER_IDLE) {
    _gingerCooldown -= dt;
    if (_gingerCooldown <= 0.0f) {
      if (!isFloorBusy()) {
        startGingerbread();
        _gingerCooldown = randFloat(240.0f, 420.0f);
      } else {
        _gingerCooldown = 12.0f;
      }
    }
  }

  if (_gingerPhase == GINGER_IDLE) {
    _gingerPausedForSnowman = false;
    return;
  }

  // Pause on the rug looking up at the dancing snowman if he pops up!
  if (_snowmanPhase != SNOWMAN_IDLE && _gingerX >= 18.0f && _gingerX <= 55.0f) {
    _gingerPausedForSnowman = true;
    return;
  }
  _gingerPausedForSnowman = false;

  switch (_gingerPhase) {
    case GINGER_IDLE:
      break;

    case GINGER_MARCH_OUT: {
      // Marches cleanly in from off-screen right onto the rug in front of the fireplace
      _gingerDir = -1;
      _gingerX -= 10.5f * dt;
      _gingerAnimPhase += dt * 10.0f;
      if (_gingerX <= 30.0f) {
        _gingerX = 30.0f;
        _gingerPhase = GINGER_SPIN_DANCE;
        _gingerTimer = 0.0f;
        _gingerAnimPhase = 0.0f;
      }
      break;
    }

    case GINGER_SPIN_DANCE: {
      _gingerTimer += dt;
      _gingerAnimPhase += dt * 10.5f;
      _gingerDir = ((static_cast<int>(_gingerTimer * 4.5f) & 1) == 0) ? 1 : -1;
      if (static_cast<int>(_gingerTimer * 4.0f) != static_cast<int>((_gingerTimer - dt) * 4.0f)) {
        spawnSpark(_gingerX + randFloat(-3.0f, 3.0f), static_cast<float>(FLOOR_WALK_Y - 7),
                   randFloat(-4.0f, 4.0f), -randFloat(2.0f, 5.0f), 0.45f, COLOR_GINGER_ICING);
      }
      if (_gingerTimer >= 2.6f) {
        _gingerDir = 1;
        _gingerPhase = GINGER_RUN_BACK;
        _gingerTimer = 0.0f;
        _gingerAnimPhase = 0.0f;
      }
      break;
    }

    case GINGER_RUN_BACK: {
      // Walks/runs all the way off-screen to the right
      _gingerDir = 1;
      _gingerX += 13.0f * dt;
      _gingerAnimPhase += dt * 12.0f;
      if (_gingerX >= 70.0f) {
        _gingerPhase = GINGER_IDLE;
        _gingerTimer = 0.0f;
      }
      break;
    }
  }
}

void ChristmasClockface::updateGrinch(float dt)
{
  // Count down scheduled Grinch arrival (30 minutes after Santa in normal mode)
  if (_grinchScheduled && !isFloorBusy()) {
    _grinchDelayTimer -= dt;
    if (_grinchDelayTimer <= 0.0f) {
      _grinchScheduled = false;
      startGrinch();
    }
  } else if (_grinchScheduled && _grinchDelayTimer > 0.0f) {
    // Keep the 30-minute timer accurate while another indoor event is finishing
    _grinchDelayTimer -= dt;
    if (_grinchDelayTimer < 0.0f) _grinchDelayTimer = 0.0f;
  }

  if (_grinchPhase == GRINCH_IDLE) {
    _grinchPausedForSnowman = false;
    _grinchWatchTimer = 0.0f;
    return;
  }

  // If the snowman is dancing in the window while the Grinch is in the room,
  // pause the Grinch and have him look up out the window at the snowman!
  const bool snowmanOut = (_snowmanPhase != SNOWMAN_IDLE);
  if (snowmanOut && _grinchX >= 10.0f && _grinchX <= 60.0f) {
    _grinchPausedForSnowman = true;
    _grinchWatchTimer += dt;
    return;
  }
  _grinchPausedForSnowman = false;
  _grinchWatchTimer = 0.0f;

  switch (_grinchPhase) {
    case GRINCH_IDLE:
      break;

    case GRINCH_SNEAK_IN: {
      // Grinch tiptoes sneakily across the floor toward Santa's gift under the tree
      _grinchDir = -1;
      _grinchX -= 8.8f * dt;
      _grinchWalkPhase += dt * 7.2f;
      if (_grinchX <= static_cast<float>(SANTA_TREE_STOP_X)) {
        _grinchX = static_cast<float>(SANTA_TREE_STOP_X);
        _grinchPhase = GRINCH_LOOK_AROUND;
        _grinchTimer = 0.0f;
      }
      break;
    }

    case GRINCH_LOOK_AROUND: {
      // Grinch glances around sneakily to make sure nobody sees him
      _grinchTimer += dt;
      if (_grinchTimer < 0.65f) {
        _grinchDir = 1;  // Looks right toward the room
      } else if (_grinchTimer < 1.35f) {
        _grinchDir = -1; // Eyes Santa's shiny present
      } else if (_grinchTimer < 1.95f) {
        _grinchDir = 1;  // One last sneaky check over his shoulder
      } else {
        _grinchDir = -1;
        _grinchPhase = GRINCH_GRAB_GIFT;
        _grinchTimer = 0.0f;
      }
      break;
    }

    case GRINCH_GRAB_GIFT: {
      // Grinch crouches and snatches the present Santa left!
      _grinchDir = -1;
      _grinchTimer += dt;
      if (!_grinchHasGift && _grinchTimer >= 0.95f) {
        _giftDelivered = false;
        _grinchHasGift = true;
        for (int k = 0; k < 5; ++k) {
          spawnSpark(17.0f + randFloat(-2.0f, 2.0f), 47.0f + randFloat(-1.5f, 1.0f),
                     randFloat(-5.5f, 5.5f), -randFloat(3.5f, 7.0f),
                     randFloat(0.45f, 0.8f),
                     (k & 1) ? COLOR_GRINCH_LIGHT : COLOR_GIFT_RIBBON_G);
        }
      }
      if (_grinchTimer >= 1.95f) {
        _grinchDir = 1;
        _grinchWalkPhase = 0.0f;
        _grinchPhase = GRINCH_SNEAK_OUT;
        _grinchTimer = 0.0f;
      }
      break;
    }

    case GRINCH_SNEAK_OUT: {
      // Grinch hustles quickly back off-screen to the right clutching the stolen gift!
      _grinchDir = 1;
      _grinchX += 13.5f * dt;
      _grinchWalkPhase += dt * 10.5f;
      if (_grinchX > 69.0f) {
        _grinchPhase = GRINCH_IDLE;
        _grinchHasGift = false;
        _grinchTimer = 0.0f;
      }
      break;
    }
  }
}

void ChristmasClockface::updateDemo(float dt)
{
  if (isFloorBusy() || isWindowForegroundBusy() || _auroraActive) {
    _demoWait = DEMO_GAP_S;
    return;
  }
  _demoWait -= dt;
  if (_demoWait <= 0.0f) {
    switch (_demoStep) {
      case 0: startSantaVisit(true); break;        // Santa + Rudolph + Snowman pause-and-watch
      case 1: startKids(); break;                  // Excited kids jump by tree
      case 2:
        if (_giftDelivered) {
          startGrinch();                           // Grinch steals Santa's gift (Elf hides!)
        } else {
          startElfMischief();
          _demoStep = 3;                           // Avoid playing Elf Mischief twice in a row
        }
        break;
      case 3: startElfMischief(); break;           // Elf on the Shelf mischief
      case 4: startCat(); break;                   // Maple the Cat visits tree & naps by fire
      case 5: startGingerbread(); break;           // Gingerbread Man parade
      case 6: startCarolers(); break;              // Christmas Carolers outside window
      case 7: startAurora(); break;                // Northern Lights & shooting star
      default: startSnowman(); break;              // Solo snowman dance in window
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
      if (!isFloorBusy()) {
        startSantaVisit(false);
      } else {
        _santaVisitPending = true;
      }
    }
  }

  if (!isFloorBusy() && _santaVisitPending) {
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
        _santaY = 25.0f; // Starts tucked up inside the expanded chimney (boxTop = 26)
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
        _santaY = 25.0f + (static_cast<float>(HEARTH_FLOOR_Y) - 25.0f) * t;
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
                  (static_cast<float>(HEARTH_FLOOR_Y) - 24.0f) * ease;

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

  // 1. Dark cozy striped wallpaper extending straight to top of display (y = 0..36)
  const float fireCx = static_cast<float>(FP_CX);
  const float fireCy = static_cast<float>(fp.boxBottom - 4);
  for (int16_t y = 0; y <= 36; ++y) {
    float dy = static_cast<float>(y) - fireCy;
    for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
      uint16_t base = ((x >> 1) & 1) ? wallA : wallB;
      if (glowLevel > 0.02f) {
        float dx = static_cast<float>(x) - fireCx;
        float distSq = dx * dx + dy * dy;
        if (distSq < 540.0f) {
          float falloff = 1.0f - (distSq / 540.0f);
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

  // 5. Cozy braided living-room rug (x = 21..41, y = 50..53)
  uint16_t rugMain   = blend565(COLOR_RUG_DARK, COLOR_RUG_MAIN, clampU8(130.0f + glowLevel * 125.0f));
  uint16_t rugBorder = blend565(COLOR_FLOOR_DIM_A, COLOR_RUG_BORDER, clampU8(140.0f + glowLevel * 115.0f));
  for (int16_t y = 50; y <= 53; ++y) {
    int16_t inset = (y == 50 || y == 53) ? 1 : 0;
    for (int16_t x = 21 + inset; x <= 41 - inset; ++x) {
      bool edge = (y == 50 || y == 53 || x == 21 + inset || x == 41 - inset);
      uint16_t col = edge ? rugBorder : (((x + y) & 1) ? rugMain : COLOR_RUG_DARK);
      setFbPixel(x, y, col);
    }
  }
}

void ChristmasClockface::renderSleighInWindow()
{
  if (_santaPhase != SANTA_SLEIGH) return;

  int16_t sx = static_cast<int16_t>(roundf(_sleighX));
  // Glide across the wide upper sky panes (above the horizontal muntin at y = 14)
  int16_t sy = 8 + static_cast<int16_t>(roundf(sinf(_animTime * 4.5f) * 0.9f));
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

  // Snowman rises smoothly up out of the snowbank (12px tall, clipped at y <= SNOWMAN_BASE_Y)
  const int16_t snowClipY = SNOWMAN_BASE_Y;
  int16_t baseY = snowClipY + static_cast<int16_t>(roundf((1.0f - _snowmanRise) * 12.0f));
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

  // Bottom snowball (7px wide plump base, y = by - 3 .. by) — clean, no dark outline
  for (int16_t dx = -2; dx <= 2; ++dx) {
    spx(cx + dx, by,     (dx <= -1) ? COLOR_SNOWMAN_SHADE : COLOR_SNOWMAN_BODY);
    spx(cx + dx, by - 3, (dx == -2) ? COLOR_SNOWMAN_SHADE : COLOR_SNOWMAN_BODY);
  }
  for (int16_t dx = -3; dx <= 3; ++dx) {
    spx(cx + dx, by - 1, (dx <= -2) ? COLOR_SNOWMAN_SHADE : COLOR_SNOWMAN_BODY);
    spx(cx + dx, by - 2, (dx <= -2) ? COLOR_SNOWMAN_SHADE : COLOR_SNOWMAN_BODY);
  }

  // Middle snowball (5px wide, y = by - 5 .. by - 4) with coal buttons
  for (int16_t dx = -2; dx <= 2; ++dx) {
    spx(cx + dx, by - 4, (dx == -2) ? COLOR_SNOWMAN_SHADE : COLOR_SNOWMAN_BODY);
    spx(cx + dx, by - 5, (dx == -2) ? COLOR_SNOWMAN_SHADE : COLOR_SNOWMAN_BODY);
  }
  spx(cx, by - 4, COLOR_SNOWMAN_HAT); // Coal button
  spx(cx, by - 5, COLOR_SNOWMAN_HAT); // Coal button

  // Waving twig arms!
  int8_t leftArmDy  = (armPose == 0 || armPose == 1) ? -1 : 1;
  int8_t rightArmDy = (armPose == 2 || armPose == 1) ? -1 : 1;
  spx(cx - 3, by - 5,              COLOR_SNOWMAN_TWIG);
  spx(cx - 4, by - 5 + leftArmDy,  COLOR_SNOWMAN_TWIG);
  spx(cx + 3, by - 5,              COLOR_SNOWMAN_TWIG);
  spx(cx + 4, by - 5 + rightArmDy, COLOR_SNOWMAN_TWIG);

  // Bright red winter scarf & fluttering tail (y = by - 6)
  for (int16_t dx = -2; dx <= 2; ++dx) {
    spx(cx + dx, by - 6, COLOR_SNOWMAN_SCARF);
  }
  spx(cx + 3, by - 6 + ((armPose & 1) ? 0 : 1), COLOR_SNOWMAN_SCARF); // Scarf tail

  // Head snowball (3px wide, y = by - 9 .. by - 7) with coal eyes & bright orange carrot nose
  for (int16_t y = by - 9; y <= by - 7; ++y) {
    spx(cx - 1, y, (y == by - 7) ? COLOR_SNOWMAN_SHADE : COLOR_SNOWMAN_BODY);
    spx(cx,     y, COLOR_SNOWMAN_BODY);
    spx(cx + 1, y, COLOR_SNOWMAN_BODY);
  }
  // Coal eyes & carrot nose (turns slightly with dance sway)
  int8_t faceDir = (swayX < 0) ? -1 : 1;
  spx(cx - 1, by - 9, COLOR_SNOWMAN_HAT);
  spx(cx + 1, by - 9, COLOR_SNOWMAN_HAT);
  spx(cx + faceDir * 1, by - 8, COLOR_SNOWMAN_CARROT);
  spx(cx + faceDir * 2, by - 8, COLOR_SNOWMAN_CARROT);

  // Cute black top hat with gray rim highlight & red ribbon band (y = by - 11 .. by - 10)
  for (int16_t dx = -2; dx <= 2; ++dx) {
    spx(cx + dx, by - 10, (dx == -2 || dx == 2) ? COLOR_SNOWMAN_HAT_HI : COLOR_SNOWMAN_HAT);
  }
  spx(cx - 1, by - 11, COLOR_SNOWMAN_HAT_HI);
  spx(cx,     by - 11, COLOR_SNOWMAN_SCARF);
  spx(cx + 1, by - 11, COLOR_SNOWMAN_HAT_HI);
}

void ChristmasClockface::renderRudolphInWindow()
{
  if (_rudolphRise <= 0.01f) return;

  float ease = smoothstep01(_rudolphRise);
  // Rise smoothly up into the lower-left window pane (clipped at y <= RUDOLPH_BASE_Y)
  int16_t baseY = RUDOLPH_BASE_Y + static_cast<int16_t>(roundf((1.0f - ease) * 11.0f));
  int16_t cx = RUDOLPH_CX;
  // Gentle curious head bob while watching Santa inside
  int16_t bob = (ease > 0.95f && sinf(_animTime * 2.8f) > 0.55f) ? -1 : 0;
  const int16_t by = baseY + bob;

  auto rpx = [this](int16_t x, int16_t y, uint16_t col) {
    if (y <= RUDOLPH_BASE_Y) {
      setWindowPixel(x, y, col);
    }
  };
  auto rblend = [this](int16_t x, int16_t y, uint16_t col, uint8_t a) {
    if (y <= RUDOLPH_BASE_Y) {
      blendWindowPixel(x, y, col, a);
    }
  };

  // 1. Warm brown reindeer neck & cream chest tuft extending all the way down to the sill
  for (int16_t y = by - 1; y <= RUDOLPH_BASE_Y; ++y) {
    for (int16_t dx = -2; dx <= 2; ++dx) {
      uint16_t col = (dx <= -1) ? COLOR_RUDOLPH_DARK : COLOR_RUDOLPH_FUR;
      if (dx == 0) col = COLOR_RUDOLPH_MUZZLE;
      rpx(cx + dx, y, col);
    }
  }

  // 2. Rounded reindeer head & snout (by - 6 .. by - 2)
  for (int16_t dx = -2; dx <= 2; ++dx) {
    rpx(cx + dx, by - 2, (dx == -2) ? COLOR_RUDOLPH_DARK : COLOR_RUDOLPH_MUZZLE);
  }
  for (int16_t dx = -3; dx <= 3; ++dx) {
    uint16_t col = (dx <= -2) ? COLOR_RUDOLPH_DARK : COLOR_RUDOLPH_FUR;
    if (dx >= -1 && dx <= 1) col = COLOR_RUDOLPH_MUZZLE;
    rpx(cx + dx, by - 3, col);
    rpx(cx + dx, by - 4, (dx <= -2) ? COLOR_RUDOLPH_DARK : COLOR_RUDOLPH_FUR);
  }
  for (int16_t dx = -2; dx <= 2; ++dx) {
    rpx(cx + dx, by - 5, (dx == -2) ? COLOR_RUDOLPH_DARK : COLOR_RUDOLPH_FUR);
    rpx(cx + dx, by - 6, (dx == -2) ? COLOR_RUDOLPH_DARK : COLOR_RUDOLPH_FUR);
  }
  for (int16_t dx = -1; dx <= 1; ++dx) {
    rpx(cx + dx, by - 7, COLOR_RUDOLPH_FUR);
  }

  // 3. Perky reindeer ears with an occasional twitch (by - 7 .. by - 6)
  bool earTwitch = (sinf(_animTime * 4.2f) > 0.88f);
  rpx(cx - 3, by - 6, COLOR_RUDOLPH_DARK);
  rpx(cx - 4, by - (earTwitch ? 7 : 6), COLOR_RUDOLPH_FUR);
  rpx(cx + 3, by - 6, COLOR_RUDOLPH_FUR);
  rpx(cx + 4, by - 6, COLOR_RUDOLPH_FUR);

  // 4. Branched golden-tan antlers (by - 10 .. by - 8)
  rpx(cx - 2, by - 8,  COLOR_RUDOLPH_ANTLER);
  rpx(cx - 2, by - 9,  COLOR_RUDOLPH_ANTLER);
  rpx(cx - 3, by - 9,  COLOR_RUDOLPH_ANTLER);
  rpx(cx - 3, by - 10, COLOR_RUDOLPH_ANTLER);
  rpx(cx - 1, by - 10, COLOR_RUDOLPH_ANTLER);

  rpx(cx + 2, by - 8,  COLOR_RUDOLPH_ANTLER);
  rpx(cx + 2, by - 9,  COLOR_RUDOLPH_ANTLER);
  rpx(cx + 3, by - 9,  COLOR_RUDOLPH_ANTLER);
  rpx(cx + 3, by - 10, COLOR_RUDOLPH_ANTLER);
  rpx(cx + 1, by - 10, COLOR_RUDOLPH_ANTLER);

  // 5. Expressive eyes tracking Santa (or glancing over at the dancing snowman!)
  bool blinking = (_rudolphBlinkTimer < 0.0f);
  if (blinking) {
    rpx(cx - 2, by - 5, COLOR_RUDOLPH_DARK);
    rpx(cx - 1, by - 5, COLOR_RUDOLPH_DARK);
    rpx(cx + 1, by - 5, COLOR_RUDOLPH_DARK);
    rpx(cx + 2, by - 5, COLOR_RUDOLPH_DARK);
  } else {
    // Look right when Santa is toward the right/fireplace or when watching the snowman
    bool lookRight = (_snowmanPhase != SNOWMAN_IDLE) || (_santaX > static_cast<float>(RUDOLPH_CX + 4));
    rpx(cx - 2, by - 5, lookRight ? COLOR_SANTA_WHITE : COLOR_BLACK);
    rpx(cx - 1, by - 5, lookRight ? COLOR_BLACK : COLOR_SANTA_WHITE);
    rpx(cx + 1, by - 5, lookRight ? COLOR_SANTA_WHITE : COLOR_BLACK);
    rpx(cx + 2, by - 5, lookRight ? COLOR_BLACK : COLOR_SANTA_WHITE);
  }

  // 6. Iconic bright pulsing glowing RED NOSE!
  float pulse = 0.65f + 0.35f * sinf(_animTime * 6.0f);
  uint8_t haloA = clampU8(pulse * 120.0f);
  rblend(cx - 1, by - 3, COLOR_RUDOLPH_GLOW, haloA);
  rblend(cx + 1, by - 3, COLOR_RUDOLPH_GLOW, haloA);
  rblend(cx,     by - 2, COLOR_RUDOLPH_GLOW, haloA);
  rblend(cx,     by - 4, COLOR_RUDOLPH_GLOW, haloA);
  rpx(cx, by - 3, COLOR_RUDOLPH_NOSE);
}

void ChristmasClockface::renderAuroraInWindow()
{
  if (!_auroraActive) return;

  // Smooth fade-in (2s), shimmer (7s), fade-out (2s)
  float env = 1.0f;
  if (_auroraTimer < 2.0f) env = _auroraTimer / 2.0f;
  else if (_auroraTimer > 9.0f) env = (11.0f - _auroraTimer) / 2.0f;
  env = smoothstep01(env);
  if (env <= 0.01f) return;

  // Shimmering vertical Northern Lights curtains across upper window sky
  for (int16_t x = WIN_GLASS_L; x <= WIN_GLASS_R; ++x) {
    float fx = static_cast<float>(x - WIN_GLASS_L);
    float band1 = 7.5f + 2.4f * sinf(fx * 0.28f + _animTime * 1.4f) +
                  1.1f * sinf(fx * 0.52f - _animTime * 2.1f);
    float band2 = 12.0f + 2.0f * sinf(fx * 0.24f - _animTime * 1.1f + 1.8f);

    for (int16_t y = WIN_GLASS_T; y <= 18; ++y) {
      float fy = static_cast<float>(y);
      float d1 = fy - band1;
      float d2 = fy - band2;

      float i1 = (d1 >= -4.5f && d1 <= 2.2f) ? (1.0f - fabsf(d1 + 1.1f) / 3.5f) : 0.0f;
      float i2 = (d2 >= -3.5f && d2 <= 2.0f) ? (1.0f - fabsf(d2 + 0.8f) / 2.8f) : 0.0f;
      if (i1 < 0.0f) i1 = 0.0f;
      if (i2 < 0.0f) i2 = 0.0f;

      float intensity = (i1 > i2) ? i1 : i2;
      if (intensity > 0.05f) {
        uint16_t col = COLOR_AURORA_GREEN;
        if (d1 < -1.8f || d2 < -1.6f) {
          col = COLOR_AURORA_VIOLET;
        } else if (i2 > i1) {
          col = COLOR_AURORA_TEAL;
        }
        uint8_t a = clampU8(intensity * env * 145.0f);
        blendWindowPixel(x, y, col, a);
      }
    }
  }

  // Bright diagonal shooting star streaking across the upper night sky
  if (_shootingStarActive) {
    int16_t sx = static_cast<int16_t>(roundf(_shootX));
    int16_t sy = static_cast<int16_t>(roundf(_shootY));
    setWindowPixel(sx, sy, COLOR_STAR_WHITE);
    blendWindowPixel(sx - 1, sy,     COLOR_STAR_GOLD,  210);
    blendWindowPixel(sx - 2, sy - 1, COLOR_STAR_GOLD,  155);
    blendWindowPixel(sx - 3, sy - 1, COLOR_SNOW_BRIGHT, 95);
    blendWindowPixel(sx - 4, sy - 2, COLOR_SNOW_DIM,    55);
  }
}

void ChristmasClockface::renderCarolersInWindow()
{
  if (_carolersPhase == CAROLERS_IDLE) return;

  int16_t baseX = static_cast<int16_t>(roundf(_carolersX));
  bool walking = (_carolersPhase == CAROLERS_WALK_IN || _carolersPhase == CAROLERS_WALK_OUT);
  int16_t walkBob = walking ? ((static_cast<int>(_carolersAnimPhase) & 1) ? -1 : 0) : 0;
  int16_t sway    = (!walking && sinf(_carolersAnimPhase) > 0.4f) ? 1 : 0;

  auto drawCaroler = [this](int16_t cx, int16_t footY, int16_t h,
                            uint16_t coatCol, uint16_t hatCol, bool topHat) {
    // Boots & bundled winter coat
    setWindowPixel(cx - 1, footY, COLOR_SNOWMAN_HAT);
    setWindowPixel(cx + 1, footY, COLOR_SNOWMAN_HAT);
    for (int16_t y = footY - h + 3; y <= footY - 1; ++y) {
      setWindowPixel(cx - 1, y, coatCol);
      setWindowPixel(cx,     y, coatCol);
      setWindowPixel(cx + 1, y, coatCol);
    }
    // Cozy scarf & rosy face
    int16_t headY = footY - h + 2;
    setWindowPixel(cx - 1, headY + 1, COLOR_SNOWMAN_SCARF);
    setWindowPixel(cx,     headY + 1, COLOR_SNOWMAN_SCARF);
    setWindowPixel(cx + 1, headY + 1, COLOR_SNOWMAN_SCARF);
    setWindowPixel(cx,     headY,     COLOR_SANTA_SKIN);
    setWindowPixel(cx + 1, headY,     COLOR_SANTA_SKIN);
    // Winter hat or top hat
    if (topHat) {
      setWindowPixel(cx - 1, headY - 1, hatCol);
      setWindowPixel(cx,     headY - 1, hatCol);
      setWindowPixel(cx + 1, headY - 1, hatCol);
      setWindowPixel(cx,     headY - 2, hatCol);
    } else {
      setWindowPixel(cx - 1, headY - 1, hatCol);
      setWindowPixel(cx,     headY - 1, hatCol);
      setWindowPixel(cx + 1, headY - 1, COLOR_SANTA_WHITE);
    }
  };

  // Warm golden lantern glow cast onto the snow by Caroler 2!
  int16_t lanX = baseX + 7;
  int16_t lanY = 22 + walkBob;
  float flicker = 0.78f + 0.22f * sinf(_animTime * 11.0f);
  for (int16_t dy = -2; dy <= 3; ++dy) {
    for (int16_t dx = -3; dx <= 3; ++dx) {
      int16_t d2 = dx * dx + dy * dy;
      if (d2 <= 9) {
        uint8_t a = clampU8((1.0f - static_cast<float>(d2) / 10.0f) * flicker * 95.0f);
        blendWindowPixel(lanX + dx, lanY + dy, COLOR_LANTERN_GLOW, a);
      }
    }
  }

  // Trio of bundled-up carolers standing on the snowy hillside
  drawCaroler(baseX,      25 + walkBob, 8, COLOR_CAROL_NAVY,  COLOR_SNOWMAN_HAT, true);
  drawCaroler(baseX + 5,  25 + (walking ? -walkBob : 0), 7, COLOR_CAROL_GREEN, COLOR_BERRY_RED, false);
  drawCaroler(baseX + 10, 26 + walkBob, 6, COLOR_CAROL_PLUM,  COLOR_STAR_GOLD, false);

  // Glowing golden lantern held by middle caroler
  setWindowPixel(lanX, lanY,     COLOR_LANTERN_CORE);
  setWindowPixel(lanX, lanY - 1, COLOR_SLEIGH_GOLD);

  // Tiny songbooks / waving hands while singing
  if (!walking) {
    setWindowPixel(baseX + 2, 22 + sway, COLOR_SANTA_WHITE);
  }

  // Floating golden musical notes drifting upward into the starry sky
  for (uint8_t i = 0; i < NOTE_COUNT; ++i) {
    if (!_notes[i].active) continue;
    float frac = 1.0f - (_notes[i].life / _notes[i].maxLife);
    int16_t nx = static_cast<int16_t>(roundf(_notes[i].x + sinf(_notes[i].phase) * 1.2f));
    int16_t ny = static_cast<int16_t>(roundf(_notes[i].y));
    uint8_t a = clampU8(frac * 255.0f);
    blendWindowPixel(nx,     ny,     COLOR_NOTE_GOLD, a);
    blendWindowPixel(nx + 1, ny - 1, COLOR_NOTE_GOLD, a);
    blendWindowPixel(nx + 1, ny - 2, COLOR_NOTE_GOLD, a);
    blendWindowPixel(nx + 2, ny - 2, COLOR_NOTE_GOLD, a);
  }
}

void ChristmasClockface::renderWindow()
{
  // 1. Night sky gradient inside larger 23x26 glass pane
  for (int16_t y = WIN_GLASS_T; y <= WIN_GLASS_B; ++y) {
    uint16_t col = nightSkyColor(y);
    for (int16_t x = WIN_GLASS_L; x <= WIN_GLASS_R; ++x) {
      setFbPixel(x, y, col);
    }
  }

  // 1b. Shimmering Northern Lights & shooting star across the upper night sky
  renderAuroraInWindow();

  // 2. Twinkling stars & crescent moon
  for (uint8_t i = 0; i < STAR_COUNT; ++i) {
    float tw = 0.5f + 0.5f * sinf(_stars[i].phase);
    uint16_t col = blend565(COLOR_STAR_DIM, COLOR_STAR_BRIGHT, clampU8(tw * 255.0f));
    setWindowPixel(_stars[i].x, _stars[i].y, col);
  }
  // Crescent moon in upper right of zoomed-in window
  setWindowPixel(35, 4, COLOR_MOON);
  setWindowPixel(36, 4, COLOR_MOON);
  setWindowPixel(37, 5, COLOR_MOON);
  setWindowPixel(36, 5, COLOR_MOON);
  setWindowPixel(36, 6, COLOR_MOON);
  setWindowPixel(37, 6, COLOR_MOON);
  setWindowPixel(35, 7, COLOR_MOON);
  setWindowPixel(36, 7, COLOR_MOON);

  // 3. Distant snowy hills & winter pine silhouettes along bottom of glass (y = 22..27)
  for (int16_t x = WIN_GLASS_L; x <= WIN_GLASS_R; ++x) {
    int16_t hillTop = 24;
    if (x <= 22) hillTop = 22;
    else if (x <= 26 || x >= 36) hillTop = 23;
    for (int16_t y = hillTop; y <= WIN_GLASS_B; ++y) {
      uint16_t col = (y <= hillTop + 1) ? COLOR_NIGHT_HILL : COLOR_NIGHT_HILL_SH;
      setWindowPixel(x, y, col);
    }
  }
  // Silhouette winter pine trees on left hills (leaving lower-right pane clear for bigger snowman)
  const struct { int16_t x; int16_t baseY; } PINES[2] = {
    {19, 22}, {24, 23}
  };
  for (int i = 0; i < 2; ++i) {
    int16_t px = PINES[i].x;
    int16_t by = PINES[i].baseY;
    setWindowPixel(px,     by - 4, COLOR_NIGHT_HILL); // Snow-dusted tip
    setWindowPixel(px - 1, by - 3, COLOR_NIGHT_PINE);
    setWindowPixel(px,     by - 3, COLOR_NIGHT_PINE);
    setWindowPixel(px + 1, by - 3, COLOR_NIGHT_PINE);
    setWindowPixel(px - 1, by - 2, COLOR_NIGHT_PINE);
    setWindowPixel(px,     by - 2, COLOR_NIGHT_PINE);
    setWindowPixel(px + 1, by - 2, COLOR_NIGHT_PINE);
    setWindowPixel(px - 1, by - 1, COLOR_NIGHT_PINE);
    setWindowPixel(px,     by - 1, COLOR_NIGHT_PINE);
    setWindowPixel(px + 1, by - 1, COLOR_NIGHT_PINE);
    setWindowPixel(px,     by,     COLOR_NIGHT_PINE);
  }

  // 4. Falling snowflakes outside & Santa's sleigh
  for (uint8_t i = 0; i < SNOW_COUNT; ++i) {
    int16_t sx = static_cast<int16_t>(roundf(_snow[i].x));
    int16_t sy = static_cast<int16_t>(roundf(_snow[i].y));
    if (_snow[i].bright) {
      setWindowPixel(sx, sy, COLOR_SNOW_BRIGHT);
    } else {
      blendWindowPixel(sx, sy, COLOR_SNOW_DIM, 185);
    }
  }
  renderSleighInWindow();

  // 5. Carolers, dancing snowman & peeking Rudolph drawn cleanly in front of background snow
  renderCarolersInWindow();
  renderSnowmanInWindow();
  renderRudolphInWindow();

  // 6. Subtle frost/snow tucked in bottom corners of the glass
  blendWindowPixel(WIN_GLASS_L,     WIN_GLASS_B, COLOR_SNOW_BRIGHT, 180);
  blendWindowPixel(WIN_GLASS_L + 1, WIN_GLASS_B, COLOR_SNOW_DIM,    120);
  blendWindowPixel(WIN_GLASS_R,     WIN_GLASS_B, COLOR_SNOW_BRIGHT, 180);
  blendWindowPixel(WIN_GLASS_R - 1, WIN_GLASS_B, COLOR_SNOW_DIM,    120);

  // 7. Window cross muntins (drawn over sky/snow/sleigh so scene is truly outside)
  const int16_t midX = 28;
  const int16_t midY = 14;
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
  // Stocking leg (zoomed in +1px taller)
  setFbPixel(x,     y + 1, bodyColor);
  setFbPixel(x + 1, y + 1, bodyColor);
  setFbPixel(x,     y + 2, bodyColor);
  setFbPixel(x + 1, y + 2, bodyColor);
  setFbPixel(x,     y + 3, bodyColor);
  setFbPixel(x + 1, y + 3, bodyColor);
  // Foot & toe
  setFbPixel(x,     y + 4, bodyColor);
  setFbPixel(x + 1, y + 4, bodyColor);
  setFbPixel((toeDir > 0) ? (x + 2) : (x - 1), y + 4, bodyColor);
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

  // 1. Chimney breast extending straight to the top of the display (y = 0 .. mantelTop - 1)
  for (int16_t y = 0; y < fp.mantelTop; ++y) {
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

void ChristmasClockface::drawElfStanding(int16_t cx, int16_t footY, int8_t d,
                                         bool running, bool upsideDown, bool waving, bool startled,
                                         float animPhase)
{
  auto px = [this](int16_t x, int16_t y, uint16_t col) {
    setFbPixel(x, y, col);
  };

  if (upsideDown) {
    // Playful cartwheel / handstand flip on the rug!
    px(cx - 1, footY,     COLOR_SANTA_WHITE); // Hands planted on rug
    px(cx + 1, footY,     COLOR_SANTA_WHITE);
    px(cx,     footY - 1, COLOR_SANTA_SKIN);  // Upside-down head
    px(cx,     footY - 2, COLOR_ELF_RED);     // Hat tip brushing rug
    for (int16_t y = footY - 4; y <= footY - 2; ++y) {
      px(cx - 1, y, COLOR_ELF_RED);
      px(cx,     y, COLOR_ELF_RED);
      px(cx + 1, y, COLOR_ELF_RED_SH);
    }
    px(cx - 1, footY - 2, COLOR_SANTA_WHITE); // Collar
    px(cx + 1, footY - 2, COLOR_SANTA_WHITE);
    // Red legs kicked high up in the air!
    px(cx - 2, footY - 5, COLOR_ELF_RED);
    px(cx + 2, footY - 5, COLOR_ELF_RED);
    px(cx - 2, footY - 6, COLOR_SANTA_WHITE); // Elf shoes in air
    px(cx + 2, footY - 6, COLOR_SANTA_WHITE);
    return;
  }

  int8_t stride = 0;
  int16_t bob = 0;
  if (running) {
    int f = static_cast<int>(animPhase) & 3;
    if (f == 0) stride = 1;
    else if (f == 2) stride = -1;
    if (f == 0 || f == 2) bob = -1;
  }
  const int16_t by = footY + bob;

  // Little white elf shoes & red legs
  px(cx + d * (1 + stride), footY,     COLOR_SANTA_WHITE);
  px(cx - d * (1 + stride), footY,     COLOR_SANTA_WHITE);
  px(cx + d * stride,       footY - 1, COLOR_ELF_RED);
  px(cx - d * stride,       footY - 1, COLOR_ELF_RED_SH);

  // Red elf tunic & pointed white collar
  for (int16_t y = by - 4; y <= by - 2; ++y) {
    px(cx - 1, y, COLOR_ELF_RED);
    px(cx,     y, COLOR_ELF_RED);
    px(cx + 1, y, COLOR_ELF_RED_SH);
  }
  px(cx - 1, by - 4, COLOR_SANTA_WHITE);
  px(cx + 1, by - 4, COLOR_SANTA_WHITE);

  // Waving arm when greeting the snowman from the floor
  if (waving) {
    bool up = (static_cast<int>(_animTime * 9.0f) & 1) != 0;
    px(cx + d * 2, by - 4,              COLOR_ELF_RED);
    px(cx + d * 2, by - (up ? 6 : 5),   COLOR_SANTA_WHITE);
  }

  // Face & pointed red hat with white pom-pom
  px(cx - 1, by - 5, COLOR_SANTA_SKIN);
  px(cx,     by - 5, COLOR_SANTA_CHEEK);
  px(cx + 1, by - 5, COLOR_SANTA_SKIN);
  px(cx - d * 1, by - 6, COLOR_SANTA_SKIN);
  px(cx,         by - 6, COLOR_SANTA_SKIN);
  px(cx + d * 1, by - 6, COLOR_BLACK);
  px(cx - 1, by - 7, COLOR_SANTA_WHITE);
  px(cx,     by - 7, COLOR_SANTA_WHITE);
  px(cx + 1, by - 7, COLOR_SANTA_WHITE);
  px(cx,         by - 8, COLOR_ELF_RED);
  px(cx - d * 1, by - 8, COLOR_ELF_RED_SH);
  px(cx - d * 1, by - 9, COLOR_ELF_RED);
  px(cx - d * 2, by - 8, COLOR_SANTA_WHITE);

  if (startled) {
    px(cx, by - 11, COLOR_ALERT_EXCL);
    px(cx, by - 13, COLOR_ALERT_EXCL);
    px(cx, by - 14, COLOR_ALERT_EXCL);
  }
}

void ChristmasClockface::renderElf(const FireplaceGeom &fp)
{
  // If Elf is currently off the mantel doing :45 mischief on the living room floor!
  if (_elfMischief != ELF_M_IDLE) {
    int16_t ex = static_cast<int16_t>(roundf(_elfX));
    int16_t ey = static_cast<int16_t>(roundf(_elfY));
    int8_t dir = _elfPausedForSnowman ? ((ex < SNOWMAN_CX) ? 1 : -1) : _elfDir;
    bool running = !_elfPausedForSnowman &&
                   (_elfMischief == ELF_M_RUN_TO_TREE || _elfMischief == ELF_M_SCRAMBLE_BACK);
    bool upsideDown = !_elfPausedForSnowman && _elfMischief == ELF_M_PLAY &&
                      (_elfTimer >= 0.9f && _elfTimer < 2.6f) &&
                      ((static_cast<int>(_elfTimer * 5.0f) & 1) == 1);
    bool startled = !_elfPausedForSnowman && _elfMischief == ELF_M_PLAY && (_elfTimer >= 2.6f);
    drawElfStanding(ex, ey, dir, running, upsideDown, _elfPausedForSnowman, startled, _elfAnimPhase);
    return;
  }

  const int16_t seatX = fp.surroundL + 1;
  const int16_t seatY = fp.mantelTop;
  const int16_t stockX = fp.surroundL;
  const int16_t stockTopY = fp.surroundTop;

  // Case A: Hidden inside the left red Christmas stocking while the Grinch is in the room!
  if (_elfHideT >= 0.85f) {
    // Duck deeper inside the stocking when the Grinch walks near the fireplace,
    // and peek eyes cautiously over the white cuff when the Grinch is over by the tree
    bool grinchClose = (_grinchX >= 36.0f);
    int16_t peekBase = stockTopY - 1;
    if (grinchClose) {
      // Only the very tip of his pointed red elf hat & pom-pom pokes above the cuff!
      setFbPixel(stockX,     peekBase,     COLOR_ELF_RED);
      setFbPixel(stockX + 1, peekBase,     COLOR_ELF_RED_SH);
      setFbPixel(stockX + 1, peekBase - 1, COLOR_SANTA_WHITE);
    } else {
      // Eyes & pointed red elf hat peeking nervously above the stocking's white cuff
      setFbPixel(stockX,     peekBase,     COLOR_SANTA_SKIN);
      setFbPixel(stockX + 1, peekBase,     COLOR_SANTA_SKIN);
      setFbPixel(stockX,     peekBase - 1, COLOR_BLACK);       // Peeking eye watching Grinch!
      setFbPixel(stockX + 1, peekBase - 1, COLOR_SANTA_SKIN);
      setFbPixel(stockX,     peekBase - 2, COLOR_SANTA_WHITE); // Hat brim
      setFbPixel(stockX + 1, peekBase - 2, COLOR_SANTA_WHITE);
      setFbPixel(stockX,     peekBase - 3, COLOR_ELF_RED);     // Pointed red hat
      setFbPixel(stockX + 1, peekBase - 3, COLOR_ELF_RED);
      setFbPixel(stockX + 1, peekBase - 4, COLOR_SANTA_WHITE); // White pom-pom
    }
    return;
  }

  // Case B: Hopping down into / hopping back up out of the stocking
  float e = smoothstep01(_elfHideT);
  int16_t cx = static_cast<int16_t>(roundf(static_cast<float>(seatX) +
                                           static_cast<float>(stockX - seatX) * e));
  int16_t baseY = static_cast<int16_t>(roundf(static_cast<float>(seatY) +
                                              static_cast<float>(stockTopY + 1 - seatY) * e));
  if (_elfHideT > 0.05f) {
    // Small hop arc while jumping off/onto the mantel ledge
    baseY -= static_cast<int16_t>(roundf(sinf(e * PI_F) * 2.5f));
  }
  int16_t clipMaxY = (_elfHideT > 0.4f) ? (stockTopY - 1) : (MATRIX_SIZE - 1);

  auto epx = [this, clipMaxY](int16_t x, int16_t y, uint16_t col) {
    if (y <= clipMaxY) {
      setFbPixel(x, y, col);
    }
  };

  // Wave to Santa, the Snowman, or the marching Gingerbread Man (and freeze when Kids are out!)
  bool waving = (_elfHideT < 0.05f) && (_grinchPhase == GRINCH_IDLE) &&
                (_santaVisible || _snowmanPhase != SNOWMAN_IDLE || _gingerPhase != GINGER_IDLE);
  bool freezeForKids = (_kidsPhase != KIDS_IDLE && !waving);
  bool legAlt = (!freezeForKids && _elfHideT < 0.05f)
                ? ((static_cast<int>(_animTime * 3.5f) & 1) != 0)
                : false;

  // 1. Little red elf legs dangling over the front edge of the mantel ledge
  epx(cx - 1, baseY,     COLOR_ELF_RED);
  epx(cx + 1, baseY,     COLOR_ELF_RED_SH);
  epx(cx - 1, baseY + 1, COLOR_ELF_RED);
  epx(cx + 1, baseY + 1, COLOR_ELF_RED_SH);
  epx(cx - 1 + (legAlt ? -1 : 0), baseY + 2, COLOR_SANTA_WHITE); // Cute white elf shoe
  epx(cx + 1 + (legAlt ? 0 : 1),  baseY + 2, COLOR_SANTA_WHITE);

  // 2. Red elf tunic & crisp white pointed elf collar (baseY - 3 .. baseY - 1)
  epx(cx - 1, baseY - 1, COLOR_ELF_RED);
  epx(cx,     baseY - 1, COLOR_ELF_RED);
  epx(cx + 1, baseY - 1, COLOR_ELF_RED_SH);
  epx(cx - 1, baseY - 2, COLOR_ELF_RED);
  epx(cx,     baseY - 2, COLOR_ELF_RED);
  epx(cx + 1, baseY - 2, COLOR_ELF_RED_SH);
  epx(cx - 1, baseY - 3, COLOR_SANTA_WHITE); // Pointed elf collar
  epx(cx,     baseY - 3, COLOR_ELF_RED);
  epx(cx + 1, baseY - 3, COLOR_SANTA_WHITE);

  // 3. Waving arm when greeting Santa or the Snowman!
  if (waving) {
    bool waveUp = (static_cast<int>(_animTime * 9.0f) & 1) != 0;
    epx(cx - 2, baseY - 3,                 COLOR_ELF_RED);
    epx(cx - 3, baseY - (waveUp ? 5 : 4),  COLOR_SANTA_WHITE); // Waving little white mitten!
  }

  // 4. Cute rosy face (baseY - 5 .. baseY - 4)
  epx(cx - 1, baseY - 4, COLOR_SANTA_SKIN);
  epx(cx,     baseY - 4, COLOR_SANTA_CHEEK);
  epx(cx + 1, baseY - 4, COLOR_SANTA_SKIN);
  epx(cx - 1, baseY - 5, COLOR_BLACK);      // Bright little eye looking toward room/window
  epx(cx,     baseY - 5, COLOR_SANTA_SKIN);
  epx(cx + 1, baseY - 5, COLOR_BLACK);

  // 5. Pointed red elf hat with white trim & pom-pom (baseY - 8 .. baseY - 6)
  epx(cx - 1, baseY - 6, COLOR_SANTA_WHITE);
  epx(cx,     baseY - 6, COLOR_SANTA_WHITE);
  epx(cx + 1, baseY - 6, COLOR_SANTA_WHITE);
  epx(cx,     baseY - 7, COLOR_ELF_RED);
  epx(cx + 1, baseY - 7, COLOR_ELF_RED_SH);
  epx(cx + 1, baseY - 8, COLOR_ELF_RED);
  epx(cx + 2, baseY - 7, COLOR_SANTA_WHITE); // Little white hat bell/pom-pom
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
  const float maxFlameH = 10.5f * _fireIntensity;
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
  for (int16_t x = TREE_CX - 6; x <= TREE_CX + 6; ++x) {
    setFbPixel(x, 48, (abs(x - TREE_CX) == 6) ? COLOR_GARLAND_GOLD : COLOR_RUG_MAIN);
    setFbPixel(x, 49, (abs(x - TREE_CX) >= 5) ? COLOR_GARLAND_GOLD : COLOR_RUG_DARK);
  }
  for (int16_t y = 45; y <= 48; ++y) {
    setFbPixel(TREE_CX - 1, y, COLOR_TRUNK_DARK);
    setFbPixel(TREE_CX,     y, COLOR_TRUNK);
    setFbPixel(TREE_CX + 1, y, COLOR_TRUNK);
  }

  // 2. Zoomed-in layered evergreen boughs (4 overlapping tiers from y = 9 to y = 45)
  struct Tier { int16_t yTop; int16_t yBot; int16_t wTop; int16_t wBot; };
  const Tier TIERS[4] = {
    {  9, 17, 0, 4 },
    { 16, 25, 2, 6 },
    { 24, 35, 3, 7 },
    { 34, 45, 5, 9 }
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
  for (int16_t dx = -3; dx <= 3; ++dx) {
    blendFbPixel(TREE_CX + dx, 16 + (dx + 3) / 2, COLOR_GARLAND_GOLD, 165);
  }
  for (int16_t dx = -5; dx <= 5; ++dx) {
    blendFbPixel(TREE_CX + dx, 25 + (dx + 5) / 3, COLOR_GARLAND_GOLD, 155);
  }
  for (int16_t dx = -7; dx <= 7; ++dx) {
    blendFbPixel(TREE_CX + dx, 36 + (dx + 7) / 4, COLOR_GARLAND_GOLD, 155);
  }

  // 4. Twinkling colorful ornaments & fairy lights
  for (uint8_t i = 0; i < TREE_LIGHT_COUNT; ++i) {
    float tw = 0.45f + 0.55f * sinf(_treeLights[i].phase);
    uint16_t col = blend565(COLOR_PINE_DARK, _treeLights[i].color, clampU8(tw * 255.0f));
    setFbPixel(_treeLights[i].x, _treeLights[i].y, col);
  }

  // 5. Glowing golden star topper (centered at TREE_CX = 8, y = 6)
  float starPulse = 0.65f + 0.35f * sinf(_animTime * 3.8f);
  uint16_t starCore = blend565(COLOR_STAR_GOLD, COLOR_STAR_WHITE, clampU8(starPulse * 210.0f));
  uint16_t starArms = blend565(COLOR_GARLAND_GOLD, COLOR_STAR_GOLD, clampU8(starPulse * 255.0f));
  blendFbPixel(TREE_CX, 3, COLOR_STAR_GOLD, clampU8(starPulse * 95.0f));
  setFbPixel(TREE_CX,     4, starArms);
  setFbPixel(TREE_CX,     5, starCore);
  setFbPixel(TREE_CX - 2, 6, starArms);
  setFbPixel(TREE_CX - 1, 6, starCore);
  setFbPixel(TREE_CX,     6, COLOR_STAR_WHITE);
  setFbPixel(TREE_CX + 1, 6, starCore);
  setFbPixel(TREE_CX + 2, 6, starArms);
  setFbPixel(TREE_CX,     7, starCore);
  setFbPixel(TREE_CX - 1, 7, starArms);
  setFbPixel(TREE_CX + 1, 7, starArms);
  setFbPixel(TREE_CX,     8, starArms);

  // 6. Bigger wrapped presents under the zoomed-in tree
  drawGiftBox(1,  46, 5, 5, COLOR_GIFT_BLUE,  COLOR_GIFT_BLUE_SH,  COLOR_GIFT_RIBBON_G);
  drawGiftBox(10, 47, 5, 4, COLOR_GIFT_GREEN, COLOR_GIFT_GREEN_SH, COLOR_GIFT_RIBBON_R);

  // Special shiny red-and-gold present placed by Santa when he crouches!
  if (_giftDelivered) {
    drawGiftBox(15, 46, 5, 5, COLOR_GIFT_RED, COLOR_GIFT_RED_SH, COLOR_GIFT_RIBBON_G);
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
    // Santa crouching beside the tree, leaning forward to place a present (22px tall: footY - 21 .. footY)
    // Sturdy black boots & bent knees (y = footY - 4 .. footY)
    for (int16_t dx = -2; dx <= 2; ++dx) {
      if (dx == 1) continue;
      px(cx + d * dx, footY,     COLOR_SANTA_BOOT);
      px(cx + d * dx, footY - 1, COLOR_SANTA_BOOT);
    }
    px(cx + d * 3, footY,     COLOR_SANTA_BOOT);
    px(cx + d * 3, footY - 1, COLOR_SANTA_BOOT);
    for (int16_t y = footY - 4; y <= footY - 2; ++y) {
      px(cx - d * 2, y, COLOR_SANTA_RED_SH);
      px(cx - d * 1, y, COLOR_SANTA_RED);
      px(cx,         y, COLOR_SANTA_RED);
      px(cx + d * 1, y, COLOR_SANTA_RED);
      px(cx + d * 2, y, COLOR_SANTA_RED);
    }

    // Lowered plump coat, white fur hem & black belt with gold buckle (footY - 13 .. footY - 5)
    for (int16_t dx = -3; dx <= 3; ++dx) {
      px(cx + d * dx, footY - 5, (dx <= -2) ? COLOR_SANTA_WHITE_SH : COLOR_SANTA_WHITE);
      px(cx + d * dx, footY - 6, (dx <= -2) ? COLOR_SANTA_RED_SH : COLOR_SANTA_RED);
      px(cx + d * dx, footY - 7, (dx == 1 || dx == 2) ? COLOR_SANTA_BUCKLE : COLOR_SANTA_BELT);
    }
    for (int16_t y = footY - 13; y <= footY - 8; ++y) {
      px(cx - d * 3, y, COLOR_SANTA_RED_SH);
      px(cx - d * 2, y, COLOR_SANTA_RED_SH);
      px(cx - d * 1, y, COLOR_SANTA_RED);
      px(cx,         y, COLOR_SANTA_RED);
      px(cx + d * 1, y, COLOR_SANTA_RED);
      px(cx + d * 2, y, (y >= footY - 11 && y <= footY - 9) ? COLOR_SANTA_WHITE : COLOR_SANTA_RED);
      px(cx + d * 3, y, COLOR_SANTA_RED);
    }

    // Reaching arm & white cuff extending forward toward the tree gift!
    px(cx + d * 4, footY - 8, COLOR_SANTA_RED);
    px(cx + d * 4, footY - 7, COLOR_SANTA_WHITE);
    px(cx + d * 5, footY - 6, COLOR_SANTA_RED); // Red mitten placing present

    // Toy sack resting on his back if not yet emptied
    if (withSack) {
      for (int16_t y = footY - 12; y <= footY - 7; ++y) {
        px(cx - d * 4, y, (y == footY - 12 || y == footY - 7) ? COLOR_SACK_DARK : COLOR_SACK_MAIN);
      }
      for (int16_t y = footY - 11; y <= footY - 8; ++y) {
        px(cx - d * 5, y, COLOR_SACK_DARK);
      }
    }

    // Head, rosy face, fluffy beard & Santa hat tilted forward (footY - 21 .. footY - 14)
    for (int16_t dx = -1; dx <= 3; ++dx) {
      px(cx + d * dx, footY - 14, (dx == -1) ? COLOR_SANTA_WHITE_SH : COLOR_SANTA_WHITE);
      px(cx + d * dx, footY - 15, (dx == -1) ? COLOR_SANTA_WHITE_SH : COLOR_SANTA_WHITE);
    }
    px(cx - d * 1, footY - 16, COLOR_SANTA_WHITE_SH);
    px(cx,         footY - 16, COLOR_SANTA_WHITE);
    px(cx + d * 1, footY - 16, COLOR_SANTA_SKIN);
    px(cx + d * 2, footY - 16, COLOR_SANTA_CHEEK);
    px(cx + d * 3, footY - 16, COLOR_SANTA_WHITE);

    px(cx - d * 1, footY - 17, COLOR_SANTA_WHITE);
    px(cx,         footY - 17, COLOR_SANTA_SKIN);
    px(cx + d * 1, footY - 17, COLOR_SANTA_SKIN);
    px(cx + d * 2, footY - 17, COLOR_BLACK); // Eye looking down at gift
    px(cx + d * 3, footY - 17, COLOR_SANTA_SKIN);

    for (int16_t dx = -2; dx <= 2; ++dx) {
      px(cx + d * dx, footY - 18, COLOR_SANTA_WHITE); // Hat brim
    }
    for (int16_t dx = -2; dx <= 1; ++dx) {
      px(cx + d * dx, footY - 19, (dx == -2) ? COLOR_SANTA_RED_SH : COLOR_SANTA_RED);
    }
    px(cx - d * 2, footY - 20, COLOR_SANTA_RED_SH);
    px(cx - d * 1, footY - 20, COLOR_SANTA_RED);
    px(cx,         footY - 20, COLOR_SANTA_RED);
    px(cx - d * 1, footY - 21, COLOR_SANTA_RED);
    px(cx,         footY - 21, COLOR_SANTA_RED);
    px(cx - d * 3, footY - 19, COLOR_SANTA_RED_SH);
    px(cx - d * 4, footY - 18, COLOR_SANTA_WHITE); // Pom-pom
    return;
  }

  // Standing, walking, waving, or window-watching Santa (24px tall: y = footY - 23 .. footY)
  int8_t stride = 0;
  int16_t bobY = 0;
  if (pose == POSE_WALK) {
    int frame = static_cast<int>(walkPhase) & 3;
    if (frame == 0) stride = 1;
    else if (frame == 2) stride = -1;
    if (frame == 0 || frame == 2) bobY = -1;
  }

  // 1. Tall black boots & longer red trousers (y = footY - 6 .. footY)
  if (stride != 0) {
    px(cx + d * (1 * stride), footY,     COLOR_SANTA_BOOT);
    px(cx + d * (2 * stride), footY,     COLOR_SANTA_BOOT);
    px(cx + d * (3 * stride), footY,     COLOR_SANTA_BOOT);
    px(cx + d * (1 * stride), footY - 1, COLOR_SANTA_BOOT);
    px(cx + d * (2 * stride), footY - 1, COLOR_SANTA_BOOT);
    px(cx + d * (1 * stride), footY - 2, COLOR_SANTA_BOOT);
    px(cx - d * (1 * stride), footY,     COLOR_SANTA_BOOT);
    px(cx - d * (2 * stride), footY,     COLOR_SANTA_BOOT);
    px(cx - d * (1 * stride), footY - 1, COLOR_SANTA_BOOT);
    px(cx - d * (1 * stride), footY - 2, COLOR_SANTA_BOOT);
    for (int16_t y = footY - 6; y <= footY - 3; ++y) {
      px(cx + d * (1 * stride), y, COLOR_SANTA_RED);
      px(cx + d * (2 * stride), y, COLOR_SANTA_RED);
      px(cx - d * (1 * stride), y, COLOR_SANTA_RED_SH);
    }
  } else {
    px(cx - d * 2, footY,     COLOR_SANTA_BOOT);
    px(cx - d * 1, footY,     COLOR_SANTA_BOOT);
    px(cx + d * 1, footY,     COLOR_SANTA_BOOT);
    px(cx + d * 2, footY,     COLOR_SANTA_BOOT);
    px(cx + d * 3, footY,     COLOR_SANTA_BOOT);
    for (int16_t y = footY - 2; y <= footY - 1; ++y) {
      px(cx - d * 2, y, COLOR_SANTA_BOOT);
      px(cx - d * 1, y, COLOR_SANTA_BOOT);
      px(cx + d * 1, y, COLOR_SANTA_BOOT);
      px(cx + d * 2, y, COLOR_SANTA_BOOT);
    }
    for (int16_t y = footY - 6; y <= footY - 3; ++y) {
      px(cx - d * 2, y, COLOR_SANTA_RED_SH);
      px(cx - d * 1, y, COLOR_SANTA_RED_SH);
      px(cx,         y, COLOR_SANTA_RED);
      px(cx + d * 1, y, COLOR_SANTA_RED);
      px(cx + d * 2, y, COLOR_SANTA_RED);
    }
  }

  const int16_t by = footY + bobY;

  // 2. Plump toy sack slung over Santa's back shoulder
  if (withSack) {
    for (int16_t y = by - 16; y <= by - 10; ++y) {
      px(cx - d * 4, y, (y == by - 16 || y == by - 10) ? COLOR_SACK_DARK : COLOR_SACK_MAIN);
      px(cx - d * 3, y, COLOR_SACK_MAIN);
    }
    for (int16_t y = by - 15; y <= by - 11; ++y) {
      px(cx - d * 5, y, COLOR_SACK_DARK);
    }
    px(cx - d * 3, by - 17, COLOR_SANTA_BUCKLE); // Sack tie
  }

  // 3. White fur coat hem (by - 7) & lower red coat (by - 8)
  for (int16_t dx = -3; dx <= 3; ++dx) {
    px(cx + d * dx, by - 7, (dx <= -2) ? COLOR_SANTA_WHITE_SH : COLOR_SANTA_WHITE);
    px(cx + d * dx, by - 8, (dx <= -2) ? COLOR_SANTA_RED_SH : COLOR_SANTA_RED);
  }

  // 4. Black belt with bright gold buckle (by - 9)
  for (int16_t dx = -3; dx <= 3; ++dx) {
    uint16_t bCol = (dx == 1 || dx == 2) ? COLOR_SANTA_BUCKLE : COLOR_SANTA_BELT;
    px(cx + d * dx, by - 9, bCol);
  }

  // 5. Taller, plumper jolly red coat torso (by - 15 .. by - 10) with white button strip
  for (int16_t y = by - 15; y <= by - 10; ++y) {
    int16_t maxDx = (y == by - 15) ? 2 : 3;
    int16_t minDx = (y == by - 15) ? -2 : -3;
    for (int16_t dx = minDx; dx <= maxDx; ++dx) {
      uint16_t col = (dx <= -2) ? COLOR_SANTA_RED_SH : COLOR_SANTA_RED;
      if (dx == 1 && y >= by - 14 && y <= by - 11) col = COLOR_SANTA_WHITE;
      px(cx + d * dx, y, col);
    }
  }

  // Swinging, waving, or surprised window-watching arm
  if (pose == POSE_WAVE) {
    px(cx + d * 3, by - 15, COLOR_SANTA_RED);
    px(cx + d * 4, by - 16, COLOR_SANTA_WHITE);
    px(cx + d * 4, by - 17, COLOR_SANTA_RED); // Raised waving mitten!
  } else if (pose == POSE_LOOK_WINDOW) {
    px(cx + d * 3, by - 14, COLOR_SANTA_RED);
    px(cx + d * 4, by - 15, COLOR_SANTA_WHITE);
    px(cx + d * 4, by - 16, COLOR_SANTA_RED); // Raised hand gesturing toward snowman
  } else {
    int16_t armDx = (stride > 0) ? 4 : ((stride < 0) ? -3 : 3);
    px(cx + d * armDx, by - 11, COLOR_SANTA_WHITE);
    px(cx + d * armDx, by - 12, COLOR_SANTA_RED);
  }

  // 6. Big fluffy white beard & rosy Santa face (by - 19 .. by - 16)
  if (pose == POSE_LOOK_WINDOW) {
    // Head tilted upward looking up out the window at the dancing snowman
    for (int16_t dx = -1; dx <= 3; ++dx) {
      px(cx + d * dx, by - 16, (dx == -1) ? COLOR_SANTA_WHITE_SH : COLOR_SANTA_WHITE);
      px(cx + d * dx, by - 17, (dx == -1) ? COLOR_SANTA_WHITE_SH : COLOR_SANTA_WHITE);
    }
    px(cx - d * 1, by - 18, COLOR_SANTA_WHITE_SH);
    px(cx,         by - 18, COLOR_SANTA_WHITE);
    px(cx + d * 1, by - 18, COLOR_SANTA_CHEEK);
    px(cx + d * 2, by - 18, COLOR_SANTA_SKIN);
    px(cx + d * 3, by - 18, COLOR_SANTA_WHITE);

    px(cx - d * 1, by - 19, COLOR_SANTA_WHITE);
    px(cx,         by - 19, COLOR_SANTA_SKIN);
    px(cx + d * 1, by - 19, COLOR_BLACK);       // Upturned eye watching window
    px(cx + d * 2, by - 19, COLOR_SANTA_SKIN);  // Upturned nose

    // Hat tilted slightly back as Santa looks up (by - 23 .. by - 20)
    for (int16_t dx = -2; dx <= 2; ++dx) {
      px(cx + d * dx, by - 20, COLOR_SANTA_WHITE);
    }
    for (int16_t dx = -2; dx <= 1; ++dx) {
      px(cx + d * dx, by - 21, (dx == -2) ? COLOR_SANTA_RED_SH : COLOR_SANTA_RED);
    }
    px(cx - d * 2, by - 22, COLOR_SANTA_RED_SH);
    px(cx - d * 1, by - 22, COLOR_SANTA_RED);
    px(cx,         by - 22, COLOR_SANTA_RED);
    px(cx - d * 2, by - 23, COLOR_SANTA_RED);
    px(cx - d * 1, by - 23, COLOR_SANTA_RED);
    px(cx - d * 3, by - 21, COLOR_SANTA_RED_SH);
    px(cx - d * 4, by - 20, COLOR_SANTA_WHITE); // Pom-pom

    if (_santaWatchTimer < 0.75f) {
      px(cx + d * 3, by - 20, COLOR_ALERT_EXCL);
      px(cx + d * 3, by - 22, COLOR_ALERT_EXCL);
      px(cx + d * 3, by - 23, COLOR_ALERT_EXCL);
    }
    return;
  }

  for (int16_t dx = -1; dx <= 3; ++dx) {
    px(cx + d * dx, by - 16, (dx == -1) ? COLOR_SANTA_WHITE_SH : COLOR_SANTA_WHITE);
    px(cx + d * dx, by - 17, (dx == -1) ? COLOR_SANTA_WHITE_SH : COLOR_SANTA_WHITE);
  }
  px(cx - d * 1, by - 18, COLOR_SANTA_WHITE_SH);
  px(cx,         by - 18, COLOR_SANTA_WHITE);
  px(cx + d * 1, by - 18, COLOR_SANTA_CHEEK);
  px(cx + d * 2, by - 18, COLOR_SANTA_WHITE);
  px(cx + d * 3, by - 18, COLOR_SANTA_WHITE);

  px(cx - d * 1, by - 19, COLOR_SANTA_WHITE);
  px(cx,         by - 19, COLOR_SANTA_SKIN);
  px(cx + d * 1, by - 19, COLOR_BLACK);       // Bright eye
  px(cx + d * 2, by - 19, COLOR_SANTA_SKIN);  // Nose

  // 7. White fur hat trim & tall drooping red Santa hat with pom-pom (by - 23 .. by - 20)
  for (int16_t dx = -2; dx <= 2; ++dx) {
    px(cx + d * dx, by - 20, COLOR_SANTA_WHITE);
  }
  for (int16_t dx = -2; dx <= 1; ++dx) {
    px(cx + d * dx, by - 21, (dx == -2) ? COLOR_SANTA_RED_SH : COLOR_SANTA_RED);
  }
  px(cx - d * 1, by - 22, COLOR_SANTA_RED_SH);
  px(cx,         by - 22, COLOR_SANTA_RED);
  px(cx + d * 1, by - 22, COLOR_SANTA_RED);
  px(cx - d * 1, by - 23, COLOR_SANTA_RED);
  px(cx,         by - 23, COLOR_SANTA_RED);
  // Drooping hat tip & pom-pom bouncing slightly behind head
  int16_t pomY = by - 21 + ((stride != 0) ? 1 : 0);
  px(cx - d * 3, by - 21, COLOR_SANTA_RED_SH);
  px(cx - d * 4, pomY,    COLOR_SANTA_WHITE);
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

void ChristmasClockface::drawKidSprite(int16_t cx, int16_t footY, int8_t d,
                                       uint16_t pjColor, uint16_t pjShade, uint16_t hairColor,
                                       bool smaller, bool jumping, bool lookingWindow, float animPhase)
{
  auto px = [this](int16_t x, int16_t y, uint16_t col) {
    setFbPixel(x, y, col);
  };

  int16_t bodyH = smaller ? 5 : 6;
  int16_t legH  = smaller ? 3 : 4;
  int8_t stride = 0;
  int16_t by = footY;

  if (jumping) {
    // Enthusiastic parabolic jump (4-5px high!)
    float hop = fabsf(sinf(animPhase));
    by -= static_cast<int16_t>(roundf(hop * (smaller ? 4.2f : 5.0f)));
  } else if (!lookingWindow) {
    int frame = static_cast<int>(animPhase) & 3;
    if (frame == 0) stride = 1;
    else if (frame == 2) stride = -1;
    if (frame == 0 || frame == 2) by -= 1;
  }

  // 1. Cozy white pajama socks & running/jumping legs
  if (jumping && by < footY) {
    // Tucked excited legs in mid-air!
    px(cx - d * 1, by,     COLOR_SANTA_WHITE);
    px(cx + d * 1, by,     COLOR_SANTA_WHITE);
    for (int16_t i = 1; i < legH; ++i) {
      px(cx - d * 1, by - i, pjShade);
      px(cx + d * 1, by - i, pjColor);
    }
  } else if (stride != 0) {
    px(cx + d * (1 * stride), by, COLOR_SANTA_WHITE);
    px(cx - d * (1 * stride), by, COLOR_SANTA_WHITE);
    for (int16_t i = 1; i < legH; ++i) {
      px(cx + d * (1 * stride), by - i, pjColor);
      px(cx - d * (1 * stride), by - i, pjShade);
    }
  } else {
    px(cx - d * 1, by, COLOR_SANTA_WHITE);
    px(cx + d * 1, by, COLOR_SANTA_WHITE);
    for (int16_t i = 1; i < legH; ++i) {
      px(cx - d * 1, by - i, pjShade);
      px(cx + d * 1, by - i, pjColor);
    }
  }

  // 2. Cozy pajama torso
  const int16_t torsoBot = by - legH;
  const int16_t torsoTop = torsoBot - bodyH + 1;
  for (int16_t y = torsoTop; y <= torsoBot; ++y) {
    px(cx - d * 1, y, pjShade);
    px(cx,         y, pjColor);
    px(cx + d * 1, y, ((y & 1) == 0) ? COLOR_SANTA_WHITE : pjColor); // Cute PJ stripe
  }

  // 3. Arms — thrown up high when jumping or pointing excitedly at the window snowman!
  if (jumping) {
    px(cx - d * 2, torsoTop,     pjShade);
    px(cx - d * 2, torsoTop - 1, COLOR_SANTA_SKIN);
    px(cx + d * 2, torsoTop,     pjColor);
    px(cx + d * 2, torsoTop - 1, COLOR_SANTA_SKIN);
  } else if (lookingWindow) {
    px(cx + d * 2, torsoTop,     pjColor);
    px(cx + d * 3, torsoTop - 1, COLOR_SANTA_SKIN); // Pointing up at snowman!
  } else {
    int16_t armShift = (stride != 0) ? 1 : 0;
    px(cx + d * 2, torsoTop + 1 + armShift, COLOR_SANTA_SKIN);
    px(cx - d * 2, torsoTop + 1 - armShift, COLOR_SANTA_SKIN);
  }

  // 4. Head, rosy face, eyes & hair
  const int16_t headBot = torsoTop - 1;
  px(cx - d * 1, headBot,     COLOR_SANTA_SKIN);
  px(cx,         headBot,     COLOR_SANTA_CHEEK);
  px(cx + d * 1, headBot,     COLOR_SANTA_SKIN);

  px(cx - d * 1, headBot - 1, hairColor);
  px(cx,         headBot - 1, COLOR_SANTA_SKIN);
  px(cx + d * 1, headBot - 1, COLOR_BLACK); // Bright eye

  px(cx - d * 1, headBot - 2, hairColor);
  px(cx,         headBot - 2, hairColor);
  px(cx + d * 1, headBot - 2, hairColor);
  if (smaller) {
    px(cx - d * 2, headBot - 1, hairColor); // Cute ponytail/bob on younger sibling
  }

  // Brief excited "!" when spotting the snowman in the window
  if (lookingWindow && _kidsWatchTimer < 0.75f && !smaller) {
    px(cx + d * 1, headBot - 4, COLOR_ALERT_EXCL);
    px(cx + d * 1, headBot - 6, COLOR_ALERT_EXCL);
    px(cx + d * 1, headBot - 7, COLOR_ALERT_EXCL);
  }
}

void ChristmasClockface::renderKids()
{
  if (_kidsPhase == KIDS_IDLE) return;

  int16_t k1x = static_cast<int16_t>(roundf(_kidsX));
  int16_t k2x = k1x + 8;
  bool jumping = (!_kidsPausedForSnowman && _kidsPhase == KIDS_JUMP);

  int8_t dir1 = _kidsPausedForSnowman ? ((k1x < SNOWMAN_CX) ? 1 : -1) : _kidsDir;
  int8_t dir2 = _kidsPausedForSnowman ? ((k2x < SNOWMAN_CX) ? 1 : -1) : _kidsDir;

  // Draw Kid 1 (slightly taller, blue PJs) & Kid 2 (younger sibling, pink PJs, staggered jump phase)
  drawKidSprite(k1x, FLOOR_WALK_Y, dir1, COLOR_KID1_PJ, COLOR_KID1_PJ_SH, COLOR_KID1_HAIR,
                false, jumping, _kidsPausedForSnowman, _kidsAnimPhase);
  drawKidSprite(k2x, FLOOR_WALK_Y, dir2, COLOR_KID2_PJ, COLOR_KID2_PJ_SH, COLOR_KID2_HAIR,
                true, jumping, _kidsPausedForSnowman, _kidsAnimPhase + 1.4f);
}

void ChristmasClockface::drawGrinchSprite(int16_t cx, int16_t footY, int8_t d,
                                          GrinchPose pose, float walkPhase, bool carryingGift)
{
  auto px = [this](int16_t x, int16_t y, uint16_t col) {
    setFbPixel(x, y, col);
  };

  if (pose == GRINCH_POSE_GRAB) {
    // Towering lanky Grinch crouched low beside the tree snatching Santa's present (23px tall: footY - 22 .. footY)
    // Long furry green feet & deeply bent lanky knees (footY - 5 .. footY)
    px(cx - d * 2, footY,     COLOR_GRINCH_DARK);
    px(cx - d * 1, footY,     COLOR_GRINCH_DARK);
    px(cx,         footY,     COLOR_GRINCH_GREEN);
    px(cx + d * 1, footY,     COLOR_GRINCH_GREEN);
    px(cx + d * 2, footY,     COLOR_GRINCH_GREEN);
    px(cx + d * 3, footY,     COLOR_GRINCH_LIGHT);
    px(cx - d * 2, footY - 1, COLOR_GRINCH_DARK);
    px(cx - d * 1, footY - 1, COLOR_GRINCH_GREEN);
    px(cx + d * 1, footY - 1, COLOR_GRINCH_GREEN);
    px(cx + d * 2, footY - 1, COLOR_GRINCH_GREEN);
    for (int16_t y = footY - 5; y <= footY - 2; ++y) {
      px(cx - d * 2, y, COLOR_GRINCH_DARK);
      px(cx - d * 1, y, COLOR_GRINCH_GREEN);
      px(cx,         y, COLOR_GRINCH_GREEN);
      px(cx + d * 1, y, COLOR_GRINCH_GREEN);
      px(cx + d * 2, y, COLOR_GRINCH_DARK);
    }

    // Hunched pear-shaped fuzzy green potbelly & lanky back (footY - 13 .. footY - 6)
    for (int16_t y = footY - 13; y <= footY - 6; ++y) {
      px(cx - d * 3, y, COLOR_GRINCH_DARK);
      px(cx - d * 2, y, COLOR_GRINCH_DARK);
      px(cx - d * 1, y, COLOR_GRINCH_GREEN);
      px(cx,         y, COLOR_GRINCH_GREEN);
      px(cx + d * 1, y, (y >= footY - 10 && y <= footY - 8) ? COLOR_GRINCH_LIGHT : COLOR_GRINCH_GREEN);
      if (y >= footY - 12 && y <= footY - 7) px(cx + d * 2, y, COLOR_GRINCH_GREEN);
    }

    // Long sneaky green arms reaching out to snatch the gift!
    px(cx + d * 3, footY - 9, COLOR_GRINCH_GREEN);
    px(cx + d * 3, footY - 8, COLOR_GRINCH_GREEN);
    px(cx + d * 4, footY - 7, COLOR_GRINCH_LIGHT);
    px(cx + d * 4, footY - 6, COLOR_GRINCH_GREEN);
    px(cx + d * 5, footY - 5, COLOR_GRINCH_LIGHT);

    // Pear-shaped fuzzy Grinch head with glowing yellow eyes & tall spiky tuft (footY - 22 .. footY - 14)
    for (int16_t dx = -1; dx <= 3; ++dx) {
      px(cx + d * dx, footY - 14, (dx == -1) ? COLOR_GRINCH_DARK : COLOR_GRINCH_GREEN);
      px(cx + d * dx, footY - 15, (dx == -1) ? COLOR_GRINCH_DARK : ((dx == 3) ? COLOR_GRINCH_LIGHT : COLOR_GRINCH_GREEN));
    }
    px(cx,         footY - 16, COLOR_GRINCH_GREEN);
    px(cx + d * 1, footY - 16, COLOR_GRINCH_GREEN);
    px(cx + d * 2, footY - 16, COLOR_GRINCH_GREEN);
    px(cx + d * 3, footY - 16, COLOR_GRINCH_GREEN);

    px(cx,         footY - 17, COLOR_GRINCH_GREEN);
    px(cx + d * 1, footY - 17, COLOR_GRINCH_GREEN);
    px(cx + d * 2, footY - 17, COLOR_GRINCH_EYE);  // Mischievous yellow eye
    px(cx + d * 3, footY - 17, COLOR_GRINCH_GREEN);

    px(cx,         footY - 18, COLOR_GRINCH_DARK);
    px(cx + d * 1, footY - 18, COLOR_GRINCH_GREEN);
    px(cx + d * 2, footY - 18, COLOR_GRINCH_DARK); // Furrowed eyebrow
    px(cx + d * 1, footY - 19, COLOR_GRINCH_GREEN);
    px(cx + d * 2, footY - 19, COLOR_GRINCH_GREEN);
    px(cx + d * 1, footY - 20, COLOR_GRINCH_GREEN);
    px(cx + d * 1, footY - 21, COLOR_GRINCH_LIGHT); // Iconic spiky top fur tuft
    px(cx,         footY - 22, COLOR_GRINCH_LIGHT);

    if (carryingGift) {
      drawGiftBox(cx + d * 3 - ((d < 0) ? 4 : 0), footY - 5, 5, 5,
                  COLOR_GIFT_RED, COLOR_GIFT_RED_SH, COLOR_GIFT_RIBBON_G);
    }
    return;
  }

  // Towering, lanky, hunched Grinch (28px tall: y = footY - 27 .. footY)
  int8_t stride = 0;
  int16_t bobY = 0;
  if (pose == GRINCH_POSE_SNEAK) {
    int frame = static_cast<int>(walkPhase) & 3;
    if (frame == 0) stride = 1;
    else if (frame == 2) stride = -1;
    if (frame == 0 || frame == 2) bobY = -1;
  }

  // 1. Extra-tall lanky furry green legs & long tiptoeing feet (y = footY - 9 .. footY)
  if (stride != 0) {
    px(cx + d * (1 * stride), footY,     COLOR_GRINCH_GREEN);
    px(cx + d * (2 * stride), footY,     COLOR_GRINCH_GREEN);
    px(cx + d * (3 * stride), footY,     COLOR_GRINCH_LIGHT); // Long sneaky toes
    px(cx + d * (1 * stride), footY - 1, COLOR_GRINCH_GREEN);
    px(cx + d * (2 * stride), footY - 1, COLOR_GRINCH_GREEN);
    px(cx - d * (1 * stride), footY,     COLOR_GRINCH_DARK);
    px(cx - d * (2 * stride), footY,     COLOR_GRINCH_DARK);
    px(cx - d * (3 * stride), footY,     COLOR_GRINCH_DARK);
    px(cx - d * (1 * stride), footY - 1, COLOR_GRINCH_DARK);
    for (int16_t y = footY - 9; y <= footY - 2; ++y) {
      px(cx + d * (1 * stride), y, COLOR_GRINCH_GREEN);
      px(cx + d * (2 * stride), y, (y <= footY - 7) ? COLOR_GRINCH_GREEN : COLOR_GRINCH_DARK);
      px(cx - d * (1 * stride), y, COLOR_GRINCH_DARK);
    }
  } else {
    px(cx - d * 2, footY,     COLOR_GRINCH_DARK);
    px(cx - d * 1, footY,     COLOR_GRINCH_DARK);
    px(cx + d * 1, footY,     COLOR_GRINCH_GREEN);
    px(cx + d * 2, footY,     COLOR_GRINCH_GREEN);
    px(cx + d * 3, footY,     COLOR_GRINCH_LIGHT);
    px(cx - d * 1, footY - 1, COLOR_GRINCH_DARK);
    px(cx + d * 1, footY - 1, COLOR_GRINCH_GREEN);
    px(cx + d * 2, footY - 1, COLOR_GRINCH_GREEN);
    for (int16_t y = footY - 9; y <= footY - 2; ++y) {
      px(cx - d * 1, y, COLOR_GRINCH_DARK);
      px(cx,         y, COLOR_GRINCH_DARK);
      px(cx + d * 1, y, COLOR_GRINCH_GREEN);
    }
  }

  const int16_t by = footY + bobY;

  // 2. Plump pear-shaped fuzzy potbelly (by - 14 .. by - 10) & slender hunched torso (by - 19 .. by - 15)
  for (int16_t y = by - 14; y <= by - 10; ++y) {
    int16_t lo = (y == by - 10 || y == by - 14) ? -2 : -3;
    int16_t hi = (y == by - 10 || y == by - 14) ? 2 : 3;
    for (int16_t dx = lo; dx <= hi; ++dx) {
      uint16_t col = (dx <= -1) ? COLOR_GRINCH_DARK : ((dx >= 2) ? COLOR_GRINCH_LIGHT : COLOR_GRINCH_GREEN);
      px(cx + d * dx, y, col);
    }
  }
  for (int16_t y = by - 19; y <= by - 15; ++y) {
    px(cx - d * 2, y, COLOR_GRINCH_DARK);
    px(cx - d * 1, y, COLOR_GRINCH_DARK);
    px(cx,         y, COLOR_GRINCH_GREEN);
    px(cx + d * 1, y, COLOR_GRINCH_GREEN);
    if (y >= by - 17) px(cx + d * 2, y, COLOR_GRINCH_LIGHT);
  }
  // Slender hunched green neck (by - 20)
  px(cx,         by - 20, COLOR_GRINCH_DARK);
  px(cx + d * 1, by - 20, COLOR_GRINCH_GREEN);

  // 3. Long sneaky arms — either creeping or visibly clutching Santa's stolen 5x5 present!
  if (carryingGift) {
    px(cx + d * 2, by - 16, COLOR_GRINCH_GREEN);
    px(cx + d * 2, by - 15, COLOR_GRINCH_GREEN);
    px(cx + d * 3, by - 15, COLOR_GRINCH_LIGHT);
    int16_t gx = (d > 0) ? (cx + 2) : (cx - 6);
    drawGiftBox(gx, by - 17, 5, 5, COLOR_GIFT_RED, COLOR_GIFT_RED_SH, COLOR_GIFT_RIBBON_G);
  } else if (pose == GRINCH_POSE_LOOK_WINDOW) {
    px(cx + d * 2, by - 17, COLOR_GRINCH_GREEN);
    px(cx + d * 3, by - 18, COLOR_GRINCH_GREEN);
    px(cx + d * 4, by - 19, COLOR_GRINCH_LIGHT);
  } else {
    // Classic sneaky Grinch hands held out in front
    int16_t armShift = (stride > 0) ? 1 : 0;
    px(cx + d * 2, by - 16,            COLOR_GRINCH_GREEN);
    px(cx + d * 3, by - 16 - armShift, COLOR_GRINCH_GREEN);
    px(cx + d * 4, by - 15 - armShift, COLOR_GRINCH_LIGHT);
  }

  // 4. Iconic pear-shaped fuzzy green head, glowing yellow eyes & spiky top fur tuft (by - 27 .. by - 21)
  for (int16_t dx = -1; dx <= 3; ++dx) {
    px(cx + d * dx, by - 21, (dx == -1) ? COLOR_GRINCH_DARK : ((dx == 3) ? COLOR_GRINCH_LIGHT : COLOR_GRINCH_GREEN));
    px(cx + d * dx, by - 22, (dx == -1) ? COLOR_GRINCH_DARK : COLOR_GRINCH_GREEN);
  }

  if (pose == GRINCH_POSE_LOOK_WINDOW) {
    // Head tilted up staring directly at the dancing snowman in the window
    px(cx - d * 1, by - 23, COLOR_GRINCH_DARK);
    px(cx,         by - 23, COLOR_GRINCH_GREEN);
    px(cx + d * 1, by - 23, COLOR_GRINCH_EYE);   // Bright yellow eye looking at window
    px(cx + d * 2, by - 23, COLOR_GRINCH_GREEN);
    px(cx - d * 1, by - 24, COLOR_GRINCH_DARK);
    px(cx,         by - 24, COLOR_GRINCH_GREEN);
    px(cx + d * 1, by - 24, COLOR_GRINCH_GREEN);
    px(cx + d * 2, by - 24, COLOR_GRINCH_LIGHT);
    px(cx - d * 1, by - 25, COLOR_GRINCH_GREEN);
    px(cx,         by - 25, COLOR_GRINCH_GREEN);
    px(cx - d * 1, by - 26, COLOR_GRINCH_LIGHT); // Tall spiky tuft
    px(cx - d * 2, by - 27, COLOR_GRINCH_LIGHT);
    if (_grinchWatchTimer < 0.75f) {
      px(cx + d * 3, by - 24, COLOR_ALERT_EXCL);
      px(cx + d * 3, by - 26, COLOR_ALERT_EXCL);
      px(cx + d * 3, by - 27, COLOR_ALERT_EXCL);
    }
    return;
  }

  px(cx - d * 1, by - 23, COLOR_GRINCH_DARK);
  px(cx,         by - 23, COLOR_GRINCH_GREEN);
  px(cx + d * 1, by - 23, COLOR_GRINCH_EYE);   // Glowing yellow Grinch eye!
  px(cx + d * 2, by - 23, COLOR_GRINCH_GREEN);
  px(cx,         by - 24, COLOR_GRINCH_GREEN);
  px(cx + d * 1, by - 24, COLOR_GRINCH_DARK);  // Furrowed mischievous eyebrow
  px(cx + d * 2, by - 24, COLOR_GRINCH_GREEN);
  px(cx,         by - 25, COLOR_GRINCH_GREEN);
  px(cx + d * 1, by - 25, COLOR_GRINCH_GREEN);
  px(cx,         by - 26, COLOR_GRINCH_LIGHT); // Iconic tall top fur tuft
  px(cx - d * 1, by - 27, COLOR_GRINCH_LIGHT);
}

void ChristmasClockface::renderGrinch()
{
  if (_grinchPhase == GRINCH_IDLE) return;

  int16_t gx = static_cast<int16_t>(roundf(_grinchX));
  int16_t gy = FLOOR_WALK_Y;

  GrinchPose pose = GRINCH_POSE_STAND;
  int8_t renderDir = _grinchDir;

  if (_grinchPausedForSnowman) {
    pose = GRINCH_POSE_LOOK_WINDOW;
    renderDir = (gx < SNOWMAN_CX) ? 1 : -1;
  } else if (_grinchPhase == GRINCH_SNEAK_IN || _grinchPhase == GRINCH_SNEAK_OUT) {
    pose = GRINCH_POSE_SNEAK;
  } else if (_grinchPhase == GRINCH_GRAB_GIFT) {
    pose = GRINCH_POSE_GRAB;
  } else {
    pose = GRINCH_POSE_STAND;
  }

  drawGrinchSprite(gx, gy, renderDir, pose, _grinchWalkPhase, _grinchHasGift);
}

void ChristmasClockface::renderCat()
{
  if (_catPhase == CAT_IDLE) return;

  int16_t cx = static_cast<int16_t>(roundf(_catX));
  int16_t fy = FLOOR_WALK_Y;
  int8_t d = _catPausedForSnowman ? ((cx < SNOWMAN_CX) ? 1 : -1) : _catDir;

  auto px = [this](int16_t x, int16_t y, uint16_t col) {
    setFbPixel(x, y, col);
  };

  // Curled-up cozy nap on the rug in front of the fire!
  if (!_catPausedForSnowman && _catPhase == CAT_NAP) {
    for (int16_t dx = -3; dx <= 3; ++dx) {
      px(cx + d * dx, fy,     COLOR_CAT_BLACK);
      px(cx + d * dx, fy - 1, (dx == -1 || dx == 0) ? COLOR_CAT_SHEEN : COLOR_CAT_BLACK);
    }
    for (int16_t dx = -2; dx <= 2; ++dx) {
      px(cx + d * dx, fy - 2, (dx == 0) ? COLOR_CAT_SHEEN : COLOR_CAT_BLACK);
    }
    // Curled head & folded ears resting on paws
    px(cx + d * 2, fy - 3, COLOR_CAT_BLACK);
    px(cx + d * 3, fy - 3, COLOR_CAT_BLACK);
    px(cx + d * 2, fy - 4, COLOR_CAT_SHEEN); // Ear tip
    px(cx + d * 1, fy - 1, COLOR_CAT_COLLAR);
    px(cx + d * 2, fy - 1, COLOR_CAT_BELL);
    // Tiny sleepy blink/closed eyes & lazy floating "z" sparkle
    if (sinf(_animTime * 1.8f) > 0.75f) {
      px(cx + d * 3, fy - 2, COLOR_CAT_EYE); // Occasional sleepy peek
    }
    int16_t zy = fy - 5 - (static_cast<int>(_animTime * 2.5f) % 3);
    blendFbPixel(cx + d * 3, zy, COLOR_SNOW_DIM, 160);
    return;
  }

  // Big arched-back cat stretch!
  if (!_catPausedForSnowman && _catPhase == CAT_STRETCH) {
    px(cx + d * 3, fy,     COLOR_CAT_BLACK); // Front paws stretched forward
    px(cx + d * 4, fy,     COLOR_CAT_SHEEN);
    px(cx - d * 3, fy,     COLOR_CAT_BLACK); // Hind paws planted
    px(cx - d * 3, fy - 1, COLOR_CAT_BLACK);
    px(cx - d * 3, fy - 2, COLOR_CAT_BLACK);
    // Arched back rising high
    px(cx - d * 2, fy - 3, COLOR_CAT_BLACK);
    px(cx - d * 1, fy - 4, COLOR_CAT_SHEEN);
    px(cx,         fy - 4, COLOR_CAT_SHEEN);
    px(cx + d * 1, fy - 3, COLOR_CAT_BLACK);
    px(cx + d * 2, fy - 2, COLOR_CAT_COLLAR);
    px(cx + d * 2, fy - 1, COLOR_CAT_BLACK);
    // Tail straight up!
    px(cx - d * 3, fy - 4, COLOR_CAT_BLACK);
    px(cx - d * 4, fy - 5, COLOR_CAT_SHEEN);
    px(cx - d * 4, fy - 6, COLOR_CAT_SHEEN);
    // Low stretched head with bright green eye
    px(cx + d * 3, fy - 2, COLOR_CAT_BLACK);
    px(cx + d * 4, fy - 2, COLOR_CAT_EYE);
    px(cx + d * 3, fy - 3, COLOR_CAT_SHEEN);
    return;
  }

  // Batting playfully at the Christmas tree ornament or staring up at the Snowman!
  bool batting = (!_catPausedForSnowman && _catPhase == CAT_BAT_ORNAMENT);
  if (batting || _catPausedForSnowman) {
    // Seated Maple cat
    px(cx - d * 2, fy,     COLOR_CAT_BLACK);
    px(cx - d * 1, fy,     COLOR_CAT_BLACK);
    px(cx,         fy,     COLOR_CAT_BLACK);
    px(cx + d * 1, fy,     COLOR_CAT_BLACK);
    for (int16_t y = fy - 3; y <= fy - 1; ++y) {
      px(cx - d * 2, y, (y == fy - 3) ? COLOR_CAT_SHEEN : COLOR_CAT_BLACK);
      px(cx - d * 1, y, COLOR_CAT_BLACK);
      px(cx,         y, COLOR_CAT_BLACK);
      px(cx + d * 1, y, COLOR_CAT_BLACK);
    }
    // Red collar & golden bell
    px(cx,         fy - 4, COLOR_CAT_COLLAR);
    px(cx + d * 1, fy - 4, COLOR_CAT_BELL);
    // Curled tail behind
    px(cx - d * 3, fy,     COLOR_CAT_BLACK);
    px(cx - d * 4, fy - 1, COLOR_CAT_SHEEN);
    // Head, pointed ears & iconic bright green Maple eyes!
    for (int16_t dx = -1; dx <= 2; ++dx) {
      px(cx + d * dx, fy - 5, COLOR_CAT_BLACK);
      px(cx + d * dx, fy - 6, COLOR_CAT_BLACK);
    }
    px(cx,         fy - 6, COLOR_CAT_EYE);
    px(cx + d * 2, fy - 6, COLOR_CAT_EYE);
    px(cx - d * 1, fy - 7, COLOR_CAT_SHEEN); // Triangular ears
    px(cx + d * 1, fy - 7, COLOR_CAT_SHEEN);

    // Playful batting paw reaching up toward low tree ornament!
    if (batting && (static_cast<int>(_catAnimPhase) & 1) == 0) {
      px(cx + d * 2, fy - 3, COLOR_CAT_BLACK);
      px(cx + d * 3, fy - 4, COLOR_CAT_SHEEN);
      px(cx + d * 4, fy - 5, COLOR_CAT_SHEEN);
    }
    return;
  }

  // Walking Maple cat with alternating paws and gracefully curved tail!
  bool step = (static_cast<int>(_catAnimPhase) & 1) != 0;
  px(cx - d * (step ? 3 : 2), fy, COLOR_CAT_BLACK);
  px(cx - d * (step ? 1 : 2), fy - 1, COLOR_CAT_BLACK);
  px(cx + d * (step ? 2 : 1), fy, COLOR_CAT_BLACK);
  px(cx + d * (step ? 1 : 2), fy - 1, COLOR_CAT_BLACK);

  // Sleek black torso with subtle silver back sheen
  for (int16_t dx = -3; dx <= 2; ++dx) {
    px(cx + d * dx, fy - 2, COLOR_CAT_BLACK);
    px(cx + d * dx, fy - 3, (dx >= -2 && dx <= 0) ? COLOR_CAT_SHEEN : COLOR_CAT_BLACK);
  }
  // Red collar & golden bell
  px(cx + d * 2, fy - 3, COLOR_CAT_COLLAR);
  px(cx + d * 2, fy - 2, COLOR_CAT_BELL);
  // Arched swishing tail
  int16_t tailTip = step ? 1 : 0;
  px(cx - d * 4, fy - 3, COLOR_CAT_BLACK);
  px(cx - d * 5, fy - 4, COLOR_CAT_BLACK);
  px(cx - d * 5, fy - 5 - tailTip, COLOR_CAT_SHEEN);
  // Head, ears & bright emerald-green eyes
  for (int16_t dx = 1; dx <= 4; ++dx) {
    px(cx + d * dx, fy - 4, COLOR_CAT_BLACK);
    px(cx + d * dx, fy - 5, COLOR_CAT_BLACK);
  }
  px(cx + d * 3, fy - 5, COLOR_CAT_EYE);
  px(cx + d * 2, fy - 6, COLOR_CAT_SHEEN); // Ears
  px(cx + d * 4, fy - 6, COLOR_CAT_SHEEN);
}

void ChristmasClockface::renderGingerbread()
{
  if (_gingerPhase == GINGER_IDLE) return;

  int16_t cx = static_cast<int16_t>(roundf(_gingerX));
  int16_t fy = FLOOR_WALK_Y;
  int8_t d = _gingerPausedForSnowman ? ((cx < SNOWMAN_CX) ? 1 : -1) : _gingerDir;

  int16_t hop = 0;
  int8_t stride = 0;
  bool dancing = (!_gingerPausedForSnowman && _gingerPhase == GINGER_SPIN_DANCE);
  if (dancing) {
    hop = static_cast<int16_t>(roundf(fabsf(sinf(_gingerAnimPhase)) * 3.5f));
  } else if (!_gingerPausedForSnowman) {
    int f = static_cast<int>(_gingerAnimPhase) & 3;
    if (f == 0) stride = 1;
    else if (f == 2) stride = -1;
    if (f == 0 || f == 2) hop = 1;
  }
  const int16_t by = fy - hop;

  auto px = [this](int16_t x, int16_t y, uint16_t col) {
    setFbPixel(x, y, col);
  };

  // 1. Gingerbread legs with white icing ankle cuffs (by - 2 .. by)
  px(cx - d * (1 + stride), by,     COLOR_GINGER_EDGE);
  px(cx + d * (1 + stride), by,     COLOR_GINGER_BODY);
  px(cx - d * 1,            by - 1, COLOR_GINGER_ICING); // Icing cuff
  px(cx + d * 1,            by - 1, COLOR_GINGER_ICING);
  px(cx - d * 1,            by - 2, COLOR_GINGER_BODY);
  px(cx + d * 1,            by - 2, COLOR_GINGER_BODY);

  // 2. Gingerbread torso with red & green gumdrop buttons (by - 6 .. by - 3)
  for (int16_t y = by - 6; y <= by - 3; ++y) {
    px(cx - 1, y, COLOR_GINGER_EDGE);
    px(cx,     y, COLOR_GINGER_BODY);
    px(cx + 1, y, COLOR_GINGER_BODY);
  }
  px(cx, by - 4, COLOR_BERRY_RED);       // Red gumdrop button
  px(cx, by - 5, COLOR_STOCKING_GREEN);  // Green gumdrop button

  // 3. Outstretched gingerbread arms with white icing wrist cuffs!
  int16_t armY = dancing ? (by - 7) : (by - 5);
  px(cx - 2, by - 5, COLOR_GINGER_BODY);
  px(cx - 3, armY,   COLOR_GINGER_ICING);
  px(cx + 2, by - 5, COLOR_GINGER_BODY);
  px(cx + 3, armY,   COLOR_GINGER_ICING);

  // 4. Round gingerbread head with white icing smile & dark eyes (by - 10 .. by - 7)
  for (int16_t dx = -1; dx <= 1; ++dx) {
    px(cx + dx, by - 7,  (dx == 0) ? COLOR_GINGER_ICING : COLOR_GINGER_BODY); // Smile
    px(cx + dx, by - 8,  COLOR_GINGER_BODY);
    px(cx + dx, by - 9,  COLOR_GINGER_BODY);
    px(cx + dx, by - 10, (dx == 0) ? COLOR_GINGER_ICING : COLOR_GINGER_EDGE); // Icing hair squiggle
  }
  px(cx - 2, by - 8, COLOR_GINGER_EDGE);
  px(cx + 2, by - 8, COLOR_GINGER_BODY);
  px(cx - 2, by - 9, COLOR_GINGER_EDGE);
  px(cx + 2, by - 9, COLOR_GINGER_BODY);
  px(cx - 1, by - 9, COLOR_BLACK); // Eyes
  px(cx + 1, by - 9, COLOR_BLACK);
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

  // Handle minute-based normal triggers (:15 Kids, :45 Elf on the Shelf mischief)
  if (_lastMinute == -1) {
    _lastMinute = snap.minute;
  } else if (snap.minute != _lastMinute) {
    _lastMinute = snap.minute;
    if (!_demoMode) {
      if (snap.minute == 15) {
        if (!isFloorBusy()) startKids();
        else _kidsPending = true;
      } else if (snap.minute == 45) {
        if (!isFloorBusy()) startElfMischief();
        else _elfMischiefPending = true;
      }
    }
  }

  updateSnowAndStars(dt);
  if (_demoMode) updateDemo(dt);
  updateSnowman(dt);
  updateCarolers(dt);
  updateAurora(dt);
  updateSantaSequence(dt, snap.hour);
  updateRudolph(dt);
  updateKids(dt);
  updateGrinch(dt);
  FireplaceGeom fp = computeFireplaceGeom();
  updateElf(dt, fp);
  updateCat(dt);
  updateGingerbread(dt);
  updateParticles(dt, fp);

  renderRoom(fp);
  renderWindow();
  renderFireplace(fp);
  renderFire(fp);
  renderTreeAndPresents();
  renderElf(fp);
  renderSanta(fp);
  renderKids();
  renderGrinch();
  renderCat();
  renderGingerbread();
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
