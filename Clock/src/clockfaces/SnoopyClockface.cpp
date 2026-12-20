#include "SnoopyClockface.h"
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

inline float clamp01(float t)
{
  if (t <= 0.0f) return 0.0f;
  if (t >= 1.0f) return 1.0f;
  return t;
}

inline float smoothstep01(float t)
{
  t = clamp01(t);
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

// ---------------------------------------------------------------------------
// Scene layout
// ---------------------------------------------------------------------------
const int16_t GROUND_Y       = 52;  // feet line for kids / standing dog
const int16_t GRASS_TOP_Y    = 47;
const int16_t HOUSE_CX       = 32;
const int16_t HOUSE_WALL_L   = 24;
const int16_t HOUSE_WALL_R   = 40;
const int16_t HOUSE_WALL_T   = 44;
const int16_t ROOF_RIDGE_Y   = 31;  // flat ridge row (top outline)
const int16_t ROOF_EAVE_Y    = 43;  // bottom eave outline row
const int16_t DOG_ROOF_Y     = 30;  // bottom row of the beagle while on the roof
const int16_t KID_HALF_W     = 4;   // kids are 9 px wide
const int16_t KID_STOP_LEFT  = 10;
const int16_t KID_STOP_RIGHT = 54;
const float   KID_SPEED      = 11.0f;
const float   DOG_WALK_SPEED = 13.0f;

// Shared football gag geometry & timing (used by both update and render)
const float   FB_LUCY_OFFSET_X      = 21.0f;
const float   FB_BALL_OFFSET_X      = 5.0f;
const float   FB_RUNUP_DELAY_S      = 0.75f;
const float   FB_AIR_DUR_S          = 0.62f;
const float   FB_LUCY_LEAVE_DELAY_S = 0.55f;

// Time-of-day sky modes
const uint8_t SKY_MIDDAY  = 0;  // 10am - 4pm
const uint8_t SKY_SUNRISE = 1;  // 7am - 10am
const uint8_t SKY_NIGHT   = 2;  // 8pm - 7am: pitch black
const uint8_t SKY_LOWSUN  = 3;  // 4pm - 6pm
const uint8_t SKY_SUNSET  = 4;  // 6pm - 8pm

// Bottom clock bar (same position & style as Christmas / Aquarium)
const uint16_t COLOR_TIME_BG    = 0x0000;
const uint16_t COLOR_TIME_FG    = 0xFFFF;
const int16_t TIME_PILL_TOP_Y   = 55;
const int16_t DATE_RIGHT_EDGE_X = 61;

// Palette
const uint16_t COLOR_BLACK      = 0x0000;
const uint16_t COLOR_WHITE      = 0xFFFF;
const uint16_t COLOR_SUN        = rgb565(255, 222, 70);
const uint16_t COLOR_SUN_GLOW   = rgb565(255, 245, 170);
const uint16_t COLOR_MOON       = rgb565(240, 238, 210);
const uint16_t COLOR_MOON_BRIGHT = rgb565(255, 250, 228);
const uint16_t COLOR_MOON_CRATER = rgb565(202, 198, 170);
const uint16_t COLOR_MOON_DARK   = rgb565(18, 20, 34);
const uint16_t COLOR_MOON_GLOW   = rgb565(120, 130, 170);
const uint16_t COLOR_STAR       = rgb565(235, 240, 255);
const uint16_t COLOR_CLOUD      = rgb565(250, 252, 255);
const uint16_t COLOR_CLOUD_SH   = rgb565(205, 220, 238);
const uint16_t COLOR_GRASS_TOP  = rgb565(84, 160, 58);
const uint16_t COLOR_GRASS_BOT  = rgb565(42, 108, 32);
const uint16_t COLOR_GRASS_DK   = rgb565(36, 96, 28);
const uint16_t COLOR_GRASS_LT   = rgb565(140, 210, 90);
const uint16_t COLOR_HOUSE       = rgb565(208, 52, 22);
const uint16_t COLOR_HOUSE_ROOF  = rgb565(224, 62, 26);
const uint16_t COLOR_HOUSE_HI    = rgb565(236, 76, 34);
const uint16_t COLOR_HOUSE_SEAM  = rgb565(126, 28, 12);
const uint16_t COLOR_HOUSE_SH    = rgb565(104, 22, 10);
const uint16_t COLOR_HOUSE_LINE  = rgb565(44, 14, 8);
const uint16_t COLOR_HOUSE_FLOOR = rgb565(64, 24, 14);
const uint16_t COLOR_FIREFLY    = rgb565(210, 255, 90);
const uint16_t COLOR_HEART      = rgb565(255, 70, 110);
const uint16_t COLOR_Z          = rgb565(220, 230, 255);
const uint16_t COLOR_BANG       = rgb565(255, 230, 60);
const uint16_t COLOR_DOTS       = rgb565(255, 255, 255);
const uint16_t COLOR_DUST       = rgb565(186, 152, 106);
const uint16_t COLOR_POW        = rgb565(255, 255, 255);
const uint16_t COLOR_MUD        = rgb565(118, 82, 46);
const uint16_t COLOR_BLANKET    = rgb565(96, 186, 248);
const uint16_t COLOR_BLANKET_LT = rgb565(168, 226, 255);
const uint16_t COLOR_BLANKET_DK = rgb565(48, 122, 198);
const uint16_t COLOR_SKATE      = rgb565(250, 250, 250);
const uint16_t COLOR_BLADE      = rgb565(160, 170, 185);
const uint16_t COLOR_BALL       = rgb565(168, 90, 38);
const uint16_t COLOR_BALL_DK    = rgb565(104, 52, 18);
const uint16_t COLOR_PIANO      = rgb565(28, 24, 30);
const uint16_t COLOR_SQUIRREL   = rgb565(148, 86, 44);
const uint16_t COLOR_SQ_TAIL    = rgb565(196, 122, 60);
const uint16_t COLOR_SQ_BELLY   = rgb565(226, 190, 146);
const uint16_t COLOR_CAT        = rgb565(142, 102, 70);
const uint16_t COLOR_CAT_DK     = rgb565(72, 48, 34);
const uint16_t COLOR_CAT_TAIL   = rgb565(166, 122, 84);
const uint16_t COLOR_CAT_LT     = rgb565(198, 164, 126);
const uint16_t COLOR_CAT_EYE    = rgb565(250, 234, 46);
const uint16_t COLOR_CAT_NOSE   = rgb565(224, 118, 124);
const uint16_t COLOR_PUMPKIN    = rgb565(240, 120, 20);
const uint16_t COLOR_PUMPKIN_DK = rgb565(190, 80, 10);
const uint16_t COLOR_STEM       = rgb565(60, 130, 40);
const uint16_t COLOR_CARVE      = rgb565(60, 20, 0);
const uint16_t COLOR_CANDLE     = rgb565(255, 220, 80);
const uint16_t COLOR_WIRE       = rgb565(20, 70, 30);
const uint16_t COLOR_BRASS      = rgb565(205, 150, 60);
const uint16_t COLOR_BRASS_HI   = rgb565(245, 205, 110);
const uint16_t COLOR_BRASS_DK   = rgb565(140, 90, 30);
const uint16_t COLOR_GLASS      = rgb565(150, 205, 225);
const uint16_t COLOR_HAT        = rgb565(130, 76, 34);
const uint16_t COLOR_HAT_DK     = rgb565(70, 36, 14);
const uint16_t COLOR_RACE_RED   = rgb565(220, 30, 30);
const uint16_t COLOR_VISOR      = rgb565(30, 30, 44);
const uint16_t COLOR_PIANO_LT   = rgb565(82, 74, 92);
const uint16_t COLOR_PIANO_HI   = rgb565(130, 122, 140);
const uint16_t COLOR_KEYS       = rgb565(250, 250, 244);
const uint16_t COLOR_BIRD       = rgb565(252, 224, 36);
const uint16_t COLOR_BIRD_DK    = rgb565(214, 168, 18);
const uint16_t COLOR_SMOKE      = rgb565(90, 90, 96);
const uint16_t COLOR_FLAK       = rgb565(30, 28, 30);
const uint16_t COLOR_FLASH      = rgb565(255, 180, 40);
const uint16_t COLOR_SCARF      = rgb565(230, 40, 40);
const uint16_t COLOR_PLANE_BODY = rgb565(184, 18, 22);
const uint16_t COLOR_PLANE_WING = rgb565(228, 30, 30);
const uint16_t COLOR_PLANE_DK   = rgb565(24, 20, 22);
const uint16_t COLOR_PROP       = rgb565(215, 215, 220);
const uint16_t COLOR_BLEAH      = rgb565(140, 245, 90);
const uint16_t COLOR_SLOBBER    = rgb565(165, 230, 255);
const uint16_t COLOR_FIELD_A    = rgb565(90, 160, 60);
const uint16_t COLOR_FIELD_B    = rgb565(150, 170, 70);
const uint16_t COLOR_FIELD_C    = rgb565(60, 120, 50);
const uint16_t COLOR_FIELD_D    = rgb565(180, 150, 90);
const uint16_t COLOR_HAZE       = rgb565(180, 210, 240);
const uint16_t COLOR_BUBBLE     = rgb565(250, 250, 250);
const uint16_t COLOR_BUBBLE_SKY = rgb565(150, 200, 250);

// Joe Cool & Schoolhouse palette
const uint16_t COLOR_JOE_RED_DK   = rgb565(168, 22, 22);
const uint16_t COLOR_JOE_SHADE_HI = rgb565(64, 86, 118);
const uint16_t COLOR_BRICK        = rgb565(158, 56, 44);
const uint16_t COLOR_BRICK_DK     = rgb565(112, 38, 30);
const uint16_t COLOR_SCHOOL_ROOF  = rgb565(58, 62, 76);
const uint16_t COLOR_SCHOOL_ROOF2 = rgb565(42, 46, 58);
const uint16_t COLOR_STONE_TRIM   = rgb565(204, 196, 178);
const uint16_t COLOR_STONE_DK     = rgb565(138, 132, 118);
const uint16_t COLOR_SIDEWALK     = rgb565(156, 152, 144);
const uint16_t COLOR_SIDEWALK_DK  = rgb565(114, 110, 104);
const uint16_t COLOR_FENCE        = rgb565(216, 212, 202);
const uint16_t COLOR_FENCE_SH     = rgb565(154, 150, 142);
const uint16_t COLOR_TRUNK        = rgb565(98, 64, 38);
const uint16_t COLOR_LEAF         = rgb565(56, 128, 48);
const uint16_t COLOR_LEAF_HI      = rgb565(92, 168, 68);
const uint16_t COLOR_SCHOOL_WIN   = rgb565(134, 186, 222);
const uint16_t COLOR_SCHOOL_WIN2  = rgb565(94, 142, 184);
const uint16_t COLOR_DOOR         = rgb565(126, 74, 38);
const uint16_t COLOR_DOOR_DK      = rgb565(74, 42, 20);
const uint16_t COLOR_HALL_WALL    = rgb565(36, 40, 50);
const uint16_t COLOR_HALL_WALL_LO = rgb565(48, 52, 64);
const uint16_t COLOR_HALL_TRIM    = rgb565(26, 30, 38);
const uint16_t COLOR_LOCKER       = rgb565(46, 76, 98);
const uint16_t COLOR_LOCKER_HI    = rgb565(70, 108, 134);
const uint16_t COLOR_LOCKER_DK    = rgb565(28, 48, 64);
const uint16_t COLOR_LOCKER_IN    = rgb565(16, 20, 28);
const uint16_t COLOR_FLOOR_A      = rgb565(58, 54, 48);
const uint16_t COLOR_FLOOR_B      = rgb565(44, 40, 36);

// Vintage typewriter & manuscript palette
const uint16_t COLOR_TW_BODY      = rgb565(46, 52, 62);
const uint16_t COLOR_TW_DARK      = rgb565(22, 24, 30);
const uint16_t COLOR_TW_METAL     = rgb565(174, 184, 198);
const uint16_t COLOR_TW_KEYS      = rgb565(224, 224, 218);
const uint16_t COLOR_INK          = rgb565(72, 76, 88);

// Mealtime dog bowl & food palette
const uint16_t COLOR_BOWL         = rgb565(214, 42, 34);
const uint16_t COLOR_BOWL_DK      = rgb565(132, 22, 18);
const uint16_t COLOR_BOWL_RIM     = rgb565(232, 232, 236);
const uint16_t COLOR_FOOD_BRK     = rgb565(242, 198, 72);   // golden breakfast kibble/eggs
const uint16_t COLOR_FOOD_LUNCH   = rgb565(186, 126, 62);   // savory lunch kibble
const uint16_t COLOR_FOOD_DIN     = rgb565(156, 94, 46);    // hearty supper kibble
const uint16_t COLOR_FOOD_HI      = rgb565(236, 186, 114);

// School world layout (doghouse at world x=32, schoolhouse at world x=142..183)
const float   SCHOOL_CAM_MAX      = 120.0f;
const int16_t SCHOOL_WORLD_LEFT   = 142;  // screen x=22 when camX=120
const float   SCHOOL_DOOR_WORLD_X = 163.0f; // screen x=43 when camX=120
const int16_t JOE_HALL_X          = 26;   // Joe Cool leans against locker 2
const int16_t JOE_HALL_Y          = 50;

// Beagle palette (classic black-and-white)
const uint16_t DOG_WHITE  = rgb565(246, 242, 232);
const uint16_t DOG_SHADE  = rgb565(194, 188, 178);
const uint16_t DOG_LINE   = rgb565(96, 90, 84);
const uint16_t DOG_NOSE   = rgb565(18, 16, 16);
const uint16_t DOG_HELMET = rgb565(120, 72, 38);
const uint16_t DOG_GOGGLE = rgb565(170, 225, 255);

// ---------------------------------------------------------------------------
// Beagle sprites. Chars:
//   W white, G soft shade, L crease line, K black, C helmet, O goggle, R scarf
// ---------------------------------------------------------------------------
// Sleeping on his back on the roof ridge: big bulbous upturned snout with black
// nose on top, teardrop black ear hanging down over the red roof, red collar,
// round belly with arm resting along the ridge, and upright feet at the other end.
const char *const DOG_LIE_SLEEP[] = {
  "...KK.............",
  "..WWWWW...........",
  ".WWWWWWW..........",
  ".WWWWWWW..........",
  ".WWWWWWW..........",
  "..WLWWWW...WWW..GW",
  ".WWWLWWW..WWWWW.GW",
  "WWWWWWWWRWWWWWW.WL",
  "WWWWWWWWRWWGGGWWWW",
  ".WWWKWWWRWWWWWGGWW",
  "...KK.....WWWW....",
  "..KKK.............",
  "..KKK.............",
  "..KKK.............",
  "...KK.............",
  "...K..............",
};
const uint8_t DOG_LIE_SLEEP_H    = 16;
const int16_t DOG_SLEEP_OVERHANG = 6;   // ear/paw rows hanging below DOG_ROOF_Y

// Cozy pose leaning in to lay his head on Lucy's shoulder during a hug
const char *const DOG_HUG_SPRITE[] = {
  "...WWW.WWWW.",
  "..WWWWWWWWWW",
  "..WWWLWWWWKK",
  "..KKWWWWWWKK",
  ".KKKKWWWWWW.",
  ".KKKKWWWWW..",
  "..KK.WW.....",
  "....RRR.....",
  "...KWWWWW...",
  "...KWWWWWW..",
  "....WWWGW...",
  "....WWGWW...",
  "...WWWLWWW..",
  "...GGGLWWG..",
};
const uint8_t DOG_HUG_H = 14;

// Standing upright on two flat feet (authored facing right; mirrored for left):
// iconic peanut-shaped head with a subtle bridge dip above the eye and a large
// bulbous snout, bold black nose on the tip, plump rounded black ear, slim neck
// with red collar, small black spot on an all-white pot-bellied body, and flat
// forward-pointing comic feet.
const char *const DOG_HIND[] = {
  "..WWW.WWWW..",
  ".WWWWWWWWWW.",
  ".WWWWKWWWWKK",
  ".KKWWWWWWWKK",
  "KKKKWWWWWWW.",
  "KKKKWWWWWW..",
  "KKKK.WW.....",
  ".KK..RRR....",
  "....WWWW....",
  "...KWWWWW...",
  "...KWWWWWW..",
  "....WWWGWW..",
  "....WWWW....",
  "....WWGWW...",
  "...WWWLWWWW.",
  "...GGGLWWWG.",
};
// Mid-stride frame while walking or jumping upright
const char *const DOG_WALK_B[] = {
  "..WWW.WWWW..",
  ".WWWWWWWWWW.",
  ".WWWWKWWWWKK",
  ".KKWWWWWWWKK",
  "KKKKWWWWWWW.",
  "KKKKWWWWWW..",
  "KKKK.WW.....",
  ".KK..RRR....",
  "....WWWW....",
  "...KWWWWW...",
  "...KWWWWWW..",
  "....WWWGWW..",
  "....WWWW....",
  "...WW..WW...",
  "..WWWW..WWWW",
  "..GGGG..GGGW",
};
const uint8_t DOG_HIND_H = 16;

// Daydream flying ace: seated on the front of the ridge in leather helmet,
// goggles and red scarf, legs dangling over the edge
const char *const DOG_PILOT[] = {
  "..CCC.WWWW..",
  ".CCCCCCWWWW.",
  ".CCCOOWWWWKK",
  ".KKCCCWWWWKK",
  "KKKKWWWWWWW.",
  "KKKK.RRRR...",
  ".KK..WWWW...",
  "...KWWWWWWW.",
  "...KWWGW..G.",
  "....WWWWWWW.",
  "....GGGWWWW.",
  ".........WW.",
  ".........WW.",
  "........WWWW",
};
const uint8_t DOG_PILOT_H = 14;
// Rows of DOG_PILOT below his seat (legs hanging over the roof edge)
const int16_t DOG_PILOT_LEG_ROWS = 4;

// Seated upright with no flying gear (short daydreams add other hats)
const char *const DOG_SEATED[] = {
  "..WWW.WWWW..",
  ".WWWWWWWWWW.",
  ".WWWWKWWWWKK",
  ".KKWWWWWWWKK",
  "KKKKWWWWWWW.",
  "KKKKWWWWWW..",
  ".KK..RRR....",
  "...KWWWWWWW.",
  "...KWWGW..G.",
  "....WWWWWWW.",
  "....GGGWWWW.",
  ".........WW.",
  ".........WW.",
  "........WWWW",
};

// Joe Cool sprites (black sunglasses + red "JOE COOL" sweater on classic upright beagle)
const char *const DOG_JOE_STAND[] = {
  "..WWW.WWWW..",
  ".WWWWWWWWWW.",
  ".WWKKVKKWWKK",
  ".KKWKKKKWWKK",
  "KKKKWWWWWWW.",
  "KKKKWWWWWW..",
  "KKKK.WW.....",
  ".KK..RRR....",
  "...RRRRRR...",
  "...RRJRJRR..",
  "...RRRRRRRR.",
  "...rRRJJRr..",
  "....rrrr....",
  "....WWGWW...",
  "...WWWLWWWW.",
  "...GGGLWWWG.",
};
const char *const DOG_JOE_WALK_B[] = {
  "..WWW.WWWW..",
  ".WWWWWWWWWW.",
  ".WWKKVKKWWKK",
  ".KKWKKKKWWKK",
  "KKKKWWWWWWW.",
  "KKKKWWWWWW..",
  "KKKK.WW.....",
  ".KK..RRR....",
  "...RRRRRR...",
  "...RRJRJRR..",
  "...RRRRRRRR.",
  "...rRRJJRr..",
  "....rrrr....",
  "...WW..WW...",
  "..WWWW..WWWW",
  "..GGGG..GGGW",
};
const char *const DOG_JOE_LEAN[] = {
  ".WWW.WWWW...",
  "WWWWWWWWWW..",
  "WWKKVKKWWKK.",
  "KKWKKKKWWKK.",
  "KKKWWWWWWW..",
  "KKKWWWWWW...",
  "KKK.WW......",
  "KK..RRR.....",
  "..RRRRRR....",
  "..RRJRJRR...",
  "..RRRRRRRW..",
  "..rRRJJRr...",
  "...rrrr.....",
  "...WW..WW...",
  "...WWWW.WWWW",
  "...GGGG.GGGW",
};
const char *const DOG_JOE_WAVE[] = {
  "..WWW.WWWW..",
  ".WWWWWWWWWW.",
  ".WWKKVKKWWKK",
  ".KKWKKKKWWKK",
  "KKKKWWWWWWW.",
  "KKKKWWWWWW..",
  "KKKK.WW...WW",
  ".KK..RRR.RRW",
  "...RRRRRRRR.",
  "...RRJRJRR..",
  "...RRRRRRR..",
  "...rRRJJRr..",
  "....rrrr....",
  "....WWGWW...",
  "...WWWLWWWW.",
  "...GGGLWWWG.",
};
const char *const DOG_JOE_NO_SHADES[] = {
  "..WWW.WWWW..",
  ".WWWWWWWWWW.",
  ".WWWWKWWWWKK",
  ".KKWWWWWWWKK",
  "KKKKWWWWWWW.",
  "KKKKWWWWWW..",
  "KKKK.WW.....",
  ".KK..RRR....",
  "...RRRRRR...",
  "...RRJRJRR..",
  "...RRRRRRRR.",
  "...rRRJJRr..",
  "....rrrr....",
  "....WWGWW...",
  "...WWWLWWWW.",
  "...GGGLWWWG.",
};
const char *const DOG_JOE_TUCK[] = {
  "..WWW.WWWW..",
  ".WWWWWWWWWW.",
  ".WWWWKWWWWKK",
  ".KKWWWWWWWKK",
  "KKKKWWWWWWW.",
  "KKKKWWWWWW..",
  "KKKK.WW.....",
  ".KK..RRR....",
  "....WWWW....",
  "...KWWWRW...",
  "...KWRRRWW..",
  "....WWrGWW..",
  "....WWWW....",
  "....WWGWW...",
  "...WWWLWWWW.",
  "...GGGLWWWG.",
};
// Flying horizontally out the school door (authored facing right; drawn face=-1 going left)
const char *const DOG_JOE_TUMBLE[] = {
  ".........WWW..",
  ".WW.....WWWWW.",
  "GWW..RRRRKVKKK",
  "GWWWRRJRJKKWKK",
  ".WW.RRRRRWWWW.",
  "....rrrrKKK...",
  "........KKK...",
  ".........KK...",
};
const uint8_t DOG_JOE_TUMBLE_H = 8;

// 3x5 micro-sign "SCHOOL" (23x5) for the schoolhouse stone frieze
const char *const SCHOOL_SIGN[5] = {
  "###.###.#.#.###.###.#..",
  "#...#...#.#.#.#.#.#.#..",
  "###.#...###.#.#.#.#.#..",
  "..#.#...#.#.#.#.#.#.#..",
  "###.###.#.#.###.###.###",
};

// Snoopy bent eagerly over his food bowl chomping away (authored facing right; 12x16)
const char *const DOG_EAT_A[] = {
  "............",
  "............",
  "............",
  "............",
  "............",
  "....WWW.....",
  "..WWWWWWWW..",
  ".KWWWWWWWWWW",
  ".KWWWRRWWKWW",
  "..WWWRWWWWKK",
  "..WWGWWKKWKK",
  "..WWWW.KKK..",
  "..WWGW..KK..",
  "..WW.WW.....",
  ".WWWW.WWWW..",
  ".GGGG.GGGW..",
};
const char *const DOG_EAT_B[] = {
  "............",
  "............",
  "............",
  "............",
  "............",
  "............",
  "...WWW......",
  "..WWWWWWW...",
  ".KWWWWWWWWW.",
  ".KWWWRRWWKWW",
  "..WWWRWWWWWW",
  "..WWGWWKKWKK",
  "..WWWW.KKKKK",
  "..WW.WW.KK..",
  ".WWWW.WWWW..",
  ".GGGG.GGGW..",
};

// Snoopy typing furiously on his vintage typewriter atop the doghouse roof (12x16)
const char *const DOG_TYPING_A[] = {
  "...WWW.WWWW.",
  "..WWWWWWWWWW",
  "..WWWWKWWWKK",
  "..KKWWWWWWKK",
  ".KKKKWWWWWW.",
  ".KKKKWWWWW..",
  ".KKKK.WW....",
  "..KK..RRR...",
  ".....WWWWW..",
  "....KWWWWWWW",
  "....KWWWWW..",
  ".....WWWGW..",
  ".....WWWW...",
  ".....WWGWW..",
  "....WWWLWWWW",
  "....GGGLWWWG",
};
const char *const DOG_TYPING_B[] = {
  "...WWW.WWWW.",
  "..WWWWWWWWWW",
  "..WWWWKWWWKK",
  "..KKWWWWWWKK",
  ".KKKKWWWWWW.",
  ".KKKKWWWWW..",
  ".KKKK.WW....",
  "..KK..RRR...",
  ".....WWWWW..",
  "....KWWWWW..",
  "....KWWWWWWW",
  ".....WWWGW..",
  ".....WWWW...",
  ".....WWGWW..",
  "....WWWLWWWW",
  "....GGGLWWWG",
};

// Red Baron's Fokker Dr.I triplane (facing right):
// w crimson wing, D wing shade, F red fuselage, I white cross mark, X strut/cross, H pilot, P prop, O wheel
const char *const BIPLANE[] = {
  "....wwwwwww..",
  "F....X...X..P",
  "FFIFXHwwwwFFP",
  "FFFFFX...X..P",
  "....wwwwwww..",
  "......O..O...",
};
const uint8_t BIPLANE_H = 6;

// Large foreground Fokker Dr.I triplane (25x12, facing right) for close passes in front of Snoopy
const char *const BIPLANE_LARGE[] = {
  ".......wwwwwwwwwwwwww....",
  "FF......DDDDDDDDDDDD...P.",
  "FFF......X.......X.....P.",
  "FFF.....wwwwwwwwwwwww..P.",
  "FFFFIIXIIHHFDDDDDDDDFFFP.",
  "FFFFIXXXIFFFFFFFFFFFFFFPP",
  "FFFFIIXIIFFFFFFFFFFFFFFP.",
  "...FFFFFFwwwwwwwwwww...P.",
  "..........X.DDDDDDD....P.",
  "...........X.....X.......",
  "...........OO...OO.......",
  "...........OO...OO.......",
};
const uint8_t BIPLANE_LARGE_H = 12;

uint16_t dogColor(char c, bool &opaque)
{
  opaque = true;
  switch (c) {
    case 'W': return DOG_WHITE;
    case 'G': return DOG_SHADE;
    case 'L': return DOG_LINE;
    case 'K': return DOG_NOSE;
    case 'C': return DOG_HELMET;
    case 'O': return DOG_GOGGLE;
    case 'R': return COLOR_SCARF;
    case 'r': return COLOR_JOE_RED_DK;
    case 'J': return COLOR_WHITE;
    case 'V': return COLOR_JOE_SHADE_HI;
    default:  opaque = false; return 0;
  }
}

// ---------------------------------------------------------------------------
// Neighborhood kids (9 px wide, facing right).
// Chars: H hair, A accessory, S skin, K eye, M mud, C shirt, D shirt shade /
// skirt, L legs, O shoes.
// ---------------------------------------------------------------------------
// Heads (9 x 8): H hair, A accessory, S skin, e ear, K eye/glasses, M mouth,
// m mud. Facing right, with a little nose bump on the right edge.
const char *const HEAD_SHORT[] = {      // the kid who just looks (round head, forehead curl)
  "..SSSHS..",
  ".SSSHHSS.",
  "SSSSSSSS.",
  "SSSSSSKS.",
  "SeSSSSSSS",
  ".SSSSSSS.",
  ".SSSSMMS.",
  "..SSSSS..",
};
const char *const HEAD_SALLY[] = {      // Sally Brown: blond curls, flipped bangs & pink bow
  "..HHHAA..",
  ".HHHHHHHH",
  "HHHHHHSS.",
  "HHSSSSKS.",
  "HSeSSSSSS",
  "HHSSSSSS.",
  "H.SSSMMS.",
  "..SSSSS..",
};
const char *const HEAD_LINUS[] = {      // Linus Van Pelt: short hair with wispy top strands
  "..H.H.H..",
  ".HHHHHHH.",
  "HHHHSSSS.",
  "HHSSSSKS.",
  "HSeSSSSSS",
  ".SSSSSSS.",
  ".SSSSMMS.",
  "..SSSSS..",
};
const char *const HEAD_LUCY[] = {       // Lucy Van Pelt: black flipped bob hair
  "..HHHHH.H",
  ".HHHHHHHH",
  "HHHHHHSS.",
  "HHHSSSKS.",
  "HHeSSSSSS",
  "HHSSSSSS.",
  "HHHSSMMS.",
  "HH.SSSS..",
};
const char *const HEAD_LUCY_SCREAM[] = { // Lucy recoiling in horror ("BLEAH!")
  "..HHHHH.H",
  ".HHHHHHHH",
  "HHHHHHSS.",
  "HHHSSSKS.",
  "HHeSSSSSS",
  "HHSSSKKS.",
  "HHHSSKKS.",
  "HH.SSSS..",
};
const char *const HEAD_PIGPEN[] = {     // Pig-Pen: messy dusty hair & smudged cheeks
  "H.HH.HH..",
  ".HHHHHHH.",
  "HHHHSmSS.",
  "HHSmSSKS.",
  "HSeSSSSSS",
  ".SSSSmSS.",
  ".SSSSMMS.",
  "..SmSSS..",
};
const char *const HEAD_SCHROEDER[] = {  // Schroeder: swept golden blond hair
  "..HHHHH..",
  ".HHHHHHHH",
  "HHHHHHSS.",
  "HHSSSSKS.",
  "HSeSSSSSS",
  ".SSSSSSS.",
  ".SSSSMMS.",
  "..SSSSS..",
};
const char *const HEAD_PATTY[] = {      // Peppermint Patty: shaggy auburn-brown hair & freckles
  "..HHHHH..",
  ".HHHHHHH.",
  "HHHHHHSS.",
  "HHHSSSKS.",
  "HHeSSSSSS",
  "HHSSfSfS.",
  "HHHSSMMS.",
  "HH.SSSS..",
};
const char *const HEAD_MARCIE[] = {     // Marcie: neat short brunette hair & round glasses
  "..HHHHH..",                          // (black rounded frame, tinted lens with a white
  ".HHHHHHH.",                          //  glint, temple arm running back to her ear)
  "HHHHHKKS.",
  "HHHKKAWK.",
  "HHeSSKKSS",
  "HHHSSSSS.",
  "HH.SSMMS.",
  "..SSSSS..",
};

// Bodies (9 wide): C shirt, D shirt shade / belt / skirt, S hands, L legs,
// O shoes (toes point right), m mud
const char *const ZIGZAG_STAND[] = {
  "...CCC...",
  "..CCCCC..",
  ".CCKCKCC.",
  ".CKCKCKC.",
  ".SCCCCCS.",
  "..DDDDD..",
  "..DDDDD..",
  "..LL.LL..",
  "..CC.CC..",
  "..OOO.OOO",
};
const char *const ZIGZAG_WALK[] = {
  "...CCC...",
  "..CCCCC..",
  ".CCKCKCC.",
  ".CKCKCKC.",
  ".SCCCCCS.",
  "..DDDDD..",
  "..DDDDD..",
  ".LL...LL.",
  ".CC...CC.",
  "OOO...OOO",
};
const char *const ZIGZAG_KICK[] = {     // Charlie Brown leaning back, swinging foot up to kick
  "..CCC....",
  ".CCCCC...",
  "CCKCKCC..",
  "CKCKCKC..",
  "SCCCCCC..",
  ".DDDDD...",
  ".DDDDDLL.",
  ".LL....CC",
  ".CC...OOO",
  "OOO......",
};
// Charlie Brown horizontal poses (facing right = feet toward +face, head at -face)
const char *const CHARLIE_FLIP[] = {    // 15x7 mid-air flip with feet flying skyward
  "...........CCOO",
  "..SSSS....LL.OO",
  ".SSSHKS..DDD...",
  "SSSSSSS.CKCD...",
  "HHeSSSSCKCKC...",
  ".SSSSSMCCCCC...",
  "..SSSS..CCC....",
};
const char *const CHARLIE_BACK[] = {    // 16x7 flat on his back staring skyward
  "...S.........OO.",
  "..SSSSM.....CCOO",
  ".SSSSKSS...LL...",
  "SSSSSSSSC.KDDD..",
  "HHeSSSSSSCKCCDD.",
  ".SSSSSS.CCKCCCC.",
  "..SSSS..CCCCCCC.",
};
const uint8_t CHARLIE_HORIZ_H = 7;
const char *const STRIPED_STAND[] = {
  "...CCC...",
  "..KKKKK..",
  ".CCCCCCC.",
  ".KKKKKKK.",
  ".SCCCCCS.",
  "..DDDDD..",
  "..LL.LL..",
  "..LL.LL..",
  "..LL.LL..",
  "..OOO.OOO",
};
const char *const STRIPED_WALK[] = {
  "...CCC...",
  "..KKKKK..",
  ".CCCCCCC.",
  ".KKKKKKK.",
  ".SCCCCCS.",
  "..DDDDD..",
  "..LL.LL..",
  ".LL...LL.",
  ".LL...LL.",
  "OOO...OOO",
};
const char *const LINUS_STAND[] = {     // Linus: red-and-black striped shirt, black shorts, white socks
  "...CCC...",
  "..KKKKK..",
  ".CCCCCCC.",
  ".KKKKKKK.",
  ".SCCCCCS.",
  "..DDDDD..",
  "..DDDDD..",
  "..LL.LL..",
  "..WW.WW..",
  "..OOO.OOO",
};
const char *const LINUS_WALK[] = {
  "...CCC...",
  "..KKKKK..",
  ".CCCCCCC.",
  ".KKKKKKK.",
  ".SCCCCCS.",
  "..DDDDD..",
  "..DDDDD..",
  ".LL...LL.",
  ".WW...WW.",
  "OOO...OOO",
};
const char *const PIGPEN_STAND[] = {    // Pig-Pen: dusty shirt under smudged denim overalls
  "...CCC...",
  "..CCmCC..",
  ".DDCCCmD.",
  ".DmDDDDD.",
  ".SDDDmDS.",
  "..DDmDD..",
  "..DD.Dm..",
  "..mD.DD..",
  "..DD.DD..",
  "..OOO.OOO",
};
const char *const PIGPEN_WALK[] = {
  "...CCC...",
  "..CCmCC..",
  ".DDCCCmD.",
  ".DmDDDDD.",
  ".SDDDmDS.",
  "..DDmDD..",
  "..DD.Dm..",
  ".mD...DD.",
  ".DD...DD.",
  "OOO...OOO",
};
const char *const SALLY_STAND[] = {     // Sally Brown's shorter pink dress + white socks
  "..CCCCC..",
  ".CCCCCCC.",
  ".SCCCCCS.",
  "..DDDDD..",
  ".DDDDDDD.",
  "..L...L..",
  "..W...W..",
  "..OO.OO..",
};
const char *const SALLY_WALK[] = {
  "..CCCCC..",
  ".CCCCCCC.",
  ".SCCCCCS.",
  "..DDDDD..",
  ".DDDDDDD.",
  ".L.....L.",
  ".W.....W.",
  "OO.....OO",
};
const char *const LUCY_DRESS_STAND[] = {
  "...CCC...",
  "..CCCCC..",
  ".CCCCCCC.",
  ".CCCCCCC.",
  ".SCCCCCS.",
  "..DDDDD..",
  ".DDDDDDD.",
  "...L.L...",
  "...W.W...",
  "...OO.OO.",
};
const char *const LUCY_DRESS_WALK[] = {
  "...CCC...",
  "..CCCCC..",
  ".CCCCCCC.",
  ".CCCCCCC.",
  ".SCCCCCS.",
  "..DDDDD..",
  ".DDDDDDD.",
  "..L...L..",
  ".W.....W.",
  "OO.....OO",
};
const char *const LUCY_KNEEL[] = {      // Lucy kneeling down for a full hug
  "...CCC...",
  "..CCCCC..",
  ".CCCCCCCS",
  ".DDDDDDDS",
  "ODDDDDDD.",
  "OODDDDD..",
};
const uint8_t LUCY_KNEEL_ROWS = 6;
const char *const MARCIE_STAND[] = {    // Marcie: red collared shirt, navy jeans, brown shoes
  "...CWC...",
  "..CCCCC..",
  ".CCCCCCC.",
  ".CCCCCCC.",
  ".SCCCCCS.",
  "..DDDDD..",
  "..LL.LL..",
  "..LL.LL..",
  "..LL.LL..",
  "..OOO.OOO",
};
const char *const MARCIE_WALK[] = {
  "...CWC...",
  "..CCCCC..",
  ".CCCCCCC.",
  ".CCCCCCC.",
  ".SCCCCCS.",
  "..DDDDD..",
  "..LL.LL..",
  ".LL...LL.",
  ".LL...LL.",
  "OOO...OOO",
};

struct KidLook {
  const char *const *head;
  const char *const *bodyStand;
  const char *const *bodyWalk;
  uint8_t bodyRows;
  uint16_t hair;
  uint16_t accessory;
  uint16_t skin;
  uint16_t shirt;
  uint16_t shirtShade;
  uint16_t legs;
  uint16_t shoes;
};

// Indexed by VisitorType
const KidLook KID_LOOKS[] = {
  // Charlie Brown: bald round head with curl, yellow zigzag shirt, black shorts, yellow socks, brown shoes
  {HEAD_SHORT, ZIGZAG_STAND, ZIGZAG_WALK, 10, rgb565(30, 24, 22), 0, rgb565(250, 200, 178),
   rgb565(245, 206, 36), rgb565(24, 24, 26), rgb565(250, 200, 178), rgb565(132, 102, 42)},
  // Sally Brown: blond curls, pink hair bow, pink dress, white socks, black shoes
  {HEAD_SALLY, SALLY_STAND, SALLY_WALK, 8, rgb565(248, 214, 72), rgb565(248, 118, 174),
   rgb565(250, 204, 178), rgb565(246, 134, 176), rgb565(216, 94, 142),
   rgb565(250, 204, 178), rgb565(28, 26, 30)},
  // Linus Van Pelt: short brown hair with wisps, red-and-black striped shirt, black shorts, white socks
  {HEAD_LINUS, LINUS_STAND, LINUS_WALK, 10, rgb565(92, 58, 32), 0, rgb565(250, 204, 178),
   rgb565(222, 42, 42), rgb565(24, 24, 28), rgb565(250, 204, 178), rgb565(96, 62, 34)},
  // Lucy Van Pelt (kiss interaction): black flipped bob, royal blue dress, white socks, black shoes
  {HEAD_LUCY, LUCY_DRESS_STAND, LUCY_DRESS_WALK, 10, rgb565(24, 22, 26), 0,
   rgb565(250, 204, 178), rgb565(56, 128, 224), rgb565(36, 92, 186),
   rgb565(250, 204, 178), rgb565(26, 24, 28)},
  // Lucy Van Pelt (hug interaction): same iconic outfit
  {HEAD_LUCY, LUCY_DRESS_STAND, LUCY_DRESS_WALK, 10, rgb565(24, 22, 26), 0,
   rgb565(250, 204, 178), rgb565(56, 128, 224), rgb565(36, 92, 186),
   rgb565(250, 204, 178), rgb565(26, 24, 28)},
  // Pig-Pen: messy dusty blond-brown hair, smudged face & dusty denim overalls
  {HEAD_PIGPEN, PIGPEN_STAND, PIGPEN_WALK, 10, rgb565(168, 134, 84), 0, rgb565(242, 198, 168),
   rgb565(204, 196, 178), rgb565(92, 122, 162), rgb565(92, 122, 162), rgb565(88, 62, 40)},
  // Peppermint Patty: shaggy auburn-brown hair, freckles, green-and-black striped shirt, dark pants
  {HEAD_PATTY, STRIPED_STAND, STRIPED_WALK, 10, rgb565(138, 76, 38), 0,
   rgb565(248, 198, 166), rgb565(46, 158, 76), rgb565(36, 44, 66), rgb565(36, 44, 66),
   rgb565(58, 38, 26)},
  // Schroeder: golden blond hair, purple-and-black striped shirt, dark navy pants, dark shoes
  {HEAD_SCHROEDER, STRIPED_STAND, STRIPED_WALK, 10, rgb565(248, 212, 74), 0, rgb565(250, 204, 178),
   rgb565(156, 74, 204), rgb565(42, 54, 96), rgb565(42, 54, 96), rgb565(36, 32, 34)},
  // VISITOR_FOOTBALL: placeholder row only (never drawn). The gag draws Charlie
  // with VISITOR_STARE and Lucy with VISITOR_LUCY_HUG; this keeps indices aligned.
  {HEAD_SHORT, ZIGZAG_STAND, ZIGZAG_WALK, 10, rgb565(30, 24, 22), 0, rgb565(250, 200, 178),
   rgb565(245, 206, 36), rgb565(24, 24, 26), rgb565(250, 200, 178), rgb565(132, 102, 42)},
  // Marcie (VISITOR_PATTY_MARCIE walks behind Peppermint Patty [VISITOR_SKATER]):
  // short brunette hair, round glasses, red collared shirt, dark navy jeans, brown shoes
  {HEAD_MARCIE, MARCIE_STAND, MARCIE_WALK, 10, rgb565(92, 50, 26), rgb565(200, 224, 248),
   rgb565(250, 204, 178), rgb565(218, 46, 46), rgb565(34, 48, 92), rgb565(34, 48, 92),
   rgb565(52, 34, 24)},
};

// Opacity-only test for the contrast-halo passes (called ~5x per pixel), so
// they skip kidColorFor's per-call blend565 color math. Keep in sync with it.
inline bool kidOpaque(char ch)
{
  switch (ch) {
    case 'H': case 'A': case 'S': case 'e': case 'f': case 'K': case 'M':
    case 'm': case 'C': case 'D': case 'L': case 'W': case 'O':
      return true;
    default:
      return false;
  }
}

bool kidColorFor(const KidLook &look, bool smile, char ch, uint16_t &out)
{
  switch (ch) {
    case 'H': out = look.hair; return true;
    case 'A': out = look.accessory; return true;
    case 'S': out = look.skin; return true;
    case 'e': out = blend565(look.skin, COLOR_BLACK, 40); return true;
    case 'f': out = blend565(look.skin, rgb565(155, 86, 48), 115); return true;
    case 'K': out = COLOR_BLACK; return true;
    case 'M': out = smile ? rgb565(220, 68, 86) : blend565(look.skin, rgb565(200, 60, 60), 120); return true;
    case 'm': out = COLOR_MUD; return true;
    case 'C': out = look.shirt; return true;
    case 'D': out = look.shirtShade; return true;
    case 'L': out = look.legs; return true;
    case 'W': out = COLOR_WHITE; return true;
    case 'O': out = look.shoes; return true;
    default: return false;
  }
}

// ---------------------------------------------------------------------------
// Small glyphs
// ---------------------------------------------------------------------------
const char *const GLYPH_Z_SMALL[] = {"###", ".#.", "###"};
const char *const GLYPH_Z_BIG[]   = {"####", "..#.", ".#..", "####"};
const char *const GLYPH_HEART[]   = {".#.#.", "#####", ".###.", "..#.."};
const char *const GLYPH_BANG[]    = {"#", "#", "#", ".", "#"};
const char *const GLYPH_DOTS[]    = {"#.#.#"};
const char *const GLYPH_STINK[]   = {"#.", ".#", "#."};
const char *const GLYPH_POW[]     = {"#.#", ".#.", "#.#"};
const char *const GLYPH_NOTE[]    = {".##", ".#.", "##."};
const char *const GLYPH_SPARK[]   = {".#.", "###", ".#."};
const char *const GLYPH_PUFF[]    = {".##.", "####", ".##."};
const char *const GLYPH_BLEAH[]   = {
  "##..#...###..#..#.#",
  "#.#.#...#...#.#.#.#",
  "##..#...##..###.###",
  "#.#.#...#...#.#.#.#",
  "##..###.###.#.#.#.#",
};

// Bushier two-tone squirrel (8x5, facing right): T tail, B body, L cream belly, K eye/nose
const char *const SQUIRREL_A[]     = {".TT..B..", "TT..BBK.", "TT.BBBBK", ".TBBLLB.", "...B..B."};
const char *const SQUIRREL_B[]     = {".TT..B..", "TT..BBK.", "TT.BBBBK", ".TBBLLB.", "....BB.."};
const char *const SQUIRREL_FLICK[] = {"TTT..B..", "TT..BBK.", ".T.BBBBK", ".TBBLLB.", "...B..B."};
// Scruffy Peanuts "Cat Next Door" (9x6, facing right):
// C tawny fur, D dark scruffy stripes/tufts, T tail, L muzzle/belly/paws, E yellow eye, P pink nose
const char *const CAT_WALK_A[] = {
  "D....D.D.",
  "TD...CDCD",
  ".TCCCECEP",
  ".DCDCLCC.",
  "..C.L.C..",
  "..L...L..",
};
const char *const CAT_WALK_B[] = {
  "D....D.D.",
  "TD...CDCD",
  ".TCCCECEP",
  ".DCDCLCC.",
  "...C.L.C.",
  "...L...L.",
};
const char *const CAT_SIT[] = {
  ".....D.D.",
  ".....CDCD",
  "....CECEP",
  "...DCDCC.",
  ".TDCCLC..",
  "TT.C..L..",
};
const char *const CAT_PUFF[] = {
  "DD.DDD.D.",
  "TTDCCCECD",
  ".TC..CCEP",
  "..C.LL.C.",
  "..C....C.",
  "..L....L.",
};
// Jack-o'-lantern (9 x 7): curled stem + leaf, rib shading, triangle eyes,
// nose and a toothy grin. g stem, l leaf, O pumpkin, D rib shade, F carved face
const char *const PUMPKIN[] = {
  "....gl...",
  ".ODOOODO.",
  "ODFOOOFDO",
  "OFFODOFFO",
  "OOOOOOOOO",
  "OFFFFFFFO",
  ".OFOFOFO.",
};
const int16_t PUMPKIN_W = 9;
const int16_t PUMPKIN_H = 7;

// Holiday lights along the trapezoid roof: left slope (top down), eave, right slope
const int8_t LIGHT_X[] = {23, 22, 21, 20, 19, 20, 24, 28, 32, 36, 40, 44, 45, 44, 43, 42, 41};
const int8_t LIGHT_Y[] = {32, 35, 38, 40, 42, 44, 44, 44, 44, 44, 44, 44, 42, 40, 38, 35, 32};
const uint8_t LIGHT_COUNT = sizeof(LIGHT_X);

}  // namespace

// ===========================================================================

SnoopyClockface::SnoopyClockface(Adafruit_GFX *display)
  : _display(display)
{
}

SnoopyClockface::~SnoopyClockface()
{
  delete[] _fb;
  _fb = nullptr;
  delete[] _prevFb;
  _prevFb = nullptr;
}

void SnoopyClockface::setup(CWDateTime *dateTime)
{
  _dateTime = dateTime;
  randomSeed(esp_random());

  if (!_fb) {
    _fb = new (std::nothrow) uint16_t[MATRIX_SIZE * MATRIX_SIZE];
  }
  if (!_prevFb) {
    _prevFb = new (std::nothrow) uint16_t[MATRIX_SIZE * MATRIX_SIZE];
  }
  if (!_fb || !_prevFb) {
    delete[] _fb;
    _fb = nullptr;
    delete[] _prevFb;
    _prevFb = nullptr;
  } else {
    memset(_fb, 0, MATRIX_SIZE * MATRIX_SIZE * sizeof(uint16_t));
    memset(_prevFb, 0, MATRIX_SIZE * MATRIX_SIZE * sizeof(uint16_t));
  }

  _lastFrameMillis = 0;
  _hasLastFrame = false;
  _animTime = 0.0f;
  _forceFullFlush = true;
  _nightDim = false;
  _moonPhase = 0.5f;
  _moonIllum = 1.0f;
  _lastMoonKey = -1;
  _southernHemisphere = WifiConfig::isSouthernHemisphereTimeZone();
  memset(_moonLitAlpha, 0, sizeof(_moonLitAlpha));

  _dogMode = DOG_SLEEP;
  _dogAfterJump = DOG_AWAKE;
  _dogLandFace = 1;
  _dogTimer = 0.0f;
  _dogFace = 1;
  _dogX = static_cast<float>(HOUSE_CX);
  _dogY = static_cast<float>(DOG_ROOF_Y);
  _dogHop = 0.0f;
  _dogWalkPhase = 0.0f;
  _wagPhase = 0.0f;
  _zTimer = 0.6f;
  _sleepDelay = -1.0f;

  _visitorPhase = V_IDLE;
  _visitorTimer = 0.0f;
  _visitCooldown = randFloat(FIRST_VISIT_MIN_S, FIRST_VISIT_MAX_S);
  _dogWoken = false;
  _dogJumped = false;
  _dotsShown = false;
  _shakeTimer = 0.0f;
  _kidHop = 0.0f;
  _kidArmForward = false;
  _kidRunAway = false;
  _kidScream = false;
  _kidSmile = false;
  _kidKneel = false;
  _kidPatHead = false;
  _lucyStage = 0;
  _pianoStage = 0;
  _pianoX = static_cast<float>(HOUSE_CX);
  _fbStage = 0;
  _fbLucyX = 0.0f;
  _fbLucyWalkPhase = 0.0f;
  _fbLucyFace = -1;
  _fbLucyDone = false;
  _pmMarcieX = 0.0f;
  _pmMarcieWalkPhase = 0.0f;
  _lastVisitorType = 255;

  _hasCompanion = false;
  _critter = CRITTER_NONE;
  _lastCritter = CRITTER_NONE;
  _critterCooldown = randFloat(FIRST_CRITTER_MIN_S, FIRST_CRITTER_MAX_S);
  _decorKind = 0;
  _decorAllowed = false;
  _decorStage = 0;
  _decorShown = 0;
  _decorDogOut = false;
  _decorDoneKey = -1;
  _pumpkinX = HOUSE_CX + 15.0f;
  _writerStage = 0;
  _writerReader = 0;
  _writerLastReader = 255;
  _writerTimer = 0.0f;
  _writerCooldown = randFloat(FIRST_WRITER_MIN_S, FIRST_WRITER_MAX_S);
  _writerFxTimer = 0.0f;
  _writerTypeAmt = 0.0f;
  _writerPaperAmt = 0.0f;
  _writerTyping = false;
  _writerPaperInMachine = false;
  _writerPageFlying = false;
  _writerKidVisible = false;
  _writerKidHasPage = false;
  _writerKidX = 70.0f;
  _writerKidFace = -1;
  _writerKidWalkPhase = 0.0f;
  _writerKidHop = 0.0f;
  _writerBirdVisible = false;
  _writerSub = 0;
  _shortFxTimer = 0.0f;

  _demo.reset(WifiConfig::loadDemoSnoopy());
  _demoTimer = 0.0f;
  _demoRunning = false;
  _demoHold = 0.0f;
  _demoDecorKind = 0;
  _demoSkyHour = 11.0f;
  _shortLen = _demo.enabled ? SHORT_DREAM_DEMO_S : SHORT_DREAM_S;
  _skateAwayS = _demo.enabled ? 8.0f : 40.0f;
  _schoolHallLen = _demo.enabled ? SCHOOL_HALL_DEMO_S : SCHOOL_HALL_S;
  _schoolPrevElapsed = -1.0f;
  _mealType = MEAL_BREAKFAST;
  _mealPrevElapsed = -1.0f;
  _hallSpawnTimer = 0.0f;
  _hallLastKid = 255;
  _joeFace = 1;
  _joeAction = 0;
  _joeActionTimer = 0.0f;
  _joeCooldown = 0.0f;
  for (uint8_t i = 0; i < HALL_KID_COUNT; ++i) {
    _hallKids[i].active = false;
  }
  for (uint8_t i = 0; i < HALL_LOCKER_COUNT; ++i) {
    _lockers[i].openAmt = 0.0f;
    _lockers[i].bookColA = COLOR_SCARF;
    _lockers[i].bookColB = COLOR_BLANKET;
  }

  _scene = SCENE_YARD;
  _lastSecond = -1;
  _secAnchorMillis = 0;
  _fieldScroll = 0.0f;
  _cloudSpeed = 0.9f;
  _airFxTimer = 0.0f;
  _chirpTimer = 0.0f;
  _airEndElapsed = 3600.0f;
  _wakeBangShown = false;
  _suitUpShown = false;

  for (uint8_t i = 0; i < PARTICLE_COUNT; ++i) {
    _particles[i].type = P_NONE;
  }

  initScene();

  if (_display) {
    _display->fillRect(0, 0, MATRIX_SIZE, MATRIX_SIZE, COLOR_BLACK);
  }
  update();
}

void SnoopyClockface::teardown()
{
  delete[] _fb;
  _fb = nullptr;
  delete[] _prevFb;
  _prevFb = nullptr;
  if (_display) {
    _display->fillRect(0, 0, MATRIX_SIZE, MATRIX_SIZE, COLOR_BLACK);
  }
}

inline void SnoopyClockface::setFbPixel(int16_t x, int16_t y, uint16_t color)
{
  if (x >= 0 && x < MATRIX_SIZE && y >= 0 && y < MATRIX_SIZE) {
    _fb[y * MATRIX_SIZE + x] = _nightDim ? blend565(color, COLOR_BLACK, 225) : color;
  }
}

inline void SnoopyClockface::blendFbPixel(int16_t x, int16_t y, uint16_t color, uint8_t alpha)
{
  if (x >= 0 && x < MATRIX_SIZE && y >= 0 && y < MATRIX_SIZE) {
    int idx = y * MATRIX_SIZE + x;
    uint16_t src = _nightDim ? blend565(color, COLOR_BLACK, 225) : color;
    _fb[idx] = blend565(_fb[idx], src, alpha);
  }
}

void SnoopyClockface::initScene()
{
  _clouds[0] = {4.0f, 6, 11};
  _clouds[1] = {30.0f, 13, 8};
  _clouds[2] = {50.0f, 3, 9};

  // Stars stay in open sky clear of the doghouse, the sleeping beagle and the
  // moon, and above standing-dog head height: he walks out to the sides behind
  // the doghouse while decorating at night, and that layer is drawn before the stars
  for (uint8_t i = 0; i < STAR_COUNT; ++i) {
    int16_t x, y;
    do {
      x = static_cast<int16_t>(random(0, MATRIX_SIZE));
      y = static_cast<int16_t>(random(0, GROUND_Y - DOG_HIND_H));
    } while ((x >= HOUSE_CX - 17 && x <= HOUSE_CX + 17 && y >= 16) ||
             (x >= 46 && y <= 15));
    _stars[i].x = x;
    _stars[i].y = y;
    _stars[i].phase = randFloat(0.0f, 2.0f * PI_F);
  }

  for (uint8_t i = 0; i < FIREFLY_COUNT; ++i) {
    _fireflies[i].x = randFloat(2.0f, 62.0f);
    _fireflies[i].y = randFloat(30.0f, 52.0f);
    _fireflies[i].phase = randFloat(0.0f, 2.0f * PI_F);
    _fireflies[i].speed = randFloat(0.6f, 1.2f);
  }

  for (uint8_t i = 0; i < TUFT_COUNT; ++i) {
    int16_t x;
    do {
      x = static_cast<int16_t>(random(0, MATRIX_SIZE));
    } while (x >= HOUSE_WALL_L - 1 && x <= HOUSE_WALL_R + 1);
    _tufts[i].x = x;
    _tufts[i].y = static_cast<int16_t>(random(GRASS_TOP_Y + 1, MATRIX_SIZE));
    long r = random(0, 10);
    _tufts[i].kind = (r < 4) ? 0 : (r < 7) ? 1 : static_cast<uint8_t>(2 + random(0, 3));
  }
}

// ---------------------------------------------------------------------------
// Update helpers
// ---------------------------------------------------------------------------
void SnoopyClockface::updateSky(int hour24, int minute)
{
  _skyHour = hour24 + minute / 60.0f;
  if (hour24 >= 7 && hour24 <= 9) {
    _skyMode = SKY_SUNRISE;
  } else if (hour24 >= 10 && hour24 <= 15) {
    _skyMode = SKY_MIDDAY;
  } else if (hour24 >= 16 && hour24 <= 17) {
    _skyMode = SKY_LOWSUN;
  } else if (hour24 >= 18 && hour24 <= 19) {
    _skyMode = SKY_SUNSET;
  } else {
    _skyMode = SKY_NIGHT;   // 8pm through 6:59am
  }
}

void SnoopyClockface::updateAmbient(float dt)
{
  const float cloudSpeed = _cloudSpeed;
  for (uint8_t i = 0; i < CLOUD_COUNT; ++i) {
    _clouds[i].x += cloudSpeed * dt * (0.7f + 0.15f * i);
    if (_clouds[i].x > MATRIX_SIZE + 2) {
      _clouds[i].x = -static_cast<float>(_clouds[i].w) - 4.0f;
      _clouds[i].y = static_cast<int16_t>(random(1, 16));
    }
  }

  // 200*PI is a common period for 0.7x, 1.1x, and 2.3x firefly trig cycles.
  const float maxFireflyPhase = 200.0f * PI_F;
  for (uint8_t i = 0; i < FIREFLY_COUNT; ++i) {
    Firefly &f = _fireflies[i];
    f.phase += dt * f.speed;
    if (f.phase >= maxFireflyPhase) f.phase -= maxFireflyPhase;
    f.x += sinf(f.phase * 0.7f + i) * 3.0f * dt;
    f.y += cosf(f.phase * 1.1f + i * 2.0f) * 2.0f * dt;
    if (f.x < 1.0f) f.x = 1.0f;
    if (f.x > 62.0f) f.x = 62.0f;
    if (f.y < 26.0f) f.y = 26.0f;
    if (f.y > 53.0f) f.y = 53.0f;
  }

  if (_shakeTimer > 0.0f) {
    _shakeTimer -= dt;
  }
}

void SnoopyClockface::spawnParticle(ParticleType type, float x, float y, float vx, float vy,
                                    float life, uint16_t color)
{
  for (uint8_t i = 0; i < PARTICLE_COUNT; ++i) {
    if (_particles[i].type == P_NONE) {
      _particles[i] = {type, x, y, vx, vy, life, life, color};
      return;
    }
  }
}

void SnoopyClockface::updateParticles(float dt)
{
  for (uint8_t i = 0; i < PARTICLE_COUNT; ++i) {
    Particle &p = _particles[i];
    if (p.type == P_NONE) continue;
    p.life -= dt;
    if (p.life <= 0.0f) {
      p.type = P_NONE;
      continue;
    }
    p.x += p.vx * dt;
    p.y += p.vy * dt;
    if (p.type == P_Z || p.type == P_STINK || p.type == P_NOTE) {
      p.x += sinf((p.maxLife - p.life) * 4.0f + i) * 2.5f * dt;
    } else if (p.type == P_PAPER) {
      if (p.y < GROUND_Y) {
        p.vy += 18.0f * dt;
        if (p.vy > 14.0f) p.vy = 14.0f;
        p.x += sinf((p.maxLife - p.life) * 7.0f + i * 1.9f) * 6.5f * dt;
      }
      if (p.y >= GROUND_Y) {
        p.y = static_cast<float>(GROUND_Y);
        p.vx *= 0.7f;
        p.vy = 0.0f;
      }
    }
  }
}

float SnoopyClockface::dogHeadX() const
{
  if (_dogMode == DOG_SLEEP) return _dogX - 5.0f;
  return _dogX + _dogFace * 1.0f;
}

float SnoopyClockface::dogHeadY() const
{
  if (_dogMode == DOG_SLEEP) return _dogY - 10.0f;
  return _dogY - 13.0f - _dogHop;
}

bool SnoopyClockface::dogOnRoof() const
{
  return _dogMode == DOG_SLEEP || _dogMode == DOG_AWAKE || _dogMode == DOG_TYPING;
}

void SnoopyClockface::wakeDog(int8_t face)
{
  if (_dogMode == DOG_SLEEP) {
    _dogMode = DOG_AWAKE;
    _dogTimer = 0.0f;
  }
  // Hop up and turn to face whoever came calling
  _dogFace = face;
  _sleepDelay = -1.0f;
  spawnParticle(P_BANG, dogHeadX(), dogHeadY() - 6.0f, 0.0f, -2.0f, 1.2f, COLOR_BANG);
}

void SnoopyClockface::jumpDog(float toX, float toY, int8_t face, DogMode after, int8_t landFace)
{
  _dogMode = DOG_JUMP;
  _dogTimer = 0.0f;
  _dogFace = face;
  _dogLandFace = (landFace != 0) ? landFace : face;
  _dogJumpFromX = _dogX;
  _dogJumpFromY = _dogY;
  _dogJumpToX = toX;
  _dogJumpToY = toY;
  _dogAfterJump = after;
}

void SnoopyClockface::startVisit(int forcedType, int companionMode)
{
  // The skater only comes by while there's ice (Dec 1 - Mar 10)
  uint8_t type;
  if (forcedType >= 0 && forcedType < VISITOR_TYPE_COUNT) {
    type = static_cast<uint8_t>(forcedType);
  } else {
    do {
      type = static_cast<uint8_t>(random(0, VISITOR_TYPE_COUNT));
    } while (type == _lastVisitorType || (type == VISITOR_SKATER && !_skatingSeason));
  }
  _lastVisitorType = type;
  _visitorType = static_cast<VisitorType>(type);

  // Some kids come over together (Charlie Brown + Sally, or Linus + Lucy)
  _hasCompanion = false;
  if (companionMode == 1 || (companionMode < 0 && random(0, 100) < 40)) {
    if (_visitorType == VISITOR_TEDDY)    { _hasCompanion = true; _companionType = VISITOR_LUCY_HUG; }
    if (_visitorType == VISITOR_STARE)    { _hasCompanion = true; _companionType = VISITOR_SALLY; }
    if (_visitorType == VISITOR_SALLY)  { _hasCompanion = true; _companionType = VISITOR_STARE; }
  }

  _kidSide = (random(0, 2) == 0) ? -1 : 1;
  _kidFace = static_cast<int8_t>(-_kidSide);
  _kidX = (_kidSide < 0) ? -6.0f : static_cast<float>(MATRIX_SIZE + 5);
  if (_visitorType == VISITOR_PIANO) {
    // Walks behind the doghouse to fetch the piano parked back there
    _kidStopX = static_cast<float>(HOUSE_CX + _kidSide * 4);
    _pianoStage = 0;
    _pianoX = static_cast<float>(HOUSE_CX);
  } else if (_visitorType == VISITOR_SALLY) {
    // Sally walks right up to the doghouse wall to bang on it
    _kidStopX = static_cast<float>((_kidSide < 0) ? HOUSE_WALL_L - 6 : HOUSE_WALL_R + 6);
  } else if (_visitorType == VISITOR_FOOTBALL) {
    // Lucy & Charlie enter together; Lucy walks across with the football
    // while Charlie stops at his run-up mark on the near side
    _fbStage = 0;
    _fbLucyX = (_kidSide < 0) ? -4.0f : static_cast<float>(MATRIX_SIZE + 4);
    _kidX = _fbLucyX + _kidSide * 12.0f;
    _fbLucyFace = _kidFace;
    _fbLucyWalkPhase = 0.0f;
    _fbLucyDone = false;
    _kidStopX = static_cast<float>(HOUSE_CX + _kidSide * 22);
  } else if (_visitorType == VISITOR_PATTY_MARCIE) {
    // Peppermint Patty leads from _kidSide with Marcie trailing close behind
    _kidX = (_kidSide < 0) ? -6.0f : static_cast<float>(MATRIX_SIZE + 6);
    _pmMarcieX = _kidX + _kidSide * 14.0f;
    _pmMarcieWalkPhase = 0.8f;
  } else {
    _kidStopX = static_cast<float>((_kidSide < 0) ? KID_STOP_LEFT : KID_STOP_RIGHT);
    // Leave room on the outside for a companion
    if (_hasCompanion) _kidStopX -= _kidSide * 5.0f;
  }
  _kidWalkPhase = 0.0f;
  _visitorPhase = V_ENTER;
  _visitorTimer = 0.0f;
  _dogWoken = false;
  _dogJumped = false;
  _dotsShown = false;
  _fxTimer = 0.0f;
  _kidHop = 0.0f;
  _kidArmForward = false;
  _kidRunAway = false;
  _kidScream = false;
  _kidSmile = (_visitorType == VISITOR_LUCY_HUG);
  _kidKneel = false;
  _kidPatHead = false;
  _lucyStage = 0;
}

void SnoopyClockface::updateVisitor(float dt, bool daytime)
{
  if (_visitorPhase == V_IDLE) {
    // Kids only come over in the daytime; the countdown pauses at night.
    if (!_demo.enabled && daytime && _dogMode == DOG_SLEEP && _critter == CRITTER_NONE &&
        _decorStage == 0 && _writerStage == 0) {
      _visitCooldown -= dt;
      if (_visitCooldown <= 0.0f) {
        startVisit();
      }
    }
    return;
  }

  _visitorTimer += dt;
  _kidArmForward = false;
  _kidHop = 0.0f;

  if (_visitorType == VISITOR_PIANO) {
    updatePianoVisitor(dt);
    return;
  }
  if (_visitorType == VISITOR_FOOTBALL) {
    updateFootballVisitor(dt);
    return;
  }
  if (_visitorType == VISITOR_PATTY_MARCIE) {
    updatePattyMarcieVisitor(dt);
    return;
  }

  // Pig-Pen trails a swirling dusty brown/tan cloud wherever he goes
  if (_visitorType == VISITOR_STINKY) {
    _fxTimer -= dt;
    if (_fxTimer <= 0.0f) {
      _fxTimer = 0.24f;
      float drift = (_visitorPhase == V_CALL || _visitorPhase == V_PLAY) ? _kidFace * 5.0f : 0.0f;
      bool puff = (random(0, 2) == 0);
      spawnParticle(puff ? P_SMOKE : P_STINK,
                    _kidX + randFloat(-5.0f, 5.0f), GROUND_Y - randFloat(4.0f, 19.0f),
                    drift + randFloat(-1.5f, 1.5f), -3.5f, 2.0f,
                    puff ? COLOR_DUST : COLOR_MUD);
    }
  }

  switch (_visitorPhase) {
    case V_ENTER: {
      _kidWalkPhase += dt * 6.0f;
      float dir = (_kidStopX > _kidX) ? 1.0f : -1.0f;
      _kidX += dir * KID_SPEED * dt;
      if ((dir > 0.0f && _kidX >= _kidStopX) || (dir < 0.0f && _kidX <= _kidStopX)) {
        _kidX = _kidStopX;
        _visitorPhase = V_CALL;
        _visitorTimer = 0.0f;
        _fxTimer = 0.0f;
      }
      break;
    }

    case V_CALL: {
      // Getting his attention
      float wakeAt = 1.4f;
      float playAt = 2.2f;
      switch (_visitorType) {
        case VISITOR_STARE:
        case VISITOR_TEDDY:
          // Just stands there looking up until he notices
          wakeAt = 3.0f;
          playAt = 3.4f;
          break;
        case VISITOR_SALLY: {
          wakeAt = 1.9f;
          playAt = 2.6f;
          _fxTimer -= dt;
          if (_fxTimer <= 0.0f && _visitorTimer < wakeAt + 0.2f) {
            _fxTimer = 0.42f;
            _shakeTimer = 0.14f;
            float wallX = (_kidSide < 0) ? HOUSE_WALL_L - 1.0f : HOUSE_WALL_R + 1.0f;
            spawnParticle(P_POW, wallX, GROUND_Y - 4.0f, 0.0f, -1.0f, 0.3f, COLOR_POW);
          }
          _kidArmForward = (_fxTimer > 0.28f) && _visitorTimer < wakeAt + 0.2f;
          break;
        }
        case VISITOR_LUCY_KISS:
        case VISITOR_LUCY_HUG:
          wakeAt = 1.2f;
          playAt = 2.0f;
          break;
        case VISITOR_STINKY:
          // The smell drifts up to the roof before he wakes
          wakeAt = 2.8f;
          playAt = 3.3f;
          break;
        default:
          break;
      }

      if (!_dogWoken && _visitorTimer > wakeAt) {
        _dogWoken = true;
        wakeDog(_kidSide);
        if (_visitorType == VISITOR_STINKY) {
          _dogFace = static_cast<int8_t>(-_kidSide); // turns his nose away
        } else if (_visitorType == VISITOR_LUCY_KISS) {
          // Smitten with Lucy!
          spawnParticle(P_HEART, dogHeadX(), dogHeadY() - 5.0f, 0.0f, -5.0f, 1.5f, COLOR_HEART);
        }
      }
      if (_visitorTimer > playAt) {
        _visitorPhase = V_PLAY;
        _visitorTimer = 0.0f;
        _fxTimer = 0.0f;
        _lucyStage = 0;
        if (_visitorType == VISITOR_LUCY_KISS) {
          // Hops down onto the grass to sneak up for a slobbery kiss
          jumpDog(_kidX + _kidFace * 13.0f, static_cast<float>(GROUND_Y),
                  static_cast<int8_t>(_kidSide), DOG_STAND);
          _dogJumped = true;
        } else if (_visitorType == VISITOR_LUCY_HUG) {
          // Hops down right beside smiling Lucy for a head pat and hug
          jumpDog(_kidX + _kidFace * 9.0f, static_cast<float>(GROUND_Y),
                  static_cast<int8_t>(_kidSide), DOG_STAND);
          _dogJumped = true;
        } else if (_visitorType == VISITOR_SKATER) {
          jumpDog(_kidX + _kidFace * 13.0f, static_cast<float>(GROUND_Y),
                  static_cast<int8_t>(_kidSide), DOG_STAND);
          _dogJumped = true;
        }
      }
      break;
    }

    case V_PLAY: {
      bool done = false;
      switch (_visitorType) {
        case VISITOR_STARE:
        case VISITOR_TEDDY:
          // They look at each other for a while... then a sigh
          if (!_dotsShown && _visitorTimer > 2.0f) {
            _dotsShown = true;
            spawnParticle(P_DOTS, _kidX - 2.0f, GROUND_Y - 21.0f, 0.0f, -1.0f, 2.0f, COLOR_DOTS);
          }
          done = _visitorTimer > 4.8f;
          break;
        case VISITOR_SALLY:
          // Sally waves happily at the startled pup
          done = _visitorTimer > 2.2f;
          break;
        case VISITOR_LUCY_KISS: {
          if (_lucyStage == 0) {
            // Once he lands on the grass, sneak right up to Lucy
            if (_dogMode == DOG_STAND) {
              _dogMode = DOG_SNEAK;
              _dogFace = static_cast<int8_t>(_kidSide);
            }
            if (_dogMode == DOG_SNEAK) {
              _dogWalkPhase += dt * 5.0f;
              float targetX = _kidX + _kidFace * 8.0f;
              float dir = (targetX > _dogX) ? 1.0f : -1.0f;
              _dogX += dir * 8.0f * dt;
              if ((dir > 0.0f && _dogX >= targetX) || (dir < 0.0f && _dogX <= targetX)) {
                _dogX = targetX;
                _dogMode = DOG_STAND;
                _lucyStage = 1;
                _visitorTimer = 0.0f;
                // Plant a big slobbery kiss right on Lucy's cheek!
                float kx = _kidX + _kidFace * 3.0f;
                float ky = GROUND_Y - 12.0f;
                spawnParticle(P_HEART, kx, ky - 3.0f, 0.0f, -5.0f, 1.4f, COLOR_HEART);
                for (uint8_t i = 0; i < 4; ++i) {
                  spawnParticle(P_SLOBBER, kx, ky,
                                _kidSide * randFloat(2.0f, 9.0f), randFloat(-9.0f, -3.0f),
                                0.65f, COLOR_SLOBBER);
                }
              }
            }
          } else if (_lucyStage == 1) {
            // Little smooch hop against her cheek
            _dogHop = sinf(clamp01(_visitorTimer / 0.55f) * PI_F) * 2.5f;
            if (_visitorTimer > 0.55f) {
              _lucyStage = 2;
              _visitorTimer = 0.0f;
              _kidScream = true;
              // Recoil backward slightly and scream "BLEAH!" about dog germs
              _kidX += _kidSide * 2.0f;
              float bx = _kidX - 9.0f;
              if (bx < 2.0f) bx = 2.0f;
              if (bx > MATRIX_SIZE - 21.0f) bx = MATRIX_SIZE - 21.0f;
              spawnParticle(P_BLEAH, bx, GROUND_Y - 26.0f, 0.0f, -2.5f, 1.8f, COLOR_BLEAH);
              spawnParticle(P_BANG, _kidX - _kidFace * 5.0f, GROUND_Y - 21.0f, 0.0f, -3.0f, 1.0f, COLOR_BANG);
              spawnParticle(P_STINK, _kidX + _kidFace * 2.0f, GROUND_Y - 16.0f,
                            _kidSide * 3.0f, -5.0f, 1.2f, COLOR_BLEAH);
            }
          } else {
            // Lucy jumps in horror screaming BLEAH; Snoopy stands there unfazed and grinning
            _kidHop = fabsf(sinf(_visitorTimer * 9.0f)) * 4.0f;
            if (_visitorTimer > 0.8f && !_dotsShown) {
              _dotsShown = true;
              spawnParticle(P_HEART, _dogX, _dogY - 17.0f, 0.0f, -4.0f, 1.5f, COLOR_HEART);
            }
            if (_visitorTimer > 1.65f) {
              _kidRunAway = true;
              done = true;
            }
          }
          break;
        }
        case VISITOR_LUCY_HUG: {
          if (_lucyStage == 0) {
            // Wait for Snoopy to land beside her, then gently pat his head
            if (_dogMode == DOG_STAND) {
              _kidPatHead = true;
              _fxTimer += dt;
              if (_fxTimer >= 0.8f && !_dotsShown) {
                _dotsShown = true;
                spawnParticle(P_HEART, _dogX, _dogY - 18.0f, 0.0f, -4.5f, 1.6f, COLOR_HEART);
              }
              if (_fxTimer > 2.2f) {
                _lucyStage = 1;
                _visitorTimer = 0.0f;
                _fxTimer = 0.0f;
                _kidPatHead = false;
                _kidKneel = true;
                _dogMode = DOG_HUG;
                _dogX = _kidX + _kidFace * 6.0f;
                _dogFace = static_cast<int8_t>(_kidSide);
              }
            }
          } else {
            // Kneeling full hug: Snoopy lays his head on her shoulder while hearts float up
            _fxTimer -= dt;
            if (_fxTimer <= 0.0f) {
              _fxTimer = 1.1f;
              spawnParticle(P_HEART, (_kidX + _dogX) * 0.5f, GROUND_Y - 18.0f,
                            randFloat(-1.0f, 1.0f), -4.5f, 1.8f, COLOR_HEART);
            }
            if (_visitorTimer > 3.8f) {
              _kidKneel = false;
              _dogMode = DOG_STAND;
              _dogX = _kidX + _kidFace * 9.0f;
              done = true;
            }
          }
          break;
        }
        case VISITOR_STINKY:
          done = _visitorTimer > 3.5f;
          break;
        case VISITOR_SKATER:
          if (_dogMode == DOG_STAND && _dogTimer > 1.2f) {
            // Off they go together to the pond
            _dogMode = DOG_WALK_OFF;
            _dogTimer = 0.0f;
            _dogFace = static_cast<int8_t>(_kidSide);
            _skateSide = _kidSide;
            done = true;
          }
          break;
        default:
          done = true;
          break;
      }
      if (done) {
        _visitorPhase = V_EXIT;
        _visitorTimer = 0.0f;
        _kidFace = _kidSide; // turn around and head home
      }
      break;
    }

    case V_EXIT: {
      float speed = _kidRunAway ? (KID_SPEED * 2.3f) : KID_SPEED;
      _kidWalkPhase += dt * (_kidRunAway ? 12.0f : 6.0f);
      if (_kidRunAway) {
        _kidHop = fabsf(sinf(_visitorTimer * 12.0f)) * 1.5f;
      }
      _kidX += _kidFace * speed * dt;
      const float exitMargin = (_visitorType == VISITOR_TEDDY) ? 14.0f : 10.0f;
      if (_kidX < -exitMargin || _kidX > MATRIX_SIZE + exitMargin) {
        _visitorPhase = V_IDLE;
        _kidRunAway = false;
        _kidScream = false;
        _kidSmile = false;
        _kidKneel = false;
        _kidPatHead = false;
        _visitCooldown = randFloat(VISIT_GAP_MIN_S, VISIT_GAP_MAX_S);
        if (_dogMode == DOG_STAND) {
          // Snoopy hops back up onto his doghouse roof after Lucy leaves
          jumpDog(static_cast<float>(HOUSE_CX), static_cast<float>(DOG_ROOF_Y),
                  static_cast<int8_t>(-_kidSide), DOG_AWAKE, _kidSide);
        } else if (_dogMode == DOG_AWAKE) {
          _sleepDelay = 3.0f;
        }
      }
      break;
    }

    default:
      break;
  }
}

void SnoopyClockface::updatePianoVisitor(float dt)
{
  const float PUSH_SPEED = KID_SPEED * 0.45f;
  const float side = static_cast<float>(_kidSide);

  switch (_visitorPhase) {
    case V_ENTER: {
      // Walk in and disappear behind the doghouse
      _kidWalkPhase += dt * 6.0f;
      _kidX -= side * KID_SPEED * dt;
      if ((side < 0.0f && _kidX >= _kidStopX) || (side > 0.0f && _kidX <= _kidStopX)) {
        _kidX = _kidStopX;
        _visitorPhase = V_CALL;
        _visitorTimer = 0.0f;
        _pianoStage = 0;
      }
      break;
    }

    case V_CALL: {
      if (_pianoStage == 0) {
        // Rummaging behind the house... then starts hauling
        if (_visitorTimer > 1.0f) {
          _pianoStage = 1;
          _visitorTimer = 0.0f;
        }
      } else if (_pianoStage == 1) {
        // Backs out, dragging the piano (too heavy to carry)
        _kidWalkPhase += dt * 3.0f;
        _kidX += side * PUSH_SPEED * dt;
        float stopX = static_cast<float>((_kidSide < 0) ? 7 : 57);
        if ((side < 0.0f && _kidX <= stopX) || (side > 0.0f && _kidX >= stopX)) {
          _kidX = stopX;
          _pianoStage = 2;
          _visitorTimer = 0.0f;
          _fxTimer = 0.0f;
        }
        float targetPianoX = _kidX - side * 10.0f;
        _pianoX = (side < 0.0f) ? fminf(static_cast<float>(HOUSE_CX), targetPianoX)
                                : fmaxf(static_cast<float>(HOUSE_CX), targetPianoX);
      } else {
        // Plays until the beagle wakes up
        _kidArmForward = fmodf(_visitorTimer, 0.3f) < 0.15f;
        _fxTimer -= dt;
        if (_fxTimer <= 0.0f) {
          _fxTimer = 0.4f;
          spawnParticle(P_NOTE, _pianoX + randFloat(-3.0f, 3.0f), GROUND_Y - 13.0f,
                        -side * randFloat(1.0f, 4.0f), -6.0f, 2.0f, COLOR_WHITE);
        }
        if (!_dogWoken && _visitorTimer > 2.2f) {
          _dogWoken = true;
          wakeDog(_kidSide);
        }
        if (_visitorTimer > 2.8f) {
          _visitorPhase = V_PLAY;
          _visitorTimer = 0.0f;
        }
      }
      break;
    }

    case V_PLAY: {
      // Keeps playing while the beagle dances on the roof
      _kidArmForward = fmodf(_visitorTimer, 0.3f) < 0.15f;
      _fxTimer -= dt;
      if (_fxTimer <= 0.0f) {
        _fxTimer = 0.35f;
        spawnParticle(P_NOTE, _pianoX + randFloat(-3.0f, 3.0f), GROUND_Y - 13.0f,
                      -side * randFloat(1.0f, 4.0f), -6.0f, 2.0f, COLOR_WHITE);
      }
      if (_visitorTimer > 7.0f) {
        _visitorPhase = V_EXIT;
        _visitorTimer = 0.0f;
        _pianoStage = 3;
      }
      break;
    }

    case V_EXIT: {
      if (_pianoStage == 3) {
        // Pushes the piano back behind the doghouse
        _kidWalkPhase += dt * 3.0f;
        _kidX -= side * PUSH_SPEED * dt;
        _pianoX = _kidX - side * 10.0f;
        if ((side < 0.0f && _pianoX >= HOUSE_CX) || (side > 0.0f && _pianoX <= HOUSE_CX)) {
          _pianoStage = 4;
          _kidFace = _kidSide; // turn and head home
        }
      } else {
        _kidWalkPhase += dt * 6.0f;
        _kidX += side * KID_SPEED * dt;
        if (_kidX < -10.0f || _kidX > MATRIX_SIZE + 10.0f) {
          _visitorPhase = V_IDLE;
          _visitCooldown = randFloat(VISIT_GAP_MIN_S, VISIT_GAP_MAX_S);
          if (_dogMode == DOG_AWAKE) {
            _sleepDelay = 3.0f;
          }
        }
      }
      break;
    }

    default:
      break;
  }
}

void SnoopyClockface::updateFootballVisitor(float dt)
{
  const float side = static_cast<float>(_kidSide);
  const float lucyStopX = static_cast<float>(HOUSE_CX) - side * FB_LUCY_OFFSET_X;
  const float ballGroundX = lucyStopX + side * FB_BALL_OFFSET_X;
  const float kickX = ballGroundX + side * 5.0f;
  const float lucyPullX = lucyStopX - side * 3.0f;
  const float fallX = static_cast<float>(HOUSE_CX) - side * 14.0f;
  const float enterSpeed = KID_SPEED * 1.25f;

  switch (_visitorPhase) {
    case V_ENTER: {
      // Lucy carries the football across the yard while Charlie takes his mark
      bool charlieMoving = (side < 0.0f) ? (_kidX < _kidStopX) : (_kidX > _kidStopX);
      if (charlieMoving) {
        _kidWalkPhase += dt * 7.0f;
        _kidX -= side * enterSpeed * dt;
        if ((side < 0.0f && _kidX >= _kidStopX) || (side > 0.0f && _kidX <= _kidStopX)) {
          _kidX = _kidStopX;
        }
      }

      bool lucyMoving = (side < 0.0f) ? (_fbLucyX < lucyStopX) : (_fbLucyX > lucyStopX);
      if (lucyMoving) {
        _fbLucyWalkPhase += dt * 7.0f;
        _fbLucyX -= side * enterSpeed * dt;
        if ((side < 0.0f && _fbLucyX >= lucyStopX) || (side > 0.0f && _fbLucyX <= lucyStopX)) {
          _fbLucyX = lucyStopX;
          _fbLucyFace = _kidSide; // kneel facing Charlie
        }
      }

      if (!_dogWoken && _visitorTimer > 1.8f) {
        _dogWoken = true;
        wakeDog(_kidSide);
      }
      if (!charlieMoving && !lucyMoving) {
        _visitorPhase = V_PLAY;
        _visitorTimer = 0.0f;
        _fbStage = 1;
        _fxTimer = 0.0f;
      }
      break;
    }

    case V_PLAY: {
      if (_fbStage == 1) {
        // Brief eye-the-ball beat, then Charlie charges in to kick
        if (_visitorTimer >= FB_RUNUP_DELAY_S) {
          _kidWalkPhase += dt * 15.0f;
          _kidX -= side * 26.0f * dt;
          if (_dogMode == DOG_AWAKE) {
            _dogFace = (_kidX > HOUSE_CX) ? 1 : -1;
          }
          if ((side < 0.0f && _kidX >= kickX) || (side > 0.0f && _kidX <= kickX)) {
            _kidX = kickX;
            _fbStage = 2;
            _visitorTimer = 0.0f;
            // Lucy yanks the football out of the way right on his swing!
            spawnParticle(P_POW, ballGroundX, GROUND_Y - 2.0f, 0.0f, -2.0f, 0.35f, COLOR_POW);
            spawnParticle(P_BANG, _kidX, GROUND_Y - 19.0f, 0.0f, -3.0f, 0.9f, COLOR_BANG);
            if (_dogMode == DOG_AWAKE) _dogTimer = 0.0f;
          }
        }
      } else if (_fbStage == 2) {
        // Short whiff follow-through before flying up; Lucy snaps back 3px
        // with the ball over the first ~0.12s instead of in a single frame
        _fbLucyX = lucyStopX + (lucyPullX - lucyStopX) * smoothstep01(clamp01(_visitorTimer / 0.12f));
        if (_visitorTimer >= 0.18f) {
          _fbLucyX = lucyPullX;
          _fbStage = 3;
          _visitorTimer = 0.0f;
        }
      } else if (_fbStage == 3) {
        // Whiff momentum sends Charlie flipping 4 dots into the air and onto his back
        float u = clamp01(_visitorTimer / FB_AIR_DUR_S);
        _kidHop = sinf(u * PI_F) * 4.0f;
        _kidX = kickX + (fallX - kickX) * u;
        if (u >= 1.0f) {
          _kidHop = 0.0f;
          _kidX = fallX;
          _fbStage = 4;
          _visitorTimer = 0.0f;
          _dotsShown = false;
          _shakeTimer = 0.08f;
          spawnParticle(P_SMOKE, fallX, GROUND_Y - 1.0f, -side * 3.0f, -1.5f, 0.75f, COLOR_DUST);
        }
      } else if (_fbStage == 4) {
        // Charlie lies flat on his back while Lucy walks away with the football
        if (!_dotsShown && _visitorTimer > 0.45f) {
          _dotsShown = true;
          spawnParticle(P_DOTS, fallX - 2.0f, GROUND_Y - 10.0f, 0.0f, -1.2f, 1.8f, COLOR_DOTS);
        }
        if (!_fbLucyDone && _visitorTimer > FB_LUCY_LEAVE_DELAY_S) {
          _fbLucyFace = static_cast<int8_t>(-_kidSide);
          _fbLucyWalkPhase += dt * 6.5f;
          _fbLucyX += _fbLucyFace * enterSpeed * dt;
          if (_fbLucyX < -9.0f || _fbLucyX > MATRIX_SIZE + 9.0f) {
            _fbLucyDone = true;
            _fxTimer = 0.0f; // time how long Charlie lies there after Lucy exits
          }
        }
        if (_fbLucyDone) {
          _fxTimer += dt;
          if (_fxTimer >= 1.8f) {
            // A couple seconds after Lucy leaves, Charlie gets back up
            _fbStage = 5;
            _visitorTimer = 0.0f;
            _dotsShown = false;
          }
        }
      } else {
        // Stage 5: stands up, sighs, turns toward the opposite side
        if (!_dotsShown && _visitorTimer > 0.15f) {
          _dotsShown = true;
          spawnParticle(P_DOTS, fallX - 2.0f, GROUND_Y - 21.0f, 0.0f, -1.0f, 1.4f, COLOR_DOTS);
        }
        if (_visitorTimer >= 0.65f) {
          _visitorPhase = V_EXIT;
          _visitorTimer = 0.0f;
          _kidFace = _kidSide; // head off the opposite side from where Lucy exited
        }
      }
      break;
    }

    case V_EXIT: {
      _kidWalkPhase += dt * 5.0f;
      _kidX += _kidFace * (KID_SPEED * 0.85f) * dt;
      if (_dogMode == DOG_AWAKE) {
        _dogFace = (_kidX > HOUSE_CX) ? 1 : -1;
      }
      if (_kidX < -10.0f || _kidX > MATRIX_SIZE + 10.0f) {
        _visitorPhase = V_IDLE;
        _fbStage = 0;
        _visitCooldown = randFloat(VISIT_GAP_MIN_S, VISIT_GAP_MAX_S);
        if (_dogMode == DOG_AWAKE) {
          _sleepDelay = 3.0f;
        }
      }
      break;
    }

    default:
      break;
  }
}

void SnoopyClockface::updatePattyMarcieVisitor(float dt)
{
  const float side = static_cast<float>(_kidSide);
  const float walkSpeed = KID_SPEED * 1.1f;

  // Peppermint Patty strides steadily across in front; Marcie follows behind
  _kidX -= side * walkSpeed * dt;
  _kidWalkPhase += dt * 6.0f;
  _pmMarcieX -= side * walkSpeed * dt;
  _pmMarcieWalkPhase += dt * 6.8f;

  if (!_dogWoken && ((side < 0.0f && _kidX >= HOUSE_CX - 14.0f) ||
                     (side > 0.0f && _kidX <= HOUSE_CX + 14.0f))) {
    _dogWoken = true;
    wakeDog(_kidSide);
  }
  if (_dogMode == DOG_AWAKE) {
    float midX = 0.5f * (_kidX + _pmMarcieX);
    _dogFace = (midX > HOUSE_CX) ? 1 : -1;
  }

  // Done once Marcie (the trailing walker) clears the opposite side
  if ((side < 0.0f && _pmMarcieX > MATRIX_SIZE + 9.0f) ||
      (side > 0.0f && _pmMarcieX < -9.0f)) {
    _visitorPhase = V_IDLE;
    _visitCooldown = randFloat(VISIT_GAP_MIN_S, VISIT_GAP_MAX_S);
    if (_dogMode == DOG_AWAKE) {
      _sleepDelay = 3.0f;
    }
  }
}

void SnoopyClockface::renderPiano(int16_t cx, int8_t keysDir)
{
  // Baby grand toy piano with propped-open lid, sheet music, black-and-white
  // keys facing keysDir, slender legs, and a brass pedal lyre
  for (int16_t i = -4; i <= 4; ++i) {
    int16_t x = cx + keysDir * i;
    setFbPixel(x, GROUND_Y - 6, COLOR_PIANO_LT);
    setFbPixel(x, GROUND_Y - 5, COLOR_PIANO);
    setFbPixel(x, GROUND_Y - 4, COLOR_PIANO);
  }
  // Deeper cheek under the keyboard
  for (int16_t i = 2; i <= 5; ++i) {
    int16_t x = cx + keysDir * i;
    setFbPixel(x, GROUND_Y - 7, COLOR_PIANO);
    setFbPixel(x, GROUND_Y - 6, COLOR_PIANO);
    setFbPixel(x, GROUND_Y - 5, COLOR_PIANO);
  }
  // White keys with black sharps above
  for (int16_t i = 3; i <= 6; ++i) {
    int16_t x = cx + keysDir * i;
    setFbPixel(x, GROUND_Y - 6, COLOR_KEYS);
    setFbPixel(x, GROUND_Y - 5, COLOR_PIANO_LT);
  }
  setFbPixel(cx + keysDir * 4, GROUND_Y - 7, COLOR_PIANO);
  setFbPixel(cx + keysDir * 5, GROUND_Y - 7, COLOR_KEYS);
  // White sheet music on the stand behind the keys
  setFbPixel(cx + keysDir * 2, GROUND_Y - 8, COLOR_KEYS);
  setFbPixel(cx + keysDir * 2, GROUND_Y - 9, COLOR_KEYS);
  setFbPixel(cx + keysDir * 1, GROUND_Y - 8, COLOR_PIANO_LT);
  // Propped-open grand piano lid angling up toward the tail
  for (int16_t step = 0; step < 6; ++step) {
    int16_t lx = cx + keysDir * (1 - step);
    int16_t ly = GROUND_Y - 7 - (step + 1) / 2;
    setFbPixel(lx, ly, COLOR_PIANO_HI);
    setFbPixel(lx, ly + 1, COLOR_PIANO);
  }
  // Brass prop stick holding the open lid
  setFbPixel(cx - keysDir * 2, GROUND_Y - 7, COLOR_BRASS);
  setFbPixel(cx - keysDir * 2, GROUND_Y - 8, COLOR_BRASS);
  // Legs and center brass pedal lyre
  for (int16_t y = GROUND_Y - 3; y <= GROUND_Y; ++y) {
    setFbPixel(cx + keysDir * 4, y, COLOR_PIANO);
    setFbPixel(cx - keysDir * 3, y, COLOR_PIANO);
  }
  setFbPixel(cx + keysDir * 1, GROUND_Y - 3, COLOR_PIANO_LT);
  setFbPixel(cx + keysDir * 1, GROUND_Y - 2, COLOR_PIANO_LT);
  setFbPixel(cx + keysDir * 1, GROUND_Y - 1, COLOR_BRASS);
}

void SnoopyClockface::updateDog(float dt)
{
  if (_dogMode != DOG_SLEEP) {
    _dogTimer += dt;
  }

  bool wagging = (_dogMode != DOG_SLEEP);
  _wagPhase += dt * (wagging ? 14.0f : 1.5f);
  if (_wagPhase > 2.0f * PI_F * 8.0f) _wagPhase -= 2.0f * PI_F * 8.0f;

  switch (_dogMode) {
    case DOG_SLEEP: {
      _zTimer -= dt;
      if (_zTimer <= 0.0f) {
        _zTimer = 1.6f;
        spawnParticle(P_Z, dogHeadX(), dogHeadY() - 1.0f,
                      -1.0f, -4.0f, 2.6f, COLOR_Z);
      }
      break;
    }

    case DOG_AWAKE: {
      // Startled little hop as he jumps up onto his feet
      // (and a small bounce when he lands back on the roof)
      if (_dogTimer < 0.35f) {
        _dogHop = sinf((_dogTimer / 0.35f) * PI_F) * 3.0f;
      } else if (_visitorPhase != V_IDLE && _visitorType == VISITOR_PIANO && _pianoStage == 2) {
        // Dancing to the music
        _dogHop = fabsf(sinf(_animTime * 6.0f)) * 2.0f;
        if (fmodf(_animTime, 1.2f) < dt) _dogFace = static_cast<int8_t>(-_dogFace);
      }
      if (_sleepDelay > 0.0f) {
        _sleepDelay -= dt;
        if (_sleepDelay <= 0.0f) {
          _sleepDelay = -1.0f;
          _dogMode = DOG_SLEEP;
          _dogFace = 1;
          _dogTimer = 0.0f;
          _zTimer = 1.0f;
        }
      }
      break;
    }

    case DOG_JUMP: {
      const float jumpDur = 0.9f;
      float t = clamp01(_dogTimer / jumpDur);
      float e = smoothstep01(t);
      _dogX = _dogJumpFromX + (_dogJumpToX - _dogJumpFromX) * e;
      float arc = sinf(t * PI_F) * 8.0f;
      _dogY = _dogJumpFromY + (_dogJumpToY - _dogJumpFromY) * t - arc;
      if (t >= 1.0f) {
        _dogX = _dogJumpToX;
        _dogY = _dogJumpToY;
        _dogMode = _dogAfterJump;
        _dogTimer = 0.0f;
        if (_dogMode == DOG_STAND) {
          spawnParticle(P_HEART, _dogX, _dogY - 17.0f, 0.0f, -5.0f, 1.5f, COLOR_HEART);
        }
        if (_dogMode == DOG_AWAKE) {
          // Back on the roof: settle facing the yard, nap again soon after
          _dogFace = _dogLandFace;
          if (_visitorPhase == V_IDLE) _sleepDelay = 2.5f;
        }
      }
      break;
    }

    case DOG_SNEAK:
    case DOG_STAND:
    case DOG_HUG:
    case DOG_TYPING:
      break;

    case DOG_WALK_OFF: {
      _dogWalkPhase += dt * 7.0f;
      _dogX += _dogFace * DOG_WALK_SPEED * dt;
      if (_dogX < -12.0f || _dogX > MATRIX_SIZE + 12.0f) {
        _dogMode = DOG_AWAY;
        _dogTimer = 0.0f;
      }
      break;
    }

    case DOG_AWAY:
      if (_dogTimer > _skateAwayS) {
        _dogMode = DOG_WALK_BACK;
        _dogTimer = 0.0f;
        _dogFace = static_cast<int8_t>(-_skateSide);
        _dogX = (_skateSide < 0) ? -10.0f : static_cast<float>(MATRIX_SIZE + 10);
        _dogY = static_cast<float>(GROUND_Y);
      }
      break;

    case DOG_WALK_BACK: {
      _dogWalkPhase += dt * 7.0f;
      _dogX += _dogFace * DOG_WALK_SPEED * dt;
      float stopX = HOUSE_CX + _skateSide * 18.0f;
      if ((_dogFace > 0 && _dogX >= stopX) || (_dogFace < 0 && _dogX <= stopX)) {
        _dogX = stopX;
        jumpDog(static_cast<float>(HOUSE_CX), static_cast<float>(DOG_ROOF_Y),
                _dogFace, DOG_AWAKE, _skateSide);
      }
      break;
    }

    default:
      break;
  }
}

// ---------------------------------------------------------------------------
// Drawing primitives
// ---------------------------------------------------------------------------
void SnoopyClockface::drawDogSprite(const char *const *rows, uint8_t h, int16_t cx,
                                    int16_t bottomY, int8_t face)
{
  int16_t w = static_cast<int16_t>(strlen(rows[0]));
  int16_t left = cx - w / 2;
  int16_t top = bottomY - h + 1;
  for (uint8_t r = 0; r < h; ++r) {
    const char *row = rows[r];
    for (int16_t c = 0; c < w; ++c) {
      char ch = row[(face >= 0) ? c : (w - 1 - c)];
      bool opaque;
      uint16_t col = dogColor(ch, opaque);
      if (opaque) setFbPixel(left + c, top + r, col);
    }
  }
}

void SnoopyClockface::drawGlyph(const char *const *rows, uint8_t h, int16_t x, int16_t y,
                                uint16_t color, uint8_t alpha)
{
  for (uint8_t r = 0; r < h; ++r) {
    const char *row = rows[r];
    for (int16_t c = 0; row[c] != '\0'; ++c) {
      if (row[c] == '#') blendFbPixel(x + c, y + r, color, alpha);
    }
  }
}

void SnoopyClockface::drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                               uint16_t color, uint8_t alpha)
{
  int16_t dx = abs(x1 - x0);
  int16_t sx = (x0 < x1) ? 1 : -1;
  int16_t dy = -abs(y1 - y0);
  int16_t sy = (y0 < y1) ? 1 : -1;
  int16_t err = dx + dy;
  for (int guard = 0; guard < 256; ++guard) {
    blendFbPixel(x0, y0, color, alpha);
    if (x0 == x1 && y0 == y1) break;
    int16_t e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

void SnoopyClockface::fillCircle(int16_t cx, int16_t cy, int16_t r, uint16_t color, uint8_t alpha)
{
  for (int16_t y = -r; y <= r; ++y) {
    for (int16_t x = -r; x <= r; ++x) {
      if (x * x + y * y <= r * r + r / 2) {
        blendFbPixel(cx + x, cy + y, color, alpha);
      }
    }
  }
}

void SnoopyClockface::drawTail(int16_t baseX, int16_t baseY, int8_t face, float angle)
{
  // Short white tail with a small black spot at the base
  float dirX = -face * sinf(angle);
  float dirY = -cosf(angle);
  for (uint8_t i = 1; i <= 2; ++i) {
    int16_t px = static_cast<int16_t>(roundf(baseX + dirX * i));
    int16_t py = static_cast<int16_t>(roundf(baseY + dirY * i));
    setFbPixel(px, py, (i == 1) ? DOG_NOSE : DOG_WHITE);
  }
}

// ---------------------------------------------------------------------------
// Rendering
// ---------------------------------------------------------------------------
void SnoopyClockface::renderSky()
{
  uint8_t topR, topG, topB, botR, botG, botB;
  uint16_t sunCol = COLOR_SUN;
  // Wide continuous elliptical arc across the full sky (7am -> 8pm),
  // peaking near the top behind upper clouds and staying clear of visitors.
  float dayU = clamp01((_skyHour - 7.0f) / 13.0f);
  float sunTheta = dayU * PI_F;
  float sunX = 32.0f - cosf(sunTheta) * 30.0f;
  float sunY = 37.0f - sinf(sunTheta) * 33.0f;
  // Rise from / set behind the grass over the first and last 30 minutes, so the
  // sun never pops in at 7am or vanishes mid-sky at 8pm (y 54 hides the disc and
  // its glow below GRASS_TOP_Y, which renderYard paints over afterwards)
  float horizonU = clamp01(fminf(_skyHour - 7.0f, 20.0f - _skyHour) / 0.5f);
  sunY = 54.0f + (sunY - 54.0f) * smoothstep01(horizonU);
  uint8_t sunR = 3;
  uint16_t cloudTint = COLOR_CLOUD;
  uint8_t cloudTintA = 0;
  switch (_skyMode) {
    case SKY_SUNRISE:
      // Pink-and-gold dawn; sun climbing on the left (east)
      topR = 90;  topG = 120; topB = 200;
      botR = 255; botG = 175; botB = 120;
      sunCol = rgb565(255, 190, 80);
      sunR = 4;
      cloudTint = rgb565(255, 190, 200);
      cloudTintA = 110;
      break;
    case SKY_LOWSUN:
      // Late afternoon: golden light, sun descending on the right
      topR = 80;  topG = 140; topB = 220;
      botR = 250; botG = 215; botB = 150;
      sunCol = rgb565(255, 210, 80);
      cloudTint = rgb565(255, 230, 170);
      cloudTintA = 80;
      break;
    case SKY_SUNSET:
      // Purple-to-orange sunset; the sun sinks behind the grass by 8pm
      topR = 60;  topG = 40;  topB = 110;
      botR = 255; botG = 110; botB = 60;
      sunCol = rgb565(255, 120, 50);
      sunR = 4;
      cloudTint = rgb565(255, 140, 120);
      cloudTintA = 150;
      break;
    case SKY_NIGHT:
      // Pitch black
      topR = 0; topG = 0; topB = 0;
      botR = 2; botG = 2; botB = 6;
      break;
    case SKY_MIDDAY:
    default:
      // Bright blue; the sun arcs high across the upper sky
      topR = 70;  topG = 150; topB = 235;
      botR = 170; botG = 215; botB = 250;
      break;
  }
  const int16_t skyBottom = MATRIX_SIZE;
  for (int16_t y = 0; y < skyBottom; ++y) {
    float t = static_cast<float>(y < GRASS_TOP_Y ? y : GRASS_TOP_Y - 1) /
              static_cast<float>(GRASS_TOP_Y - 1);
    uint16_t col = rgb565(static_cast<uint8_t>(topR + (botR - topR) * t),
                          static_cast<uint8_t>(topG + (botG - topG) * t),
                          static_cast<uint8_t>(topB + (botB - topB) * t));
    for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
      _fb[y * MATRIX_SIZE + x] = col;
    }
  }

  if (_skyMode == SKY_NIGHT) {
    return;  // no sun or clouds; stars and moon are drawn later in renderNightSky()
  }

  int16_t sx = static_cast<int16_t>(roundf(sunX));
  int16_t sy = static_cast<int16_t>(roundf(sunY));
  fillCircle(sx, sy, sunR + 2, COLOR_SUN_GLOW, 60);
  fillCircle(sx, sy, sunR, sunCol, 255);

  // Faint daytime moon: setting in the west after sunrise (7-10am), rising
  // in the east in the late afternoon / evening (5-8pm)
  int hour = static_cast<int>(_skyHour);
  if (hour >= 7 && hour <= 9) {
    drawMoon(52, 9, 110, false);
  } else if (hour >= 17 && hour <= 19) {
    drawMoon(11, 10, 110, false);
  }

  // Soft multi-puff dome clouds, warmed by the low sun at either end of the day
  uint16_t cloudHi = blend565(COLOR_WHITE, cloudTint, cloudTintA / 2);
  uint16_t cloudCol = blend565(COLOR_CLOUD, cloudTint, cloudTintA);
  uint16_t cloudSh = blend565(COLOR_CLOUD_SH, cloudTint, cloudTintA);
  for (uint8_t i = 0; i < CLOUD_COUNT; ++i) {
    int16_t cx = static_cast<int16_t>(roundf(_clouds[i].x));
    int16_t cy = _clouds[i].y;
    int16_t w = _clouds[i].w;
    int16_t p1 = w / 3;
    int16_t p2 = (w * 2) / 3;
    // Soft tapered belly and main base
    for (int16_t x = 1; x < w - 1; ++x) {
      blendFbPixel(cx + x, cy + 2, cloudSh, 210);
      blendFbPixel(cx + x, cy + 1, cloudCol, 235);
    }
    blendFbPixel(cx, cy + 1, cloudCol, 140);
    blendFbPixel(cx + w - 1, cy + 1, cloudCol, 140);
    blendFbPixel(cx, cy + 2, cloudSh, 110);
    blendFbPixel(cx + w - 1, cy + 2, cloudSh, 110);
    // Two rounded upper cloud puffs with lit crowns
    for (int16_t x = 1; x < w - 1; ++x) {
      if (abs(x - p1) <= 2 || abs(x - p2) <= 1) {
        blendFbPixel(cx + x, cy, cloudCol, 235);
      }
    }
    int16_t crownL = (p1 - 1 > 2) ? (p1 - 1) : 2;
    int16_t crownR = (p1 + 1 < w - 3) ? (p1 + 1) : (w - 3);
    for (int16_t x = crownL; x <= crownR; ++x) {
      blendFbPixel(cx + x, cy - 1, cloudHi, 235);
    }
    blendFbPixel(cx + p1, cy - 2, cloudHi, 180);
    if (w >= 9) {
      blendFbPixel(cx + p2, cy - 1, cloudHi, 210);
    }
  }
}

void SnoopyClockface::renderYard(int16_t o)
{
  // Open grass yard extending smoothly down from the sky horizon
  for (int16_t y = GRASS_TOP_Y + o; y < MATRIX_SIZE; ++y) {
    if (y < 0) continue;
    float t = static_cast<float>(y - o - GRASS_TOP_Y) / static_cast<float>(MATRIX_SIZE - 1 - GRASS_TOP_Y);
    uint16_t col = blend565(COLOR_GRASS_TOP, COLOR_GRASS_BOT, clampU8(t * 255.0f));
    for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
      _fb[y * MATRIX_SIZE + x] = col;
    }
  }
  // Ragged grass horizon line
  for (int16_t x = 0; x < MATRIX_SIZE; x += 3) {
    setFbPixel(x, GRASS_TOP_Y - 1 + o, COLOR_GRASS_TOP);
  }

  static const uint16_t FLOWERS[3] = {
    rgb565(255, 240, 80), rgb565(255, 255, 255), rgb565(255, 120, 170)
  };
  for (uint8_t i = 0; i < TUFT_COUNT; ++i) {
    const Tuft &t = _tufts[i];
    if (t.kind == 0) {
      setFbPixel(t.x, t.y + o, COLOR_GRASS_DK);
      setFbPixel(t.x + 1, t.y - 1 + o, COLOR_GRASS_DK);
    } else if (t.kind == 1) {
      setFbPixel(t.x, t.y + o, COLOR_GRASS_LT);
    } else {
      setFbPixel(t.x, t.y + o, FLOWERS[t.kind - 2]);
    }
  }
}

void SnoopyClockface::renderDoghouse(int16_t s, int16_t o)
{
  if (o == 0) {
    // Shadow on the grass
    for (int16_t x = HOUSE_WALL_L - 1; x <= HOUSE_WALL_R + 1; ++x) {
      blendFbPixel(x + s, GROUND_Y + 1, COLOR_GRASS_DK, 160);
    }
  } else {
    // Airborne: show the dark floorboards underneath
    for (int16_t x = HOUSE_WALL_L; x <= HOUSE_WALL_R; ++x) {
      setFbPixel(x + s, GROUND_Y + 1 + o, COLOR_HOUSE_FLOOR);
    }
  }

  // Side-profile red wall with crisp dark outlines, eave shadow, and plank seams
  for (int16_t y = HOUSE_WALL_T; y <= GROUND_Y; ++y) {
    for (int16_t x = HOUSE_WALL_L; x <= HOUSE_WALL_R; ++x) {
      uint16_t col = COLOR_HOUSE;
      if (x == HOUSE_WALL_L || x == HOUSE_WALL_R) {
        col = COLOR_HOUSE_LINE;
      } else if (y == HOUSE_WALL_T) {
        col = COLOR_HOUSE_SH;
      } else if ((y == HOUSE_WALL_T + 3 || y == HOUSE_WALL_T + 6) &&
                 x > HOUSE_WALL_L + 1 && x < HOUSE_WALL_R - 1) {
        col = COLOR_HOUSE_SEAM;
      }
      setFbPixel(x + s, y + o, col);
    }
  }

  // Subtle grass tufts & a tiny blossom overlapping the bottom edge of the wall
  if (o == 0) {
    const uint16_t grassMid = blend565(COLOR_GRASS_TOP, COLOR_BLACK, 96);
    const uint16_t grassLt  = blend565(COLOR_GRASS_LT, COLOR_BLACK, 108);
    static const int8_t BLADE_X[] = {HOUSE_WALL_L + 2, HOUSE_WALL_L + 5, HOUSE_CX,
                                     HOUSE_WALL_R - 5, HOUSE_WALL_R - 2};
    static const int8_t BLADE_H[] = {1, 2, 1, 2, 1};
    for (uint8_t i = 0; i < sizeof(BLADE_X); ++i) {
      for (int16_t h = 0; h < BLADE_H[i]; ++h) {
        setFbPixel(BLADE_X[i] + s, GROUND_Y - h, (h == 0) ? grassMid : grassLt);
      }
    }
    blendFbPixel(HOUSE_CX + 2 + s, GROUND_Y - 1, rgb565(235, 175, 65), 180);
  }

  // Classic wide trapezoid red roof with horizontal planks, overhanging eave lip, and dark outline
  static const int8_t ROOF_HW[13] = {9, 9, 10, 10, 10, 11, 11, 11, 12, 12, 13, 13, 12};
  for (int16_t i = 0; i <= ROOF_EAVE_Y - ROOF_RIDGE_Y; ++i) {
    int16_t y = ROOF_RIDGE_Y + i;
    int16_t hw = ROOF_HW[i];
    int16_t lx = HOUSE_CX - hw;
    int16_t rx = HOUSE_CX + hw;
    for (int16_t x = lx; x <= rx; ++x) {
      uint16_t col = COLOR_HOUSE_ROOF;
      bool edge = (x == lx) || (x == rx);
      if (y == ROOF_RIDGE_Y || y == ROOF_EAVE_Y || edge) {
        col = COLOR_HOUSE_LINE;
      } else if (y == ROOF_EAVE_Y - 2) {
        col = COLOR_HOUSE_SH;
      } else if ((y == ROOF_RIDGE_Y + 3 || y == ROOF_RIDGE_Y + 6) &&
                 x > lx + 1 && x < rx - 1) {
        col = COLOR_HOUSE_SEAM;
      } else if (y == ROOF_RIDGE_Y + 1) {
        col = COLOR_HOUSE_HI;
      }
      setFbPixel(x + s, y + o, col);
    }
  }
}

void SnoopyClockface::renderDog(int16_t shakeX)
{
  if (_dogMode == DOG_AWAY) return;

  int16_t x = static_cast<int16_t>(roundf(_dogX)) + (dogOnRoof() ? shakeX : 0);
  int16_t y = static_cast<int16_t>(roundf(_dogY - _dogHop));
  int8_t f = _dogFace;

  switch (_dogMode) {
    case DOG_SLEEP: {
      // Classic belly-up nap on the roof ridge (long black ear hanging over the side)
      drawDogSprite(DOG_LIE_SLEEP, DOG_LIE_SLEEP_H, x, y + DOG_SLEEP_OVERHANG, 1);
      // Slow breathing: his round tummy swells up one pixel
      if (sinf(_animTime * 1.6f) > 0.5f) {
        for (int16_t dx = 2; dx <= 4; ++dx) setFbPixel(x + dx, y - 5, DOG_WHITE);
      }
      break;
    }
    case DOG_AWAKE:
      drawTail(x - f * 3, y - 4, f, 1.3f + 0.45f * sinf(_wagPhase));
      drawDogSprite(DOG_HIND, DOG_HIND_H, x, y, f);
      break;
    case DOG_HUG:
      drawTail(x - f * 3, y - 4, f, 1.4f + 0.35f * sinf(_wagPhase));
      drawDogSprite(DOG_HUG_SPRITE, DOG_HUG_H, x, y, f);
      break;
    case DOG_JUMP:
      drawTail(x - f * 3, y - 4, f, 1.1f);
      drawDogSprite(DOG_WALK_B, DOG_HIND_H, x, y, f);
      break;
    case DOG_STAND:
      drawTail(x - f * 3, y - 4, f, 1.3f + 0.5f * sinf(_wagPhase));
      drawDogSprite(DOG_HIND, DOG_HIND_H, x, y, f);
      break;
    case DOG_TYPING: {
      drawTail(x - f * 3, y - 4, f, 1.25f + 0.45f * sinf(_wagPhase));
      const char *const *spr = DOG_HIND;
      if (_writerTyping) {
        spr = (fmodf(_animTime, 0.16f) < 0.08f) ? DOG_TYPING_A : DOG_TYPING_B;
      } else if (_writerStage == 5 && _writerReader != 2) {
        spr = (fmodf(_animTime, 0.28f) < 0.14f) ? DOG_HIND : DOG_WALK_B;
      }
      drawDogSprite(spr, DOG_HIND_H, x, y, f);
      break;
    }
    case DOG_INSIDE:
      break;
    case DOG_SNEAK:
    case DOG_WALK_OFF:
    case DOG_WALK_BACK:
    case DOG_DECOR_WALK: {
      // Both walk frames keep his feet on the ground (the mid-stride frame's
      // split legs already sell the step) so the body and tail never jitter
      bool stride = static_cast<int>(_dogWalkPhase) % 2 == 0;
      drawTail(x - f * 3, y - 4, f, 1.2f + 0.4f * sinf(_wagPhase));
      drawDogSprite(stride ? DOG_HIND : DOG_WALK_B, DOG_HIND_H, x, y, f);
      break;
    }
    default:
      break;
  }
}

void SnoopyClockface::drawKid(int16_t cx, int16_t footY, int8_t face, VisitorType type,
                              float walkPhase, bool walking, bool armUp, bool armWave,
                              bool armForward, bool scream, bool smile, bool kneel, bool patHead,
                              const char *const *customBody, uint8_t customBodyRows)
{
  // Checked here because VISITOR_TYPE_COUNT is private to the class
  static_assert(sizeof(KID_LOOKS) / sizeof(KID_LOOKS[0]) == VISITOR_TYPE_COUNT,
                "KID_LOOKS needs one row per VisitorType");
  const KidLook &look = KID_LOOKS[type];
  bool stride = !kneel && !customBody && walking && (static_cast<int>(walkPhase) % 2 == 0);
  const char *const *head = scream ? HEAD_LUCY_SCREAM : look.head;
  const char *const *body = customBody ? customBody
                          : kneel      ? LUCY_KNEEL
                                       : (stride ? look.bodyWalk : look.bodyStand);
  const uint8_t bodyRows = kneel ? LUCY_KNEEL_ROWS
                         : (customBody && customBodyRows > 0) ? customBodyRows
                                                              : look.bodyRows;

  const int16_t w = 2 * KID_HALF_W + 1;
  const int16_t headRows = 8;
  const int16_t left = cx - KID_HALF_W;
  const int16_t bodyTop = footY - bodyRows + 1;
  const int16_t headTop = bodyTop - headRows;
  // Natural gait: the body dips 1px on the legs-apart stride frame while the
  // bottom 4 rows (legs) stay planted. Dipping (not lifting) makes the torso
  // overlap the top of the legs, so no background gap can open between them.
  int16_t bob = stride ? 1 : 0;

  // Subtle 1px dark contrast halo behind the kid's silhouette so faces, hair,
  // and outfits stay crisp against bright skies, low sun, and grass.
  const int16_t legSplit = kneel ? bodyRows : (bodyRows - 4);
  auto isOpaqueAt = [&](int16_t px, int16_t py) -> bool {
    int16_t c = px - left;
    if (c < 0 || c >= w) return false;
    int16_t sc = (face >= 0) ? c : (w - 1 - c);
    int16_t hr = py - (headTop + bob);
    if (hr >= 0 && hr < headRows && kidOpaque(head[hr][sc])) return true;
    int16_t brUpper = py - bodyTop - bob;
    if (brUpper >= 0 && brUpper < legSplit && kidOpaque(body[brUpper][sc])) return true;
    int16_t brLower = py - bodyTop;
    if (brLower >= legSplit && brLower < bodyRows && kidOpaque(body[brLower][sc])) return true;
    return false;
  };
  for (int16_t py = headTop + bob - 1; py <= footY + 1; ++py) {
    for (int16_t px = left - 1; px <= left + w; ++px) {
      if (isOpaqueAt(px, py)) continue;
      if (isOpaqueAt(px - 1, py) || isOpaqueAt(px + 1, py) ||
          isOpaqueAt(px, py - 1) || isOpaqueAt(px, py + 1)) {
        blendFbPixel(px, py, COLOR_BLACK, 72);
      }
    }
  }

  for (int16_t r = 0; r < headRows; ++r) {
    for (int16_t c = 0; c < w; ++c) {
      char ch = head[r][(face >= 0) ? c : (w - 1 - c)];
      uint16_t col;
      if (kidColorFor(look, smile, ch, col)) setFbPixel(left + c, headTop + r + bob, col);
    }
  }
  // Bottom-up so the dipped torso (shorts / dress hem) draws over the leg tops
  for (int16_t r = bodyRows - 1; r >= 0; --r) {
    for (int16_t c = 0; c < w; ++c) {
      char ch = body[r][(face >= 0) ? c : (w - 1 - c)];
      uint16_t col;
      if (kidColorFor(look, smile, ch, col)) {
        bool lower = !kneel && (r >= bodyRows - 4);   // legs stay planted
        setFbPixel(left + c, bodyTop + r + (lower ? 0 : bob), col);
      }
    }
  }

  if (kneel) return;

  // Front arm: the sleeve sits at x + face*3, the hand hangs near mid-torso
  int16_t shoulderY = bodyTop + ((bodyRows >= 10) ? 2 : 1) + bob;
  int16_t handRow = bodyTop + ((bodyRows >= 10) ? 4 : 2) + bob;
  if (armForward || armUp || armWave || patHead) {
    // lift the resting hand off the hip
    setFbPixel(cx + face * 3, handRow, look.shirt);
  }
  if (patHead) {
    // Reach gently out and pat the top of Snoopy's head
    int16_t patBob = (fmodf(_animTime, 0.45f) < 0.22f) ? -1 : 0;
    setFbPixel(cx + face * 4, shoulderY - 1, look.shirt);
    setFbPixel(cx + face * 5, shoulderY - 2 + patBob, look.skin);
    setFbPixel(cx + face * 6, shoulderY - 2 + patBob, look.skin);
    setFbPixel(cx + face * 7, shoulderY - 2 + patBob, look.skin);
  } else if (armForward) {
    // Reach straight out in front (banging / playing / hauling)
    setFbPixel(cx + face * 4, shoulderY + 1, look.shirt);
    setFbPixel(cx + face * 5, shoulderY + 1, look.skin);
    setFbPixel(cx + face * 6, shoulderY + 1, look.skin);
  } else if (armUp || armWave) {
    int16_t armX = cx + face * 4;
    if (armWave && fmodf(_animTime, 0.5f) < 0.25f) armX += face;
    setFbPixel(cx + face * 4, shoulderY, look.shirt);
    setFbPixel(armX, shoulderY - 1, look.shirt);
    setFbPixel(armX, shoulderY - 2, look.skin);
    setFbPixel(armX, shoulderY - 3, look.skin);
    if (scream) {
      // Throw back arm up in horror too!
      setFbPixel(cx - face * 3, handRow, look.shirt);
      setFbPixel(cx - face * 4, shoulderY, look.shirt);
      setFbPixel(cx - face * 4, shoulderY - 1, look.skin);
      setFbPixel(cx - face * 4, shoulderY - 2, look.skin);
    }
  }
}

void SnoopyClockface::drawHorizKid(int16_t cx, int16_t bottomY, int8_t face, VisitorType type,
                                   const char *const *rows, uint8_t h)
{
  const KidLook &look = KID_LOOKS[type];
  const int16_t w = static_cast<int16_t>(strlen(rows[0]));
  const int16_t left = cx - w / 2;
  const int16_t top = bottomY - h + 1;

  auto isOpaqueAt = [&](int16_t px, int16_t py) -> bool {
    int16_t r = py - top;
    int16_t c = px - left;
    if (r < 0 || r >= h || c < 0 || c >= w) return false;
    return kidOpaque(rows[r][(face >= 0) ? c : (w - 1 - c)]);
  };
  for (int16_t py = top - 1; py <= bottomY + 1; ++py) {
    for (int16_t px = left - 1; px <= left + w; ++px) {
      if (isOpaqueAt(px, py)) continue;
      if (isOpaqueAt(px - 1, py) || isOpaqueAt(px + 1, py) ||
          isOpaqueAt(px, py - 1) || isOpaqueAt(px, py + 1)) {
        blendFbPixel(px, py, COLOR_BLACK, 72);
      }
    }
  }

  for (uint8_t r = 0; r < h; ++r) {
    for (int16_t c = 0; c < w; ++c) {
      char ch = rows[r][(face >= 0) ? c : (w - 1 - c)];
      uint16_t col;
      if (kidColorFor(look, false, ch, col)) setFbPixel(left + c, top + r, col);
    }
  }
}

void SnoopyClockface::drawFootball(int16_t cx, int16_t bottomY)
{
  static const char *const BALL[4] = {".B.", "BLB", "BLB", ".D."};
  for (int16_t r = 0; r < 4; ++r) {
    for (int16_t c = 0; c < 3; ++c) {
      uint16_t col;
      switch (BALL[r][c]) {
        case 'B': col = COLOR_BALL; break;
        case 'L': col = COLOR_WHITE; break;
        case 'D': col = COLOR_BALL_DK; break;
        default: continue;
      }
      setFbPixel(cx - 1 + c, bottomY - 3 + r, col);
    }
  }
}

void SnoopyClockface::renderFootballVisitor()
{
  const float side = static_cast<float>(_kidSide);
  const float lucyStopX = static_cast<float>(HOUSE_CX) - side * FB_LUCY_OFFSET_X;
  const int16_t ballGroundX = static_cast<int16_t>(roundf(lucyStopX + side * FB_BALL_OFFSET_X));

  // Lucy with her football (kneeling while holding on grass, upright once she yanks it away)
  if (!_fbLucyDone) {
    int16_t lx = static_cast<int16_t>(roundf(_fbLucyX));
    bool atHoldSpot = (_fbStage == 0 && fabsf(_fbLucyX - lucyStopX) <= 0.5f) || (_fbStage == 1);
    bool lucyWalk = (_fbStage == 0 && !atHoldSpot) || (_fbStage == 4 && _visitorTimer > FB_LUCY_LEAVE_DELAY_S);
    bool lucyYank = (_fbStage == 2);
    int16_t lucyBob = (lucyWalk && (static_cast<int>(_fbLucyWalkPhase) % 2 == 0)) ? 1 : 0;

    drawKid(lx, GROUND_Y, _fbLucyFace, VISITOR_LUCY_HUG, _fbLucyWalkPhase, lucyWalk,
            lucyYank, false, !atHoldSpot && !lucyYank, false, true, atHoldSpot, false);
    if (atHoldSpot) {
      drawFootball(ballGroundX, GROUND_Y);
    } else if (lucyYank) {
      drawFootball(lx + _fbLucyFace * 4, GROUND_Y - 9);
    } else {
      drawFootball(lx + _fbLucyFace * 4, GROUND_Y - 5 + lucyBob);
    }
  }

  // Charlie Brown: walk/run -> kick swing -> airborne flip -> flat on back -> get up & exit
  int16_t kx = static_cast<int16_t>(roundf(_kidX));
  int16_t ky = GROUND_Y - static_cast<int16_t>(roundf(_kidHop));
  if (_fbStage == 3) {
    const char *const *pose = (_visitorTimer < FB_AIR_DUR_S * 0.55f) ? CHARLIE_FLIP : CHARLIE_BACK;
    drawHorizKid(kx, ky, _kidFace, VISITOR_STARE, pose, CHARLIE_HORIZ_H);
  } else if (_fbStage == 4) {
    drawHorizKid(kx, GROUND_Y, _kidFace, VISITOR_STARE, CHARLIE_BACK, CHARLIE_HORIZ_H);
  } else {
    bool charlieWalk = (_visitorPhase == V_ENTER && fabsf(_kidX - _kidStopX) > 0.5f) ||
                       (_fbStage == 1 && _visitorTimer >= FB_RUNUP_DELAY_S) ||
                       (_visitorPhase == V_EXIT);
    const char *const *customBody = (_fbStage == 2) ? ZIGZAG_KICK : nullptr;
    drawKid(kx, GROUND_Y, _kidFace, VISITOR_STARE, _kidWalkPhase, charlieWalk,
            false, false, false, false, false, false, false, customBody,
            static_cast<uint8_t>(sizeof(ZIGZAG_KICK) / sizeof(ZIGZAG_KICK[0])));
  }
}

void SnoopyClockface::renderPattyMarcieVisitor()
{
  // Peppermint Patty in front (green striped shirt, no skates) waving casually
  // as she passes the doghouse; Marcie follows dutifully behind
  int16_t px = static_cast<int16_t>(roundf(_kidX));
  int16_t mx = static_cast<int16_t>(roundf(_pmMarcieX));
  bool pattyWave = fabsf(_kidX - HOUSE_CX) < 11.0f;
  drawKid(px, GROUND_Y, _kidFace, VISITOR_SKATER, _kidWalkPhase, true,
          false, pattyWave, false);
  drawKid(mx, GROUND_Y, _kidFace, VISITOR_PATTY_MARCIE, _pmMarcieWalkPhase, true,
          false, false, false);
}

void SnoopyClockface::drawBlanket(int16_t kx, int8_t f)
{
  // Linus's sky-blue security blanket trailing from his back hand along the grass
  int16_t hx = kx - f * 4;
  int16_t hy = GROUND_Y - 5;
  setFbPixel(hx, hy + 1, COLOR_BLANKET_LT);
  setFbPixel(hx - f, hy + 1, COLOR_BLANKET);
  setFbPixel(hx - f, hy + 2, COLOR_BLANKET);
  setFbPixel(hx - f * 2, hy + 2, COLOR_BLANKET_LT);
  setFbPixel(hx - f * 2, hy + 3, COLOR_BLANKET);
  setFbPixel(hx - f * 3, hy + 3, COLOR_BLANKET_DK);
  for (int16_t i = 2; i <= 7; ++i) {
    int16_t bx = hx - f * i;
    setFbPixel(bx, GROUND_Y - 1, (i % 2 == 0) ? COLOR_BLANKET_LT : COLOR_BLANKET);
    setFbPixel(bx, GROUND_Y, (i % 3 == 0) ? COLOR_BLANKET_DK : COLOR_BLANKET);
  }
  setFbPixel(hx - f * 8, GROUND_Y, COLOR_BLANKET_DK);
}

void SnoopyClockface::renderVisitor()
{
  if (_visitorPhase == V_IDLE) return;

  if (_visitorType == VISITOR_FOOTBALL) {
    renderFootballVisitor();
    return;
  }
  if (_visitorType == VISITOR_PATTY_MARCIE) {
    renderPattyMarcieVisitor();
    return;
  }

  int16_t kx = static_cast<int16_t>(roundf(_kidX));
  int16_t ky = GROUND_Y - static_cast<int16_t>(roundf(_kidHop));
  bool walking = (_visitorPhase == V_ENTER || _visitorPhase == V_EXIT);
  bool here = (_visitorPhase == V_CALL || _visitorPhase == V_PLAY);

  bool armUp = false;
  bool armWave = false;
  bool armForward = _kidArmForward;
  switch (_visitorType) {
    case VISITOR_SALLY:
      armWave = (_visitorPhase == V_PLAY);
      break;
    case VISITOR_LUCY_KISS:
      // Arms thrown up in horror while recoiling and running away
      armUp = _kidScream || _kidRunAway;
      armWave = _kidRunAway;
      break;
    case VISITOR_LUCY_HUG:
      armWave = (_visitorPhase == V_CALL);
      break;
    case VISITOR_SKATER:
      armWave = here;
      break;
    default:
      break;
  }

  if (_visitorType == VISITOR_PIANO) {
    if (_visitorPhase != V_ENTER) {
      // Keys face Schroeder (who is on the outer side of the piano)
      renderPiano(static_cast<int16_t>(roundf(_pianoX)), static_cast<int8_t>(_kidSide));
    }
    bool hauling = (_visitorPhase == V_CALL && _pianoStage == 1) ||
                   (_visitorPhase == V_EXIT && _pianoStage == 3);
    drawKid(kx, GROUND_Y, _kidFace, _visitorType, _kidWalkPhase,
            walking || hauling || _pianoStage == 4, false, false,
            armForward || hauling);
    return;
  }

  // Linus's blue security blanket dragged along the grass behind him (drawn first)
  if (_visitorType == VISITOR_TEDDY) drawBlanket(kx, _kidFace);

  drawKid(kx, ky, _kidFace, _visitorType, _kidWalkPhase, walking,
          armUp, armWave, armForward, _kidScream, _kidSmile, _kidKneel, _kidPatHead);

  // Pig-Pen's swirling personal dust cloud orbiting his feet and shoulders
  if (_visitorType == VISITOR_STINKY) {
    for (uint8_t i = 0; i < 6; ++i) {
      float ang = _animTime * (3.2f + (i % 3) * 0.9f) + i * 1.15f;
      int16_t dx = static_cast<int16_t>(roundf(cosf(ang) * (4.5f + (i % 2) * 1.5f)));
      int16_t dy = -2 - static_cast<int16_t>(i * 3) + static_cast<int16_t>(roundf(sinf(ang * 1.3f)));
      uint16_t dc = (i % 2 == 0) ? COLOR_DUST : COLOR_MUD;
      blendFbPixel(kx + dx, GROUND_Y + dy, dc, 200);
      blendFbPixel(kx + dx + 1, GROUND_Y + dy, dc, 110);
    }
  }

  // Tag-along companion, standing on the outside of the main kid
  if (_hasCompanion) {
    int16_t cx = kx + _kidSide * 10;
    if (_companionType == VISITOR_TEDDY) drawBlanket(cx, _kidFace);
    bool compWave = (_companionType == VISITOR_SALLY) && _visitorPhase == V_PLAY;
    drawKid(cx, GROUND_Y, _kidFace, _companionType, _kidWalkPhase + 1.0f, walking,
            false, compWave, false);
  }

  // Ice skates slung over the skater's shoulder
  if (_visitorType == VISITOR_SKATER) {
    int16_t bob = (walking && static_cast<int>(_kidWalkPhase) % 2 == 0) ? 1 : 0;  // matches drawKid's stride dip
    int16_t sx = kx - _kidFace * 4;
    int16_t sy = GROUND_Y - 6 + bob;
    drawLine(kx - _kidFace, GROUND_Y - 9 + bob, sx, sy - 2, COLOR_SKATE, 200);  // laces
    for (int16_t i = 0; i < 2; ++i) {
      int16_t x = sx - _kidFace * i * 2;
      setFbPixel(x, sy - 1, COLOR_SKATE);
      setFbPixel(x, sy, COLOR_SKATE);
      setFbPixel(x - _kidFace, sy, COLOR_SKATE);
      setFbPixel(x, sy + 1, COLOR_BLADE);
      setFbPixel(x - _kidFace, sy + 1, COLOR_BLADE);
    }
  }
}

void SnoopyClockface::renderParticles()
{
  for (uint8_t i = 0; i < PARTICLE_COUNT; ++i) {
    const Particle &p = _particles[i];
    if (p.type == P_NONE) continue;
    float frac = p.life / p.maxLife;           // 1 -> 0
    uint8_t alpha = clampU8(fminf(1.0f, frac * 2.0f) * 255.0f);
    int16_t x = static_cast<int16_t>(roundf(p.x));
    int16_t y = static_cast<int16_t>(roundf(p.y));
    switch (p.type) {
      case P_Z:
        if (frac > 0.5f) drawGlyph(GLYPH_Z_SMALL, 3, x, y, p.color, alpha);
        else             drawGlyph(GLYPH_Z_BIG, 4, x, y, p.color, alpha);
        break;
      case P_HEART:
        drawGlyph(GLYPH_HEART, 4, x - 2, y, p.color, alpha);
        break;
      case P_BANG:
        drawGlyph(GLYPH_BANG, 5, x, y, p.color, alpha);
        break;
      case P_DOTS:
        drawGlyph(GLYPH_DOTS, 1, x, y, p.color, alpha);
        break;
      case P_STINK:
        drawGlyph(GLYPH_STINK, 3, x, y, p.color, clampU8(alpha * 0.8f));
        break;
      case P_POW:
        drawGlyph(GLYPH_POW, 3, x - 1, y - 1, p.color, alpha);
        break;
      case P_NOTE:
        drawGlyph(GLYPH_NOTE, 3, x, y, p.color, alpha);
        break;
      case P_SPARK:
        drawGlyph(GLYPH_SPARK, 3, x - 1, y - 1, p.color, alpha);
        break;
      case P_BUBBLE:
        if (frac > 0.6f) {
          blendFbPixel(x, y, p.color, alpha);
        } else {
          blendFbPixel(x, y - 1, p.color, alpha);
          blendFbPixel(x - 1, y, p.color, alpha);
          blendFbPixel(x + 1, y, p.color, alpha);
          blendFbPixel(x, y + 1, p.color, alpha);
        }
        break;
      case P_STREAK:
        for (int16_t k = 0; k < 4; ++k) blendFbPixel(x + k, y, p.color, clampU8(alpha * (1.0f - k * 0.22f)));
        break;
      case P_SMOKE:
        if (frac > 0.75f) {
          blendFbPixel(x, y, p.color, alpha);
        } else {
          drawGlyph(GLYPH_PUFF, 3, x - 1, y - 1, p.color, clampU8(alpha * 0.85f));
        }
        break;
      case P_FLAK:
        if (frac > 0.85f) {
          drawGlyph(GLYPH_SPARK, 3, x - 1, y - 1, COLOR_FLASH, 255);
        } else {
          drawGlyph(GLYPH_PUFF, 3, x - 2, y - 1, p.color, alpha);
          blendFbPixel(x, y - 2, p.color, alpha / 2);
        }
        break;
      case P_BLEAH:
        drawGlyph(GLYPH_BLEAH, 5, x, y, p.color, alpha);
        break;
      case P_SLOBBER:
        blendFbPixel(x, y, p.color, alpha);
        blendFbPixel(x, y + 1, COLOR_WHITE, alpha / 2);
        break;
      case P_PAPER: {
        bool flip = fmodf(_animTime * 9.0f + i, 2.0f) < 1.0f;
        blendFbPixel(x, y, COLOR_WHITE, alpha);
        blendFbPixel(x + (flip ? 1 : -1), y, DOG_SHADE, alpha);
        blendFbPixel(x, y + 1, flip ? COLOR_WHITE : COLOR_INK, clampU8(alpha * 0.85f));
        break;
      }
      default:
        break;
    }
  }
}

void SnoopyClockface::updateMoonPhase(const TimeSnapshot &snap)
{
  const int key = ((snap.year * 13 + snap.month) * 32 + snap.day) * 24 + snap.hour;
  if (key == _lastMoonKey) {
    return;
  }
  _lastMoonKey = key;
  _moonPhase = computeAstronomicalMoonPhase(snap);
  rebuildMoonSprite();
}

void SnoopyClockface::rebuildMoonSprite()
{
  const float moonR = 4.55f;
  MoonIllum moon;
  moon.setPhase(_moonPhase, _southernHemisphere);
  _moonIllum = moon.frac;

  for (int16_t dy = -4; dy <= 4; ++dy) {
    int16_t rowOff = (dy + 4) * MOON_DIAM;
    for (int16_t dx = -4; dx <= 4; ++dx) {
      _moonLitAlpha[rowOff + (dx + 4)] = (dx * dx + dy * dy <= 20)
                                          ? moon.pixelAlpha(dx, dy, moonR)
                                          : 0U;
    }
  }
}

void SnoopyClockface::drawMoon(int16_t cx, int16_t cy, uint8_t alpha, bool nightMode)
{
  if (nightMode) {
    uint8_t haloA = clampU8((12.0f + _moonIllum * 42.0f) * (static_cast<float>(alpha) / 255.0f));
    for (int16_t dy = -6; dy <= 6; ++dy) {
      for (int16_t dx = -6; dx <= 6; ++dx) {
        int16_t d2 = dx * dx + dy * dy;
        if (d2 > 20 && d2 <= 42) {
          blendFbPixel(cx + dx, cy + dy, COLOR_MOON_GLOW, (d2 <= 30) ? haloA : (haloA / 2));
        }
      }
    }
  }

  for (int16_t dy = -4; dy <= 4; ++dy) {
    int16_t rowOff = (dy + 4) * MOON_DIAM;
    for (int16_t dx = -4; dx <= 4; ++dx) {
      if (dx * dx + dy * dy > 20) continue;
      uint8_t litA = _moonLitAlpha[rowOff + (dx + 4)];
      if (!nightMode) {
        if (litA > 0U) {
          uint8_t a = static_cast<uint8_t>((static_cast<uint16_t>(litA) * alpha) / 255U);
          blendFbPixel(cx + dx, cy + dy, COLOR_MOON, a);
        }
      } else {
        bool crater = (dx == -2 && dy == 0) || (dx == 2 && dy == 1) || (dx == -1 && dy == 2);
        uint16_t litCol = crater
                          ? COLOR_MOON_CRATER
                          : ((dx <= -1 && dy <= -1) ? COLOR_MOON_BRIGHT : COLOR_MOON);
        blendFbPixel(cx + dx, cy + dy, blend565(COLOR_MOON_DARK, litCol, litA), alpha);
      }
    }
  }
}

void SnoopyClockface::renderNightSky()
{
  // Drawn after the night darkening so they stay bright
  for (uint8_t i = 0; i < STAR_COUNT; ++i) {
    float tw = 0.5f + 0.5f * sinf(_animTime * 1.8f + _stars[i].phase);
    blendFbPixel(_stars[i].x, _stars[i].y, COLOR_STAR, clampU8(60.0f + tw * 180.0f));
  }
  drawMoon(53, 8, 255, true);
}

void SnoopyClockface::renderFireflies()
{
  for (uint8_t i = 0; i < FIREFLY_COUNT; ++i) {
    const Firefly &f = _fireflies[i];
    float glow = sinf(f.phase * 2.3f);
    if (glow <= 0.1f) continue;
    int16_t x = static_cast<int16_t>(roundf(f.x));
    int16_t y = static_cast<int16_t>(roundf(f.y));
    uint8_t a = clampU8(glow * 255.0f);
    blendFbPixel(x, y, COLOR_FIREFLY, a);
    blendFbPixel(x - 1, y, COLOR_FIREFLY, a / 4);
    blendFbPixel(x + 1, y, COLOR_FIREFLY, a / 4);
    blendFbPixel(x, y - 1, COLOR_FIREFLY, a / 4);
    blendFbPixel(x, y + 1, COLOR_FIREFLY, a / 4);
  }
}

// ===========================================================================
// Noon daydream
// ===========================================================================
namespace {
// How far the doghouse has lifted off (0 on the grass, 1 cruising)
float liftAmount(float e)
{
  return (e < 8.0f) ? 0.0f : smoothstep01((e - 8.0f) / 7.0f);
}

// Doghouse offset from its spot in the yard while flying
void housePose(float e, float cycleS, float introS, float &ox, float &oy)
{
  float l = liftAmount(e);
  ox = 0.0f;
  oy = -12.0f * l;
  if (e >= 8.0f) {
    ox += 2.0f * sinf(e * 0.7f) * l;
    oy += 1.5f * sinf(e * 1.3f) * l;
  }
  if (e >= introS) {
    float t = fmodf(e - introS, cycleS);
    if (t >= 14.0f && t < 22.0f) {
      oy += 5.0f * sinf((t - 14.0f) / 8.0f * PI_F);   // hit! dives away
    } else if (t >= 22.0f && t < 30.0f) {
      ox += 7.0f * sinf((t - 22.0f) / 8.0f * PI_F);   // surges after the rival
    }
  }
}

// Rival biplane position; returns false while it's off-screen
bool rivalPose(float e, float cycleS, float introS, float &x, float &y, int8_t &face, bool &behind)
{
  if (e < introS) return false;
  float t = fmodf(e - introS, cycleS);
  behind = false;
  if (t < 8.0f) {
    // Close high pass from the right (large foreground perspective)
    face = -1;
    x = 78.0f - (t / 8.0f) * 94.0f;
    y = 10.0f + 2.0f * sinf(t * 2.0f);
    return true;
  }
  if (t >= 14.0f && t < 22.0f) {
    // Swoops in from behind (small & distant), guns blazing, and roars past
    float u = (t - 14.0f) / 8.0f;
    face = 1;
    behind = true;
    x = -10.0f + u * 84.0f;
    y = 24.0f - 8.0f * sinf(u * PI_F);
    return true;
  }
  if (t >= 22.0f && t < 30.0f) {
    // Now he's the hunted one: weaving close in front, then escapes into the clouds
    float u = t - 22.0f;
    face = 1;
    x = 78.0f + (48.0f - 78.0f) * smoothstep01(u) + 3.0f * sinf(u * 1.5f);
    y = 13.0f + 3.5f * sinf(u * 1.1f);
    if (u > 6.0f) {
      x += (u - 6.0f) * 10.0f;
      y -= (u - 6.0f) * 16.0f;
    }
    return true;
  }
  return false;
}
}  // namespace

bool SnoopyClockface::isDaydreamTime(const TimeSnapshot &snap)
{
  return snap.hour == 12 ||
         (snap.hour == 13 && snap.minute == 0 &&
          snap.second < static_cast<int>(DREAM_FADE_IN_END_S));
}

void SnoopyClockface::enterScene(Scene scene)
{
  // Preserve airborne smoke/flak/notes and cloud speed when seamlessly fading
  // out of the noon flight into the dream-bubble reveal.
  const bool airToDream = (_scene == SCENE_AIR && scene == SCENE_DREAM);
  if (!airToDream) {
    for (uint8_t i = 0; i < PARTICLE_COUNT; ++i) {
      _particles[i].type = P_NONE;
    }
  }
  _shakeTimer = 0.0f;
  _airFxTimer = 0.0f;
  _chirpTimer = 0.0f;

  // Whatever was going on in the yard is over: back to napping on the roof
  _visitorPhase = V_IDLE;
  _hasCompanion = false;
  _kidHop = 0.0f;
  _kidRunAway = false;
  _kidScream = false;
  _kidSmile = false;
  _kidKneel = false;
  _kidPatHead = false;
  _lucyStage = 0;
  _pianoStage = 0;
  _fbStage = 0;
  _fbLucyX = 0.0f;
  _fbLucyWalkPhase = 0.0f;
  _fbLucyFace = -1;
  _fbLucyDone = false;
  _pmMarcieX = 0.0f;
  _pmMarcieWalkPhase = 0.0f;
  _critter = CRITTER_NONE;
  _decorStage = 0;
  _writerStage = 0;
  _writerTyping = false;
  _writerTypeAmt = 0.0f;
  _writerPaperInMachine = false;
  _writerPageFlying = false;
  _writerKidVisible = false;
  _writerKidHasPage = false;
  _writerBirdVisible = false;
  _shortFxTimer = 0.0f;
  _dogMode = DOG_SLEEP;
  _dogTimer = 0.0f;
  _dogFace = 1;
  _dogX = static_cast<float>(HOUSE_CX);
  _dogY = static_cast<float>(DOG_ROOF_Y);
  _dogHop = 0.0f;
  _sleepDelay = -1.0f;
  _zTimer = 1.0f;

  if (scene == SCENE_AIR) {
    _fieldScroll = 0.0f;
    _wakeBangShown = false;
    _suitUpShown = false;
  } else if (scene == SCENE_SCHOOL) {
    _schoolPrevElapsed = -1.0f;
    initSchoolHall();
  } else if (scene == SCENE_MEAL) {
    _mealPrevElapsed = -1.0f;
  } else if (scene == SCENE_YARD &&
             (_scene == SCENE_DREAM || _scene == SCENE_SHORT ||
              _scene == SCENE_SCHOOL || _scene == SCENE_MEAL)) {
    _visitCooldown = randFloat(VISIT_GAP_MIN_S, VISIT_GAP_MAX_S);
    _cloudSpeed = 0.9f;
  }
  if (scene != SCENE_AIR && !airToDream) {
    _cloudSpeed = 0.9f;
  }
  _scene = scene;
}

void SnoopyClockface::updateAir(float dt, float e)
{
  float l = liftAmount(e);
  _cloudSpeed = 0.9f + 15.0f * l;
  _fieldScroll += dt * 8.0f * l;

  float ox, oy;
  housePose(e, AIR_CYCLE_S, AIR_INTRO_S, ox, oy);
  const float birdX = 45.0f + ox;
  const float birdY = 39.0f + oy;

  if (e < AIR_INTRO_S) {
    // Snoring until Woodstock arrives
    if (e < 5.0f) {
      _zTimer -= dt;
      if (_zTimer <= 0.0f) {
        _zTimer = 1.6f;
        spawnParticle(P_Z, HOUSE_CX - 5.0f, DOG_ROOF_Y - 11.0f, -1.0f, -4.0f, 2.6f, COLOR_Z);
      }
    }
    // Bird chirps right in his ear
    if (e >= 3.5f && e < 5.5f) {
      _chirpTimer -= dt;
      if (_chirpTimer <= 0.0f) {
        _chirpTimer = 0.45f;
        spawnParticle(P_NOTE, birdX + 1.0f, birdY - 4.0f, 2.0f, -6.0f, 1.4f, COLOR_WHITE);
      }
    }
    if (e >= 5.0f && !_wakeBangShown) {
      _wakeBangShown = true;
      spawnParticle(P_BANG, HOUSE_CX + 1.0f, DOG_ROOF_Y - 18.0f, 0.0f, -2.0f, 1.2f, COLOR_BANG);
    }
    if (e >= 6.5f && !_suitUpShown) {
      _suitUpShown = true;
      for (uint8_t i = 0; i < 4; ++i) {
        spawnParticle(P_SPARK, HOUSE_CX + randFloat(-6.0f, 6.0f), DOG_ROOF_Y - randFloat(2.0f, 12.0f),
                      0.0f, -3.0f, randFloat(0.5f, 0.9f), COLOR_WHITE);
      }
    }
    // Dust kicked up as the doghouse lifts off the grass
    if (e >= 8.0f && e < 10.5f) {
      _airFxTimer -= dt;
      if (_airFxTimer <= 0.0f) {
        _airFxTimer = 0.12f;
        float side = (random(0, 2) == 0) ? -1.0f : 1.0f;
        spawnParticle(P_SMOKE, HOUSE_CX + side * randFloat(6.0f, 12.0f), GROUND_Y + 1.0f + l * 26.0f,
                      side * randFloat(6.0f, 12.0f), -2.0f, 1.0f, rgb565(96, 80, 58));
      }
    }
    return;
  }

  float t = fmodf(e - AIR_INTRO_S, AIR_CYCLE_S);
  _airFxTimer -= dt;

  if (t >= 8.0f && t < 14.0f) {
    // Ack-ack! Flak bursts all around
    if (_airFxTimer <= 0.0f) {
      _airFxTimer = 0.5f;
      spawnParticle(P_FLAK, HOUSE_CX + ox + randFloat(-24.0f, 24.0f), randFloat(3.0f, 30.0f),
                    -10.0f, 0.0f, 1.4f, COLOR_FLAK);
    }
  } else if (t >= 15.5f && t < 24.0f) {
    // Hit! Trailing smoke from the doghouse
    if (_airFxTimer <= 0.0f) {
      _airFxTimer = 0.12f;
      spawnParticle(P_SMOKE, HOUSE_CX + ox - 10.0f, ROOF_RIDGE_Y + oy + 4.0f,
                    -18.0f, randFloat(-3.0f, -1.0f), 1.6f, COLOR_SMOKE);
    }
  } else if (t >= 30.0f) {
    // Calm cruise; Woodstock sings along
    _chirpTimer -= dt;
    if (_chirpTimer <= 0.0f) {
      _chirpTimer = 1.6f;
      spawnParticle(P_NOTE, birdX + 1.0f, birdY - 4.0f, -4.0f, -5.0f, 1.4f, COLOR_WHITE);
    }
  }

  // Muzzle flashes from the rival during its attack run
  float rx, ry;
  int8_t rface;
  bool behind;
  if (t >= 14.0f && t < 19.0f && rivalPose(e, AIR_CYCLE_S, AIR_INTRO_S, rx, ry, rface, behind)) {
    _chirpTimer -= dt;
    if (_chirpTimer <= 0.0f) {
      _chirpTimer = 0.25f;
      spawnParticle(P_SPARK, rx + rface * 7.0f, ry, rface * 30.0f, 0.0f, 0.3f, COLOR_FLASH);
    }
  }
}

void SnoopyClockface::renderFields(int16_t topY)
{
  static const uint16_t FIELDS[4] = {COLOR_FIELD_A, COLOR_FIELD_B, COLOR_FIELD_C, COLOR_FIELD_D};
  for (int16_t y = topY; y < MATRIX_SIZE; ++y) {
    int16_t band = y - topY;
    int16_t rowBand = band / 3;
    // Nearer rows (lower on screen) scroll faster for parallax
    float scroll = _fieldScroll * (1.0f + band * 0.18f);
    uint8_t haze = clampU8(170.0f - band * 14.0f);
    for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
      int32_t cell = static_cast<int32_t>((x + scroll) / (7 + rowBand * 2)) + rowBand * 3;
      uint16_t col = FIELDS[static_cast<uint32_t>(cell * 2654435761U >> 7) % 4];
      _fb[y * MATRIX_SIZE + x] = blend565(col, COLOR_HAZE, haze);
    }
  }
}

void SnoopyClockface::renderBiplane(int16_t cx, int16_t cy, int8_t face, bool large)
{
  // Red Baron's Fokker Dr.I triplane (small & distant behind Snoopy; large & close in front)
  const char *const *rows = large ? BIPLANE_LARGE : BIPLANE;
  const uint8_t h = large ? BIPLANE_LARGE_H : BIPLANE_H;
  const int16_t w = large ? 25 : 13;
  int16_t left = cx - w / 2;
  int16_t top = cy - h / 2;
  bool propBlur = fmodf(_animTime, 0.1f) < 0.05f;
  for (uint8_t r = 0; r < h; ++r) {
    for (int16_t c = 0; c < w; ++c) {
      char ch = rows[r][(face >= 0) ? c : (w - 1 - c)];
      uint16_t col;
      switch (ch) {
        case 'w': col = COLOR_PLANE_WING; break;
        case 'D': col = COLOR_HOUSE_SH;   break;
        case 'F': col = COLOR_PLANE_BODY; break;
        case 'I': col = COLOR_WHITE;      break;
        case 'X':
        case 'O':
        case 'H': col = COLOR_PLANE_DK;   break;
        case 'P':
          if (!propBlur) continue;
          col = COLOR_PROP;
          break;
        default: continue;
      }
      setFbPixel(left + c, top + r, col);
    }
  }
}

void SnoopyClockface::renderBird(int16_t x, int16_t y, int8_t face, bool wingUp)
{
  // Woodstock: bright yellow bird with spiky head tuft, bead eye, and long yellow beak
  setFbPixel(x - face, y - 3, COLOR_BIRD);          // spiky head tuft
  setFbPixel(x + face, y - 3, COLOR_BIRD);
  setFbPixel(x, y - 2, COLOR_BIRD);                 // head
  setFbPixel(x + face, y - 2, COLOR_BLACK);         // eye
  setFbPixel(x + 2 * face, y - 2, COLOR_BIRD);      // long yellow beak
  setFbPixel(x + 3 * face, y - 2, COLOR_BIRD);
  setFbPixel(x + face, y - 1, COLOR_BIRD);          // lower beak / neck
  setFbPixel(x + 2 * face, y - 1, COLOR_BIRD);
  setFbPixel(x - face, y, COLOR_BIRD_DK);           // tail
  setFbPixel(x, y, COLOR_BIRD);                     // body
  setFbPixel(x + face, y, COLOR_BIRD);
  setFbPixel(x, y + 1, COLOR_BIRD);
  if (wingUp) {
    setFbPixel(x - face, y - 1, COLOR_BIRD);
    setFbPixel(x - 2 * face, y - 2, COLOR_BIRD_DK);
  } else {
    setFbPixel(x - face, y + 1, COLOR_BIRD_DK);     // tucked wing
    setFbPixel(x + face, y + 1, COLOR_BLACK);       // tiny stick feet
  }
}

void SnoopyClockface::renderPilot(int16_t cx, int16_t seatY, float e)
{
  // seatY is the row he sits on; his legs hang below it over the eave
  int16_t bottomY = seatY + DOG_PILOT_LEG_ROWS;
  drawTail(cx - 3, seatY - 1, 1, 1.9f + 0.25f * sinf(e * 10.0f));
  // Scarf streaming out behind in the wind (drawn behind his black ear)
  int16_t nx = cx - 2;
  int16_t ny = bottomY - (DOG_PILOT_H - 1) + 5;
  for (int16_t i = 1; i <= 7; ++i) {
    float amp = fminf(1.0f, i * 0.35f);
    int16_t y = ny + static_cast<int16_t>(roundf(sinf(e * 14.0f - i * 0.9f) * amp));
    setFbPixel(nx - i, y, (i % 2) ? COLOR_SCARF : rgb565(180, 24, 24));
  }
  drawDogSprite(DOG_PILOT, DOG_PILOT_H, cx, bottomY, 1);
}

void SnoopyClockface::renderAir(float e)
{
  _skyMode = SKY_MIDDAY;
  renderSky();

  float l = liftAmount(e);
  if (l < 1.0f) {
    // The yard drops away beneath the rising doghouse
    renderYard(static_cast<int16_t>(roundf(l * 26.0f)));
  }
  if (l > 0.3f) {
    float f = smoothstep01((l - 0.3f) / 0.7f);
    renderFields(static_cast<int16_t>(roundf(64.0f - 14.0f * f)));
  }
  // Darken the backdrop a little so the characters stand out
  fadeToBlack(0.25f);

  float ox, oy;
  housePose(e, AIR_CYCLE_S, AIR_INTRO_S, ox, oy);
  int16_t hx = static_cast<int16_t>(roundf(ox));
  int16_t hy = static_cast<int16_t>(roundf(oy));

  float rx = 0.0f, ry = 0.0f;
  int8_t rface = 1;
  bool behind = false;
  bool rival = rivalPose(e, AIR_CYCLE_S, AIR_INTRO_S, rx, ry, rface, behind);
  if (rival && behind) {
    renderBiplane(static_cast<int16_t>(roundf(rx)), static_cast<int16_t>(roundf(ry)), rface, false);
  }

  renderDoghouse(hx, hy);

  int16_t dx = HOUSE_CX + hx;
  int16_t dy = DOG_ROOF_Y + hy;
  if (e < 5.0f) {
    drawDogSprite(DOG_LIE_SLEEP, DOG_LIE_SLEEP_H, dx, dy + DOG_SLEEP_OVERHANG, 1);
  } else if (e < 6.5f) {
    int16_t hop = (e < 5.35f) ? static_cast<int16_t>(roundf(sinf((e - 5.0f) / 0.35f * PI_F) * 3.0f)) : 0;
    drawTail(dx - 3, dy - 4 - hop, 1, 1.3f + 0.45f * sinf(_animTime * 14.0f));
    drawDogSprite(DOG_HIND, DOG_HIND_H, dx, dy - hop, 1);
  } else {
    renderPilot(dx, dy, e);
  }

  // Woodstock: flies in, then rides along on the eave
  if (e < 3.5f) {
    float u = e / 3.5f;
    int16_t bx = static_cast<int16_t>(roundf(-4.0f + u * 49.0f));
    int16_t by = static_cast<int16_t>(roundf(8.0f + u * 31.0f + sinf(e * 9.0f) * 1.5f * (1.0f - u)));
    renderBird(bx, by, 1, fmodf(e, 0.2f) < 0.1f);
  } else {
    bool chirping = (e < 5.5f) || fmodf(e, 1.6f) < 0.3f;
    renderBird(45 + hx, 39 + hy, 1, chirping && fmodf(e, 0.24f) < 0.12f);
  }

  if (rival && !behind) {
    renderBiplane(static_cast<int16_t>(roundf(rx)), static_cast<int16_t>(roundf(ry)), rface, true);
  }
}

void SnoopyClockface::fadeToBlack(float amount)
{
  uint8_t a = clampU8(clamp01(amount) * 255.0f);
  if (a == 0) return;
  for (int i = 0; i < MATRIX_SIZE * MATRIX_SIZE; ++i) {
    _fb[i] = blend565(_fb[i], COLOR_BLACK, a);
  }
}

void SnoopyClockface::renderDream(float s)
{
  if (s < DREAM_FADE_OUT_S) {
    // The flight fades away seamlessly from where it ended...
    renderAir(_airEndElapsed + s);
    renderParticles();
    fadeToBlack(s / DREAM_FADE_OUT_S);
    return;
  }

  // ...revealing he never left the roof: asleep in the dark, dreaming
  _skyMode = SKY_MIDDAY;
  renderYardScene(0);
  if (s >= DREAM_BUBBLE_END_S) {
    fadeToBlack(1.0f - (s - DREAM_BUBBLE_END_S) / (DREAM_FADE_IN_END_S - DREAM_BUBBLE_END_S));
    return;
  }
  fadeToBlack(0.82f);

  float bt = s - DREAM_FADE_OUT_S;
  float span = DREAM_BUBBLE_END_S - DREAM_FADE_OUT_S;
  float vis = fminf(1.0f, fminf(bt / 0.6f, (span - bt) / 0.6f));
  uint8_t a = clampU8(vis * 255.0f);

  // Thought trail rising from his sleeping head
  blendFbPixel(29, 21, COLOR_BUBBLE, a);
  for (int16_t y = 19; y <= 20; ++y) {
    for (int16_t x = 27; x <= 28; ++x) blendFbPixel(x, y, COLOR_BUBBLE, a);
  }

  // Dream bubble
  const int16_t bcx = 26, bcy = 10, rx = 19, ry = 8;
  for (int16_t y = bcy - ry - 1; y <= bcy + ry + 1; ++y) {
    for (int16_t x = bcx - rx - 1; x <= bcx + rx + 1; ++x) {
      float nx = static_cast<float>(x - bcx) / rx;
      float ny = static_cast<float>(y - bcy) / ry;
      float d = nx * nx + ny * ny;
      if (d > 1.12f) continue;
      if (d <= 0.66f) {
        blendFbPixel(x, y, COLOR_BUBBLE_SKY, a);
        continue;
      }
      // Scalloped cloud edge
      float wobble = 0.12f * sinf(atan2f(ny, nx) * 7.0f);
      if (d <= 0.78f + wobble) {
        blendFbPixel(x, y, COLOR_BUBBLE_SKY, a);
      } else if (d <= 1.0f + wobble) {
        blendFbPixel(x, y, COLOR_BUBBLE, a);
      }
    }
  }

  // Inside the bubble: a tiny red side-profile doghouse flying after a tiny biplane
  int16_t mx = static_cast<int16_t>(roundf(22.0f + sinf(bt * 1.2f) * 5.0f));
  int16_t my = static_cast<int16_t>(roundf(12.0f + sinf(bt * 2.0f) * 1.5f));
  for (int16_t i = 0; i < 3; ++i) {
    int16_t hw = (i == 0) ? 2 : 3;
    uint16_t col = (i == 2) ? COLOR_HOUSE_SH : COLOR_HOUSE_ROOF;
    for (int16_t x = mx - hw; x <= mx + hw; ++x) blendFbPixel(x, my - 3 + i, col, a);
  }
  for (int16_t y = my; y <= my + 1; ++y) {
    for (int16_t x = mx - 2; x <= mx + 2; ++x) blendFbPixel(x, y, COLOR_HOUSE, a);
  }
  blendFbPixel(mx, my - 4, DOG_WHITE, a);
  blendFbPixel(mx + 1, my - 4, DOG_WHITE, a);
  blendFbPixel(mx + 1, my - 5, DOG_HELMET, a);
  blendFbPixel(mx - 1, my - 4, COLOR_SCARF, a);
  blendFbPixel(mx - 2, my - 4 + ((fmodf(bt, 0.3f) < 0.15f) ? 0 : 1), COLOR_SCARF, a);

  // Tiny Red Baron crimson triplane inside the dream bubble
  int16_t px = mx + 11 + static_cast<int16_t>(roundf(sinf(bt * 1.7f) * 2.0f));
  int16_t py = my - 5 + static_cast<int16_t>(roundf(sinf(bt * 2.6f) * 1.5f));
  for (int16_t x = px - 1; x <= px + 2; ++x) {
    blendFbPixel(x, py - 1, COLOR_PLANE_WING, a);
    blendFbPixel(x, py + 1, COLOR_PLANE_WING, a);
  }
  for (int16_t x = px - 3; x <= px + 2; ++x) blendFbPixel(x, py, COLOR_PLANE_BODY, a);
  blendFbPixel(px - 2, py, COLOR_WHITE, a);
  if (fmodf(_animTime, 0.1f) < 0.05f) blendFbPixel(px + 3, py, COLOR_PROP, a);
}

void SnoopyClockface::renderYardScene(int16_t shakeX)
{
  renderSky();
  renderYard();
  // Darken & tint the backdrop BEFORE foreground characters so visitors pop
  // cleanly even against a bright low sun, sunrise, or sunset horizon.
  float backdropDim = (_skyMode == SKY_MIDDAY) ? 0.36f : 0.42f;
  fadeToBlack(backdropDim);
  if (_skyMode == SKY_SUNRISE || _skyMode == SKY_LOWSUN || _skyMode == SKY_SUNSET) {
    uint16_t tint;
    uint8_t alpha;
    switch (_skyMode) {
      case SKY_SUNRISE: tint = rgb565(255, 150, 120); alpha = 35; break;
      case SKY_LOWSUN:  tint = rgb565(255, 190, 90);  alpha = 30; break;
      case SKY_SUNSET:
      default:          tint = rgb565(140, 50, 60);   alpha = 65; break;
    }
    for (int16_t i = 0; i < MATRIX_SIZE * MATRIX_SIZE; ++i) {
      _fb[i] = blend565(_fb[i], tint, alpha);
    }
  }
  // Backyard critters walk along the back grass behind the doghouse
  renderCritter(false);
  // Schroeder and his piano are drawn behind the doghouse while fetching/returning it,
  // and in front while playing so the full baby grand silhouette stays clear.
  bool pianoBehind = (_visitorPhase != V_IDLE && _visitorType == VISITOR_PIANO && _pianoStage != 2);
  bool dogBehind = (_dogMode == DOG_DECOR_WALK);
  bool pumpkinBehind = (_decorKind == 2 && _decorStage == 3 && _decorShown > 0);
  bool patFront = (_visitorPhase == V_PLAY && _visitorType == VISITOR_LUCY_HUG && _kidPatHead);
  if (pianoBehind) renderVisitor();
  if (dogBehind) renderDog(shakeX);
  if (pumpkinBehind) renderDecorations(false, shakeX);
  renderDoghouse(shakeX);
  if (!pumpkinBehind) renderDecorations(false, shakeX);

  if (_skyMode == SKY_NIGHT) {
    // Darken the scene up to the doghouse depth, draw night sky + glowing
    // lights/pumpkin face, then render foreground characters darkened on top
    // so Snoopy and visitors naturally occlude lights behind them.
    for (int16_t i = 0; i < MATRIX_SIZE * MATRIX_SIZE; ++i) {
      _fb[i] = blend565(_fb[i], COLOR_BLACK, 225);
    }
    renderNightSky();
    renderDecorations(true, shakeX);
    _nightDim = true;
  }

  if (!pianoBehind && !patFront) renderVisitor();
  if (!dogBehind) renderDog(shakeX);
  renderTypewriter(shakeX);
  if (patFront) renderVisitor();
  renderWriter();
  // Foreground arm wrapping snugly around Snoopy's back during Lucy's kneeling hug
  if (_visitorPhase == V_PLAY && _visitorType == VISITOR_LUCY_HUG && _kidKneel) {
    int16_t lx = static_cast<int16_t>(roundf(_kidX));
    const KidLook &lucy = KID_LOOKS[VISITOR_LUCY_HUG];
    setFbPixel(lx + _kidFace * 4, GROUND_Y - 4, lucy.shirt);
    setFbPixel(lx + _kidFace * 5, GROUND_Y - 4, lucy.skin);
    setFbPixel(lx + _kidFace * 6, GROUND_Y - 4, lucy.skin);
  }
  renderCritter(true);   // butterfly flutters in front
  _nightDim = false;
}

// ===========================================================================
// Stray animals
// ===========================================================================
void SnoopyClockface::startCritter(int forced)
{
  uint8_t t;
  if (forced > CRITTER_NONE && forced <= CRITTER_BUTTERFLY) {
    t = static_cast<uint8_t>(forced);
  } else {
    do {
      t = static_cast<uint8_t>(random(1, 4));
    } while (t == _lastCritter);
  }
  _critter = static_cast<CritterType>(t);
  _lastCritter = _critter;
  _critterPhase = 0;
  _critterTimer = 0.0f;
  _critterSide = (random(0, 2) == 0) ? -1 : 1;
  _critterDir = static_cast<int8_t>(-_critterSide);
  _critterX = (_critterSide < 0) ? -5.0f : MATRIX_SIZE + 4.0f;
  _critterY = GRASS_TOP_Y + 2.0f;   // feet in the back grass yard
  if (_critter == CRITTER_BUTTERFLY) {
    static const uint16_t WINGS[3] = {
      rgb565(255, 150, 40), rgb565(190, 110, 255), rgb565(80, 200, 255)
    };
    _critterColor = WINGS[random(0, 3)];
    _critterY = randFloat(10.0f, 20.0f);
    _critterStartX = _critterX;
    _critterStartY = _critterY;
  }
}

void SnoopyClockface::updateCritter(float dt, bool daytime)
{
  if (_critter == CRITTER_NONE) {
    if (!_demo.enabled && daytime && _visitorPhase == V_IDLE && _decorStage == 0 &&
        _writerStage == 0 && _dogMode == DOG_SLEEP) {
      _critterCooldown -= dt;
      if (_critterCooldown <= 0.0f) startCritter();
    }
    return;
  }

  _critterTimer += dt;
  bool done = false;
  const float side = static_cast<float>(_critterSide);

  switch (_critter) {
    case CRITTER_SQUIRREL: {
      float pauseX = (_critterSide < 0) ? 12.0f : 52.0f;
      if (_critterPhase == 0) {
        // Scampers across the back grass...
        _critterX -= side * 22.0f * dt;
        if ((side < 0.0f && _critterX >= pauseX) || (side > 0.0f && _critterX <= pauseX)) {
          _critterPhase = 1;
          _critterTimer = 0.0f;
        }
      } else if (_critterPhase == 1) {
        // ...freezes, tail flicking, while he sits up and stares
        if (_critterTimer > 0.4f && _dogMode == DOG_SLEEP) {
          wakeDog(_critterSide);
        }
        if (_critterTimer > 2.8f) {
          _critterPhase = 2;
          _critterTimer = 0.0f;
        }
      } else {
        // ...then dashes across behind the doghouse; his head follows it
        _critterX -= side * 32.0f * dt;
        if (_dogMode == DOG_AWAKE) {
          _dogFace = (_critterX > _dogX) ? 1 : -1;
        }
        done = (_critterX < -8.0f || _critterX > MATRIX_SIZE + 8.0f);
      }
      break;
    }

    case CRITTER_CAT: {
      float sitX = (_critterSide < 0) ? 10.0f : 54.0f;
      if (_critterPhase == 0) {
        _critterX -= side * 8.0f * dt;
        if ((side < 0.0f && _critterX >= sitX) || (side > 0.0f && _critterX <= sitX)) {
          _critterPhase = 1;
          _critterTimer = 0.0f;
        }
      } else if (_critterPhase == 1) {
        // Sits on the grass; he wakes up and barks at it
        if (_critterTimer > 1.0f && _dogMode == DOG_SLEEP) {
          wakeDog(_critterSide);
        }
        if (_dogMode == DOG_AWAKE) {
          for (float barkAt = 1.6f; barkAt < 3.0f; barkAt += 0.55f) {
            if (_critterTimer >= barkAt && _critterTimer - dt < barkAt) {
              spawnParticle(P_BANG, dogHeadX() + _dogFace * 3.0f, dogHeadY() - 5.0f,
                            _dogFace * 3.0f, -3.0f, 0.6f, COLOR_BANG);
              // Restart DOG_AWAKE's hop arc
              _dogTimer = 0.0f;
            }
          }
        }
        if (_critterTimer > 3.4f) {
          _critterPhase = 2;           // fur puffed up, bolts back the way it came
          _critterTimer = 0.0f;
          _critterDir = _critterSide;
        }
      } else {
        _critterX += side * 30.0f * dt;
        done = (_critterX < -8.0f || _critterX > MATRIX_SIZE + 8.0f);
      }
      break;
    }

    case CRITTER_BUTTERFLY: {
      // Lands right on the end of his upturned black nose while he sleeps
      const float noseX = HOUSE_CX - 5.5f;
      const float noseY = DOG_ROOF_Y - 10.0f;
      if (_critterPhase == 0) {
        float u = smoothstep01(_critterTimer / 6.0f);
        float wob = 1.0f - u;
        _critterX = _critterStartX + (noseX - _critterStartX) * u + sinf(_critterTimer * 2.3f) * 6.0f * wob;
        _critterY = _critterStartY + (noseY - _critterStartY) * u + sinf(_critterTimer * 3.1f) * 4.0f * wob;
        _critterDir = (noseX > _critterX) ? 1 : -1;
        if (_critterTimer >= 6.0f) {
          _critterPhase = 1;
          _critterTimer = 0.0f;
        }
      } else if (_critterPhase == 1) {
        if (_critterTimer > 2.8f) {
          // Achoo! Up he gets and off it flutters
          wakeDog(1);
          spawnParticle(P_POW, noseX + 1.0f, noseY, 0.0f, 0.0f, 0.35f, COLOR_WHITE);
          _critterPhase = 2;
          _critterTimer = 0.0f;
          _critterDir = 1;
        }
      } else {
        _critterX += 9.0f * dt + sinf(_critterTimer * 5.0f) * 6.0f * dt;
        _critterY -= 8.0f * dt;
        done = (_critterY < -4.0f || _critterX > MATRIX_SIZE + 4.0f);
      }
      break;
    }

    default:
      done = true;
      break;
  }

  if (done) {
    _critter = CRITTER_NONE;
    _critterCooldown = randFloat(CRITTER_GAP_MIN_S, CRITTER_GAP_MAX_S);
    if (_dogMode == DOG_AWAKE) _sleepDelay = 3.0f;
  }
}

void SnoopyClockface::renderCritter(bool front)
{
  if (_critter == CRITTER_NONE) return;
  bool isFront = (_critter == CRITTER_BUTTERFLY);
  if (front != isFront) return;

  int16_t x = static_cast<int16_t>(roundf(_critterX));
  int16_t y = static_cast<int16_t>(roundf(_critterY));
  int8_t f = _critterDir;

  if (_critter == CRITTER_BUTTERFLY) {
    // 5x4 shaded monarch/swallowtail butterfly with dark wingtips & soft flap
    bool open = (_critterPhase == 1)
                    ? (fmodf(_animTime, 0.9f) < 0.72f)
                    : (fmodf(_animTime, 0.22f) < 0.13f);
    uint16_t wingHi = blend565(_critterColor, COLOR_WHITE, 90);
    setFbPixel(x, y - 1, COLOR_PLANE_DK);
    setFbPixel(x, y,     COLOR_PLANE_DK);
    setFbPixel(x, y + 1, COLOR_PLANE_DK);
    if (open) {
      setFbPixel(x - 2, y - 2, COLOR_PLANE_DK);
      setFbPixel(x + 2, y - 2, COLOR_PLANE_DK);
      setFbPixel(x - 1, y - 1, wingHi);
      setFbPixel(x + 1, y - 1, wingHi);
      setFbPixel(x - 2, y - 1, _critterColor);
      setFbPixel(x + 2, y - 1, _critterColor);
      setFbPixel(x - 1, y,     _critterColor);
      setFbPixel(x + 1, y,     _critterColor);
      setFbPixel(x - 2, y,     COLOR_PLANE_DK);
      setFbPixel(x + 2, y,     COLOR_PLANE_DK);
      setFbPixel(x - 1, y + 1, _critterColor);
      setFbPixel(x + 1, y + 1, _critterColor);
    } else {
      setFbPixel(x,     y - 2, _critterColor);
      setFbPixel(x,     y - 3, COLOR_PLANE_DK);
      setFbPixel(x - 1, y - 2, wingHi);
      setFbPixel(x + 1, y - 2, wingHi);
      setFbPixel(x - 1, y - 1, _critterColor);
      setFbPixel(x + 1, y - 1, _critterColor);
    }
    return;
  }

  const char *const *rows;
  uint8_t h = 5;
  if (_critter == CRITTER_SQUIRREL) {
    if (_critterPhase == 1) {
      rows = (fmodf(_critterTimer, 0.5f) < 0.25f) ? SQUIRREL_FLICK : SQUIRREL_A;
    } else {
      rows = (fmodf(_animTime, 0.16f) < 0.08f) ? SQUIRREL_A : SQUIRREL_B;
    }
  } else {
    h = 6;
    if (_critterPhase == 1) {
      rows = CAT_SIT;
    } else if (_critterPhase == 2) {
      rows = (fmodf(_animTime, 0.14f) < 0.09f) ? CAT_PUFF : CAT_WALK_B;
    } else {
      rows = (fmodf(_animTime, 0.5f) < 0.25f) ? CAT_WALK_A : CAT_WALK_B;
    }
  }
  int16_t w = static_cast<int16_t>(strlen(rows[0]));
  int16_t left = x - w / 2;
  int16_t top = y - h + 1;
  for (uint8_t r = 0; r < h; ++r) {
    for (int16_t c = 0; c < w; ++c) {
      char ch = rows[r][(f >= 0) ? c : (w - 1 - c)];
      uint16_t col;
      if (_critter == CRITTER_SQUIRREL) {
        switch (ch) {
          case 'B': col = COLOR_SQUIRREL; break;
          case 'T': col = COLOR_SQ_TAIL;  break;
          case 'L': col = COLOR_SQ_BELLY; break;
          case 'K': col = COLOR_BLACK;    break;
          default: continue;
        }
      } else {
        switch (ch) {
          case 'C': col = COLOR_CAT;      break;
          case 'D': col = COLOR_CAT_DK;   break;
          case 'T': col = COLOR_CAT_TAIL; break;
          case 'L': col = COLOR_CAT_LT;   break;
          case 'E': col = COLOR_CAT_EYE;  break;
          case 'P': col = COLOR_CAT_NOSE; break;
          default: continue;
        }
      }
      setFbPixel(left + c, top + r, col);
    }
  }
}

// ===========================================================================
// Holiday decorations (lights in December, jack-o'-lantern in October)
// ===========================================================================
void SnoopyClockface::startDecor()
{
  _decorStage = 1;
  _decorTimer = 0.0f;
  _decorFx = 0.0f;
  _decorShown = 0;
  _decorDogOut = false;
  _pumpkinX = static_cast<float>(HOUSE_CX);
  wakeDog(1);
}

void SnoopyClockface::refreshDecorAllowed(const TimeSnapshot &snap)
{
  if (_demo.enabled) {
    _decorKind = _demoDecorKind;
    _decorAllowed = (_decorKind != 0);
  } else {
    _decorKind = (snap.month == 12) ? 1 : (snap.month == 10) ? 2 : 0;
    // Up from 7am on the 1st for the rest of the month
    _decorAllowed = (_decorKind != 0) && !(snap.day == 1 && snap.hour < 7);
  }
}

void SnoopyClockface::updateDecor(float dt, const TimeSnapshot &snap)
{
  refreshDecorAllowed(snap);
  const int key = snap.month * 100 + snap.day;
  const float PUMPKIN_HOME_X = HOUSE_CX + 15.0f;
  // DOG_DECOR_WALK draws him behind the doghouse. Start and end that walk where his
  // 12px sprite fully clears the roof eaves (x 19..45) and eave lights, so switching
  // between behind and in front never pops him over or under the house.
  const float DECOR_CLEAR_DX = 20.0f;

  if (_decorStage == 0) {
    if (!_demo.enabled && _decorKind != 0 && snap.day == 1 && snap.hour == 7 && snap.minute < 10 &&
        _decorDoneKey != key && _visitorPhase == V_IDLE && _critter == CRITTER_NONE &&
        _writerStage == 0 && _dogMode == DOG_SLEEP) {
      // 7am on the 1st: time to decorate!
      _decorDoneKey = key;
      startDecor();
    }
    return;
  }

  _decorTimer += dt;
  switch (_decorStage) {
    case 1:
      // Up, stretch... and hop down beside the doghouse to go around the side
      if (_decorTimer > 1.4f) {
        jumpDog(HOUSE_CX + DECOR_CLEAR_DX, static_cast<float>(GROUND_Y), -1, DOG_STAND);
        _decorStage = 2;
        _decorTimer = 0.0f;
      }
      break;

    case 2:
      if (_dogMode == DOG_STAND && _dogTimer > 0.4f) {
        _dogMode = DOG_DECOR_WALK;
        _dogFace = -1;
      }
      if (_dogMode == DOG_DECOR_WALK) {
        _dogWalkPhase += dt * 7.0f;
        _dogX -= 8.0f * dt;
        if (_dogX <= HOUSE_CX) {
          // In through the door
          _dogX = static_cast<float>(HOUSE_CX);
          _dogMode = DOG_INSIDE;
          _decorStage = 3;
          _decorTimer = 0.0f;
        }
      }
      break;

    case 3: {
      // Rummaging around inside (the whole doghouse shakes)...
      _decorFx -= dt;
      if (_decorTimer < 2.0f && _decorFx <= 0.0f) {
        _decorFx = 0.45f;
        _shakeTimer = 0.14f;
        spawnParticle(P_POW, HOUSE_CX + randFloat(-2.0f, 2.0f), GROUND_Y - 6.0f,
                      0.0f, -1.0f, 0.3f, COLOR_WHITE);
      }
      if (_decorTimer >= 2.0f) {
        if (_decorKind == 1) {
          // ...and the lights come on one by one along the roof
          uint8_t want = static_cast<uint8_t>((_decorTimer - 2.0f) / 0.15f) + 1;
          _decorShown = (want > LIGHT_COUNT) ? LIGHT_COUNT : want;
          if (_decorTimer > 2.0f + LIGHT_COUNT * 0.15f + 0.8f) {
            _decorStage = 4;
            _decorTimer = 0.0f;
          }
        } else {
          // ...and a jack-o'-lantern rolls out of the doorway
          _decorShown = 1;
          _pumpkinX += 9.0f * dt;
          if (_pumpkinX >= PUMPKIN_HOME_X) {
            _pumpkinX = PUMPKIN_HOME_X;
            _decorStage = 4;
            _decorTimer = 0.0f;
          }
        }
      }
      break;
    }

    case 4:
      // Back out the door to admire his work, then up onto the roof
      if (!_decorDogOut) {
        _decorDogOut = true;
        _dogMode = DOG_DECOR_WALK;
        _dogX = static_cast<float>(HOUSE_CX);
        _dogY = static_cast<float>(GROUND_Y);
        _dogFace = (_decorKind == 2) ? -1 : 1;
      }
      if (_dogMode == DOG_DECOR_WALK) {
        _dogWalkPhase += dt * 7.0f;
        _dogX += _dogFace * 8.0f * dt;
        if (fabsf(_dogX - HOUSE_CX) >= DECOR_CLEAR_DX) {
          _dogMode = DOG_STAND;
          _dogTimer = 0.0f;
          _dogFace = static_cast<int8_t>(-_dogFace); // turn to look at it
          _decorTimer = 0.0f;
          spawnParticle(P_HEART, _dogX, _dogY - 17.0f, 0.0f, -5.0f, 1.6f, COLOR_HEART);
        }
      } else if (_dogMode == DOG_STAND && _decorTimer > 1.6f) {
        jumpDog(static_cast<float>(HOUSE_CX), static_cast<float>(DOG_ROOF_Y), _dogFace, DOG_AWAKE, 1);
        _decorStage = 5;
      }
      break;

    case 5:
      if (_dogMode == DOG_AWAKE) {
        _sleepDelay = 4.0f;
        _decorStage = 0;
      }
      break;

    default:
      _decorStage = 0;
      break;
  }
}

void SnoopyClockface::renderDecorations(bool glowPass, int16_t shakeX, int16_t worldOffsetX)
{
  if (!_decorAllowed) return;

  if (_decorKind == 1) {
    uint8_t shown = (_decorStage >= 3 || _decorStage == 0) ? LIGHT_COUNT : 0;
    if (_decorStage == 3) shown = _decorShown;
    if (_decorStage > 0 && _decorStage < 3) shown = 0;
    static const uint16_t BULBS[4] = {
      rgb565(255, 50, 50), rgb565(60, 230, 80), rgb565(70, 120, 255), rgb565(255, 210, 40)
    };
    const int16_t dx = shakeX + worldOffsetX;
    if (!glowPass) {
      // Wire along the eave between the hanging bulbs
      if (shown > 5) {
        for (int16_t x = 20; x <= 44; ++x) setFbPixel(x + dx, ROOF_EAVE_Y + 1, COLOR_WIRE);
      }
    }
    for (uint8_t i = 0; i < shown; ++i) {
      uint16_t c = BULBS[i % 4];
      bool bright = sinf(_animTime * 2.6f + i * 1.7f) > -0.4f;
      if (!bright) c = blend565(c, COLOR_BLACK, 140);
      int16_t lx = LIGHT_X[i] + dx;
      int16_t ly = LIGHT_Y[i];
      if (glowPass && bright) {
        blendFbPixel(lx - 1, ly, c, 70);
        blendFbPixel(lx + 1, ly, c, 70);
        blendFbPixel(lx, ly - 1, c, 70);
        blendFbPixel(lx, ly + 1, c, 70);
      }
      setFbPixel(lx, ly, c);
    }
    return;
  }

  if (_decorKind == 2) {
    bool visible = (_decorStage == 0) || (_decorStage >= 3 && _decorShown > 0);
    if (!visible) return;
    int16_t cx = static_cast<int16_t>(roundf(_pumpkinX)) + worldOffsetX;
    bool rolling = (_decorStage == 3 && _decorShown > 0);
    int16_t top = GROUND_Y - (PUMPKIN_H - 1) - ((rolling && fmodf(_animTime, 0.3f) < 0.15f) ? 1 : 0);
    int16_t left = cx - PUMPKIN_W / 2;
    for (int16_t r = 0; r < PUMPKIN_H; ++r) {
      for (int16_t c = 0; c < PUMPKIN_W; ++c) {
        char ch = PUMPKIN[r][c];
        uint16_t col;
        switch (ch) {
          case 'g': col = COLOR_STEM; break;
          case 'l': col = COLOR_GRASS_TOP; break;
          case 'O': col = COLOR_PUMPKIN; break;
          case 'D': col = COLOR_PUMPKIN_DK; break;
          case 'F': col = COLOR_CARVE; break;
          default: continue;
        }
        if (glowPass) {
          if (ch != 'F') continue;
          // While rolling out it is drawn behind the doghouse: only light the
          // part of the face that has already cleared the right wall
          if (rolling && left + c <= HOUSE_WALL_R) continue;
          // Candlelit face glows in the dark
          float flick = 0.75f + 0.25f * sinf(_animTime * 11.0f + c);
          col = blend565(COLOR_CARVE, COLOR_CANDLE, clampU8(flick * 255.0f));
          blendFbPixel(left + c, top + r - 1, COLOR_CANDLE, 40);
        }
        setFbPixel(left + c, top + r, col);
      }
    }
  }
}

// ===========================================================================
// Short top-of-the-hour daydreams
// ===========================================================================
bool SnoopyClockface::isShortDreamTime(const TimeSnapshot &snap, float frac, float &elapsed)
{
  bool validHour = (snap.hour >= 8 && snap.hour <= 11) || (snap.hour >= 14 && snap.hour <= 19);
  if (!validHour) return false;
  // Breakfast (8am) and Dinner (6pm) play first, followed immediately by the daydream
  float startOffset = (snap.hour == 8 || snap.hour == 18) ? MEAL_DURATION_S : 0.0f;
  float e = snap.minute * 60.0f + snap.second + frac - startOffset;
  if (e < 0.0f || e >= SHORT_DREAM_S) return false;
  elapsed = e;
  return true;
}

void SnoopyClockface::drawSeated(int16_t cx, int16_t seatY, uint8_t hat)
{
  int16_t bottomY = seatY + DOG_PILOT_LEG_ROWS;
  drawTail(cx - 3, seatY - 1, 1, 1.9f + 0.25f * sinf(_animTime * 8.0f));
  drawDogSprite(DOG_SEATED, DOG_PILOT_H, cx, bottomY, 1);
  int16_t top = bottomY - (DOG_PILOT_H - 1);   // top row of his head
  switch (hat) {
    case SHORT_SPACE: {
      // Rounded glass dome fitted to his head (1px clear of ear, crown and nose)
      // that sits on a silver neck ring at his collar, so it never covers his body.
      // Columns are relative to the 12px sprite's left edge (cx - 6).
      static const int8_t DOME_TOP = -2;
      static const int8_t DOME_L[] = {2, 0, -1, -1, -1, -1, -1, -1, 0};
      static const int8_t DOME_R[] = {9, 11, 12, 12, 12, 12, 12, 12, 11};
      const int8_t domeRows = static_cast<int8_t>(sizeof(DOME_L));
      const int16_t left = cx - 6;
      for (int8_t i = 0; i < domeRows; ++i) {
        int16_t y = top + DOME_TOP + i;
        bool ring = (i == domeRows - 1);
        for (int8_t c = DOME_L[i]; c <= DOME_R[i]; ++c) {
          if (ring) {
            setFbPixel(left + c, y, COLOR_BLADE);
            continue;
          }
          // Rim wherever a 4-neighbour falls outside the dome
          bool rim = (i == 0) || c == DOME_L[i] || c == DOME_R[i] ||
                     c < DOME_L[i - 1] || c > DOME_R[i - 1];
          blendFbPixel(left + c, y, COLOR_GLASS, rim ? 200 : 45);
        }
      }
      setFbPixel(left + 8, top + DOME_TOP + 1, COLOR_WHITE);   // glint
      break;
    }
    case SHORT_WEST: {
      // Cowboy hat
      for (int16_t x = cx - 5; x <= cx + 5; ++x) setFbPixel(x, top, COLOR_HAT);
      for (int16_t x = cx - 3; x <= cx + 2; ++x) {
        setFbPixel(x, top - 1, COLOR_HAT_DK);
        setFbPixel(x, top - 2, COLOR_HAT);
      }
      for (int16_t x = cx - 2; x <= cx + 1; ++x) setFbPixel(x, top - 3, COLOR_HAT);
      break;
    }
    case SHORT_RACE: {
      // Racing helmet with a dark visor
      for (int16_t y = top - 1; y <= top + 2; ++y) {
        for (int16_t x = cx - 5; x <= cx + 3; ++x) {
          if (y == top - 1 && (x == cx - 5 || x == cx + 3)) continue;
          setFbPixel(x, y, (y == top) ? COLOR_WHITE : COLOR_RACE_RED);
        }
      }
      for (int16_t x = cx; x <= cx + 4; ++x) setFbPixel(x, top + 2, COLOR_VISOR);
      break;
    }
    default:
      break;
  }
}

void SnoopyClockface::updateShort(float dt, float s)
{
  _shortFxTimer -= dt;
  switch (_shortType) {
    case SHORT_SEA:
      // Bubbles rising from the diving helmet
      if (_shortFxTimer <= 0.0f) {
        _shortFxTimer = randFloat(0.4f, 0.9f);
        spawnParticle(P_BUBBLE, HOUSE_CX + 1.0f, DOG_ROOF_Y - 18.0f, randFloat(-1.0f, 1.0f),
                      -9.0f, 2.6f, rgb565(200, 235, 255));
      }
      break;
    case SHORT_WEST:
      // Dust kicked up behind the galloping doghouse
      if (_shortFxTimer <= 0.0f) {
        _shortFxTimer = 0.18f;
        spawnParticle(P_SMOKE, HOUSE_CX - 12.0f, GROUND_Y - 2.0f, -22.0f, -3.0f, 0.9f,
                      rgb565(225, 190, 130));
      }
      break;
    case SHORT_RACE:
      // Speed streaks whooshing past
      if (_shortFxTimer <= 0.0f) {
        _shortFxTimer = 0.09f;
        spawnParticle(P_STREAK, MATRIX_SIZE + 2.0f, randFloat(4.0f, 42.0f), -90.0f, 0.0f, 0.9f,
                      COLOR_WHITE);
      }
      break;
    default:
      break;
  }
  (void)s;
}

void SnoopyClockface::renderSpaceDream(float s)
{
  // Deep space with stars streaming past the rocket-powered doghouse
  for (int16_t y = 0; y < MATRIX_SIZE; ++y) {
    uint16_t col = rgb565(2, 2, static_cast<uint8_t>(10 + y / 4));
    for (int16_t x = 0; x < MATRIX_SIZE; ++x) _fb[y * MATRIX_SIZE + x] = col;
  }
  for (uint8_t i = 0; i < STAR_COUNT; ++i) {
    int16_t x = static_cast<int16_t>((_stars[i].x * 7 + i * 13) % MATRIX_SIZE);
    float fy = fmodf(_stars[i].y * 1.7f + i * 5.0f + s * (18.0f + (i % 3) * 10.0f), 64.0f);
    int16_t y = static_cast<int16_t>(fy);
    setFbPixel(x, y, COLOR_STAR);
    blendFbPixel(x, y - 1, COLOR_STAR, 70);
  }
  // Ringed planet drifting by
  int16_t px = 50, py = 13 + static_cast<int16_t>(roundf(sinf(s * 0.3f) * 2.0f));
  fillCircle(px, py, 5, rgb565(210, 120, 200), 255);
  fillCircle(px - 2, py - 2, 2, rgb565(240, 170, 230), 255);
  for (int16_t x = -9; x <= 9; ++x) {
    int16_t ry = static_cast<int16_t>(roundf(x * 0.2f));
    if (abs(x) > 4) setFbPixel(px + x, py + ry, rgb565(240, 220, 160));
    else setFbPixel(px + x, py + ry + 1, rgb565(240, 220, 160));
  }
  // A little blue-green planet far below
  fillCircle(6, 60, 7, rgb565(40, 90, 200), 255);
  fillCircle(4, 58, 3, rgb565(60, 170, 80), 255);

  fadeToBlack(0.25f);  // darker backdrop so the characters stand out

  int16_t ox = static_cast<int16_t>(roundf(sinf(s * 0.8f) * 2.0f));
  int16_t oy = -10 + static_cast<int16_t>(roundf(sinf(s * 1.3f) * 2.0f));
  // Rocket flame under the floor
  int16_t fy = GROUND_Y + 2 + oy;
  for (int16_t x = HOUSE_CX - 6; x <= HOUSE_CX + 6; ++x) {
    int16_t len = 2 + static_cast<int16_t>(random(0, 5)) - abs(x - HOUSE_CX) / 3;
    for (int16_t i = 0; i < len; ++i) {
      uint16_t c = (i == 0) ? rgb565(255, 255, 200) : (i < 3) ? rgb565(255, 200, 40) : rgb565(255, 90, 20);
      setFbPixel(x + ox, fy + i, c);
    }
  }
  renderDoghouse(ox, oy);
  drawSeated(HOUSE_CX + ox, DOG_ROOF_Y + oy, SHORT_SPACE);
}

void SnoopyClockface::renderSeaDream(float s)
{
  // Underwater: blue depths, shimmering light rays, seaweed and fish
  for (int16_t y = 0; y < MATRIX_SIZE; ++y) {
    float t = y / 63.0f;
    uint16_t col = rgb565(static_cast<uint8_t>(20 - 15 * t), static_cast<uint8_t>(100 - 70 * t),
                          static_cast<uint8_t>(170 - 90 * t));
    for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
      uint16_t c = col;
      if (y < 44 && (static_cast<int>(x + y / 2 + s * 4.0f) % 16) < 3) {
        c = blend565(col, rgb565(120, 200, 240), 50);
      }
      _fb[y * MATRIX_SIZE + x] = c;
    }
  }
  // Sandy seafloor with ripples
  for (int16_t y = 50; y < MATRIX_SIZE; ++y) {
    for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
      bool ripple = ((x + y * 3) % 11) == 0;
      _fb[y * MATRIX_SIZE + x] = ripple ? rgb565(170, 150, 100) : rgb565(200, 180, 120);
    }
  }
  // Swaying seaweed
  static const int16_t WEED_X[4] = {5, 11, 53, 59};
  for (uint8_t k = 0; k < 4; ++k) {
    int16_t h = 10 + (k * 3) % 5;
    for (int16_t i = 0; i < h; ++i) {
      int16_t x = WEED_X[k] + static_cast<int16_t>(roundf(sinf(s * 1.5f + i * 0.5f + k) * 1.2f * i / h));
      setFbPixel(x, 50 - i, (i % 2) ? rgb565(40, 160, 70) : rgb565(30, 130, 60));
    }
  }
  // Tropical fish with Aquarium-style wagging forked tails
  for (uint8_t k = 0; k < 2; ++k) {
    int8_t dir = (k == 0) ? 1 : -1;
    float fx = fmodf(s * (8.0f + k * 5.0f) + k * 40.0f, 90.0f) - 13.0f;
    int16_t cx = static_cast<int16_t>((dir > 0) ? fx : MATRIX_SIZE - fx);
    int16_t cy = ((k == 0) ? 12 : 22) + static_cast<int16_t>(roundf(sinf(s * 2.0f + k * 3.0f)));
    int16_t wag = static_cast<int16_t>(roundf(sinf(s * 12.0f + k * 2.5f)));
    uint16_t body   = (k == 0) ? rgb565(255, 140, 30) : rgb565(255, 224, 48);
    uint16_t accent = (k == 0) ? rgb565(255, 224, 80) : rgb565(255, 100, 56);
    setFbPixel(cx + dir * 2, cy,     body);          // Nose
    setFbPixel(cx + dir,     cy - 1, body);          // Upper front
    setFbPixel(cx + dir,     cy,     COLOR_BLACK);   // Eye
    setFbPixel(cx + dir,     cy + 1, body);          // Lower front
    setFbPixel(cx,           cy - 1, accent);        // Dorsal stripe
    setFbPixel(cx,           cy,     body);          // Center body
    setFbPixel(cx,           cy + 1, body);          // Belly
    setFbPixel(cx - dir,     cy,     accent);        // Tail base
    setFbPixel(cx - dir * 2, cy - 1 + wag, accent);  // Wagging upper tail fin
    setFbPixel(cx - dir * 2, cy + 1 + wag, accent);  // Wagging lower tail fin
  }

  fadeToBlack(0.25f);

  // Doghouse resting on the seafloor; he stands on the roof in a fitted brass helmet
  int16_t oy = -2;
  renderDoghouse(0, oy);
  int16_t cx = HOUSE_CX, bottom = DOG_ROOF_Y + oy;
  int16_t sway = static_cast<int16_t>(roundf(sinf(s * 0.9f)));
  drawTail(cx - 3 + sway, bottom - 4, 1, 1.3f + 0.3f * sinf(s * 3.0f));
  // Draw Snoopy's standing body (rows 8..15) so ear/nose pixels never poke out,
  // then fit a compact 9x8 domed Mark V brass diving helmet onto his shoulders.
  const uint8_t bodyStart = 8;
  drawDogSprite(DOG_HIND + bodyStart, DOG_HIND_H - bodyStart, cx + sway, bottom, 1);
  static const char *const DIVE_HELMET[8] = {
    "....DDDD....",
    "...DHHBBDD..",
    "..DHBBDWGGD.",
    "..DBBBDGKGD.",
    "..DBBBDGGGD.",
    "..DDBBDDDD..",
    "...DDBBBD...",
    "...DBDDBD...",
  };
  const int16_t hLeft = cx + sway - 6;
  const int16_t hTop  = bottom - (DOG_HIND_H - 1);
  for (uint8_t r = 0; r < 8; ++r) {
    for (int16_t c = 0; c < 12; ++c) {
      uint16_t col;
      switch (DIVE_HELMET[r][c]) {
        case 'B': col = COLOR_BRASS;    break;
        case 'H': col = COLOR_BRASS_HI; break;
        case 'D': col = COLOR_BRASS_DK; break;
        case 'G': col = COLOR_GLASS;    break;
        case 'W': col = COLOR_WHITE;    break;
        case 'K': col = COLOR_BLACK;    break;
        default: continue;
      }
      setFbPixel(hLeft + c, hTop + r, col);
    }
  }
}

void SnoopyClockface::renderWestDream(float s)
{
  // Desert sunset with mesas, cacti and a tumbleweed
  for (int16_t y = 0; y < MATRIX_SIZE; ++y) {
    float t = fminf(1.0f, y / 46.0f);
    uint16_t col = rgb565(255, static_cast<uint8_t>(200 - 70 * t), static_cast<uint8_t>(120 - 60 * t));
    for (int16_t x = 0; x < MATRIX_SIZE; ++x) _fb[y * MATRIX_SIZE + x] = col;
  }
  fillCircle(14, 18, 5, rgb565(255, 240, 160), 255);
  int16_t scroll = static_cast<int16_t>(s * 4.0f);
  for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
    int16_t xx = (x + scroll) % 80;
    int16_t h = 0;
    if (xx >= 10 && xx < 12) h = (xx - 10) * 6;
    else if (xx >= 12 && xx < 30) h = 12;
    else if (xx >= 30 && xx < 32) h = (32 - xx) * 6;
    else if (xx >= 50 && xx < 52) h = (xx - 50) * 4;
    else if (xx >= 52 && xx < 64) h = 7;
    else if (xx >= 64 && xx < 66) h = (66 - xx) * 4;
    for (int16_t i = 0; i < h; ++i) setFbPixel(x, 45 - i, rgb565(160, 70, 50));
  }
  for (int16_t y = 46; y < MATRIX_SIZE; ++y) {
    uint16_t c = rgb565(225, static_cast<uint8_t>(175 - (y - 46) * 2), 100);
    for (int16_t x = 0; x < MATRIX_SIZE; ++x) _fb[y * MATRIX_SIZE + x] = c;
  }
  // Cacti whizzing by
  for (uint8_t k = 0; k < 3; ++k) {
    int16_t x = static_cast<int16_t>(70.0f - fmodf(s * 22.0f + k * 37.0f, 111.0f));
    uint16_t g = rgb565(50, 140, 60);
    for (int16_t i = 0; i < 7; ++i) setFbPixel(x, 51 - i, g);
    setFbPixel(x - 1, 47, g); setFbPixel(x - 2, 47, g); setFbPixel(x - 2, 46, g);
    setFbPixel(x + 1, 48, g); setFbPixel(x + 2, 48, g); setFbPixel(x + 2, 47, g);
  }
  // Tumbleweed
  int16_t tx = static_cast<int16_t>(70.0f - fmodf(s * 28.0f, 100.0f));
  int16_t ty = 50 - static_cast<int16_t>(fabsf(sinf(s * 6.0f)) * 3.0f);
  for (int16_t a = 0; a < 8; ++a) {
    float ang = a * PI_F / 4.0f + s * 6.0f;
    setFbPixel(tx + static_cast<int16_t>(roundf(cosf(ang) * 2.0f)),
               ty + static_cast<int16_t>(roundf(sinf(ang) * 2.0f)), rgb565(150, 100, 50));
  }

  fadeToBlack(0.25f);

  // Galloping doghouse
  int16_t oy = -4 - static_cast<int16_t>(roundf(fabsf(sinf(s * 6.0f)) * 3.0f));
  renderDoghouse(0, oy);
  int16_t seatY = DOG_ROOF_Y + oy;
  drawSeated(HOUSE_CX, seatY, SHORT_WEST);
  // Spinning lasso overhead
  int16_t top = seatY + DOG_PILOT_LEG_ROWS - (DOG_PILOT_H - 1);
  int16_t lx = HOUSE_CX + 3, ly = top - 6;
  uint16_t rope = rgb565(240, 220, 170);
  for (int16_t a = 0; a < 12; ++a) {
    float ang = a * PI_F / 6.0f + s * 9.0f;
    setFbPixel(lx + static_cast<int16_t>(roundf(cosf(ang) * 5.0f)),
               ly + static_cast<int16_t>(roundf(sinf(ang) * 1.5f)), rope);
  }
  drawLine(HOUSE_CX + 5, seatY - 6, lx + 1, ly + 1, rope, 255);
}

void SnoopyClockface::renderRaceDream(float s)
{
  // Racetrack: hills, curb, asphalt and a dashed line racing by
  renderSky();
  for (int16_t y = 30; y < 44; ++y) {
    for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
      int16_t xx = (x + static_cast<int16_t>(s * 12.0f)) % 23;
      uint16_t c = (y < 32 + (xx % 7) / 2) ? rgb565(110, 190, 90) : rgb565(70, 150, 60);
      _fb[y * MATRIX_SIZE + x] = c;
    }
  }
  int16_t fast = static_cast<int16_t>(s * 60.0f);
  for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
    setFbPixel(x, 44, (((x + fast) / 4) % 2) ? COLOR_WHITE : COLOR_RACE_RED);
    for (int16_t y = 45; y < MATRIX_SIZE; ++y) setFbPixel(x, y, rgb565(70, 70, 76));
    if (((x + fast) % 12) < 6) setFbPixel(x, 54, COLOR_WHITE);
  }
  // Checkered flag waving near the finish (scales with Demo Mode length)
  if (s > _shortLen * 0.82f) {
    for (int16_t y = 26; y <= 44; ++y) setFbPixel(56, y, rgb565(180, 180, 180));
    for (int16_t c = 0; c < 6; ++c) {
      int16_t wave = static_cast<int16_t>(roundf(sinf(s * 8.0f + c) * 0.6f));
      for (int16_t r = 0; r < 4; ++r) {
        setFbPixel(57 + c, 26 + r + wave, ((c + r) % 2) ? COLOR_BLACK : COLOR_WHITE);
      }
    }
  }

  fadeToBlack(0.25f);

  // Doghouse on wheels
  int16_t oy = -6 + ((fmodf(s, 0.2f) < 0.1f) ? 0 : 1);
  renderDoghouse(0, oy);
  for (int16_t k = 0; k < 2; ++k) {
    int16_t wx = (k == 0) ? HOUSE_CX - 7 : HOUSE_CX + 7;
    int16_t wy = GROUND_Y + oy + 3;
    fillCircle(wx, wy, 2, rgb565(20, 20, 20), 255);
    bool spoke = fmodf(s * 10.0f, 1.0f) < 0.5f;
    setFbPixel(wx + (spoke ? 1 : 0), wy + (spoke ? 0 : 1), rgb565(170, 170, 170));
    setFbPixel(wx, wy, rgb565(170, 170, 170));
  }
  drawSeated(HOUSE_CX, DOG_ROOF_Y + oy, SHORT_RACE);
}

void SnoopyClockface::renderShort(float s)
{
  const float fade = 0.8f;
  const float end = _shortLen;
  if (s < fade) {
    // Drifting off...
    renderYardScene(0);
    fadeToBlack(s / fade);
    return;
  }
  if (s >= end - fade) {
    // ...and waking back up on the roof
    renderYardScene(0);
    fadeToBlack(1.0f - (s - (end - fade)) / fade);
    return;
  }
  switch (_shortType) {
    case SHORT_SPACE: renderSpaceDream(s); break;
    case SHORT_SEA:   renderSeaDream(s);   break;
    case SHORT_WEST:  renderWestDream(s);  break;
    case SHORT_RACE:
    default:          renderRaceDream(s);  break;
  }
  renderParticles();
  if (s < fade * 2.0f) fadeToBlack(1.0f - (s - fade) / fade);
  else if (s > end - fade * 2.0f) fadeToBlack((s - (end - fade * 2.0f)) / fade);
}

// ===========================================================================
// Joe Cool goes to school (random hour 9am - 4pm, replacing a short daydream)
// ===========================================================================
uint8_t SnoopyClockface::schoolHourForDay(const TimeSnapshot &snap)
{
  // School-session hours (9am-4pm), excluding noon's hour-long Flying Ace
  static const uint8_t SCHOOL_HOURS[7] = {9, 10, 11, 13, 14, 15, 16};
  uint32_t h = static_cast<uint32_t>(snap.year) * 374761393U +
               static_cast<uint32_t>(snap.month) * 668265263U +
               static_cast<uint32_t>(snap.day) * 2147483647U;
  h ^= h >> 13;
  h *= 1274126177U;
  h ^= h >> 16;
  return SCHOOL_HOURS[h % 7];
}

bool SnoopyClockface::isSchoolTripTime(const TimeSnapshot &snap, float frac, float &elapsed) const
{
  if (snap.hour != schoolHourForDay(snap)) return false;
  // At 1pm, let the 15s Noon Flying Ace dream reveal finish first
  float startOffset = (snap.hour == 13) ? DREAM_FADE_IN_END_S : 0.0f;
  float e = snap.minute * 60.0f + snap.second + frac - startOffset;
  float totalS = SCHOOL_INTRO_S + SCHOOL_HALL_S + SCHOOL_OUTRO_S;
  if (e < 0.0f || e >= totalS) return false;
  elapsed = e;
  return true;
}

bool SnoopyClockface::isMealTime(const TimeSnapshot &snap, float frac,
                                 MealType &meal, float &elapsed) const
{
  float startOffset = 0.0f;
  if (snap.hour == 8) {
    meal = MEAL_BREAKFAST;
    startOffset = 0.0f;
  } else if (snap.hour == 13) {
    meal = MEAL_LUNCH;
    // After the 1pm dream reveal, and after Joe Cool if 1pm is today's school hour
    startOffset = DREAM_FADE_IN_END_S;
    if (schoolHourForDay(snap) == 13) {
      startOffset += SCHOOL_INTRO_S + SCHOOL_HALL_S + SCHOOL_OUTRO_S;
    }
  } else if (snap.hour == 18) {
    meal = MEAL_DINNER;
    startOffset = 0.0f;
  } else {
    return false;
  }
  float e = snap.minute * 60.0f + snap.second + frac - startOffset;
  if (e < 0.0f || e >= MEAL_DURATION_S) return false;
  elapsed = e;
  return true;
}

void SnoopyClockface::initSchoolHall()
{
  static const uint16_t BOOK_COLORS[6] = {
    rgb565(220, 56, 56), rgb565(240, 198, 48), rgb565(68, 176, 86),
    rgb565(76, 144, 232), rgb565(214, 106, 210), rgb565(242, 136, 44)
  };
  for (uint8_t i = 0; i < HALL_LOCKER_COUNT; ++i) {
    _lockers[i].openAmt = 0.0f;
    _lockers[i].bookColA = BOOK_COLORS[i % 6];
    _lockers[i].bookColB = BOOK_COLORS[(i + 2) % 6];
  }
  for (uint8_t i = 0; i < HALL_KID_COUNT; ++i) {
    _hallKids[i].active = false;
  }
  _hallLastKid = 255;
  _joeFace = 1;
  _joeAction = 0;
  _joeActionTimer = 0.0f;
  _joeCooldown = 0.6f;

  // Seed the hallway immediately so kids are visible right as the fade-in finishes
  spawnHallKid(true, 10.0f);
  spawnHallKid(false, 2.0f);
  _hallSpawnTimer = 1.6f;
}

void SnoopyClockface::spawnHallKid(bool forceLocker, float startOffset)
{
  static const VisitorType HALL_KID_POOL[] = {
    VISITOR_STARE,        // Charlie Brown
    VISITOR_SALLY,        // Sally Brown
    VISITOR_TEDDY,        // Linus Van Pelt
    VISITOR_LUCY_HUG,     // Lucy Van Pelt
    VISITOR_STINKY,       // Pig-Pen
    VISITOR_SKATER,       // Peppermint Patty
    VISITOR_PIANO,        // Schroeder
    VISITOR_PATTY_MARCIE  // Marcie
  };
  static const uint8_t POOL_COUNT = sizeof(HALL_KID_POOL) / sizeof(HALL_KID_POOL[0]);
  static const uint16_t BOOK_COLS[5] = {
    rgb565(230, 60, 60), rgb565(245, 206, 42), rgb565(62, 184, 88),
    rgb565(78, 150, 240), rgb565(220, 110, 215)
  };

  int slot = -1;
  for (uint8_t i = 0; i < HALL_KID_COUNT; ++i) {
    if (!_hallKids[i].active) {
      slot = i;
      break;
    }
  }
  if (slot < 0) return;

  // Pick a kid that isn't currently on screen and wasn't the last spawned
  uint8_t pick = 0;
  for (uint8_t tries = 0; tries < 12; ++tries) {
    uint8_t cand = static_cast<uint8_t>(random(0, POOL_COUNT));
    if (cand == _hallLastKid) continue;
    bool inUse = false;
    for (uint8_t i = 0; i < HALL_KID_COUNT; ++i) {
      if (_hallKids[i].active && _hallKids[i].type == HALL_KID_POOL[cand]) {
        inUse = true;
        break;
      }
    }
    if (!inUse) {
      pick = cand;
      break;
    }
  }
  _hallLastKid = pick;

  // Find an unoccupied locker (never locker 2, where Joe Cool leans)
  int8_t freeLockers[HALL_LOCKER_COUNT];
  uint8_t freeCount = 0;
  for (int8_t l = 0; l < HALL_LOCKER_COUNT; ++l) {
    if (l == 2) continue;
    bool taken = false;
    for (uint8_t i = 0; i < HALL_KID_COUNT; ++i) {
      if (_hallKids[i].active && _hallKids[i].usesLocker && _hallKids[i].lockerIdx == l) {
        taken = true;
        break;
      }
    }
    if (!taken && _lockers[l].openAmt < 0.05f) {
      freeLockers[freeCount++] = l;
    }
  }

  bool usesLocker = (freeCount > 0) && (forceLocker || random(0, 100) < 62);
  int8_t dir = (random(0, 2) == 0) ? 1 : -1;

  HallKid &k = _hallKids[slot];
  k.active = true;
  k.type = HALL_KID_POOL[pick];
  k.dir = dir;
  k.face = dir;
  k.x = (dir > 0) ? (-6.0f + startOffset) : (static_cast<float>(MATRIX_SIZE + 6) - startOffset);
  k.speed = randFloat(10.5f, 13.5f);
  k.walkPhase = randFloat(0.0f, 3.0f);
  k.usesLocker = usesLocker;
  k.lockerIdx = usesLocker ? freeLockers[random(0, freeCount)] : -1;
  k.stage = 0;
  k.timer = 0.0f;
  k.hasBook = !usesLocker && (random(0, 100) < 55);
  k.bookCol = BOOK_COLS[random(0, 5)];
}

void SnoopyClockface::updateSchoolHall(float dt)
{
  _hallSpawnTimer -= dt;
  if (_hallSpawnTimer <= 0.0f) {
    spawnHallKid();
    _hallSpawnTimer = randFloat(1.9f, 3.6f);
  }

  for (uint8_t i = 0; i < HALL_KID_COUNT; ++i) {
    HallKid &k = _hallKids[i];
    if (!k.active) continue;

    if (!k.usesLocker) {
      // Walks straight through the schoolhouse, completely ignoring Joe Cool
      k.x += k.dir * k.speed * dt;
      k.walkPhase += dt * 6.5f;
      if (k.x < -10.0f || k.x > MATRIX_SIZE + 10.0f) {
        k.active = false;
      }
      continue;
    }

    const float lockerCx = 6.0f + k.lockerIdx * 10.0f;
    // Lockers 0-1 hinge left (kid faces left); lockers 3-5 hinge right (kid faces right),
    // standing squarely in front of their locker (clear of both Joe Cool and swinging doors).
    const bool rightHinge = (k.lockerIdx >= 3);
    const float stopX = lockerCx;

    switch (k.stage) {
      case 0: {
        // Walk to their locker
        float dx = stopX - k.x;
        int8_t moveDir = (dx >= 0.0f) ? 1 : -1;
        k.face = moveDir;
        k.x += moveDir * k.speed * dt;
        k.walkPhase += dt * 6.5f;
        if ((moveDir > 0 && k.x >= stopX) || (moveDir < 0 && k.x <= stopX)) {
          k.x = stopX;
          k.face = rightHinge ? 1 : -1; // face their locker door
          k.stage = 1;
          k.timer = 0.0f;
        }
        break;
      }
      case 1: {
        // Opening locker door
        k.timer += dt;
        float u = clamp01(k.timer / 0.45f);
        _lockers[k.lockerIdx].openAmt = smoothstep01(u);
        if (u >= 1.0f) {
          k.stage = 2;
          k.timer = 0.0f;
        }
        break;
      }
      case 2: {
        // Looking inside locker & swapping a schoolbook
        float prevT = k.timer;
        k.timer += dt;
        if (prevT < 0.85f && k.timer >= 0.85f) {
          k.hasBook = !k.hasBook;
          if (k.hasBook) {
            k.bookCol = _lockers[k.lockerIdx].bookColA;
          }
        }
        if (k.timer >= 1.85f) {
          k.stage = 3;
          k.timer = 0.0f;
        }
        break;
      }
      case 3: {
        // Closing locker door
        k.timer += dt;
        float u = clamp01(k.timer / 0.4f);
        _lockers[k.lockerIdx].openAmt = 1.0f - smoothstep01(u);
        if (u >= 1.0f) {
          _lockers[k.lockerIdx].openAmt = 0.0f;
          k.stage = 4;
          k.timer = 0.0f;
          // Continue across the hallway (never stopping for Joe Cool)
          k.face = k.dir;
        }
        break;
      }
      case 4:
      default: {
        k.x += k.dir * k.speed * dt;
        k.walkPhase += dt * 6.5f;
        if (k.x < -10.0f || k.x > MATRIX_SIZE + 10.0f) {
          k.active = false;
        }
        break;
      }
    }
  }

  // Joe Cool tries to get kids' attention as they walk past or use nearby lockers
  if (_joeCooldown > 0.0f) _joeCooldown -= dt;

  if (_joeAction == 0) {
    if (_joeCooldown <= 0.0f) {
      float bestDist = 19.0f;
      int bestIdx = -1;
      for (uint8_t i = 0; i < HALL_KID_COUNT; ++i) {
        if (!_hallKids[i].active) continue;
        float d = fabsf(_hallKids[i].x - static_cast<float>(JOE_HALL_X));
        if (d < bestDist) {
          bestDist = d;
          bestIdx = i;
        }
      }
      if (bestIdx >= 0) {
        _joeFace = (_hallKids[bestIdx].x >= static_cast<float>(JOE_HALL_X)) ? 1 : -1;
        _joeAction = (random(0, 2) == 0) ? 1 : 2;
        _joeActionTimer = 0.0f;
        if (_joeAction == 1) {
          spawnParticle(P_NOTE, JOE_HALL_X + _joeFace * 5.0f, JOE_HALL_Y - 17.0f,
                        _joeFace * 2.5f, -5.0f, 1.3f, COLOR_BANG);
        } else {
          spawnParticle(P_SPARK, JOE_HALL_X + _joeFace * 2.0f, JOE_HALL_Y - 14.0f,
                        0.0f, -2.5f, 0.8f, COLOR_WHITE);
        }
      }
    }
  } else if (_joeAction == 1 || _joeAction == 2) {
    float prevT = _joeActionTimer;
    _joeActionTimer += dt;
    if (prevT < 0.55f && _joeActionTimer >= 0.55f) {
      spawnParticle(P_SPARK, JOE_HALL_X + _joeFace * 1.0f, JOE_HALL_Y - 13.0f,
                    0.0f, -2.0f, 0.65f, COLOR_WHITE);
    }
    if (_joeActionTimer >= 1.45f) {
      // Completely ignored! Deadpan "..." reaction
      _joeAction = 3;
      _joeActionTimer = 0.0f;
      spawnParticle(P_DOTS, JOE_HALL_X - 2.0f, JOE_HALL_Y - 19.0f,
                    0.0f, -1.5f, 1.4f, COLOR_DOTS);
    }
  } else {
    _joeActionTimer += dt;
    if (_joeActionTimer >= 1.25f) {
      _joeAction = 0;
      _joeActionTimer = 0.0f;
      _joeCooldown = 1.5f;
    }
  }
}

void SnoopyClockface::updateSchool(float dt, float e)
{
  const float hallStart = SCHOOL_INTRO_S;
  const float outroStart = hallStart + _schoolHallLen;

  // If the face was selected mid-scene, don't fire stale earlier one-shot FX
  if (_schoolPrevElapsed < 0.0f && e > 1.0f) {
    _schoolPrevElapsed = e;
  }
  auto crossed = [&](float t) -> bool {
    return _schoolPrevElapsed < t && e >= t;
  };

  if (e < hallStart) {
    // Intro: wake up, enter doghouse, put on Joe Cool outfit, walk to school
    if (crossed(0.0f)) {
      spawnParticle(P_BANG, HOUSE_CX + 1.0f, DOG_ROOF_Y - 17.0f, 0.0f, -2.5f, 1.1f, COLOR_BANG);
    }
    if (crossed(3.4f) || crossed(3.9f) || crossed(4.35f)) {
      _shakeTimer = 0.14f;
      spawnParticle(P_POW, HOUSE_CX + randFloat(-3.0f, 3.0f), GROUND_Y - 6.0f,
                    0.0f, -2.0f, 0.35f, COLOR_WHITE);
      spawnParticle(P_SPARK, HOUSE_CX + randFloat(-5.0f, 5.0f), GROUND_Y - 11.0f,
                    0.0f, -3.5f, 0.65f, COLOR_BANG);
    }
    if (crossed(6.25f)) {
      // Cool sunglasses glint before strutting off to school
      spawnParticle(P_SPARK, 13.0f, GROUND_Y - 13.0f, 0.0f, -2.0f, 0.7f, COLOR_WHITE);
    }
  } else if (e < outroStart) {
    if (crossed(hallStart)) {
      for (uint8_t i = 0; i < PARTICLE_COUNT; ++i) _particles[i].type = P_NONE;
      initSchoolHall();
    }
    updateSchoolHall(dt);
  } else {
    if (crossed(outroStart)) {
      for (uint8_t i = 0; i < PARTICLE_COUNT; ++i) _particles[i].type = P_NONE;
    }
    const float ot = e - outroStart;
    auto crossedOut = [&](float t) -> bool {
      return (_schoolPrevElapsed - outroStart) < t && ot >= t;
    };
    if (crossedOut(0.6f)) {
      // Thrown right out the front doors of the school!
      const float doorScreenX = SCHOOL_DOOR_WORLD_X - SCHOOL_CAM_MAX;
      spawnParticle(P_POW, doorScreenX - 2.0f, GROUND_Y - 10.0f, -4.0f, -2.0f, 0.45f, COLOR_POW);
      spawnParticle(P_BANG, doorScreenX - 4.0f, GROUND_Y - 18.0f, -2.0f, -3.0f, 0.9f, COLOR_BANG);
    }
    if (crossedOut(1.5f)) {
      // Landing dust puff on the sidewalk/grass
      spawnParticle(P_SMOKE, 18.0f, GROUND_Y - 1.0f, -4.0f, -2.0f, 0.8f, COLOR_DUST);
      spawnParticle(P_SMOKE, 21.0f, GROUND_Y - 1.0f, 3.0f, -1.5f, 0.7f, COLOR_DUST);
    }
    if (crossedOut(3.15f) || crossedOut(3.55f)) {
      // Tucking the Joe Cool outfit back into his white fur
      spawnParticle(P_SPARK, 18.0f + randFloat(-3.0f, 3.0f), GROUND_Y - 8.0f,
                    randFloat(-2.0f, 2.0f), -4.0f, 0.6f, COLOR_WHITE);
    }
    if (crossedOut(3.9f)) {
      spawnParticle(P_DOTS, 16.0f, GROUND_Y - 19.0f, 0.0f, -1.5f, 1.4f, COLOR_DOTS);
    }
    if (crossedOut(13.3f)) {
      spawnParticle(P_Z, HOUSE_CX - 5.0f, DOG_ROOF_Y - 11.0f, -1.0f, -4.0f, 2.4f, COLOR_Z);
    }
  }

  _schoolPrevElapsed = e;
}

void SnoopyClockface::drawSchoolBuilding(int16_t leftX, float doorOpen)
{
  // Classic red-brick elementary schoolhouse: 42px wide (leftX .. leftX+41)
  const int16_t wallL = leftX + 2;
  const int16_t wallR = leftX + 39;
  const int16_t centerX = leftX + 21;

  // Bell cupola & golden school bell on the peak
  for (int16_t y = 10; y <= 15; ++y) {
    for (int16_t x = centerX - 3; x <= centerX + 3; ++x) {
      bool post = (x == centerX - 3 || x == centerX + 3 || y == 15);
      setFbPixel(x, y, post ? COLOR_STONE_TRIM : COLOR_SCHOOL_ROOF2);
    }
  }
  // Cupola mini peaked cap
  for (int16_t i = 0; i < 4; ++i) {
    for (int16_t x = centerX - (3 - i); x <= centerX + (3 - i); ++x) {
      setFbPixel(x, 9 - i, COLOR_SCHOOL_ROOF);
    }
  }
  setFbPixel(centerX, 12, COLOR_BRASS_HI);
  setFbPixel(centerX, 13, COLOR_BRASS);
  setFbPixel(centerX - 1, 13, COLOR_BRASS_DK);
  setFbPixel(centerX + 1, 13, COLOR_BRASS_DK);

  // Peaked main roof (y = 15..23)
  for (int16_t y = 15; y <= 23; ++y) {
    int16_t inset = (23 - y) * 2;
    int16_t rxL = leftX + inset;
    int16_t rxR = leftX + 41 - inset;
    if (rxL > rxR) continue;
    for (int16_t x = rxL; x <= rxR; ++x) {
      uint16_t col = (y == 23) ? COLOR_STONE_TRIM
                   : ((y % 2) ? COLOR_SCHOOL_ROOF : COLOR_SCHOOL_ROOF2);
      setFbPixel(x, y, col);
    }
  }

  // Red brick facade (y = 24..51)
  for (int16_t y = 24; y <= 51; ++y) {
    for (int16_t x = wallL; x <= wallR; ++x) {
      uint16_t col = COLOR_BRICK;
      if (x == wallL || x == wallR) {
        col = COLOR_BRICK_DK;
      } else if ((y % 3 == 0) || (((x + (y / 3) * 2) % 5) == 0)) {
        col = COLOR_BRICK_DK;
      }
      setFbPixel(x, y, col);
    }
  }

  // Pale limestone frieze + crisp "SCHOOL" sign (y = 25..31)
  for (int16_t y = 25; y <= 31; ++y) {
    for (int16_t x = leftX + 7; x <= leftX + 35; ++x) {
      bool border = (y == 25 || y == 31 || x == leftX + 7 || x == leftX + 35);
      setFbPixel(x, y, border ? COLOR_STONE_DK : COLOR_STONE_TRIM);
    }
  }
  drawGlyph(SCHOOL_SIGN, 5, leftX + 10, 26, rgb565(46, 20, 16), 255);

  // Flanking tall multi-pane school windows
  const int16_t winXs[2] = {
    static_cast<int16_t>(leftX + 4),
    static_cast<int16_t>(leftX + 31)
  };
  for (uint8_t w = 0; w < 2; ++w) {
    int16_t wx = winXs[w];
    for (int16_t y = 34; y <= 44; ++y) {
      for (int16_t x = wx; x <= wx + 6; ++x) {
        bool frame = (x == wx || x == wx + 6 || y == 34 || y == 44 ||
                      x == wx + 3 || y == 39);
        uint16_t col = frame ? COLOR_STONE_TRIM
                             : ((y < 39) ? COLOR_SCHOOL_WIN : COLOR_SCHOOL_WIN2);
        setFbPixel(x, y, col);
      }
    }
  }

  // Double entrance doors (centerX - 5 .. centerX + 5, y = 35..50)
  const int16_t doorL = centerX - 5;
  const int16_t doorR = centerX + 5;
  // Stone doorway frame
  for (int16_t y = 34; y <= 50; ++y) {
    setFbPixel(doorL - 1, y, COLOR_STONE_TRIM);
    setFbPixel(doorR + 1, y, COLOR_STONE_TRIM);
  }
  for (int16_t x = doorL - 1; x <= doorR + 1; ++x) {
    setFbPixel(x, 34, COLOR_STONE_TRIM);
  }
  // Dark interior behind doors
  for (int16_t y = 35; y <= 50; ++y) {
    for (int16_t x = doorL; x <= doorR; ++x) {
      setFbPixel(x, y, COLOR_LOCKER_IN);
    }
  }
  // Swinging double door leaves (each 5px wide when closed, retracting outward as doorOpen -> 1)
  int16_t leafW = static_cast<int16_t>(roundf(5.0f * (1.0f - clamp01(doorOpen))));
  if (leafW > 0) {
    for (int16_t y = 35; y <= 50; ++y) {
      for (int16_t i = 0; i < leafW; ++i) {
        bool border = (y == 35 || y == 50 || i == 0 || i == leafW - 1);
        uint16_t col = border ? COLOR_DOOR_DK : COLOR_DOOR;
        setFbPixel(doorL + i, y, col);
        setFbPixel(doorR - i, y, col);
      }
    }
    if (leafW >= 3) {
      // Brass door handles
      setFbPixel(doorL + leafW - 2, 43, COLOR_BRASS_HI);
      setFbPixel(doorR - leafW + 2, 43, COLOR_BRASS_HI);
    }
  }

  // Stone entrance steps
  for (int16_t x = doorL - 2; x <= doorR + 2; ++x) {
    setFbPixel(x, 51, COLOR_STONE_TRIM);
    setFbPixel(x, 52, COLOR_STONE_DK);
  }
}

void SnoopyClockface::renderSchoolOutside(float camX, float doorOpen)
{
  const int16_t camXi = static_cast<int16_t>(roundf(camX));
  renderSky();

  // Open grass extending smoothly from the sky horizon
  for (int16_t y = GRASS_TOP_Y; y < MATRIX_SIZE; ++y) {
    float t = static_cast<float>(y - GRASS_TOP_Y) / static_cast<float>(MATRIX_SIZE - 1 - GRASS_TOP_Y);
    uint16_t col = blend565(COLOR_GRASS_TOP, COLOR_GRASS_BOT, clampU8(t * 255.0f));
    for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
      _fb[y * MATRIX_SIZE + x] = col;
    }
  }
  for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
    if (((x + camXi) % 3) == 0) {
      setFbPixel(x, GRASS_TOP_Y - 1, COLOR_GRASS_TOP);
    }
  }

  // Original yard tufts (pixel-for-pixel identical to renderYard at camX = 0)
  static const uint16_t FLOWERS[3] = {
    rgb565(255, 240, 80), rgb565(255, 255, 255), rgb565(255, 120, 170)
  };
  for (uint8_t i = 0; i < TUFT_COUNT; ++i) {
    const Tuft &t = _tufts[i];
    int16_t sx = t.x - camXi;
    if (sx < -2 || sx >= MATRIX_SIZE + 2) continue;
    if (t.kind == 0) {
      setFbPixel(sx, t.y, COLOR_GRASS_DK);
      setFbPixel(sx + 1, t.y - 1, COLOR_GRASS_DK);
    } else if (t.kind == 1) {
      setFbPixel(sx, t.y, COLOR_GRASS_LT);
    } else {
      setFbPixel(sx, t.y, FLOWERS[t.kind - 2]);
    }
  }

  // Neighborhood picket fence along the middle stretch (world x = 66..126)
  for (int16_t wx = 66; wx <= 126; ++wx) {
    int16_t sx = wx - camXi;
    if (sx < 0 || sx >= MATRIX_SIZE) continue;
    setFbPixel(sx, GRASS_TOP_Y - 4, COLOR_FENCE_SH);
    setFbPixel(sx, GRASS_TOP_Y - 1, COLOR_FENCE_SH);
    if ((wx % 4) == 0) {
      for (int16_t y = GRASS_TOP_Y - 6; y <= GRASS_TOP_Y; ++y) {
        setFbPixel(sx, y, COLOR_FENCE);
      }
      setFbPixel(sx + 1, GRASS_TOP_Y - 5, COLOR_FENCE_SH);
      setFbPixel(sx + 1, GRASS_TOP_Y - 4, COLOR_FENCE_SH);
      setFbPixel(sx + 1, GRASS_TOP_Y - 3, COLOR_FENCE_SH);
      setFbPixel(sx + 1, GRASS_TOP_Y - 2, COLOR_FENCE_SH);
      setFbPixel(sx + 1, GRASS_TOP_Y - 1, COLOR_FENCE_SH);
      setFbPixel(sx + 1, GRASS_TOP_Y,     COLOR_FENCE_SH);
    }
  }

  // Leafy neighborhood trees between the backyard and the schoolhouse
  static const int16_t TREE_WX[2] = {80, 114};
  for (uint8_t i = 0; i < 2; ++i) {
    int16_t tx = TREE_WX[i] - camXi;
    if (tx < -12 || tx >= MATRIX_SIZE + 12) continue;
    for (int16_t y = GRASS_TOP_Y - 12; y <= GRASS_TOP_Y + 1; ++y) {
      setFbPixel(tx - 1, y, COLOR_TRUNK);
      setFbPixel(tx,     y, COLOR_TRUNK);
      setFbPixel(tx + 1, y, COLOR_TRUNK);
    }
    fillCircle(tx, GRASS_TOP_Y - 16, 7, COLOR_LEAF, 255);
    fillCircle(tx - 4, GRASS_TOP_Y - 13, 5, COLOR_LEAF, 255);
    fillCircle(tx + 4, GRASS_TOP_Y - 13, 5, COLOR_LEAF, 255);
    fillCircle(tx - 2, GRASS_TOP_Y - 19, 4, COLOR_LEAF_HI, 255);
  }

  // Concrete sidewalk leading up to the schoolhouse (world x = 112..192)
  for (int16_t wx = 112; wx <= 192; ++wx) {
    int16_t sx = wx - camXi;
    if (sx < 0 || sx >= MATRIX_SIZE) continue;
    bool seam = ((wx % 10) == 0);
    setFbPixel(sx, GROUND_Y - 1, COLOR_SIDEWALK_DK);
    setFbPixel(sx, GROUND_Y,     seam ? COLOR_SIDEWALK_DK : COLOR_SIDEWALK);
    setFbPixel(sx, GROUND_Y + 1, seam ? COLOR_SIDEWALK_DK : COLOR_SIDEWALK);
    setFbPixel(sx, GROUND_Y + 2, COLOR_SIDEWALK_DK);
  }

  // Match renderYardScene's exact backdrop dim & warm/cool sky tint
  float backdropDim = (_skyMode == SKY_MIDDAY) ? 0.36f : 0.42f;
  fadeToBlack(backdropDim);
  if (_skyMode == SKY_SUNRISE || _skyMode == SKY_LOWSUN || _skyMode == SKY_SUNSET) {
    uint16_t tint;
    uint8_t alpha;
    switch (_skyMode) {
      case SKY_SUNRISE: tint = rgb565(255, 150, 120); alpha = 35; break;
      case SKY_LOWSUN:  tint = rgb565(255, 190, 90);  alpha = 30; break;
      case SKY_SUNSET:
      default:          tint = rgb565(140, 50, 60);   alpha = 65; break;
    }
    for (int16_t i = 0; i < MATRIX_SIZE * MATRIX_SIZE; ++i) {
      _fb[i] = blend565(_fb[i], tint, alpha);
    }
  }

  // Schoolhouse building (offscreen to the right at camX=0)
  int16_t schoolLeft = SCHOOL_WORLD_LEFT - camXi;
  if (schoolLeft < MATRIX_SIZE + 4 && schoolLeft + 44 > -4) {
    drawSchoolBuilding(schoolLeft, doorOpen);
  }
}

void SnoopyClockface::renderSchoolHall()
{
  // Upper hallway wall (y = 0..15)
  for (int16_t y = 0; y < 16; ++y) {
    uint8_t blendA = static_cast<uint8_t>((y * 255) / 15);
    uint16_t col = blend565(COLOR_HALL_WALL, COLOR_HALL_WALL_LO, blendA);
    for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
      _fb[y * MATRIX_SIZE + x] = col;
    }
  }
  // Overhead hallway lights with gentle downward glow
  const int16_t lightXs[2] = {16, 48};
  for (uint8_t l = 0; l < 2; ++l) {
    int16_t lx = lightXs[l];
    for (int16_t x = lx - 4; x <= lx + 4; ++x) {
      setFbPixel(x, 1, rgb565(230, 232, 218));
      blendFbPixel(x, 2, rgb565(200, 210, 200), 90);
      blendFbPixel(x, 3, rgb565(180, 190, 190), 40);
    }
  }
  // Left hallway notice/chalkboard & right EXIT sign up high
  for (int16_t y = 5; y <= 11; ++y) {
    for (int16_t x = 4; x <= 14; ++x) {
      bool edge = (x == 4 || x == 14 || y == 5 || y == 11);
      setFbPixel(x, y, edge ? COLOR_TRUNK : rgb565(34, 72, 48));
    }
  }
  setFbPixel(6, 7, COLOR_STONE_TRIM);
  setFbPixel(7, 7, COLOR_STONE_TRIM);
  setFbPixel(9, 7, COLOR_STONE_TRIM);
  setFbPixel(6, 9, COLOR_STONE_TRIM);
  setFbPixel(8, 9, COLOR_STONE_TRIM);
  setFbPixel(10, 9, COLOR_STONE_TRIM);
  for (int16_t y = 6; y <= 9; ++y) {
    for (int16_t x = 51; x <= 58; ++x) {
      setFbPixel(x, y, (y == 6 || y == 9 || x == 51 || x == 58) ? COLOR_HALL_TRIM : rgb565(150, 32, 32));
    }
  }
  setFbPixel(53, 7, COLOR_WHITE);
  setFbPixel(55, 7, COLOR_WHITE);
  setFbPixel(56, 8, COLOR_WHITE);

  // Classic round school wall clock centered above the lockers
  const int16_t clkX = 32, clkY = 7;
  fillCircle(clkX, clkY, 4, COLOR_HALL_TRIM, 255);
  fillCircle(clkX, clkY, 3, rgb565(214, 210, 196), 255);
  float hrAng = (_skyHour / 12.0f) * 2.0f * PI_F - PI_F * 0.5f;
  float minAng = fmodf(_skyHour, 1.0f) * 2.0f * PI_F - PI_F * 0.5f;
  setFbPixel(clkX, clkY, COLOR_BLACK);
  setFbPixel(clkX + static_cast<int16_t>(roundf(cosf(hrAng) * 1.6f)),
             clkY + static_cast<int16_t>(roundf(sinf(hrAng) * 1.6f)), COLOR_BLACK);
  setFbPixel(clkX + static_cast<int16_t>(roundf(cosf(minAng) * 2.5f)),
             clkY + static_cast<int16_t>(roundf(sinf(minAng) * 2.5f)), COLOR_BLACK);

  // Locker bank backdrop & top cornice (y = 16..45)
  for (int16_t y = 16; y <= 45; ++y) {
    for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
      _fb[y * MATRIX_SIZE + x] = COLOR_HALL_TRIM;
    }
  }

  // Pass 1: closed lockers & open locker interiors
  for (uint8_t i = 0; i < HALL_LOCKER_COUNT; ++i) {
    int16_t lx = 2 + i * 10;
    bool open = (_lockers[i].openAmt > 0.05f);
    if (!open) {
      for (int16_t y = 17; y <= 43; ++y) {
        for (int16_t x = lx; x <= lx + 8; ++x) {
          uint16_t col = COLOR_LOCKER;
          if (x == lx || y == 17) col = COLOR_LOCKER_HI;
          else if (x == lx + 8 || y == 43) col = COLOR_LOCKER_DK;
          setFbPixel(x, y, col);
        }
      }
      // Top louver vents
      for (int16_t x = lx + 2; x <= lx + 6; ++x) {
        setFbPixel(x, 19, COLOR_LOCKER_DK);
        setFbPixel(x, 21, COLOR_LOCKER_DK);
      }
      // Locker latch handle (opposite the hinge side)
      int16_t handleX = (i >= 3) ? (lx + 1) : (lx + 7);
      setFbPixel(handleX, 30, COLOR_STONE_TRIM);
      setFbPixel(handleX, 31, COLOR_STONE_DK);
    } else {
      // Open locker dark interior + shelves + colorful books
      for (int16_t y = 17; y <= 43; ++y) {
        for (int16_t x = lx; x <= lx + 8; ++x) {
          bool rim = (x == lx || x == lx + 8 || y == 17 || y == 43);
          setFbPixel(x, y, rim ? COLOR_LOCKER_DK : COLOR_LOCKER_IN);
        }
      }
      for (int16_t x = lx + 1; x <= lx + 7; ++x) {
        setFbPixel(x, 25, COLOR_LOCKER_DK);
        setFbPixel(x, 35, COLOR_LOCKER_DK);
      }
      // Stacked books inside the locker
      for (int16_t y = 21; y <= 24; ++y) {
        setFbPixel(lx + 2, y, _lockers[i].bookColA);
        setFbPixel(lx + 3, y, _lockers[i].bookColA);
        setFbPixel(lx + 5, y, _lockers[i].bookColB);
        setFbPixel(lx + 6, y, COLOR_STONE_TRIM);
      }
      for (int16_t x = lx + 2; x <= lx + 6; ++x) {
        setFbPixel(x, 34, _lockers[i].bookColB);
        setFbPixel(x, 33, _lockers[i].bookColA);
      }
    }
  }

  // Pass 2: swinging locker doors drawn on top of neighboring locker edge
  for (uint8_t i = 0; i < HALL_LOCKER_COUNT; ++i) {
    if (_lockers[i].openAmt <= 0.05f) continue;
    int16_t lx = 2 + i * 10;
    bool rightHinge = (i >= 3);
    int16_t hingeX = rightHinge ? (lx + 8) : lx;
    int16_t swingDir = rightHinge ? 1 : -1;
    int16_t swingW = 1 + static_cast<int16_t>(roundf(_lockers[i].openAmt * 3.0f));
    for (int16_t y = 17; y <= 43; ++y) {
      for (int16_t d = 0; d <= swingW; ++d) {
        int16_t dx = hingeX + swingDir * d;
        uint16_t col = (d == swingW) ? COLOR_LOCKER_HI
                     : (d == 0)      ? COLOR_LOCKER_DK
                                     : COLOR_LOCKER;
        setFbPixel(dx, y, col);
      }
    }
  }

  // Hallway tiled floor (y = 46..63)
  for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
    setFbPixel(x, 45, COLOR_HALL_TRIM);
  }
  for (int16_t y = 46; y < MATRIX_SIZE; ++y) {
    int16_t tileRow = (y - 46) / 4;
    for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
      int16_t tileCol = x / 8;
      _fb[y * MATRIX_SIZE + x] = ((tileRow + tileCol) % 2 == 0) ? COLOR_FLOOR_A : COLOR_FLOOR_B;
    }
  }

  auto drawHallKid = [&](const HallKid &k, int16_t footY) {
    int16_t kx = static_cast<int16_t>(roundf(k.x));
    bool walking = !k.usesLocker || (k.stage == 0 || k.stage == 4);
    bool armFwd = k.usesLocker && (k.stage == 1 || k.stage == 2 || k.stage == 3);
    drawKid(kx, footY, k.face, k.type, k.walkPhase, walking, false, false, armFwd);
    // Schoolbook held against chest/arm
    if (k.hasBook) {
      int16_t bob = (walking && (static_cast<int>(k.walkPhase) % 2 == 0)) ? 1 : 0;
      int16_t bx = kx + k.face * 3;
      int16_t by = footY - 8 + bob;
      for (int16_t r = 0; r < 4; ++r) {
        setFbPixel(bx, by + r, k.bookCol);
        setFbPixel(bx + k.face, by + r, (r == 1 || r == 2) ? COLOR_WHITE : k.bookCol);
      }
    }
    // Subtle dust motes around Pig-Pen
    if (k.type == VISITOR_STINKY) {
      for (uint8_t d = 0; d < 4; ++d) {
        float ang = _animTime * (3.0f + d * 0.7f) + d * 1.5f;
        int16_t ox = static_cast<int16_t>(roundf(cosf(ang) * 5.0f));
        int16_t oy = -3 - static_cast<int16_t>(d * 4);
        blendFbPixel(kx + ox, footY + oy, COLOR_DUST, 175);
      }
    }
  };

  // Back layer: kids currently opening/using/closing lockers (y = 50)
  for (uint8_t i = 0; i < HALL_KID_COUNT; ++i) {
    const HallKid &k = _hallKids[i];
    if (!k.active) continue;
    if (k.usesLocker && (k.stage == 1 || k.stage == 2 || k.stage == 3)) {
      drawHallKid(k, 50);
    }
  }

  // Joe Cool leaning against Locker 2 (x = 26, y = 50), trying to get attention
  {
    int16_t jx = JOE_HALL_X;
    int16_t jy = JOE_HALL_Y;
    const char *const *spr = DOG_JOE_LEAN;
    if (_joeAction == 1) {
      spr = DOG_JOE_WAVE;
      jy -= static_cast<int16_t>(roundf(sinf(clamp01(_joeActionTimer / 0.5f) * PI_F) * 1.5f));
    } else if (_joeAction == 2) {
      // Cool swagger dance/bounce trying to impress passing kids
      bool step = fmodf(_joeActionTimer, 0.36f) < 0.18f;
      spr = step ? DOG_JOE_STAND : DOG_JOE_WALK_B;
      jy -= static_cast<int16_t>(roundf(fabsf(sinf(_joeActionTimer * 7.5f)) * 2.0f));
    } else if (_joeAction == 3) {
      spr = DOG_JOE_STAND;
    }
    drawTail(jx - _joeFace * 3, jy - 4, _joeFace,
             (_joeAction == 3) ? 1.0f : (1.3f + 0.35f * sinf(_animTime * 8.0f)));
    drawDogSprite(spr, DOG_HIND_H, jx, jy, _joeFace);
  }

  // Front layer: kids walking through the schoolhouse hallway (y = 52)
  for (uint8_t i = 0; i < HALL_KID_COUNT; ++i) {
    const HallKid &k = _hallKids[i];
    if (!k.active) continue;
    if (!k.usesLocker || k.stage == 0 || k.stage == 4) {
      drawHallKid(k, GROUND_Y);
    }
  }
}

void SnoopyClockface::renderSchool(float e)
{
  const float hallStart = SCHOOL_INTRO_S;
  const float outroStart = hallStart + _schoolHallLen;
  int16_t houseShakeX = (_shakeTimer > 0.0f)
                      ? ((fmodf(_shakeTimer, 0.07f) < 0.035f) ? 1 : -1)
                      : 0;

  if (e >= hallStart && e < outroStart) {
    float ht = e - hallStart;
    renderSchoolHall();
    renderParticles();
    if (ht < 0.6f) {
      fadeToBlack(1.0f - ht / 0.6f);
    } else if (ht > _schoolHallLen - 0.6f) {
      fadeToBlack((ht - (_schoolHallLen - 0.6f)) / 0.6f);
    }
    return;
  }

  float camX = 0.0f;
  float doorOpen = 0.0f;
  float dogWorldX = static_cast<float>(HOUSE_CX);
  float dogY = static_cast<float>(DOG_ROOF_Y);
  int8_t dogFace = 1;
  bool dogBehindHouse = false;
  bool dogHidden = false;
  bool dogSleeping = false;
  bool dogTumbling = false;
  const char *const *dogSpr = DOG_HIND;
  float fadeAmt = 0.0f;

  if (e < hallStart) {
    // INTRO: wake -> jump off roof -> into doghouse -> Joe Cool -> walk & scroll to school
    if (e < 0.8f) {
      dogWorldX = static_cast<float>(HOUSE_CX);
      float hop = (e < 0.35f) ? sinf((e / 0.35f) * PI_F) * 3.0f : 0.0f;
      dogY = DOG_ROOF_Y - hop;
      dogFace = 1;
      dogSpr = DOG_HIND;
    } else if (e < 1.6f) {
      float t = clamp01((e - 0.8f) / 0.8f);
      dogWorldX = HOUSE_CX + 20.0f * smoothstep01(t);
      dogY = DOG_ROOF_Y + (GROUND_Y - DOG_ROOF_Y) * t - sinf(t * PI_F) * 8.0f;
      dogFace = 1;
      dogSpr = DOG_WALK_B;
    } else if (e < 1.8f) {
      dogWorldX = HOUSE_CX + 20.0f;
      dogY = static_cast<float>(GROUND_Y);
      dogFace = -1;
      dogSpr = DOG_HIND;
    } else if (e < 3.2f) {
      float t = clamp01((e - 1.8f) / 1.4f);
      dogWorldX = (HOUSE_CX + 20.0f) - 20.0f * t;
      dogY = static_cast<float>(GROUND_Y);
      dogFace = -1;
      dogBehindHouse = true;
      dogSpr = (fmodf(e * 7.0f, 2.0f) < 1.0f) ? DOG_HIND : DOG_WALK_B;
    } else if (e < 4.7f) {
      dogHidden = true;
    } else if (e < 6.1f) {
      // Comes out of his doghouse wearing the Joe Cool outfit!
      float t = clamp01((e - 4.7f) / 1.4f);
      dogWorldX = static_cast<float>(HOUSE_CX) - 20.0f * t;
      dogY = static_cast<float>(GROUND_Y);
      dogFace = -1;
      dogBehindHouse = true;
      dogSpr = (fmodf(e * 7.0f, 2.0f) < 1.0f) ? DOG_JOE_STAND : DOG_JOE_WALK_B;
    } else if (e < 6.9f) {
      // Turns right on the grass and strikes his cool pose
      dogWorldX = static_cast<float>(HOUSE_CX - 20);
      dogY = static_cast<float>(GROUND_Y);
      dogFace = 1;
      dogSpr = DOG_JOE_LEAN;
    } else if (e < 13.5f) {
      // Walks to the school while background scrolls smoothly from doghouse to schoolhouse
      float u = clamp01((e - 6.9f) / 6.6f);
      dogWorldX = 12.0f + (SCHOOL_DOOR_WORLD_X - 12.0f) * u;
      camX = dogWorldX - 24.0f;
      if (camX < 0.0f) camX = 0.0f;
      if (camX > SCHOOL_CAM_MAX) camX = SCHOOL_CAM_MAX;
      dogY = static_cast<float>(GROUND_Y);
      dogFace = 1;
      dogSpr = (fmodf(e * 7.5f, 2.0f) < 1.0f) ? DOG_JOE_STAND : DOG_JOE_WALK_B;
    } else if (e < 14.3f) {
      // Doors open, Joe Cool steps inside the schoolhouse
      float u = clamp01((e - 13.5f) / 0.8f);
      camX = SCHOOL_CAM_MAX;
      doorOpen = (u < 0.4f) ? smoothstep01(u / 0.4f)
               : (u < 0.7f) ? 1.0f
                            : (1.0f - smoothstep01((u - 0.7f) / 0.3f));
      dogWorldX = SCHOOL_DOOR_WORLD_X;
      dogY = static_cast<float>(GROUND_Y);
      dogFace = 1;
      dogHidden = (u >= 0.45f);
      dogSpr = DOG_JOE_STAND;
    } else {
      camX = SCHOOL_CAM_MAX;
      dogHidden = true;
      fadeAmt = clamp01((e - 14.3f) / 0.7f);
    }
  } else {
    // OUTRO: fade back outside -> thrown out -> tuck outfit into fur -> walk home -> sleep
    const float ot = e - outroStart;
    if (ot < 0.6f) {
      camX = SCHOOL_CAM_MAX;
      dogHidden = true;
      fadeAmt = 1.0f - clamp01(ot / 0.6f);
    } else if (ot < 1.5f) {
      // Thrown flying out of the school doors!
      float u = clamp01((ot - 0.6f) / 0.9f);
      camX = SCHOOL_CAM_MAX;
      doorOpen = (u < 0.65f) ? 1.0f : (1.0f - smoothstep01((u - 0.65f) / 0.35f));
      dogWorldX = SCHOOL_DOOR_WORLD_X + (138.0f - SCHOOL_DOOR_WORLD_X) * u;
      dogY = (GROUND_Y - 7.0f) + 7.0f * u - sinf(u * PI_F) * 10.0f;
      dogFace = -1;
      dogTumbling = true;
    } else if (ot < 1.9f) {
      // Small landing bounce
      float u = clamp01((ot - 1.5f) / 0.4f);
      camX = SCHOOL_CAM_MAX;
      dogWorldX = 138.0f;
      dogY = GROUND_Y - sinf(u * PI_F) * 3.0f;
      dogFace = -1;
      dogTumbling = (u < 0.6f);
      dogSpr = DOG_JOE_STAND;
    } else if (ot < 2.5f) {
      // Gets back up on his feet facing the school
      camX = SCHOOL_CAM_MAX;
      dogWorldX = 138.0f;
      dogY = static_cast<float>(GROUND_Y);
      dogFace = 1;
      dogSpr = DOG_JOE_STAND;
    } else if (ot < 3.1f) {
      // Pulls off sunglasses
      camX = SCHOOL_CAM_MAX;
      dogWorldX = 138.0f;
      dogY = static_cast<float>(GROUND_Y);
      dogFace = 1;
      dogSpr = DOG_JOE_NO_SHADES;
    } else if (ot < 3.8f) {
      // Tucks the Joe Cool sweater right back into his white fur
      camX = SCHOOL_CAM_MAX;
      dogWorldX = 138.0f;
      dogY = static_cast<float>(GROUND_Y);
      dogFace = 1;
      dogSpr = DOG_JOE_TUCK;
    } else if (ot < 4.5f) {
      // Plain classic Snoopy again, sighs and turns toward home
      camX = SCHOOL_CAM_MAX;
      dogWorldX = 138.0f;
      dogY = static_cast<float>(GROUND_Y);
      dogFace = (ot < 4.15f) ? 1 : -1;
      dogSpr = DOG_HIND;
    } else if (ot < 11.0f) {
      // Walks back to his doghouse while background scrolls smoothly back left
      float u = clamp01((ot - 4.5f) / 6.5f);
      dogWorldX = 138.0f + (12.0f - 138.0f) * u;
      camX = dogWorldX - 18.0f;
      if (camX < 0.0f) camX = 0.0f;
      if (camX > SCHOOL_CAM_MAX) camX = SCHOOL_CAM_MAX;
      dogY = static_cast<float>(GROUND_Y);
      dogFace = -1;
      dogSpr = (fmodf(ot * 7.5f, 2.0f) < 1.0f) ? DOG_HIND : DOG_WALK_B;
    } else if (ot < 11.4f) {
      // Stops beside doghouse and looks up at the roof
      camX = 0.0f;
      dogWorldX = 12.0f;
      dogY = static_cast<float>(GROUND_Y);
      dogFace = 1;
      dogSpr = DOG_HIND;
    } else if (ot < 12.3f) {
      // Jumps back up onto the roof ridge
      float t = clamp01((ot - 11.4f) / 0.9f);
      camX = 0.0f;
      dogWorldX = 12.0f + (static_cast<float>(HOUSE_CX) - 12.0f) * smoothstep01(t);
      dogY = GROUND_Y + (DOG_ROOF_Y - GROUND_Y) * t - sinf(t * PI_F) * 8.0f;
      dogFace = 1;
      dogSpr = DOG_WALK_B;
    } else if (ot < 13.1f) {
      // Settles on roof
      camX = 0.0f;
      dogWorldX = static_cast<float>(HOUSE_CX);
      float bounce = (ot - 12.3f < 0.3f) ? sinf(((ot - 12.3f) / 0.3f) * PI_F) * 2.0f : 0.0f;
      dogY = DOG_ROOF_Y - bounce;
      dogFace = 1;
      dogSpr = DOG_HIND;
    } else {
      // Back belly-up asleep on the roof!
      camX = 0.0f;
      dogWorldX = static_cast<float>(HOUSE_CX);
      dogY = static_cast<float>(DOG_ROOF_Y);
      dogSleeping = true;
    }
  }

  renderSchoolOutside(camX, doorOpen);
  const int16_t camXi = static_cast<int16_t>(roundf(camX));
  const int16_t dogSx = static_cast<int16_t>(roundf(dogWorldX - camX));
  const int16_t dogSy = static_cast<int16_t>(roundf(dogY));

  auto drawActiveDog = [&]() {
    if (dogHidden) return;
    if (dogSleeping) {
      drawDogSprite(DOG_LIE_SLEEP, DOG_LIE_SLEEP_H, dogSx, dogSy + DOG_SLEEP_OVERHANG, 1);
      if (sinf(_animTime * 1.6f) > 0.5f) {
        for (int16_t dx = 2; dx <= 4; ++dx) setFbPixel(dogSx + dx, dogSy - 5, DOG_WHITE);
      }
    } else if (dogTumbling) {
      drawDogSprite(DOG_JOE_TUMBLE, DOG_JOE_TUMBLE_H, dogSx, dogSy, dogFace);
    } else {
      drawTail(dogSx - dogFace * 3, dogSy - 4, dogFace, 1.25f + 0.4f * sinf(_animTime * 12.0f));
      drawDogSprite(dogSpr, DOG_HIND_H, dogSx, dogSy, dogFace);
    }
  };

  if (dogBehindHouse) drawActiveDog();
  if (HOUSE_CX + 22 - camXi >= 0 && HOUSE_CX - 22 - camXi < MATRIX_SIZE) {
    renderDoghouse(houseShakeX - camXi, 0);
    renderDecorations(false, houseShakeX, -camXi);
  }
  if (!dogBehindHouse) drawActiveDog();

  renderParticles();
  if (fadeAmt > 0.0f) fadeToBlack(fadeAmt);
}

// ===========================================================================
// World-Famous Author (Woodstock wakes Snoopy, typewriter story, Charlie/Linus/Lucy)
// ===========================================================================
void SnoopyClockface::startWriter(int forcedReader)
{
  uint8_t reader;
  if (forcedReader >= 0 && forcedReader <= 2) {
    reader = static_cast<uint8_t>(forcedReader);
  } else {
    do {
      reader = static_cast<uint8_t>(random(0, 3));
    } while (reader == _writerLastReader);
  }
  _writerLastReader = reader;
  _writerReader = reader;
  _writerStage = 1;
  _writerSub = 0;
  _writerTimer = 0.0f;
  _writerFxTimer = 0.0f;
  _writerTypeAmt = 0.0f;
  _writerPaperAmt = 0.0f;
  _writerTyping = false;
  _writerPaperInMachine = false;
  _writerPageFlying = false;
  _writerKidVisible = false;
  _writerKidHasPage = false;
  _writerKidX = 70.0f;
  _writerKidFace = -1;
  _writerKidWalkPhase = 0.0f;
  _writerKidHop = 0.0f;
  _writerBirdVisible = true;
  _writerBirdX = -5.0f;
  _writerBirdY = 10.0f;
  _writerBirdFace = 1;
  _writerBirdFlap = true;
}

void SnoopyClockface::updateWriter(float dt, bool daytime)
{
  if (_writerStage == 0) {
    if (!_demo.enabled && daytime && _dogMode == DOG_SLEEP && _visitorPhase == V_IDLE &&
        _critter == CRITTER_NONE && _decorStage == 0) {
      _writerCooldown -= dt;
      if (_writerCooldown <= 0.0f) {
        startWriter();
      }
    }
    return;
  }

  const float prevT = _writerTimer;
  _writerTimer += dt;
  _writerKidHop = 0.0f;

  auto crossed = [&](float t) -> bool {
    return prevT < t && _writerTimer >= t;
  };

  switch (_writerStage) {
    case 1: {
      // Woodstock flies in from the left sky and chirps Snoopy awake
      if (_writerTimer < 1.45f) {
        float u = clamp01(_writerTimer / 1.45f);
        float e = smoothstep01(u);
        _writerBirdX = -5.0f + (44.0f + 5.0f) * e;
        _writerBirdY = 10.0f + (28.0f - 10.0f) * e + sinf(_writerTimer * 9.0f) * 1.6f * (1.0f - u);
        _writerBirdFace = 1;
        _writerBirdFlap = fmodf(_animTime, 0.18f) < 0.09f;
      } else {
        _writerBirdX = 44.0f;
        _writerBirdY = 28.0f;
        _writerBirdFace = -1;
        bool chirpBeat = _writerTimer < 2.4f;
        _writerBirdFlap = chirpBeat && (fmodf(_animTime, 0.22f) < 0.11f);
        if (chirpBeat) {
          _writerFxTimer -= dt;
          if (_writerFxTimer <= 0.0f) {
            _writerFxTimer = 0.42f;
            spawnParticle(P_NOTE, _writerBirdX - 1.0f, _writerBirdY - 5.0f,
                          -2.0f, -6.0f, 1.3f, COLOR_WHITE);
          }
        }
        if (crossed(2.15f)) {
          wakeDog(1);
        }
        if (_writerTimer >= 2.75f) {
          _writerStage = 2;
          _writerTimer = 0.0f;
          _writerFxTimer = 0.0f;
          _dogMode = DOG_TYPING;
          _dogFace = 1;
          _sleepDelay = -1.0f;
        }
      }
      break;
    }

    case 2: {
      // Snoopy pulls out his typewriter on the roof and types a story
      if (_writerTimer < 0.85f) {
        float u = smoothstep01(clamp01(_writerTimer / 0.85f));
        _dogX = static_cast<float>(HOUSE_CX) - 4.0f * u; // 32 -> 28
        _writerTypeAmt = u;
        _writerPaperInMachine = (u > 0.55f);
        _writerPaperAmt = 0.0f;
        _writerTyping = false;
        // Woodstock hops down to the right roof eave to cheer him on
        _writerBirdX = 44.0f + 1.0f * u;
        _writerBirdY = 28.0f + (39.0f - 28.0f) * u - sinf(u * PI_F) * 4.0f;
        _writerBirdFace = -1;
        _writerBirdFlap = (u > 0.1f && u < 0.9f) && (fmodf(_animTime, 0.18f) < 0.09f);
        if (crossed(0.55f)) {
          spawnParticle(P_SPARK, 37.0f, 25.0f, 0.0f, -2.5f, 0.6f, COLOR_WHITE);
        }
      } else if (_writerTimer < 4.45f) {
        _dogX = 28.0f;
        _writerTypeAmt = 1.0f;
        _writerPaperInMachine = true;
        _writerTyping = true;
        _writerPaperAmt = clamp01((_writerTimer - 0.85f) / 3.4f);
        _writerBirdX = 45.0f;
        _writerBirdY = 39.0f;
        _writerBirdFace = -1;
        // Carriage return DING! sparkles & Woodstock chirps
        if (crossed(1.9f) || crossed(3.0f) || crossed(4.1f)) {
          spawnParticle(P_SPARK, 37.0f, 19.0f, 0.0f, -3.5f, 0.65f, COLOR_BANG);
        }
        bool chirp = (_writerTimer > 2.2f && _writerTimer < 2.8f);
        _writerBirdFlap = chirp && (fmodf(_animTime, 0.22f) < 0.11f);
        if (crossed(2.3f)) {
          spawnParticle(P_NOTE, _writerBirdX, _writerBirdY - 5.0f, -1.5f, -5.5f, 1.3f, COLOR_WHITE);
        }
      } else {
        _writerTyping = false;
        _writerPaperAmt = 1.0f;
        _writerBirdFlap = false;
        if (_writerTimer >= 4.95f) {
          _writerStage = 3;
          _writerSub = 0;
          _writerTimer = 0.0f;
          _writerFxTimer = 0.0f;
        }
      }
      break;
    }

    case 3: {
      // Woodstock flies off-screen right to fetch Charlie Brown, Linus, or Lucy
      if (_writerSub == 0) {
        float u = clamp01(_writerTimer / 1.15f);
        _writerBirdFace = 1;
        _writerBirdFlap = fmodf(_animTime, 0.16f) < 0.08f;
        _writerBirdX = 45.0f + 26.0f * u;
        _writerBirdY = 39.0f - 20.0f * smoothstep01(u) + sinf(_writerTimer * 10.0f) * 1.4f;
        if (u >= 1.0f) {
          _writerSub = 1;
          _writerTimer = 0.0f;
          _writerBirdVisible = false;
        }
      } else if (_writerSub == 1) {
        // Brief pause off-screen while Woodstock fetches the reader
        if (_writerTimer >= 0.45f) {
          _writerSub = 2;
          _writerTimer = 0.0f;
          _writerFxTimer = 0.2f;
          _writerKidVisible = true;
          _writerKidX = static_cast<float>(MATRIX_SIZE + 6);
          _writerKidFace = -1;
          _writerKidWalkPhase = 0.0f;
          _writerBirdVisible = true;
          _writerBirdFace = -1;
          _writerBirdX = _writerKidX - 7.0f;
          _writerBirdY = 23.0f;
        }
      } else {
        // Woodstock leads Charlie Brown / Linus / Lucy in from the right
        const float stopX = 50.0f;
        _writerKidWalkPhase += dt * 6.2f;
        _writerKidX -= (KID_SPEED * 1.05f) * dt;
        _writerBirdX = _writerKidX - 7.0f;
        _writerBirdY = 23.0f + sinf(_animTime * 9.0f) * 1.8f;
        _writerBirdFace = -1;
        _writerBirdFlap = fmodf(_animTime, 0.18f) < 0.09f;
        _writerFxTimer -= dt;
        if (_writerFxTimer <= 0.0f) {
          _writerFxTimer = 0.55f;
          spawnParticle(P_NOTE, _writerBirdX, _writerBirdY - 4.0f, 1.0f, -5.0f, 1.1f, COLOR_WHITE);
        }
        if (_writerKidX <= stopX) {
          _writerKidX = stopX;
          _writerStage = 4;
          _writerTimer = 0.0f;
          _writerFxTimer = 0.0f;
          _writerPaperInMachine = false;
          _writerPageFlying = true;
          _writerPageX = 37.0f;
          _writerPageY = 21.0f;
        }
      }
      break;
    }

    case 4: {
      // Woodstock perches on the eave; the finished story flutters down to the kid to read
      if (_writerTimer < 0.65f) {
        float bu = smoothstep01(clamp01(_writerTimer / 0.65f));
        _writerBirdX = 43.0f + 2.0f * bu;
        _writerBirdY = 23.0f + (39.0f - 23.0f) * bu;
        _writerBirdFace = 1;
        _writerBirdFlap = fmodf(_animTime, 0.18f) < 0.09f;
      } else {
        _writerBirdX = 45.0f;
        _writerBirdY = 39.0f;
        _writerBirdFace = 1;
        _writerBirdFlap = false;
      }

      if (_writerTimer < 1.05f) {
        float u = clamp01(_writerTimer / 1.05f);
        float e = smoothstep01(u);
        _writerPageFlying = true;
        _writerPageX = 37.0f + (45.0f - 37.0f) * e + sinf(u * PI_F * 2.5f) * 2.0f * (1.0f - u);
        _writerPageY = 21.0f + (40.0f - 21.0f) * u;
      } else {
        _writerPageFlying = false;
        _writerKidHasPage = true;
      }

      if (_writerTimer >= 2.95f) {
        _writerStage = 5;
        _writerTimer = 0.0f;
        _writerFxTimer = 0.0f;
        if (_writerReader == 2) {
          // Lucy HATES the story! Rips it into flying paper scraps immediately!
          _writerKidHasPage = false;
          spawnParticle(P_BANG, _writerKidX - 4.0f, GROUND_Y - 22.0f, 0.0f, -3.0f, 1.1f, COLOR_BANG);
          spawnParticle(P_POW, _writerKidX - 5.0f, GROUND_Y - 12.0f, 0.0f, -2.0f, 0.4f, COLOR_POW);
          for (uint8_t i = 0; i < 8; ++i) {
            spawnParticle(P_PAPER, _writerKidX - 4.0f + randFloat(-2.0f, 2.0f),
                          GROUND_Y - 11.0f + randFloat(-2.0f, 2.0f),
                          randFloat(-12.0f, 10.0f), randFloat(-14.0f, -5.0f),
                          randFloat(2.0f, 2.9f), COLOR_WHITE);
          }
        } else {
          // Charlie Brown or Linus LOVES the story!
          spawnParticle(P_HEART, _writerKidX, GROUND_Y - 22.0f, 0.0f, -4.5f, 1.6f, COLOR_HEART);
          spawnParticle(P_SPARK, _writerKidX - 4.0f, GROUND_Y - 19.0f, -1.5f, -4.0f, 1.0f, COLOR_BANG);
        }
      }
      break;
    }

    case 5: {
      // Reaction beat!
      if (_writerReader != 2) {
        // Charlie Brown or Linus likes it: smiling, hopping, hearts & sparkles!
        _writerKidHop = fabsf(sinf(_writerTimer * 7.0f)) * 2.5f;
        _dogHop = fabsf(sinf(_writerTimer * 7.5f)) * 2.5f;
        _writerBirdFlap = fmodf(_animTime, 0.24f) < 0.12f;
        if (crossed(0.65f)) {
          spawnParticle(P_HEART, _dogX, DOG_ROOF_Y - 18.0f, 0.0f, -4.5f, 1.6f, COLOR_HEART);
        }
        if (crossed(1.0f) || crossed(2.1f)) {
          spawnParticle(P_NOTE, _writerBirdX, _writerBirdY - 5.0f, 1.0f, -5.5f, 1.3f, COLOR_WHITE);
        }
        if (crossed(1.35f)) {
          spawnParticle(P_SPARK, _writerKidX + 3.0f, GROUND_Y - 21.0f, 1.5f, -4.0f, 1.0f, COLOR_BANG);
        }
        if (crossed(2.3f)) {
          spawnParticle(P_HEART, _writerKidX, GROUND_Y - 22.0f, 0.0f, -4.5f, 1.5f, COLOR_HEART);
        }
        if (_writerTimer >= 3.5f) {
          _dogHop = 0.0f;
          _writerStage = 6;
          _writerSub = 0;
          _writerTimer = 0.0f;
          _writerKidFace = 1;
        }
      } else {
        // Lucy hates it: stomping in fury while Snoopy & Woodstock stare deadpan
        _writerKidHop = fabsf(sinf(_writerTimer * 10.5f)) * 3.0f;
        _dogHop = 0.0f;
        _writerBirdFlap = false;
        if (crossed(0.7f)) {
          spawnParticle(P_DOTS, _dogX - 2.0f, DOG_ROOF_Y - 19.0f, 0.0f, -1.2f, 1.6f, COLOR_DOTS);
        }
        if (crossed(1.25f)) {
          spawnParticle(P_BANG, _writerKidX + 4.0f, GROUND_Y - 22.0f, 1.0f, -3.0f, 0.9f, COLOR_BANG);
        }
        if (crossed(2.2f)) {
          spawnParticle(P_DOTS, _writerBirdX - 3.0f, _writerBirdY - 6.0f, 0.0f, -1.2f, 1.4f, COLOR_DOTS);
        }
        if (_writerTimer >= 3.2f) {
          _writerStage = 6;
          _writerSub = 0;
          _writerTimer = 0.0f;
          _writerKidFace = 1;
        }
      }
      break;
    }

    case 6: {
      // Reader exits right, Snoopy tucks away typewriter, Woodstock flies off, back to sleep
      if (_writerKidVisible) {
        bool angry = (_writerReader == 2);
        float speed = angry ? (KID_SPEED * 1.65f) : KID_SPEED;
        _writerKidWalkPhase += dt * (angry ? 10.0f : 6.0f);
        if (angry) {
          _writerKidHop = fabsf(sinf(_writerTimer * 11.0f)) * 1.5f;
        }
        _writerKidX += speed * dt;
        const float exitMargin = (_writerReader == 1) ? 14.0f : 10.0f;
        if (_writerKidX > MATRIX_SIZE + exitMargin) {
          _writerKidVisible = false;
          _writerKidHasPage = false;
          _writerSub = 1;
          _writerTimer = 0.0f;
        }
      } else {
        // Tuck typewriter away & walk back to center of roof while Woodstock flies off
        float u = clamp01(_writerTimer / 0.75f);
        float e = smoothstep01(u);
        _writerTypeAmt = 1.0f - e;
        _dogX = 28.0f + 4.0f * e; // 28 -> 32
        if (_writerBirdVisible) {
          _writerBirdFace = 1;
          _writerBirdFlap = fmodf(_animTime, 0.16f) < 0.08f;
          _writerBirdX += 20.0f * dt;
          _writerBirdY -= 16.0f * dt;
          if (_writerBirdX > MATRIX_SIZE + 6.0f || _writerBirdY < -5.0f) {
            _writerBirdVisible = false;
          }
        }
        if (u >= 1.0f && !_writerBirdVisible) {
          _dogX = static_cast<float>(HOUSE_CX);
          _dogMode = DOG_AWAKE;
          _dogFace = 1;
          _dogTimer = 0.4f;
          _sleepDelay = 1.6f;
          _writerTypeAmt = 0.0f;
          _writerStage = 0;
          _writerCooldown = randFloat(WRITER_GAP_MIN_S, WRITER_GAP_MAX_S);
        }
      }
      break;
    }

    default:
      _writerStage = 0;
      break;
  }
}

void SnoopyClockface::renderTypewriter(int16_t shakeX)
{
  if (_writerTypeAmt <= 0.01f) return;

  // Vintage dark-metal typewriter resting on the flat roof ridge (x = 33..40, y = 24..30)
  const int16_t bx = 33 + shakeX;
  const int16_t yOff = static_cast<int16_t>(roundf((1.0f - _writerTypeAmt) * 7.0f));
  const int16_t baseY = DOG_ROOF_Y + yOff;
  int16_t carriageDx = 0;
  if (_writerTyping) {
    float lineU = fmodf(_writerTimer, 1.1f) / 1.1f;
    carriageDx = static_cast<int16_t>(roundf(-1.0f + lineU * 2.0f));
  }

  auto putClip = [&](int16_t x, int16_t y, uint16_t col) {
    if (y <= DOG_ROOF_Y) setFbPixel(x, y, col);
  };

  // White paper sheet rising out of the roller carriage
  if (_writerPaperInMachine) {
    int16_t paperH = 2 + static_cast<int16_t>(roundf(_writerPaperAmt * 3.0f));
    int16_t px = bx + 3 + carriageDx;
    for (int16_t r = 0; r < paperH; ++r) {
      int16_t py = baseY - 6 - r;
      for (int16_t c = 0; c < 4; ++c) {
        bool ink = (r > 0 && (r % 2 == 1) && (c == 1 || c == 2));
        putClip(px + c, py, ink ? COLOR_INK : COLOR_WHITE);
      }
    }
  }

  // Platen roller & silver carriage return lever
  for (int16_t c = 2; c <= 7; ++c) {
    putClip(bx + c + carriageDx, baseY - 5, (c == 2 || c == 7) ? COLOR_TW_METAL : COLOR_TW_DARK);
  }
  putClip(bx + 1 + carriageDx, baseY - 6, COLOR_TW_METAL);

  // Main typewriter chassis (dark charcoal body + highlight edge)
  for (int16_t c = 1; c <= 7; ++c) {
    putClip(bx + c, baseY - 4, COLOR_TW_BODY);
    putClip(bx + c, baseY - 3, (c == 7) ? COLOR_TW_DARK : COLOR_TW_BODY);
  }
  for (int16_t c = 0; c <= 7; ++c) {
    putClip(bx + c, baseY - 2, COLOR_TW_BODY);
    putClip(bx + c, baseY - 1, COLOR_TW_DARK);
    putClip(bx + c, baseY,     COLOR_TW_DARK);
  }
  // Sloped white/light-gray typewriter keys facing Snoopy
  putClip(bx + 1, baseY - 3, COLOR_TW_KEYS);
  putClip(bx + 3, baseY - 3, COLOR_TW_KEYS);
  putClip(bx + 0, baseY - 2, COLOR_TW_KEYS);
  putClip(bx + 2, baseY - 2, COLOR_TW_KEYS);
  putClip(bx + 4, baseY - 2, COLOR_TW_KEYS);
}

void SnoopyClockface::renderWriter()
{
  if (_writerStage == 0) return;

  // Visiting reader kid (Charlie Brown, Linus with blue blanket, or Lucy)
  if (_writerKidVisible) {
    VisitorType kidType = (_writerReader == 0) ? VISITOR_STARE
                        : (_writerReader == 1) ? VISITOR_TEDDY
                                               : VISITOR_LUCY_HUG;
    int16_t kx = static_cast<int16_t>(roundf(_writerKidX));
    int16_t ky = GROUND_Y - static_cast<int16_t>(roundf(_writerKidHop));
    bool walking = (_writerStage == 3 || _writerStage == 6);
    bool angry = (_writerReader == 2) && (_writerStage == 5 || _writerStage == 6);
    bool happy = (_writerReader != 2) && (_writerStage == 5 || _writerStage == 6);
    bool reading = (_writerStage == 4 && _writerKidHasPage);

    if (kidType == VISITOR_TEDDY) {
      drawBlanket(kx, _writerKidFace);
    }
    drawKid(kx, ky, _writerKidFace, kidType, _writerKidWalkPhase, walking,
            angry, happy || (angry && _writerStage == 6), reading,
            angry, happy, false, false);

    // Crisp 4x5 white manuscript page held in their hands
    if (_writerKidHasPage) {
      int16_t px = kx + _writerKidFace * 5 - 1;
      int16_t py = ky - (happy ? 14 : 12);
      for (int16_t r = 0; r < 5; ++r) {
        for (int16_t c = 0; c < 4; ++c) {
          bool ink = ((r == 1 || r == 3) && (c == 1 || c == 2));
          setFbPixel(px + c, py + r, ink ? COLOR_INK : COLOR_WHITE);
        }
      }
    }
  }

  // Manuscript page fluttering down from the doghouse roof into the reader's hands
  if (_writerPageFlying) {
    int16_t px = static_cast<int16_t>(roundf(_writerPageX));
    int16_t py = static_cast<int16_t>(roundf(_writerPageY));
    for (int16_t r = 0; r < 4; ++r) {
      for (int16_t c = 0; c < 4; ++c) {
        bool ink = (r == 1 && (c == 1 || c == 2));
        setFbPixel(px + c - 1, py + r - 1, ink ? COLOR_INK : COLOR_WHITE);
      }
    }
  }

  // Woodstock flying or perched on the doghouse roof/eave
  if (_writerBirdVisible) {
    renderBird(static_cast<int16_t>(roundf(_writerBirdX)),
               static_cast<int16_t>(roundf(_writerBirdY)),
               _writerBirdFace, _writerBirdFlap);
  }
}

// ===========================================================================
// Mealtime (Breakfast 8:00am, Lunch 1:00pm, Dinner 6:00pm)
// ===========================================================================
void SnoopyClockface::drawFoodBowl(int16_t cx, int16_t bottomY, uint8_t foodLevel, MealType meal)
{
  // Classic red dog dish with silver rim (7px wide x 4px tall) + heaped food mound
  uint16_t foodCol = (meal == MEAL_BREAKFAST) ? COLOR_FOOD_BRK
                   : (meal == MEAL_LUNCH)     ? COLOR_FOOD_LUNCH
                                              : COLOR_FOOD_DIN;
  if (foodLevel > 0) {
    // Base layer of food inside the rim
    for (int16_t dx = -2; dx <= 2; ++dx) {
      setFbPixel(cx + dx, bottomY - 3, (dx == 0) ? COLOR_FOOD_HI : foodCol);
    }
    if (foodLevel >= 2) {
      for (int16_t dx = -2; dx <= 2; ++dx) {
        if (abs(dx) <= 1 || meal == MEAL_DINNER) {
          setFbPixel(cx + dx, bottomY - 4, (dx == -1) ? COLOR_FOOD_HI : foodCol);
        }
      }
    }
    if (foodLevel >= 3) {
      // Extra heaped top peak (and tiny breakfast egg-white/gold accent or dinner mound)
      setFbPixel(cx, bottomY - 5, (meal == MEAL_BREAKFAST) ? COLOR_WHITE : COLOR_FOOD_HI);
      setFbPixel(cx - 1, bottomY - 5, foodCol);
      if (meal == MEAL_DINNER) setFbPixel(cx + 1, bottomY - 5, foodCol);
    }
  }

  // Silver rim & tapered red bowl body
  for (int16_t dx = -3; dx <= 3; ++dx) {
    setFbPixel(cx + dx, bottomY - 2, (abs(dx) == 3) ? COLOR_BOWL_DK : COLOR_BOWL_RIM);
    setFbPixel(cx + dx, bottomY - 1, (dx >= 2) ? COLOR_BOWL_DK : COLOR_BOWL);
  }
  for (int16_t dx = -2; dx <= 2; ++dx) {
    setFbPixel(cx + dx, bottomY, (dx >= 1) ? COLOR_BOWL_DK : COLOR_BOWL);
  }
  // Tiny bone highlight in the center of the dish
  setFbPixel(cx, bottomY - 1, COLOR_WHITE);
}

void SnoopyClockface::updateMeal(float dt, float e)
{
  if (_mealPrevElapsed < 0.0f && e > 1.0f) {
    _mealPrevElapsed = e;
  }
  auto crossed = [&](float t) -> bool {
    return _mealPrevElapsed < t && e >= t;
  };

  if (crossed(0.1f)) {
    spawnParticle(P_Z, HOUSE_CX - 5.0f, DOG_ROOF_Y - 11.0f, -1.0f, -4.0f, 2.2f, COLOR_Z);
  }
  // Rising warm breakfast/dinner aroma wisps from the fresh dish
  if ((_mealType == MEAL_BREAKFAST || _mealType == MEAL_DINNER) &&
      (crossed(2.8f) || crossed(4.0f) || crossed(5.2f))) {
    spawnParticle(P_SMOKE, 16.0f + randFloat(-1.5f, 1.5f), GROUND_Y - 6.0f,
                  randFloat(-1.0f, 1.0f), -4.5f, 1.1f, COLOR_WHITE);
  }
  if (crossed(2.6f)) {
    // Snoopy smells food and wakes up!
    spawnParticle(P_BANG, HOUSE_CX - 2.0f, DOG_ROOF_Y - 17.0f, 0.0f, -2.5f, 1.1f, COLOR_BANG);
  }
  // Suppertime Happy Dance music notes & hearts!
  if (crossed(4.1f) || crossed(5.0f) || crossed(5.8f)) {
    spawnParticle(P_NOTE, 26.0f + randFloat(-4.0f, 4.0f), GROUND_Y - 19.0f,
                  randFloat(-2.5f, 2.5f), -6.0f, 1.3f, COLOR_BANG);
  }
  if (crossed(4.6f) || (_mealType == MEAL_DINNER && crossed(5.4f))) {
    spawnParticle(P_HEART, 26.0f, GROUND_Y - 20.0f, 0.0f, -5.0f, 1.4f, COLOR_HEART);
  }
  // Chomping crumbs flying up from the bowl!
  if (crossed(7.5f) || crossed(8.8f) || crossed(10.1f) || crossed(11.4f)) {
    uint16_t crumbCol = (_mealType == MEAL_BREAKFAST) ? COLOR_FOOD_BRK : COLOR_FOOD_HI;
    spawnParticle(P_POW, 16.0f + randFloat(-2.0f, 2.0f), GROUND_Y - 6.0f,
                  randFloat(-5.0f, 4.0f), -6.0f, 0.45f, crumbCol);
  }
  if (crossed(9.4f)) {
    spawnParticle(P_HEART, 22.0f, GROUND_Y - 15.0f, 0.0f, -4.5f, 1.5f, COLOR_HEART);
  }
  if (crossed(12.8f)) {
    // Dish licked sparkling clean!
    spawnParticle(P_SPARK, 16.0f, GROUND_Y - 5.0f, 0.0f, -3.0f, 0.8f, COLOR_WHITE);
    spawnParticle(P_HEART, 22.0f, GROUND_Y - 18.0f, 0.0f, -4.5f, 1.5f, COLOR_HEART);
  }
  if (crossed(18.1f)) {
    spawnParticle(P_HEART, HOUSE_CX, DOG_ROOF_Y - 17.0f, 0.0f, -4.5f, 1.4f, COLOR_HEART);
  }
  if (crossed(18.9f)) {
    spawnParticle(P_Z, HOUSE_CX - 5.0f, DOG_ROOF_Y - 11.0f, -1.0f, -4.0f, 2.2f, COLOR_Z);
  }

  _mealPrevElapsed = e;
  (void)dt;
}

void SnoopyClockface::renderMeal(float e)
{
  // Same yard backdrop as renderYardScene so transitions to/from yard & daydreams are seamless
  renderSky();
  renderYard();
  float backdropDim = (_skyMode == SKY_MIDDAY) ? 0.36f : 0.42f;
  fadeToBlack(backdropDim);
  if (_skyMode == SKY_SUNRISE || _skyMode == SKY_LOWSUN || _skyMode == SKY_SUNSET) {
    uint16_t tint;
    uint8_t alpha;
    switch (_skyMode) {
      case SKY_SUNRISE: tint = rgb565(255, 150, 120); alpha = 35; break;
      case SKY_LOWSUN:  tint = rgb565(255, 190, 90);  alpha = 30; break;
      case SKY_SUNSET:
      default:          tint = rgb565(140, 50, 60);   alpha = 65; break;
    }
    for (int16_t i = 0; i < MATRIX_SIZE * MATRIX_SIZE; ++i) {
      _fb[i] = blend565(_fb[i], tint, alpha);
    }
  }

  // Charlie Brown state (walks in from left with the bowl, sets it down, waves, leaves)
  bool charlieVisible = (e < 4.8f);
  float charlieX = -6.0f;
  int8_t charlieFace = 1;
  bool charlieWalk = false;
  bool charlieArmFwd = false;
  bool charlieWave = false;
  bool charlieSmile = false;
  float charliePhase = 0.0f;

  if (e < 2.2f) {
    float u = clamp01(e / 2.2f);
    charlieX = -6.0f + 18.0f * u; // -6 -> 12
    charlieFace = 1;
    charlieWalk = true;
    charlieArmFwd = true;
    charliePhase = e * 6.0f;
  } else if (e < 2.7f) {
    charlieX = 12.0f;
    charlieFace = 1;
    charlieArmFwd = true;
    charlieSmile = true;
  } else if (e < 3.0f) {
    charlieX = 12.0f;
    charlieFace = 1;
    charlieWave = true;
    charlieSmile = true;
  } else if (e < 4.8f) {
    float u = clamp01((e - 3.0f) / 1.8f);
    charlieX = 12.0f - 22.0f * u; // 12 -> -10
    charlieFace = -1;
    charlieWalk = true;
    charlieSmile = true;
    charliePhase = (e - 3.0f) * 6.0f;
  }

  // Snoopy state
  float dogX = static_cast<float>(HOUSE_CX);
  float dogY = static_cast<float>(DOG_ROOF_Y);
  int8_t dogFace = 1;
  bool dogSleeping = false;
  bool dogHidden = false;
  bool dogBehindHouse = false;
  const char *const *dogSpr = DOG_HIND;

  if (e < 2.6f) {
    dogSleeping = true;
  } else if (e < 3.0f) {
    float hop = sinf(clamp01((e - 2.6f) / 0.35f) * PI_F) * 3.0f;
    dogY = DOG_ROOF_Y - hop;
    dogFace = -1;
    dogSpr = DOG_HIND;
  } else if (e < 3.9f) {
    float t = clamp01((e - 3.0f) / 0.9f);
    dogX = HOUSE_CX + (26.0f - HOUSE_CX) * smoothstep01(t);
    dogY = DOG_ROOF_Y + (GROUND_Y - DOG_ROOF_Y) * t - sinf(t * PI_F) * 8.0f;
    dogFace = -1;
    dogSpr = DOG_WALK_B;
  } else if (e < 6.2f) {
    // Iconic Suppertime Happy Dance!
    float dtDance = e - 3.9f;
    dogX = 26.0f;
    dogY = GROUND_Y - fabsf(sinf(dtDance * 11.0f)) * 3.0f;
    dogFace = -1;
    dogSpr = (fmodf(dtDance * 7.5f, 2.0f) < 1.0f) ? DOG_HIND : DOG_WALK_B;
  } else if (e < 6.8f) {
    float u = clamp01((e - 6.2f) / 0.6f);
    dogX = 26.0f - 3.0f * u; // 26 -> 23
    dogY = static_cast<float>(GROUND_Y);
    dogFace = -1;
    dogSpr = (fmodf(e * 7.0f, 2.0f) < 1.0f) ? DOG_HIND : DOG_WALK_B;
  } else if (e < 12.8f) {
    // Gobbling up his meal!
    dogX = 23.0f;
    dogY = static_cast<float>(GROUND_Y);
    dogFace = -1;
    dogSpr = (fmodf(e * 8.0f, 2.0f) < 1.0f) ? DOG_EAT_A : DOG_EAT_B;
  } else if (e < 13.4f) {
    // Steps to the empty bowl to pick it up (x=12 fully clears the roof eave at x=19)
    float u = clamp01((e - 12.8f) / 0.6f);
    dogX = 23.0f - 11.0f * u; // 23 -> 12
    dogY = static_cast<float>(GROUND_Y);
    dogFace = (u < 0.65f) ? -1 : 1;
    dogSpr = (u < 0.65f) ? ((fmodf(e * 7.0f, 2.0f) < 1.0f) ? DOG_HIND : DOG_WALK_B) : DOG_HIND;
  } else if (e < 14.9f) {
    // Trots behind the doghouse carrying the empty dish in his mouth
    float u = clamp01((e - 13.4f) / 1.5f);
    dogX = 12.0f + (static_cast<float>(HOUSE_CX) - 12.0f) * u; // 12 -> 32
    dogY = static_cast<float>(GROUND_Y);
    dogFace = 1;
    dogBehindHouse = true;
    dogSpr = (fmodf(e * 7.0f, 2.0f) < 1.0f) ? DOG_HIND : DOG_WALK_B;
  } else if (e < 15.3f) {
    // Dropping empty dish inside the doghouse
    dogHidden = true;
  } else if (e < 16.6f) {
    // Walks back out from behind the doghouse to the left clear of the eave (x=12)
    float u = clamp01((e - 15.3f) / 1.3f);
    dogX = static_cast<float>(HOUSE_CX) - (static_cast<float>(HOUSE_CX) - 12.0f) * u; // 32 -> 12
    dogY = static_cast<float>(GROUND_Y);
    dogFace = -1;
    dogBehindHouse = true;
    dogSpr = (fmodf(e * 7.0f, 2.0f) < 1.0f) ? DOG_HIND : DOG_WALK_B;
  } else if (e < 17.0f) {
    dogX = 12.0f;
    dogY = static_cast<float>(GROUND_Y);
    dogFace = 1;
    dogSpr = DOG_HIND;
  } else if (e < 17.9f) {
    // Jumps back up onto the roof
    float t = clamp01((e - 17.0f) / 0.9f);
    dogX = 12.0f + (static_cast<float>(HOUSE_CX) - 12.0f) * smoothstep01(t);
    dogY = GROUND_Y + (DOG_ROOF_Y - GROUND_Y) * t - sinf(t * PI_F) * 8.0f;
    dogFace = 1;
    dogSpr = DOG_WALK_B;
  } else if (e < 18.6f) {
    float bounce = (e - 17.9f < 0.3f) ? sinf(((e - 17.9f) / 0.3f) * PI_F) * 2.0f : 0.0f;
    dogX = static_cast<float>(HOUSE_CX);
    dogY = DOG_ROOF_Y - bounce;
    dogFace = 1;
    dogSpr = DOG_HIND;
  } else {
    dogSleeping = true;
  }

  // Dog bowl position & remaining food level
  bool bowlVisible = (e < 14.9f);
  bool bowlBehindHouse = dogBehindHouse;
  float bowlX = 16.0f;
  float bowlY = static_cast<float>(GROUND_Y);
  uint8_t foodLevel = 3;
  if (e < 2.2f) {
    int16_t bob = (static_cast<int>(charliePhase) % 2 == 0) ? 1 : 0;
    bowlX = charlieX + 6.0f;
    bowlY = static_cast<float>(GROUND_Y - 7 + bob);
  } else if (e < 2.7f) {
    float u = smoothstep01(clamp01((e - 2.2f) / 0.5f));
    bowlX = 18.0f + (16.0f - 18.0f) * u;
    bowlY = (GROUND_Y - 7.0f) + 7.0f * u;
  } else if (e < 8.2f) {
    foodLevel = 3;
  } else if (e < 10.4f) {
    foodLevel = 2;
  } else if (e < 12.2f) {
    foodLevel = 1;
  } else if (e < 13.15f) {
    foodLevel = 0;
  } else if (e < 13.4f) {
    // Smoothly lifts empty bowl from the grass up to Snoopy's mouth (no teleport)
    float u = smoothstep01(clamp01((e - 13.15f) / 0.25f));
    foodLevel = 0;
    bowlX = 16.0f + 2.0f * u;
    bowlY = static_cast<float>(GROUND_Y) - 10.0f * u;
  } else if (e < 14.9f) {
    // Carried in Snoopy's mouth behind the doghouse
    foodLevel = 0;
    bowlX = dogX + 6.0f;
    bowlY = static_cast<float>(GROUND_Y - 10);
  }

  auto drawMealDog = [&]() {
    if (dogHidden) return;
    int16_t sx = static_cast<int16_t>(roundf(dogX));
    int16_t sy = static_cast<int16_t>(roundf(dogY));
    if (dogSleeping) {
      drawDogSprite(DOG_LIE_SLEEP, DOG_LIE_SLEEP_H, sx, sy + DOG_SLEEP_OVERHANG, 1);
      if (sinf(_animTime * 1.6f) > 0.5f) {
        for (int16_t dx = 2; dx <= 4; ++dx) setFbPixel(sx + dx, sy - 5, DOG_WHITE);
      }
    } else {
      float wagSpeed = (e >= 6.8f && e < 12.8f) ? 20.0f : 13.0f;
      int16_t tailY = (e >= 6.8f && e < 12.8f) ? (sy - 6) : (sy - 4);
      drawTail(sx - dogFace * 3, tailY, dogFace, 1.3f + 0.45f * sinf(_animTime * wagSpeed));
      drawDogSprite(dogSpr, DOG_HIND_H, sx, sy, dogFace);
    }
  };

  if (dogBehindHouse) drawMealDog();
  if (bowlVisible && bowlBehindHouse) {
    drawFoodBowl(static_cast<int16_t>(roundf(bowlX)),
                 static_cast<int16_t>(roundf(bowlY)), foodLevel, _mealType);
  }
  renderDoghouse(0);
  renderDecorations(false, 0);
  if (charlieVisible) {
    drawKid(static_cast<int16_t>(roundf(charlieX)), GROUND_Y, charlieFace, VISITOR_STARE,
            charliePhase, charlieWalk, false, charlieWave, charlieArmFwd, false, charlieSmile);
  }
  if (bowlVisible && !bowlBehindHouse) {
    drawFoodBowl(static_cast<int16_t>(roundf(bowlX)),
                 static_cast<int16_t>(roundf(bowlY)), foodLevel, _mealType);
  }
  if (!dogBehindHouse) drawMealDog();
  renderParticles();
}

// ===========================================================================
// Demo Mode
// ===========================================================================
namespace {
// Daytime looks the yard steps cycle through (sunrise, midday, low sun, sunset)
const float DEMO_DAY_HOURS[] = {8.5f, 11.0f, 14.5f, 16.5f, 18.5f};
const float DEMO_ACE_AIR_S = 55.0f;   // intro + one full dogfight cycle
}  // namespace

void SnoopyClockface::updateDemo(float dt, Scene &want, float &elapsed)
{
  enum DemoKind : uint8_t {
    DK_SCHOOL, DK_WRITER, DK_MEAL, DK_VISIT, DK_PAIR, DK_CRITTER, DK_DECOR, DK_SHORT, DK_ACE
  };
  struct DemoStep {
    DemoKind kind;
    uint8_t arg;
  };
  static const DemoStep DEMO_STEPS[] = {
    {DK_ACE,     0},                    // Flying Ace vs. Red Baron (perspective fix)
    {DK_SCHOOL,  0},                    // Joe Cool goes to school
    {DK_MEAL,    MEAL_BREAKFAST},       // Breakfast (8:00 am)
    {DK_MEAL,    MEAL_LUNCH},           // Lunch (1:00 pm)
    {DK_MEAL,    MEAL_DINNER},          // Dinner (6:00 pm)
    {DK_WRITER,  2},                    // Typewriter story: Lucy hates it (paper scraps fix)
    {DK_WRITER,  0},                    // Typewriter story: Charlie Brown likes it
    {DK_WRITER,  1},                    // Typewriter story: Linus likes it
    {DK_VISIT,   VISITOR_STARE},        // Charlie Brown
    {DK_VISIT,   VISITOR_SALLY},        // Sally Brown banging on the doghouse
    {DK_PAIR,    VISITOR_STARE},        // Charlie Brown + Sally together
    {DK_CRITTER, CRITTER_SQUIRREL},     // squirrel
    {DK_VISIT,   VISITOR_TEDDY},        // Linus Van Pelt with blue security blanket
    {DK_VISIT,   VISITOR_LUCY_KISS},    // Lucy kiss ("BLEAH!" dog germs)
    {DK_VISIT,   VISITOR_LUCY_HUG},     // Lucy rare smile, head pat & kneeling full hug
    {DK_PAIR,    VISITOR_TEDDY},        // Linus + Lucy together
    {DK_VISIT,   VISITOR_FOOTBALL},     // Lucy pulls the football away from Charlie Brown
    {DK_SHORT,   SHORT_SPACE},          // astronaut daydream
    {DK_CRITTER, CRITTER_CAT},          // cat
    {DK_VISIT,   VISITOR_STINKY},       // Pig-Pen with swirling dust cloud
    {DK_VISIT,   VISITOR_PIANO},        // Schroeder & baby grand piano
    {DK_SHORT,   SHORT_SEA},            // deep-sea daydream
    {DK_DECOR,   2},                    // October jack-o'-lantern
    {DK_CRITTER, CRITTER_BUTTERFLY},    // butterfly
    {DK_VISIT,   VISITOR_SKATER},       // Peppermint Patty (ice skater)
    {DK_VISIT,   VISITOR_PATTY_MARCIE}, // Peppermint Patty & Marcie
    {DK_SHORT,   SHORT_WEST},           // cowboy daydream
    {DK_DECOR,   1},                    // December lights
    {DK_SHORT,   SHORT_RACE},           // racecar daydream
  };
  static const uint8_t DEMO_STEP_COUNT = sizeof(DEMO_STEPS) / sizeof(DEMO_STEPS[0]);

  want = SCENE_YARD;
  elapsed = 0.0f;

  if (!_demoRunning) {
    // Shared Demo Mode pacing (2 s initial delay, 5 s gap between steps)
    if (!_demo.pollNext(dt, false)) return;
    const DemoStep &step = DEMO_STEPS[_demo.step % DEMO_STEP_COUNT];
    _demoRunning = true;
    _demoTimer = 0.0f;
    _demoHold = 0.0f;
    // Decorations show off best at night, Flying Ace runs at noon, school runs
    // in bright morning daylight, meals match their real clock hour skies, else daylight sweep
    _demoSkyHour = (step.kind == DK_DECOR)  ? 21.0f
                 : (step.kind == DK_ACE)    ? 12.0f
                 : (step.kind == DK_SCHOOL) ? 11.0f
                 : (step.kind == DK_MEAL)   ? ((step.arg == MEAL_BREAKFAST) ? 8.0f
                                             : (step.arg == MEAL_LUNCH)     ? 13.0f
                                                                            : 18.0f)
                 : DEMO_DAY_HOURS[_demo.step % (sizeof(DEMO_DAY_HOURS) / sizeof(DEMO_DAY_HOURS[0]))];
    switch (step.kind) {
      case DK_WRITER:  startWriter(step.arg); break;
      case DK_VISIT:   startVisit(step.arg, 0); break;
      case DK_PAIR:    startVisit(step.arg, 1); break;
      case DK_CRITTER: startCritter(step.arg); break;
      case DK_DECOR:   _demoDecorKind = step.arg; startDecor(); break;
      default: break;
    }
  }

  _demo.pollNext(dt, true);
  const DemoStep &step = DEMO_STEPS[_demo.step % DEMO_STEP_COUNT];
  _demoTimer += dt;

  bool done = false;
  switch (step.kind) {
    case DK_SCHOOL:
      want = SCENE_SCHOOL;
      _schoolHallLen = SCHOOL_HALL_DEMO_S;
      elapsed = _demoTimer;
      done = _demoTimer >= (SCHOOL_INTRO_S + SCHOOL_HALL_DEMO_S + SCHOOL_OUTRO_S);
      break;
    case DK_WRITER:
      done = (_writerStage == 0 && _dogMode == DOG_SLEEP);
      break;
    case DK_MEAL:
      want = SCENE_MEAL;
      _mealType = static_cast<MealType>(step.arg);
      elapsed = _demoTimer;
      done = _demoTimer >= MEAL_DURATION_S;
      break;
    case DK_VISIT:
    case DK_PAIR:
      done = (_visitorPhase == V_IDLE && _dogMode == DOG_SLEEP);
      break;
    case DK_CRITTER:
      done = (_critter == CRITTER_NONE && _dogMode == DOG_SLEEP);
      break;
    case DK_DECOR:
      if (_decorStage == 0 && _dogMode == DOG_SLEEP) {
        // Admire the decorations glowing for a few seconds
        _demoHold += dt;
        done = _demoHold > 4.0f;
        if (done) _demoDecorKind = 0;
      }
      break;
    case DK_SHORT:
      want = SCENE_SHORT;
      _shortType = static_cast<ShortDream>(step.arg);
      elapsed = _demoTimer;
      done = _demoTimer >= SHORT_DREAM_DEMO_S;
      break;
    case DK_ACE:
      if (_demoTimer < DEMO_ACE_AIR_S) {
        want = SCENE_AIR;
        elapsed = _demoTimer;
      } else {
        want = SCENE_DREAM;
        elapsed = _demoTimer - DEMO_ACE_AIR_S;
      }
      done = _demoTimer >= DEMO_ACE_AIR_S + DREAM_FADE_IN_END_S;
      break;
  }
  if (done) {
    want = SCENE_YARD;
    _demoRunning = false;
    _demoTimer = 0.0f;
    _demo.advance(DEMO_STEP_COUNT);
  }
}

void SnoopyClockface::update()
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
  if (_animTime >= 600.0f) _animTime -= 600.0f;

  TimeSnapshot snap = _dateTime->snapshot();
  updateMoonPhase(snap);

  // Sub-second clock for smooth daydream choreography
  if (snap.second != _lastSecond) {
    _lastSecond = snap.second;
    _secAnchorMillis = now;
  }
  float frac = static_cast<float>(now - _secAnchorMillis) / 1000.0f;
  if (frac > 0.999f) frac = 0.999f;

  Scene want = SCENE_YARD;
  float elapsed = 0.0f;
  if (_demo.enabled) {
    updateDemo(dt, want, elapsed);
    int h = static_cast<int>(_demoSkyHour);
    updateSky(h, static_cast<int>((_demoSkyHour - h) * 60.0f));
  } else {
    updateSky(snap.hour, snap.minute);
  }
  refreshDecorAllowed(snap);
  if (_demo.enabled) {
    // scene chosen by the demo controller above
  } else if (snap.hour == 12) {
    want = SCENE_AIR;
    elapsed = snap.minute * 60.0f + snap.second + frac;
  } else if (isDaydreamTime(snap)) {
    want = SCENE_DREAM;
    elapsed = snap.second + frac;
  } else if (isSchoolTripTime(snap, frac, elapsed)) {
    want = SCENE_SCHOOL;
    _schoolHallLen = SCHOOL_HALL_S;
  } else if (isMealTime(snap, frac, _mealType, elapsed)) {
    want = SCENE_MEAL;
  } else if (isShortDreamTime(snap, frac, elapsed)) {
    want = SCENE_SHORT;
    _shortType = static_cast<ShortDream>(snap.hour % 4);
  }
  if (want != _scene) {
    enterScene(want);
  }

  if (_scene == SCENE_AIR) {
    _skyMode = SKY_MIDDAY;
    _airEndElapsed = elapsed;
    updateAmbient(dt);
    updateAir(dt, elapsed);
    updateParticles(dt);
    renderAir(elapsed);
    renderParticles();
  } else if (_scene == SCENE_DREAM) {
    _skyMode = SKY_MIDDAY;
    if (elapsed < DREAM_FADE_OUT_S) {
      // Keep flying smoothly from where the flight left off while fading out
      updateAir(dt, _airEndElapsed + elapsed);
    } else {
      _cloudSpeed = 0.9f;
    }
    updateAmbient(dt);
    updateParticles(dt);
    renderDream(elapsed);
  } else if (_scene == SCENE_SHORT) {
    updateAmbient(dt);
    updateShort(dt, elapsed);
    updateParticles(dt);
    renderShort(elapsed);
  } else if (_scene == SCENE_SCHOOL) {
    updateAmbient(dt);
    updateSchool(dt, elapsed);
    updateParticles(dt);
    renderSchool(elapsed);
  } else if (_scene == SCENE_MEAL) {
    updateAmbient(dt);
    updateMeal(dt, elapsed);
    updateParticles(dt);
    renderMeal(elapsed);
  } else {
    bool daytime = _demo.enabled || (snap.hour >= 7 && snap.hour < 20);
    // There's only ice to skate on from December 1 through March 10
    _skatingSeason = (snap.month == 12) || (snap.month <= 2) ||
                     (snap.month == 3 && snap.day <= 10);

    _dogHop = 0.0f;
    updateAmbient(dt);
    updateDecor(dt, snap);
    updateVisitor(dt, daytime);
    updateCritter(dt, daytime);
    updateWriter(dt, daytime);
    updateDog(dt);
    updateParticles(dt);

    int16_t shakeX = 0;
    if (_shakeTimer > 0.0f) {
      shakeX = (fmodf(_shakeTimer, 0.07f) < 0.035f) ? 1 : -1;
    }
    renderYardScene(shakeX);
    if (_skyMode == SKY_NIGHT) {
      renderFireflies();
    }
    renderParticles();
  }

  drawFbCompactTimePill(_fb, MATRIX_SIZE, MATRIX_SIZE,
                        snap.hour, snap.minute, snap.isAM,
                        TIME_PILL_TOP_Y, COLOR_TIME_BG, COLOR_TIME_FG);
  drawFbShortDatePill(_fb, MATRIX_SIZE, MATRIX_SIZE,
                      snap.month, snap.day, DATE_RIGHT_EDGE_X,
                      TIME_PILL_TOP_Y, COLOR_TIME_BG, COLOR_TIME_FG);

  flushFbDiff(_display, _fb, _prevFb, MATRIX_SIZE, MATRIX_SIZE, _forceFullFlush);
  _forceFullFlush = false;
}
