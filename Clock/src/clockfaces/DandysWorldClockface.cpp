#include "DandysWorldClockface.h"
#include "ClockfaceCommon.h"
#include "../core/WifiConfig.h"
#include <math.h>
#include <new>
#include <string.h>

namespace {
const float PI_F = 3.14159265f;

// Stage & layout geometry (64x64 matrix)
const int16_t HEADER_H          = 10; // y = 0..9
const int16_t CAB_LEFT          = 5;  // x = 5..58 (54 px wide)
const int16_t CAB_RIGHT         = 58;
const int16_t CAB_TOP           = 10; // y = 10..53 (44 px tall)
const int16_t CAB_BOTTOM        = 53;
const int16_t CAB_WIDTH         = CAB_RIGHT - CAB_LEFT + 1;
const int16_t CAB_HEIGHT        = CAB_BOTTOM - CAB_TOP + 1;
const int16_t STAGE_CENTER_X    = 32;
const int16_t STAGE_GROUND_Y    = 49;
const int16_t FLOOR_LINE_Y      = 45;

// Bottom clock bar (matches Aquarium / Haunted House / Christmas / Snoopy)
const int16_t TIME_PILL_TOP_Y   = 55;
const int16_t DATE_RIGHT_EDGE_X = 61;
const uint16_t COLOR_TIME_BG    = 0x0000;
const uint16_t COLOR_TIME_FG    = 0xFFFF;

// High-contrast elevator frame & door palette
const uint16_t COLOR_BLACK       = 0x0000;
const uint16_t COLOR_WHITE       = 0xFFFF;
const uint16_t COLOR_BRASS_DARK  = 0x4180;
const uint16_t COLOR_BRASS_MID   = 0xA3E2;
const uint16_t COLOR_BRASS_HI    = 0xFE89;
const uint16_t COLOR_HEADER_BG   = 0x0000; // Pure black for maximum text contrast
const uint16_t COLOR_DOOR_DARK   = 0x18E4;
const uint16_t COLOR_DOOR_MID    = 0x31C8;
const uint16_t COLOR_DOOR_LIGHT  = 0x5AEB;
const uint16_t COLOR_DOOR_SHINE  = 0x8C71;
const uint16_t COLOR_BULB_OFF    = 0x3186;
const uint16_t COLOR_BULB_WARM   = 0xFFE6;
const uint16_t COLOR_BULB_DING   = 0xFFFF;
const uint16_t COLOR_BTN_UP      = 0x37E6;
const uint16_t COLOR_BTN_IDLE    = 0x39E7;

// Phase durations (seconds)
const float DOOR_OPEN_SECS       = 0.80f;
const float DOOR_CLOSE_SECS      = 0.70f;
const float TRAVEL_SECS          = 1.05f;
const float INTERACT_DURATION_S  = 4.20f; // Multi-stage in-game character action choreography

struct ToonTheme {
  const char *name;
  uint16_t nameColor;
  uint16_t wallTop;      // Deep low-luminance tones so bright Toons pop!
  uint16_t wallBottom;
  uint16_t stripeColor;
  uint16_t floorA;
  uint16_t floorB;
  uint16_t particleColors[3];
  uint8_t  buddies[3];   // 3 distinct paired buddies for this Toon's 3 in-game interactions
};

const ToonTheme TOON_THEMES[9] = {
  // 0: Dandy — buddies: Pebble (Tape), Sprout (Medkit), Vee (Speed Candy)
  { "DANDY",   0xFFE0, 0x0043, 0x08A5, 0x0084, 0x18E4, 0x1083, { 0xF800, 0xFFE0, 0x07E0 }, { 2, 4, 5 } },
  // 1: Astro — buddies: Dandy (Nap Time), Pebble (Stealth Cloak), Sprout (Starlight Lullaby)
  { "ASTRO",   0x87FF, 0x1002, 0x1824, 0x1803, 0x1843, 0x1002, { 0x87FF, 0xFFE0, 0xFFFF }, { 0, 2, 4 } },
  // 2: Pebble — buddies: Shelly (Speak! + Tape), Dandy (Pop Find), Vee (Zoomies Distractor)
  { "PEBBLE",  0xFFFF, 0x0023, 0x0865, 0x0044, 0x18A4, 0x1063, { 0xFFFF, 0x07FF, 0xFFE0 }, { 3, 0, 5 } },
  // 3: Shelly — buddies: Vee (Machine Crank), Sprout (Inspiration Boost), Pebble (Fossil Show)
  { "SHELLY",  0xFFE6, 0x0083, 0x0905, 0x00C4, 0x10A4, 0x0863, { 0xFFE0, 0xFD20, 0xFFFF }, { 5, 4, 2 } },
  // 4: Sprout — buddies: Astro (Baked w/ Love), Shelly (Overprotective Bandage), Dandy (Tape Gather)
  { "SPROUT",  0xFBAE, 0x0023, 0x0865, 0x0044, 0x1064, 0x0843, { 0xF9CE, 0x47F0, 0xFFFF }, { 1, 3, 0 } },
  // 5: Vee — buddies: Shelly (Mic Check), Dandy (Game Show Quiz), Astro (Camera Item Spot)
  { "VEE",     0x5FE0, 0x1002, 0x1824, 0x1023, 0x1844, 0x1022, { 0x5FE0, 0xB7E8, 0xFFE0 }, { 3, 0, 1 } },
  // 6: Gourdy — buddies: Bobette (Pumpkin BOO!), Bassie (Lantern Glow), Pebble (Candy Bucket)
  { "GOURDY",  0xFBA0, 0x0803, 0x1025, 0x0824, 0x1844, 0x1022, { 0xFA40, 0xFFE0, 0xD35F }, { 8, 7, 2 } },
  // 7: Bassie — buddies: Gourdy (Egg Drop), Shelly (Bandage Drop), Bobette (Petal Twirl)
  { "BASSIE",  0xFBAE, 0x0082, 0x0104, 0x00A3, 0x08C3, 0x0062, { 0xFBAE, 0xFFE0, 0xB7FF }, { 6, 3, 8 } },
  // 8: Bobette — buddies: Bassie (Gift Box), Pebble (Snowball Toss), Gourdy (Ornament Shine)
  { "BOBETTE", 0xFA8A, 0x0023, 0x0885, 0x0044, 0x1084, 0x0843, { 0xFFFF, 0xFFE0, 0xF800 }, { 7, 2, 6 } }
};

// Compact 3x5 uppercase font for elevator header (A-Z, 0-9, space)
uint8_t tinyGlyphRow(char c, uint8_t row)
{
  if (row >= 5) return 0;
  switch (c) {
    case 'A': { static const uint8_t g[5] = { 0x2, 0x5, 0x7, 0x5, 0x5 }; return g[row]; }
    case 'B': { static const uint8_t g[5] = { 0x6, 0x5, 0x6, 0x5, 0x6 }; return g[row]; }
    case 'C': { static const uint8_t g[5] = { 0x3, 0x4, 0x4, 0x4, 0x3 }; return g[row]; }
    case 'D': { static const uint8_t g[5] = { 0x6, 0x5, 0x5, 0x5, 0x6 }; return g[row]; }
    case 'E': { static const uint8_t g[5] = { 0x7, 0x4, 0x6, 0x4, 0x7 }; return g[row]; }
    case 'F': { static const uint8_t g[5] = { 0x7, 0x4, 0x6, 0x4, 0x4 }; return g[row]; }
    case 'G': { static const uint8_t g[5] = { 0x3, 0x4, 0x5, 0x5, 0x3 }; return g[row]; }
    case 'H': { static const uint8_t g[5] = { 0x5, 0x5, 0x7, 0x5, 0x5 }; return g[row]; }
    case 'I': { static const uint8_t g[5] = { 0x7, 0x2, 0x2, 0x2, 0x7 }; return g[row]; }
    case 'L': { static const uint8_t g[5] = { 0x4, 0x4, 0x4, 0x4, 0x7 }; return g[row]; }
    case 'N': { static const uint8_t g[5] = { 0x6, 0x5, 0x5, 0x5, 0x5 }; return g[row]; }
    case 'O': { static const uint8_t g[5] = { 0x2, 0x5, 0x5, 0x5, 0x2 }; return g[row]; }
    case 'P': { static const uint8_t g[5] = { 0x6, 0x5, 0x6, 0x4, 0x4 }; return g[row]; }
    case 'R': { static const uint8_t g[5] = { 0x6, 0x5, 0x6, 0x5, 0x5 }; return g[row]; }
    case 'S': { static const uint8_t g[5] = { 0x3, 0x4, 0x2, 0x1, 0x6 }; return g[row]; }
    case 'T': { static const uint8_t g[5] = { 0x7, 0x2, 0x2, 0x2, 0x2 }; return g[row]; }
    case 'U': { static const uint8_t g[5] = { 0x5, 0x5, 0x5, 0x5, 0x7 }; return g[row]; }
    case 'V': { static const uint8_t g[5] = { 0x5, 0x5, 0x5, 0x5, 0x2 }; return g[row]; }
    case 'Y': { static const uint8_t g[5] = { 0x5, 0x5, 0x2, 0x2, 0x2 }; return g[row]; }
    case '0': { static const uint8_t g[5] = { 0x7, 0x5, 0x5, 0x5, 0x7 }; return g[row]; }
    case '1': { static const uint8_t g[5] = { 0x2, 0x6, 0x2, 0x2, 0x7 }; return g[row]; }
    case '2': { static const uint8_t g[5] = { 0x7, 0x1, 0x7, 0x4, 0x7 }; return g[row]; }
    case '3': { static const uint8_t g[5] = { 0x7, 0x1, 0x7, 0x1, 0x7 }; return g[row]; }
    case '4': { static const uint8_t g[5] = { 0x5, 0x5, 0x7, 0x1, 0x1 }; return g[row]; }
    case '5': { static const uint8_t g[5] = { 0x7, 0x4, 0x7, 0x1, 0x7 }; return g[row]; }
    case '6': { static const uint8_t g[5] = { 0x7, 0x4, 0x7, 0x5, 0x7 }; return g[row]; }
    case '7': { static const uint8_t g[5] = { 0x7, 0x1, 0x1, 0x1, 0x1 }; return g[row]; }
    case '8': { static const uint8_t g[5] = { 0x7, 0x5, 0x7, 0x5, 0x7 }; return g[row]; }
    case '9': { static const uint8_t g[5] = { 0x7, 0x5, 0x7, 0x1, 0x7 }; return g[row]; }
    case '!': { static const uint8_t g[5] = { 0x2, 0x2, 0x2, 0x0, 0x2 }; return g[row]; }
    case '-': { static const uint8_t g[5] = { 0x0, 0x0, 0x7, 0x0, 0x0 }; return g[row]; }
    case 'K': { static const uint8_t g[5] = { 0x5, 0x5, 0x6, 0x5, 0x5 }; return g[row]; }
    default:  return 0;
  }
}

uint16_t blend565(uint16_t bg, uint16_t fg, uint8_t alpha)
{
  if (alpha == 0) return bg;
  if (alpha == 255) return fg;
  uint16_t inv = 255 - alpha;
  uint16_t br = (bg >> 11) & 0x1F;
  uint16_t bgc = (bg >> 5) & 0x3F;
  uint16_t bb = bg & 0x1F;
  uint16_t fr = (fg >> 11) & 0x1F;
  uint16_t fgc = (fg >> 5) & 0x3F;
  uint16_t fb = fg & 0x1F;
  uint16_t r = (br * inv + fr * alpha + 127) / 255;
  uint16_t g = (bgc * inv + fgc * alpha + 127) / 255;
  uint16_t b = (bb * inv + fb * alpha + 127) / 255;
  return (r << 11) | (g << 5) | b;
}

float smoothStep(float t)
{
  if (t <= 0.0f) return 0.0f;
  if (t >= 1.0f) return 1.0f;
  return t * t * (3.0f - 2.0f * t);
}

// Smooth envelope: ramps 0->1 over [0..0.18], holds 1 over [0.18..0.82], ramps 1->0 over [0.82..1]
float presenceEnvelope(float t)
{
  if (t <= 0.0f || t >= 1.0f) return 0.0f;
  if (t < 0.18f) return smoothStep(t / 0.18f);
  if (t > 0.82f) return smoothStep((1.0f - t) / 0.18f);
  return 1.0f;
}
} // namespace

DandysWorldClockface::DandysWorldClockface(Adafruit_GFX *display)
  : _display(display)
{
}

DandysWorldClockface::~DandysWorldClockface()
{
  delete[] _fb;
  _fb = nullptr;
  delete[] _prevFb;
  _prevFb = nullptr;
}

void DandysWorldClockface::setup(CWDateTime *dateTime)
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
  _forceFullFlush = true;
  _lastMinute = -1;
  _lastHour = -1;
  _currentMonth = 1;
  _currentDay = 1;
  _isBirthday = false;

  _animTime = 0.0f;
  _currentToon = TOON_DANDY;
  _nextToon = TOON_ASTRO;
  _floorNumber = 1;
  _floorStepCount = 0;
  _shopPartyActive = false;
  _shopPartyPending = false;
  _blackoutActive = false;
  _blackoutTimer = 0.0f;
  _doorRippleTimer = 1.0f;
  _phase = PHASE_OPENING;
  _phaseTimer = 0.0f;
  _doorOpen = 0.0f;
  _blinkTimer = 2.6f;
  _blinkDuration = 0.0f;
  _interactTimer = 1.2f;
  _interactProgress = 0.0f;
  _activeVariant = 0;
  memset(_toonVariant, 0, sizeof(_toonVariant));
  _dingFlash = 1.0f;

  _demo.reset(WifiConfig::loadDemoDandysWorld());
  resetParticles();

  if (_display) {
    _display->fillRect(0, 0, MATRIX_SIZE, MATRIX_SIZE, COLOR_BLACK);
  }
  update();
}

void DandysWorldClockface::teardown()
{
  delete[] _fb;
  _fb = nullptr;
  delete[] _prevFb;
  _prevFb = nullptr;
  _forceFullFlush = true;
  if (_display) {
    _display->fillRect(0, 0, MATRIX_SIZE, MATRIX_SIZE, COLOR_BLACK);
  }
}

void DandysWorldClockface::setPx(int16_t x, int16_t y, uint16_t color)
{
  if (!_fb || x < 0 || x >= MATRIX_SIZE || y < 0 || y >= MATRIX_SIZE) return;
  _fb[y * MATRIX_SIZE + x] = color;
}

void DandysWorldClockface::setPxAlpha(int16_t x, int16_t y, uint16_t color, uint8_t alpha)
{
  if (!_fb || x < 0 || x >= MATRIX_SIZE || y < 0 || y >= MATRIX_SIZE) return;
  uint16_t &dst = _fb[y * MATRIX_SIZE + x];
  dst = blend565(dst, color, alpha);
}

void DandysWorldClockface::fillRectFb(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color)
{
  if (!_fb || w <= 0 || h <= 0) return;
  int16_t x0 = x < 0 ? 0 : x;
  int16_t y0 = y < 0 ? 0 : y;
  int16_t x1 = (x + w > MATRIX_SIZE) ? MATRIX_SIZE : (x + w);
  int16_t y1 = (y + h > MATRIX_SIZE) ? MATRIX_SIZE : (y + h);
  for (int16_t py = y0; py < y1; ++py) {
    uint16_t *row = _fb + py * MATRIX_SIZE;
    for (int16_t px = x0; px < x1; ++px) {
      row[px] = color;
    }
  }
}

void DandysWorldClockface::drawHLineFb(int16_t x, int16_t y, int16_t w, uint16_t color)
{
  fillRectFb(x, y, w, 1, color);
}

void DandysWorldClockface::drawVLineFb(int16_t x, int16_t y, int16_t h, uint16_t color)
{
  fillRectFb(x, y, 1, h, color);
}

void DandysWorldClockface::fillCircleFb(int16_t cx, int16_t cy, int16_t r, uint16_t color)
{
  if (r <= 0) {
    setPx(cx, cy, color);
    return;
  }
  int32_t r2 = static_cast<int32_t>(r) * r;
  for (int16_t dy = -r; dy <= r; ++dy) {
    for (int16_t dx = -r; dx <= r; ++dx) {
      if (dx * dx + dy * dy <= r2) {
        setPx(cx + dx, cy + dy, color);
      }
    }
  }
}

void DandysWorldClockface::drawCircleFb(int16_t cx, int16_t cy, int16_t r, uint16_t color)
{
  if (r <= 0) {
    setPx(cx, cy, color);
    return;
  }
  int16_t x = r;
  int16_t y = 0;
  int16_t err = 1 - x;
  while (x >= y) {
    setPx(cx + x, cy + y, color);
    setPx(cx + y, cy + x, color);
    setPx(cx - y, cy + x, color);
    setPx(cx - x, cy + y, color);
    setPx(cx - x, cy - y, color);
    setPx(cx - y, cy - x, color);
    setPx(cx + y, cy - x, color);
    setPx(cx + x, cy - y, color);
    ++y;
    if (err < 0) {
      err += 2 * y + 1;
    } else {
      --x;
      err += 2 * (y - x) + 1;
    }
  }
}

void DandysWorldClockface::fillEllipseFb(int16_t cx, int16_t cy, int16_t rx, int16_t ry, uint16_t color)
{
  if (rx <= 0 || ry <= 0) return;
  float invRx2 = 1.0f / static_cast<float>(rx * rx);
  float invRy2 = 1.0f / static_cast<float>(ry * ry);
  for (int16_t dy = -ry; dy <= ry; ++dy) {
    float fy = (dy * dy) * invRy2;
    for (int16_t dx = -rx; dx <= rx; ++dx) {
      if ((dx * dx) * invRx2 + fy <= 1.02f) {
        setPx(cx + dx, cy + dy, color);
      }
    }
  }
}

void DandysWorldClockface::drawLineFb(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color)
{
  int16_t dx = abs(x1 - x0);
  int16_t sx = (x0 < x1) ? 1 : -1;
  int16_t dy = -abs(y1 - y0);
  int16_t sy = (y0 < y1) ? 1 : -1;
  int16_t err = dx + dy;
  for (;;) {
    setPx(x0, y0, color);
    if (x0 == x1 && y0 == y1) break;
    int16_t e2 = 2 * err;
    if (e2 >= dy) {
      err += dy;
      x0 += sx;
    }
    if (e2 <= dx) {
      err += dx;
      y0 += sy;
    }
  }
}

void DandysWorldClockface::drawTinyText(int16_t x, int16_t y, const char *text, uint16_t color)
{
  if (!text) return;
  int16_t cursor = x;
  for (const char *p = text; *p; ++p) {
    char c = *p;
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    if (c == ' ') {
      cursor += 3;
      continue;
    }
    for (uint8_t row = 0; row < 5; ++row) {
      uint8_t bits = tinyGlyphRow(c, row);
      for (uint8_t col = 0; col < 3; ++col) {
        if (bits & (0x04 >> col)) {
          setPx(cursor + col, y + row, color);
        }
      }
    }
    cursor += 4;
  }
}

void DandysWorldClockface::drawTinyTextCentered(int16_t centerX, int16_t y, const char *text, uint16_t color)
{
  if (!text) return;
  int16_t totalW = 0;
  for (const char *p = text; *p; ++p) {
    totalW += (*p == ' ') ? 3 : 4;
  }
  if (totalW > 0) totalW -= 1;
  drawTinyText(centerX - totalW / 2, y, text, color);
}

void DandysWorldClockface::resetParticles()
{
  for (uint8_t i = 0; i < PARTICLE_COUNT; ++i) {
    _particles[i].active = false;
  }
  _particleSpawnTimer = 0.0f;
}

void DandysWorldClockface::spawnParticle(bool burst, int16_t originX, int16_t originY)
{
  int slot = -1;
  for (uint8_t i = 0; i < PARTICLE_COUNT; ++i) {
    if (!_particles[i].active) {
      slot = i;
      break;
    }
  }
  if (slot < 0) return;

  Particle &p = _particles[slot];
  const ToonTheme &theme = TOON_THEMES[_currentToon];
  p.active = true;
  p.life = 0.0f;
  p.phase = randFloat(0.0f, 2.0f * PI_F);
  p.color = theme.particleColors[random(0, 3)];

  if ((_currentToon == TOON_BOBETTE || _currentMonth == 12) && !burst && !_isBirthday && !_shopPartyActive) {
    // Gentle falling snowflakes for Bobette or December!
    p.x = randFloat(CAB_LEFT + 3.0f, CAB_RIGHT - 3.0f);
    p.y = CAB_TOP + 2.0f;
    p.vx = randFloat(-2.5f, 2.5f);
    p.vy = randFloat(7.0f, 11.5f);
    p.maxLife = randFloat(2.8f, 4.2f);
    p.kind = 3;
  } else if ((_isBirthday || _shopPartyActive) && !burst) {
    // Festive falling rainbow confetti during Birthday Mode or Hourly Shop Party!
    static const uint16_t CONFETTI[6] = { 0xF800, 0xFFE0, 0x5FE0, 0x07FF, 0xFBAE, 0xD35F };
    p.x = randFloat(CAB_LEFT + 3.0f, CAB_RIGHT - 3.0f);
    p.y = CAB_TOP + 2.0f;
    p.vx = randFloat(-4.0f, 4.0f);
    p.vy = randFloat(9.0f, 15.0f);
    p.maxLife = randFloat(2.2f, 3.4f);
    p.color = CONFETTI[random(0, 6)];
    p.kind = 1;
  } else if (burst) {
    float angle = randFloat(-PI_F, 0.1f);
    float speed = randFloat(9.0f, 19.0f);
    p.x = static_cast<float>(originX) + randFloat(-4.0f, 4.0f);
    p.y = static_cast<float>(originY) + randFloat(-3.0f, 3.0f);
    p.vx = cosf(angle) * speed;
    p.vy = sinf(angle) * speed - 4.0f;
    p.maxLife = randFloat(0.9f, 1.5f);
    p.kind = (_currentToon == TOON_SPROUT || _currentToon == TOON_PEBBLE) ? 2 : 0;
  } else {
    bool leftSide = (random(0, 2) == 0);
    p.x = leftSide ? randFloat(CAB_LEFT + 3.0f, 18.0f) : randFloat(46.0f, CAB_RIGHT - 3.0f);
    p.y = randFloat(24.0f, 44.0f);
    p.vx = randFloat(-1.8f, 1.8f);
    p.vy = randFloat(-5.5f, -2.2f);
    p.maxLife = randFloat(1.8f, 2.8f);
    p.kind = (_currentToon == TOON_ASTRO || _currentToon == TOON_VEE) ? 0 : 1;
  }
}

void DandysWorldClockface::updateParticles(float dt)
{
  if (_doorOpen > 0.4f) {
    _particleSpawnTimer -= dt;
    if (_particleSpawnTimer <= 0.0f) {
      spawnParticle(false, STAGE_CENTER_X, 32);
      _particleSpawnTimer = (_currentToon == TOON_BOBETTE) ? 0.28f : 0.48f;
    }
  }

  for (uint8_t i = 0; i < PARTICLE_COUNT; ++i) {
    Particle &p = _particles[i];
    if (!p.active) continue;
    p.life += dt;
    if (p.life >= p.maxLife) {
      p.active = false;
      continue;
    }
    p.phase += dt * 3.0f;
    p.x += (p.vx + sinf(p.phase) * 2.0f) * dt;
    p.y += p.vy * dt;
    if (p.x < CAB_LEFT + 1 || p.x > CAB_RIGHT - 1 ||
        p.y < CAB_TOP + 1 || p.y > CAB_BOTTOM - 1) {
      p.active = false;
    }
  }
}

uint8_t DandysWorldClockface::pickNextToon()
{
  ++_floorStepCount;

  // Seasonal tie-in: feature the seasonal Main Toon every 3rd floor during their season
  // (while still rotating cleanly through all 9 Toons!)
  if (!_demo.enabled && (_floorStepCount % 3 == 0)) {
    if (_currentMonth == 10 && _currentToon != TOON_GOURDY)  return TOON_GOURDY;  // October: Halloween
    if (_currentMonth == 12 && _currentToon != TOON_BOBETTE) return TOON_BOBETTE; // December: Christmas
    if ((_currentMonth == 3 || _currentMonth == 4) && _currentToon != TOON_BASSIE) {
      return TOON_BASSIE; // Spring: Easter
    }
  }
  return static_cast<uint8_t>((_currentToon + 1) % TOON_COUNT);
}

void DandysWorldClockface::triggerNextFloor(uint8_t targetToon, bool shopParty)
{
  _nextToon = targetToon % TOON_COUNT;
  _shopPartyPending = shopParty;
  if (_phase == PHASE_SHOWING || _phase == PHASE_OPENING) {
    _phase = PHASE_CLOSING;
    _phaseTimer = 0.0f;
    _interactProgress = 0.0f;
    _blackoutActive = false;
    _blackoutTimer = 0.0f;
  }
}

void DandysWorldClockface::updateAnimation(float dt, const TimeSnapshot &snap)
{
  _currentMonth = snap.month;
  _currentDay   = snap.day;
  _isBirthday   = (snap.month == 10 && snap.day == 29);

  _animTime += dt;
  if (_animTime >= 3600.0f) {
    _animTime -= 3600.0f; // Keep float trig precision crisp over multi-day uptime
  }
  if (_dingFlash > 0.0f) {
    _dingFlash -= dt * 1.8f;
    if (_dingFlash < 0.0f) _dingFlash = 0.0f;
  }
  if (_doorRippleTimer > 0.0f) {
    _doorRippleTimer -= dt * 1.4f;
    if (_doorRippleTimer < 0.0f) _doorRippleTimer = 0.0f;
  }

  // Cozy Blackout timer (glows softly for 4.5s then lights click back on!)
  if (_blackoutActive) {
    _blackoutTimer -= dt;
    if (_blackoutTimer <= 0.0f) {
      _blackoutActive = false;
      _blackoutTimer = 0.0f;
      _dingFlash = 0.9f; // Cheerful light-back-on flash!
    }
  }

  // Blinking
  if (_blinkDuration > 0.0f) {
    _blinkDuration -= dt;
    if (_blinkDuration < 0.0f) _blinkDuration = 0.0f;
  } else {
    _blinkTimer -= dt;
    if (_blinkTimer <= 0.0f) {
      _blinkDuration = 0.14f;
      _blinkTimer = randFloat(2.4f, 4.8f);
    }
  }

  // Interactive buddy / birthday act while showing
  if (_phase == PHASE_SHOWING && !_shopPartyActive) {
    if (_interactProgress > 0.0f) {
      float prev = _interactProgress;
      _interactProgress += dt / INTERACT_DURATION_S;
      if (prev < 0.55f && _interactProgress >= 0.55f) {
        for (uint8_t b = 0; b < 6; ++b) {
          spawnParticle(true, 38, 34);
        }
      }
      if (_interactProgress >= 1.0f) {
        _interactProgress = 0.0f;
      }
    } else {
      _interactTimer -= dt;
      if (_interactTimer <= 0.0f) {
        _activeVariant = _toonVariant[_currentToon];
        _toonVariant[_currentToon] = static_cast<uint8_t>((_toonVariant[_currentToon] + 1) % 3);
        _interactProgress = 0.001f;
        _interactTimer = _demo.enabled ? 99.0f : randFloat(5.0f, 7.5f);
      }
    }
  }

  // Elevator state machine
  switch (_phase) {
    case PHASE_OPENING: {
      _phaseTimer += dt;
      float t = _phaseTimer / DOOR_OPEN_SECS;
      _doorOpen = smoothStep(t);
      if (t >= 1.0f) {
        _doorOpen = 1.0f;
        _phase = PHASE_SHOWING;
        _phaseTimer = 0.0f;
        _interactTimer = _demo.enabled ? 0.65f : 2.2f;
      }
      break;
    }

    case PHASE_SHOWING: {
      _phaseTimer += dt;
      _doorOpen = 1.0f;
      break;
    }

    case PHASE_CLOSING: {
      _phaseTimer += dt;
      float t = _phaseTimer / DOOR_CLOSE_SECS;
      _doorOpen = 1.0f - smoothStep(t);
      if (t >= 1.0f) {
        _doorOpen = 0.0f;
        _phase = PHASE_TRAVEL;
        _phaseTimer = 0.0f;
        resetParticles();
      }
      break;
    }

    case PHASE_TRAVEL: {
      _phaseTimer += dt;
      _doorOpen = 0.0f;
      if (_phaseTimer >= TRAVEL_SECS) {
        _shopPartyActive = _shopPartyPending;
        _shopPartyPending = false;
        _currentToon = _shopPartyActive ? TOON_DANDY : _nextToon;
        _floorNumber = static_cast<uint8_t>(_currentToon + 1);
        _phase = PHASE_OPENING;
        _phaseTimer = 0.0f;
        _dingFlash = 1.0f;
        _doorRippleTimer = 1.0f;

        // Cozy Blackout on :15/:30/:45 in normal mode, or on Astro/Vee/Gourdy in Demo Mode!
        if (!_shopPartyActive && !_isBirthday) {
          bool quarterHour = (!_demo.enabled && (snap.minute == 15 || snap.minute == 30 || snap.minute == 45));
          bool demoGlow    = (_demo.enabled && (_currentToon == TOON_ASTRO || _currentToon == TOON_VEE));
          if (quarterHour || demoGlow) {
            _blackoutActive = true;
            _blackoutTimer = 4.5f;
          }
        }
        for (uint8_t b = 0; b < 4; ++b) {
          spawnParticle(false, STAGE_CENTER_X, 32);
        }
      }
      break;
    }
  }

  // Scheduling: Demo Mode (9 Toons + Hourly Shop Party showcase) vs Normal Mode
  bool busy = (_phase != PHASE_SHOWING) || (_interactProgress > 0.0f) ||
              (_shopPartyActive && _phaseTimer < 4.5f);
  if (_demo.enabled) {
    if (_demo.pollNext(dt, busy)) {
      // Steps 0..8 = all 9 Toons, Step 9 = Dandy's Shop Intermission Party!
      uint8_t nextStep = static_cast<uint8_t>((_demo.step + 1) % (TOON_COUNT + 1));
      if (nextStep == TOON_COUNT) {
        triggerNextFloor(TOON_DANDY, true);
      } else {
        triggerNextFloor(nextStep, false);
      }
      _demo.advance(TOON_COUNT + 1);
    }
  } else {
    if (_lastHour >= 0 && snap.hour != _lastHour) {
      // Top of every hour: Dandy's Shop Intermission Party!
      triggerNextFloor(TOON_DANDY, true);
    } else if (_lastMinute >= 0 && snap.minute != _lastMinute) {
      triggerNextFloor(pickNextToon(), false);
    }
  }
  _lastMinute = snap.minute;
  _lastHour   = snap.hour;

  updateParticles(dt);
}

void DandysWorldClockface::drawCabBackdrop()
{
  const ToonTheme &theme = TOON_THEMES[_currentToon];

  // Cozy Blackout Mode: pitch-dark cab so glowing Toons & sparkles shine!
  if (_blackoutActive) {
    fillRectFb(CAB_LEFT, CAB_TOP, CAB_WIDTH, CAB_HEIGHT, COLOR_BLACK);
    // Faint warm glow halo around center stage
    for (int16_t y = CAB_TOP + 6; y < FLOOR_LINE_Y; ++y) {
      for (int16_t x = CAB_LEFT + 8; x <= CAB_RIGHT - 8; ++x) {
        int16_t dx = x - STAGE_CENTER_X;
        int16_t dy = y - 30;
        int32_t d2 = dx * dx + dy * dy;
        if (d2 < 260) {
          uint8_t a = static_cast<uint8_t>(30 - (d2 * 26) / 260);
          setPxAlpha(x, y, theme.nameColor, a);
        }
      }
    }
    // Twinkling cozy fireflies / starlight dots in the dark
    for (uint8_t i = 0; i < 6; ++i) {
      float tw = 0.5f + 0.5f * sinf(_animTime * 3.5f + i * 1.7f);
      int16_t fx = CAB_LEFT + 4 + ((i * 19) % (CAB_WIDTH - 8));
      int16_t fy = CAB_TOP + 4 + ((i * 11) % 30);
      setPxAlpha(fx, fy, (i & 1) ? 0xFFE0 : theme.nameColor, static_cast<uint8_t>(90 + tw * 165));
    }
    // Dim dark floor line
    drawHLineFb(CAB_LEFT, FLOOR_LINE_Y, CAB_WIDTH, 0x1082);
    return;
  }

  // Deep high-contrast cab wall (low luminance so bright Toons pop!)
  for (int16_t y = CAB_TOP; y < FLOOR_LINE_Y; ++y) {
    uint8_t frac = static_cast<uint8_t>(((y - CAB_TOP) * 255) / (FLOOR_LINE_Y - CAB_TOP));
    uint16_t baseCol = blend565(theme.wallTop, theme.wallBottom, frac);
    for (int16_t x = CAB_LEFT; x <= CAB_RIGHT; ++x) {
      uint16_t col = ((x - CAB_LEFT) % 6 < 2) ? blend565(baseCol, theme.stripeColor, 85) : baseCol;
      int16_t dx = abs(x - STAGE_CENTER_X);
      int16_t coneHalf = 8 + (y - CAB_TOP) / 2;
      if (dx < coneHalf) {
        uint8_t glow = static_cast<uint8_t>(22 - (dx * 18) / coneHalf);
        col = blend565(col, COLOR_BULB_WARM, glow);
      }
      setPx(x, y, col);
    }
  }

  // Subtle themed / seasonal / birthday background details
  if (_isBirthday || _shopPartyActive) {
    // Festive rainbow birthday/party bunting across top of cab!
    static const uint16_t BUNT[6] = { 0xF800, 0xFC00, 0xFFE0, 0x07E0, 0x07FF, 0xF81F };
    drawHLineFb(CAB_LEFT, CAB_TOP + 1, CAB_WIDTH, 0xDEFB);
    for (int16_t i = 0; i < 9; ++i) {
      int16_t bx = CAB_LEFT + 2 + i * 6;
      uint16_t c = BUNT[(i + static_cast<int>(_animTime * 2.0f)) % 6];
      drawHLineFb(bx, CAB_TOP + 2, 4, c);
      drawHLineFb(bx + 1, CAB_TOP + 3, 2, c);
    }
  } else if (_currentToon == TOON_ASTRO) {
    static const int8_t STARS[6][2] = {
      {9, 14}, {15, 22}, {49, 14}, {53, 23}, {10, 34}, {52, 33}
    };
    for (uint8_t i = 0; i < 6; ++i) {
      float tw = 0.5f + 0.5f * sinf(_animTime * 2.5f + i * 1.3f);
      setPxAlpha(STARS[i][0], STARS[i][1], COLOR_WHITE, static_cast<uint8_t>(100 + tw * 155));
    }
  } else if (_currentToon == TOON_VEE) {
    for (int16_t y = CAB_TOP + 2; y < FLOOR_LINE_Y; y += 4) {
      for (int16_t x = CAB_LEFT; x <= CAB_RIGHT; ++x) {
        setPxAlpha(x, y, 0x0320, 40);
      }
    }
  } else if (_currentToon == TOON_DANDY) {
    static const uint16_t PENNANTS[6] = { 0xF800, 0xFC00, 0xFFE0, 0x07E0, 0x04BF, 0x901F };
    for (int16_t i = 0; i < 9; ++i) {
      int16_t px = CAB_LEFT + 3 + i * 6;
      setPx(px, CAB_TOP + 1, PENNANTS[i % 6]);
      setPx(px + 1, CAB_TOP + 2, PENNANTS[i % 6]);
    }
  } else if (_currentMonth == 10) {
    // October subtle Halloween twilight sparkles
    for (int16_t i = 0; i < 6; ++i) {
      setPx(CAB_LEFT + 4 + i * 9, CAB_TOP + 2, (i & 1) ? 0xFB20 : 0xB2BF);
    }
  } else if (_currentMonth == 12) {
    // December subtle festive string lights
    for (int16_t i = 0; i < 9; ++i) {
      uint16_t c = (i % 3 == 0) ? 0xF800 : ((i % 3 == 1) ? 0x07E0 : 0xFFE0);
      setPx(CAB_LEFT + 3 + i * 6, CAB_TOP + 2, c);
    }
  } else if (_currentMonth == 3 || _currentMonth == 4) {
    // Spring pastel bunting dots
    for (int16_t i = 0; i < 9; ++i) {
      uint16_t c = (i % 3 == 0) ? 0xFC53 : ((i % 3 == 1) ? 0xFFE0 : 0x87FF);
      setPx(CAB_LEFT + 3 + i * 6, CAB_TOP + 2, c);
    }
  }

  // Ceiling light fixture bar
  drawHLineFb(STAGE_CENTER_X - 6, CAB_TOP, 13, COLOR_BRASS_MID);
  drawHLineFb(STAGE_CENTER_X - 4, CAB_TOP + 1, 9, COLOR_BULB_WARM);

  // Dark checkered elevator floor (y = FLOOR_LINE_Y .. CAB_BOTTOM)
  drawHLineFb(CAB_LEFT, FLOOR_LINE_Y, CAB_WIDTH, COLOR_BRASS_DARK);
  for (int16_t y = FLOOR_LINE_Y + 1; y <= CAB_BOTTOM; ++y) {
    int16_t rowIdx = (y - FLOOR_LINE_Y) / 3;
    for (int16_t x = CAB_LEFT; x <= CAB_RIGHT; ++x) {
      int16_t colIdx = (x - CAB_LEFT) / 6;
      uint16_t tileCol = ((rowIdx + colIdx) & 1) ? theme.floorA : theme.floorB;
      setPx(x, y, tileCol);
    }
  }
}

void DandysWorldClockface::drawParticles(bool behindToon)
{
  for (uint8_t i = 0; i < PARTICLE_COUNT; ++i) {
    const Particle &p = _particles[i];
    if (!p.active) continue;
    bool isBehind = (i & 1) == 0;
    if (isBehind != behindToon) continue;

    int16_t px = static_cast<int16_t>(roundf(p.x));
    int16_t py = static_cast<int16_t>(roundf(p.y));
    float fade = 1.0f - (p.life / p.maxLife);
    uint8_t alpha = static_cast<uint8_t>(fade * 255.0f);

    if (p.kind == 0) {
      setPxAlpha(px, py, COLOR_WHITE, alpha);
      setPxAlpha(px - 1, py, p.color, alpha / 2);
      setPxAlpha(px + 1, py, p.color, alpha / 2);
      setPxAlpha(px, py - 1, p.color, alpha / 2);
      setPxAlpha(px, py + 1, p.color, alpha / 2);
    } else if (p.kind == 2) {
      setPxAlpha(px - 1, py - 1, p.color, alpha);
      setPxAlpha(px + 1, py - 1, p.color, alpha);
      setPxAlpha(px - 1, py, p.color, alpha);
      setPxAlpha(px, py, p.color, alpha);
      setPxAlpha(px + 1, py, p.color, alpha);
      setPxAlpha(px, py + 1, p.color, alpha);
    } else if (p.kind == 3) {
      setPxAlpha(px, py, COLOR_WHITE, alpha);
      setPxAlpha(px + 1, py, 0xCE7F, alpha / 2);
    } else {
      setPxAlpha(px, py, p.color, alpha);
      setPxAlpha(px + 1, py, p.color, alpha / 2);
    }
  }
}

// -----------------------------------------------------------------------------
// In-Game Props & Cross-Character Buddy Helpers
// -----------------------------------------------------------------------------
void DandysWorldClockface::drawIchorMachine(int16_t x, int16_t groundY, float fillFrac, bool skillGlow, float crankPhase)
{
  // Iconic Dandy's World Ichor extraction machine with rotating side valve/crank
  const uint16_t METAL_DARK  = 0x4A69;
  const uint16_t METAL_MID   = 0x7BEF;
  const uint16_t METAL_HI    = 0xC618;
  const uint16_t GLASS_EMPTY = 0x18E4;
  const uint16_t ICHOR_GLOW  = skillGlow ? 0x5FE0 : 0x07FF;

  // Base pedestal
  fillRectFb(x - 4, groundY - 2, 9, 3, METAL_MID);
  drawHLineFb(x - 4, groundY - 2, 9, METAL_HI);
  // Glass extraction tube
  fillRectFb(x - 3, groundY - 12, 7, 10, GLASS_EMPTY);
  drawVLineFb(x - 3, groundY - 12, 10, METAL_DARK);
  drawVLineFb(x + 3, groundY - 12, 10, METAL_DARK);
  int16_t fillH = static_cast<int16_t>(roundf(fillFrac * 9.0f));
  if (fillH > 9) fillH = 9;
  if (fillH > 0) {
    fillRectFb(x - 2, groundY - 2 - fillH, 5, fillH, ICHOR_GLOW);
    drawVLineFb(x - 1, groundY - 2 - fillH, fillH, COLOR_WHITE);
  }
  // Top cap & Skill Check indicator light
  fillRectFb(x - 4, groundY - 15, 9, 3, METAL_MID);
  drawHLineFb(x - 4, groundY - 15, 9, METAL_HI);
  setPx(x, groundY - 14, skillGlow ? 0x5FE0 : 0xFFE0);
  // Animated rotating crank handle on left side
  int16_t handleY = groundY - 8 + static_cast<int16_t>(roundf(sinf(crankPhase) * 2.0f));
  drawHLineFb(x - 6, groundY - 8, 3, METAL_DARK);
  fillRectFb(x - 7, handleY - 1, 2, 2, METAL_HI);
}

void DandysWorldClockface::drawShopCounter(int16_t cx, int16_t groundY, bool festive)
{
  // Dandy's Gardenview Shop wooden counter with Bandage, Pop & Medkit on display
  const uint16_t WOOD_TOP  = 0xDCA5;
  const uint16_t WOOD_MID  = 0x9342;
  const uint16_t WOOD_DARK = 0x6221;
  fillRectFb(cx - 12, groundY - 8, 25, 9, WOOD_MID);
  drawHLineFb(cx - 13, groundY - 9, 27, WOOD_TOP);
  drawHLineFb(cx - 12, groundY - 7, 25, WOOD_DARK);
  drawVLineFb(cx - 4, groundY - 7, 8, WOOD_DARK);
  drawVLineFb(cx + 4, groundY - 7, 8, WOOD_DARK);
  if (festive) {
    // Glowing rainbow party lights strung across the counter front!
    static const uint16_t BULBS[6] = { 0xF800, 0xFC00, 0xFFE0, 0x07E0, 0x07FF, 0xF81F };
    for (int16_t i = 0; i < 6; ++i) {
      uint16_t c = BULBS[(i + static_cast<int>(_animTime * 4.0f)) % 6];
      fillRectFb(cx - 10 + i * 4, groundY - 5, 2, 2, c);
    }
  }
  // 3 tiny shop items on counter: Bandage (left), Pop bottle (mid), Medkit (right)
  fillRectFb(cx - 10, groundY - 11, 4, 2, 0xFFFF);
  setPx(cx - 8, groundY - 11, 0xF800);
  fillRectFb(cx - 1, groundY - 12, 3, 3, 0x07FF);
  setPx(cx, groundY - 13, 0xFFFF);
  fillRectFb(cx + 7, groundY - 12, 4, 3, 0xFFFF);
  setPx(cx + 8, groundY - 11, 0xF800);
  setPx(cx + 9, groundY - 11, 0xF800);
}

void DandysWorldClockface::drawMixingBowl(int16_t cx, int16_t groundY, float stirPhase)
{
  // Sprout's baking mixing bowl + animated whisk!
  fillEllipseFb(cx, groundY - 3, 5, 3, 0xDEFB);
  drawHLineFb(cx - 5, groundY - 5, 11, COLOR_WHITE);
  drawHLineFb(cx - 4, groundY - 4, 9, 0xFC53); // Pink strawberry batter!
  // Animated stirring spoon/whisk
  int16_t sx = cx + static_cast<int16_t>(roundf(sinf(stirPhase) * 3.0f));
  drawLineFb(sx, groundY - 5, sx + 2, groundY - 10, 0xC591);
}

void DandysWorldClockface::drawStaminaBar(int16_t cx, int16_t y, float fillFrac)
{
  // Iconic Dandy's World cyan stamina bar refilling above a Toon!
  fillRectFb(cx - 6, y, 13, 3, 0x18E4);
  int16_t w = static_cast<int16_t>(roundf(fillFrac * 11.0f));
  if (w > 11) w = 11;
  if (w > 0) {
    fillRectFb(cx - 5, y + 1, w, 1, (fillFrac > 0.85f) ? 0xFFFF : 0x07FF);
  }
}

void DandysWorldClockface::drawMedkit(int16_t cx, int16_t cy)
{
  // Iconic Dandy's World white Medkit with red cross
  fillRectFb(cx - 3, cy - 2, 7, 5, COLOR_WHITE);
  drawHLineFb(cx - 1, cy - 3, 3, 0xC618); // Handle
  drawHLineFb(cx - 1, cy, 3, 0xF800);
  drawVLineFb(cx, cy - 1, 3, 0xF800);
}

void DandysWorldClockface::drawBandage(int16_t cx, int16_t cy)
{
  // Classic pink-tan Bandage healing item
  fillRectFb(cx - 3, cy - 1, 7, 3, 0xFD34);
  fillRectFb(cx - 1, cy - 1, 3, 3, COLOR_WHITE);
  setPx(cx, cy, 0xF810);
}

void DandysWorldClockface::drawPopBottle(int16_t cx, int16_t cy)
{
  // Sparkling cyan Bottle of Pop stamina item
  fillRectFb(cx - 2, cy - 2, 5, 5, 0x07FF);
  drawVLineFb(cx - 1, cy - 2, 4, COLOR_WHITE);
  fillRectFb(cx - 1, cy - 4, 3, 2, 0xFFFF);
  drawHLineFb(cx - 1, cy - 5, 3, 0xF800); // Red cap
}

void DandysWorldClockface::drawFossilProp(int16_t cx, int16_t cy)
{
  // Golden ammonite/dino fossil specimen for Shelly's show-and-tell
  fillCircleFb(cx, cy, 3, 0xFFE0);
  drawCircleFb(cx, cy, 2, 0xDCA5);
  setPx(cx, cy, 0x72A4);
  setPx(cx + 1, cy - 1, COLOR_WHITE);
}

void DandysWorldClockface::drawPumpkinBucket(int16_t cx, int16_t groundY)
{
  // Halloween trick-or-treat pumpkin candy bucket overflowing with treats
  drawCircleFb(cx, groundY - 7, 3, 0x4208); // Handle
  fillEllipseFb(cx, groundY - 3, 4, 3, 0xFB20);
  setPx(cx - 1, groundY - 3, COLOR_BLACK);
  setPx(cx + 1, groundY - 3, COLOR_BLACK);
  // Overflowing colorful candy tops
  setPx(cx - 2, groundY - 6, 0xF800);
  setPx(cx,     groundY - 7, 0xFFE0);
  setPx(cx + 2, groundY - 6, 0xD35F);
}

void DandysWorldClockface::drawBirthdayCake(int16_t cx, int16_t groundY, bool giant)
{
  // Festive multi-tier frosted birthday cake with flickering candles!
  int16_t w1 = giant ? 13 : 9;
  int16_t w2 = giant ? 9  : 7;
  // Bottom tier
  fillRectFb(cx - w1 / 2, groundY - 4, w1, 5, 0xFBAE);
  drawHLineFb(cx - w1 / 2, groundY - 4, w1, COLOR_WHITE);
  // Top tier
  fillRectFb(cx - w2 / 2, groundY - 8, w2, 4, 0xFFE0);
  drawHLineFb(cx - w2 / 2, groundY - 8, w2, 0xFC53);
  // Sprinkles
  setPx(cx - 2, groundY - 2, 0x07FF);
  setPx(cx + 2, groundY - 2, 0x5FE0);
  setPx(cx,     groundY - 6, 0xF800);
  // 3 lit candles with flickering flames!
  bool flicker = (fmodf(_animTime * 9.0f, 1.0f) < 0.5f);
  for (int16_t dx = -2; dx <= 2; dx += 2) {
    drawVLineFb(cx + dx, groundY - 11, 3, 0x07FF);
    setPx(cx + dx, groundY - 12, flicker ? 0xFFE0 : 0xFC00);
    if (flicker) setPx(cx + dx, groundY - 13, COLOR_WHITE);
  }
}

void DandysWorldClockface::drawBalloon(int16_t cx, int16_t cy, uint16_t color)
{
  // Floating shiny birthday balloon on a wavy string
  fillEllipseFb(cx, cy, 3, 4, color);
  setPx(cx - 1, cy - 2, COLOR_WHITE); // Shine
  setPx(cx, cy + 4, color);
  drawLineFb(cx, cy + 5, cx + static_cast<int16_t>(roundf(sinf(_animTime * 4.0f))), cy + 11, 0xCE79);
}

void DandysWorldClockface::drawPartyHat(int16_t cx, int16_t baseY, uint16_t color, uint16_t trim)
{
  // Cute triangular birthday party hat with pom-pom on top!
  drawHLineFb(cx - 3, baseY,     7, trim);
  drawHLineFb(cx - 2, baseY - 1, 5, color);
  drawHLineFb(cx - 2, baseY - 2, 5, color);
  drawHLineFb(cx - 1, baseY - 3, 3, trim);
  drawHLineFb(cx - 1, baseY - 4, 3, color);
  fillCircleFb(cx,    baseY - 5, 1, 0xFFE0); // Pom-pom
}

void DandysWorldClockface::drawTapeItem(int16_t cx, int16_t cy)
{
  // Iconic golden Dandy's World VHS Tape currency
  fillRectFb(cx - 3, cy - 2, 7, 4, 0xFFE0);
  drawHLineFb(cx - 3, cy - 2, 7, COLOR_WHITE);
  setPx(cx - 2, cy, 0x4208);
  setPx(cx + 2, cy, 0x4208);
  drawHLineFb(cx - 1, cy, 3, 0xFC00);
}

void DandysWorldClockface::drawCupcake(int16_t cx, int16_t cy)
{
  // Sprout's "Baked with Love" strawberry cupcake
  fillRectFb(cx - 2, cy + 1, 5, 3, 0xDF10);
  fillEllipseFb(cx, cy - 1, 3, 2, 0xFC53);
  setPx(cx, cy - 3, 0xF800);
  setPx(cx - 1, cy - 1, COLOR_WHITE);
}

void DandysWorldClockface::drawGiftBox(int16_t cx, int16_t groundY, bool opened)
{
  // Bobette's festive wrapped gift box
  fillRectFb(cx - 4, groundY - 6, 9, 7, 0xF884);
  drawVLineFb(cx, groundY - 6, 7, 0xFFE0);
  drawHLineFb(cx - 4, groundY - 3, 9, 0xFFE0);
  int16_t lidY = opened ? (groundY - 10) : (groundY - 7);
  fillRectFb(cx - 5, lidY, 11, 2, 0x2668);
  setPx(cx - 1, lidY - 1, 0xFFE0);
  setPx(cx + 1, lidY - 1, 0xFFE0);
  if (opened) {
    fillCircleFb(cx, groundY - 8, 2, 0xFFE0);
    setPx(cx - 1, groundY - 9, COLOR_WHITE);
  }
}

void DandysWorldClockface::drawEasterEgg(int16_t cx, int16_t groundY, float wobble, bool cracked)
{
  if (cracked) {
    // Cracked bottom shell + blooming pastel flowers!
    fillRectFb(cx - 3, groundY - 2, 7, 3, 0xFC53);
    drawHLineFb(cx - 3, groundY - 2, 7, 0xFFE0);
    fillCircleFb(cx - 2, groundY - 5, 2, 0xFC53);
    setPx(cx - 2, groundY - 5, 0xFFE0);
    fillCircleFb(cx + 2, groundY - 6, 2, 0x87FF);
    setPx(cx + 2, groundY - 6, COLOR_WHITE);
    fillCircleFb(cx, groundY - 7, 2, 0xFFE0);
    return;
  }
  int16_t ox = static_cast<int16_t>(roundf(sinf(wobble * 22.0f) * 1.5f));
  fillEllipseFb(cx + ox, groundY - 3, 3, 4, 0xFC53);
  drawHLineFb(cx + ox - 2, groundY - 3, 5, 0xFFE0);
  setPx(cx + ox, groundY - 5, 0x87FF);
}

void DandysWorldClockface::drawEmoteBubble(int16_t cx, int16_t topY, EmoteKind kind, uint16_t accentColor)
{
  // Crisp white emote bubble against dark cab
  fillRectFb(cx - 4, topY + 1, 9, 7, COLOR_WHITE);
  setPx(cx, topY + 8, COLOR_WHITE);

  int16_t midY = topY + 4;
  switch (kind) {
    case EMOTE_HEART:
      setPx(cx - 2, midY - 1, accentColor);
      setPx(cx - 1, midY - 1, accentColor);
      setPx(cx + 1, midY - 1, accentColor);
      setPx(cx + 2, midY - 1, accentColor);
      drawHLineFb(cx - 2, midY, 5, accentColor);
      drawHLineFb(cx - 1, midY + 1, 3, accentColor);
      setPx(cx, midY + 2, accentColor);
      break;
    case EMOTE_STAR:
      setPx(cx, midY - 2, accentColor);
      drawHLineFb(cx - 2, midY, 5, accentColor);
      setPx(cx, midY - 1, accentColor);
      setPx(cx, midY + 1, accentColor);
      setPx(cx - 1, midY + 2, accentColor);
      setPx(cx + 1, midY + 2, accentColor);
      break;
    case EMOTE_EXCL:
      drawVLineFb(cx, midY - 2, 3, accentColor);
      setPx(cx, midY + 2, accentColor);
      break;
    case EMOTE_ZZZ:
      drawHLineFb(cx - 2, midY - 2, 3, accentColor);
      setPx(cx - 1, midY - 1, accentColor);
      drawHLineFb(cx - 2, midY, 3, accentColor);
      drawHLineFb(cx + 1, midY, 2, accentColor);
      setPx(cx + 1, midY + 1, accentColor);
      drawHLineFb(cx + 1, midY + 2, 2, accentColor);
      break;
    case EMOTE_NOTE:
      drawVLineFb(cx + 1, midY - 2, 4, accentColor);
      setPx(cx + 2, midY - 2, accentColor);
      fillRectFb(cx - 1, midY + 1, 2, 2, accentColor);
      break;
  }
}

void DandysWorldClockface::drawMiniBuddy(uint8_t buddyToon, int16_t cx, int16_t groundY, bool happy, float act)
{
  // Crisp, faithfully-shaped ~13x17px chibi buddy with walk-in steps, lean-in & goodbye wave!
  bool walking = (act > 0.0f && act < 0.18f) || (act > 0.82f && act < 1.0f);
  bool leaning = (act >= 0.22f && act <= 0.76f);
  bool waving  = (act >= 0.78f && act <= 0.94f);

  int16_t walkHop = walking ? static_cast<int16_t>(roundf(-fabsf(sinf(_animTime * 15.0f)) * 1.5f)) : 0;
  int16_t happyHop = happy ? static_cast<int16_t>(roundf(-fabsf(sinf(_animTime * 9.0f)) * 2.5f)) : 0;
  int16_t stepX = walking ? static_cast<int16_t>(roundf(sinf(_animTime * 15.0f))) : 0;
  int16_t leanX = leaning ? -1 : 0; // Subtly leans left toward the spotlight Toon!

  int16_t gy = groundY + (happy ? happyHop : walkHop);
  int16_t hy = gy - 11;

  // Ground shadow
  fillEllipseFb(cx, groundY + 1, 5, 1, COLOR_BLACK);

  // Quick goodbye wave arm on left side as buddy heads out!
  if (waving && buddyToon != TOON_PEBBLE) {
    int16_t waveY = static_cast<int16_t>(roundf(sinf(_animTime * 18.0f) * 1.5f));
    drawLineFb(cx - 3, gy - 6, cx - 6, gy - 9 + waveY, COLOR_WHITE);
  }

  switch (buddyToon) {
    case TOON_PEBBLE: {
      // Chamfered pet-rock dog with 4 stepping stubby legs & wagging hexagonal tail
      int16_t by = gy - 5;
      fillRectFb(cx + 5, by - 2 + ((happy || waving) ? -1 : 0), 2, 2, 0xE71C);
      fillRectFb(cx - 5 + stepX, by + 2, 2, 3, 0xE71C);
      fillRectFb(cx - 2 - stepX, by + 2, 2, 3, 0xC618);
      fillRectFb(cx + 1 + stepX, by + 2, 2, 3, 0xC618);
      fillRectFb(cx + 4 - stepX, by + 2, 2, 3, 0xE71C);
      drawHLineFb(cx - 4 + leanX, by - 3, 9,  0xC618);
      fillRectFb(cx - 5 + leanX,  by - 2, 11, 4, 0x94B2);
      drawHLineFb(cx - 4 + leanX, by + 2, 9,  0x632C);
      drawHLineFb(cx - 3 + leanX, by - 2, 5,  0xE71C);
      fillRectFb(cx - 3 + leanX, by - 1, 2, 2, COLOR_WHITE);
      fillRectFb(cx + 2 + leanX, by - 1, 2, 2, COLOR_WHITE);
      setPx(cx - 3 + leanX, by - 1, COLOR_BLACK);
      setPx(cx + 2 + leanX, by - 1, COLOR_BLACK);
      setPx(cx + leanX,     by + 1, COLOR_BLACK);
      break;
    }

    case TOON_DANDY: {
      static const uint16_t P[6] = { 0xF800, 0xFC00, 0xFFE0, 0x07E0, 0x04BF, 0xA01F };
      fillRectFb(cx - 2 + stepX, gy - 2, 1, 2, 0x8E93);
      fillRectFb(cx + 2 - stepX, gy - 2, 1, 2, 0x8E93);
      fillRectFb(cx - 2, gy - 6, 5, 4, 0xCF7A);
      for (int i = 0; i < 6; ++i) {
        float a = i * (PI_F / 3.0f) - PI_F / 2.0f;
        fillCircleFb(cx + leanX + static_cast<int16_t>(roundf(cosf(a) * 3.6f)),
                     hy + static_cast<int16_t>(roundf(sinf(a) * 3.6f)), 2, P[i]);
      }
      fillCircleFb(cx + leanX, hy, 3, COLOR_WHITE);
      setPx(cx - 2 + leanX, hy + 1, 0x67EC);
      setPx(cx + 2 + leanX, hy + 1, 0x67EC);
      setPx(cx - 1 + leanX, hy - 1, COLOR_BLACK);
      setPx(cx + 1 + leanX, hy - 1, COLOR_BLACK);
      setPx(cx + leanX,     hy + 1, COLOR_BLACK);
      break;
    }

    case TOON_ASTRO: {
      fillRectFb(cx - 2 + stepX, gy - 2, 2, 2, 0x7CF9);
      fillRectFb(cx + 1 - stepX, gy - 2, 2, 2, 0x7CF9);
      for (int16_t dy = 0; dy < 6; ++dy) {
        int16_t hw = 2 + (dy >= 2 ? 1 : 0) + (dy >= 5 ? 1 : 0);
        drawHLineFb(cx - hw, gy - 7 + dy, hw * 2 + 1, 0x4C5F);
      }
      drawHLineFb(cx - 2, gy - 7, 5, 0x8E5F);
      fillCircleFb(cx + leanX, hy, 4, COLOR_BLACK);
      fillCircleFb(cx - 1 + leanX, hy, 3, 0x87FF);
      fillCircleFb(cx + 2 + leanX, hy, 3, COLOR_BLACK);
      drawHLineFb(cx - 2 + leanX, hy - 4, 6, 0x337D);
      drawHLineFb(cx + 1 + leanX, hy - 5, 4, 0x337D);
      setPx(cx + 5 + leanX, hy - 4, 0x337D);
      setPx(cx + 5 + leanX, hy - 3, 0x87FF);
      setPx(cx - 2 + leanX, hy, COLOR_BLACK);
      setPx(cx + 2 + leanX, hy, COLOR_WHITE);
      break;
    }

    case TOON_SHELLY: {
      fillRectFb(cx - 2 + stepX, gy - 2, 1, 2, 0xF717);
      fillRectFb(cx + 2 - stepX, gy - 2, 1, 2, 0xF717);
      fillRectFb(cx - 2, gy - 7, 5, 3, 0xDDF3);
      drawHLineFb(cx - 3, gy - 4, 7, 0x72A4);
      drawHLineFb(cx - 3, gy - 3, 7, 0x72A4);
      drawHLineFb(cx - 4, gy - 2, 9, 0x72A4);
      drawVLineFb(cx - 2, gy - 7, 3, 0x72A4);
      drawVLineFb(cx + 2, gy - 7, 3, 0x72A4);
      fillCircleFb(cx + leanX, hy, 4, 0xF717);
      drawHLineFb(cx - 2 + leanX, hy - 4, 4, 0xFFBC);
      drawVLineFb(cx - 4 + leanX, hy - 1, 3, 0x18C3);
      setPx(cx - 3 + leanX, hy - 2, 0x18C3);
      setPx(cx - 3 + leanX, hy + 2, 0x18C3);
      setPx(cx - 1 + leanX, hy - 1, COLOR_BLACK);
      setPx(cx + 2 + leanX, hy - 1, COLOR_BLACK);
      setPx(cx + 3 + leanX, hy + 1, 0xFC60);
      break;
    }

    case TOON_SPROUT: {
      fillRectFb(cx - 2 + stepX, gy - 2, 1, 2, 0x9822);
      fillRectFb(cx + 2 - stepX, gy - 2, 1, 2, 0x9822);
      fillRectFb(cx - 2, gy - 5, 5, 3, 0xF0A4);
      drawHLineFb(cx - 4 + leanX, hy - 2, 9, 0xF0A4);
      drawHLineFb(cx - 4 + leanX, hy - 1, 9, 0xF0A4);
      drawHLineFb(cx - 3 + leanX, hy,     7, 0xF0A4);
      drawHLineFb(cx - 3 + leanX, hy + 1, 7, 0xF0A4);
      drawHLineFb(cx - 2 + leanX, hy + 2, 5, 0xF0A4);
      drawHLineFb(cx - 1 + leanX, hy + 3, 3, 0xF0A4);
      drawHLineFb(cx - 4 + leanX, hy - 3, 9, 0x57F2);
      drawHLineFb(cx - 2 + leanX, hy - 4, 5, 0x57F2);
      setPx(cx - 1 + leanX, hy - 5, 0x57F2);
      setPx(cx + 1 + leanX, hy - 5, 0x57F2);
      setPx(cx - 2 + leanX, hy - 1, COLOR_BLACK);
      setPx(cx + 2 + leanX, hy - 1, COLOR_BLACK);
      fillRectFb(cx - 3, gy - 7, 7, 2, COLOR_WHITE);
      drawHLineFb(cx - 3, gy - 6, 7, 0xF9CE);
      drawVLineFb(cx + 3, gy - 6, 3, COLOR_WHITE);
      break;
    }

    case TOON_VEE: {
      drawLineFb(cx + 2, gy - 4, cx + 6, gy - 6, 0x6B4D);
      setPx(cx + 6, gy - 7, 0xDEFB);
      fillRectFb(cx - 2 + stepX, gy - 2, 1, 2, 0x6B4D);
      fillRectFb(cx + 2 - stepX, gy - 2, 1, 2, 0x6B4D);
      fillRectFb(cx - 2, gy - 6, 5, 4, 0x8F0E);
      drawHLineFb(cx - 2, gy - 6, 5, 0x5FE0);
      setPx(cx - 2 + leanX, hy - 4, 0x6B4D);
      setPx(cx - 3 + leanX, hy - 5, 0x6B4D);
      setPx(cx - 2 + leanX, hy - 6, 0x6B4D);
      setPx(cx - 3 + leanX, hy - 7, 0xDEFB);
      drawLineFb(cx + 2 + leanX, hy - 4, cx + 3 + leanX, hy - 7, 0x6B4D);
      setPx(cx + 3 + leanX, hy - 7, 0xDEFB);
      fillRectFb(cx - 4 + leanX, hy - 3, 9, 6, 0x8F0E);
      fillRectFb(cx - 3 + leanX, hy - 2, 7, 4, COLOR_BLACK);
      setPx(cx - 2 + leanX, hy - 1, 0x5FE0);
      setPx(cx + 2 + leanX, hy - 1, 0x5FE0);
      drawHLineFb(cx - 1 + leanX, hy + 1, 3, happy ? 0xD7F0 : 0x5FE0);
      break;
    }

    case TOON_GOURDY: {
      drawLineFb(cx + 3, gy - 4, cx + 6, gy - 6, 0x3666);
      setPx(cx + 6, gy - 7, 0x77AC);
      fillRectFb(cx - 2 + stepX, gy - 2, 1, 2, 0xFB20);
      fillRectFb(cx + 2 - stepX, gy - 2, 1, 2, 0xFB20);
      fillRectFb(cx - 2, gy - 6, 5, 4, 0xFB20);
      setPx(cx - 3, gy - 5, 0x77AC);
      setPx(cx - 4, gy - 5, 0xFB20);
      setPx(cx + 3, gy - 5, 0x77AC);
      setPx(cx + 4, gy - 5, 0xFB20);
      setPx(cx + leanX,     hy - 4, 0x8AA3);
      drawHLineFb(cx + 1 + leanX, hy - 4, 2, 0x77AC);
      fillRectFb(cx - 4 + leanX, hy - 2, 9, 5, 0xFB20);
      drawHLineFb(cx - 3 + leanX, hy - 3, 7, 0xFB20);
      drawVLineFb(cx - 2 + leanX, hy - 2, 5, 0xB200);
      drawVLineFb(cx + 2 + leanX, hy - 2, 5, 0xB200);
      setPx(cx - 2 + leanX, hy - 1, COLOR_WHITE);
      setPx(cx + 2 + leanX, hy - 1, COLOR_WHITE);
      drawHLineFb(cx - 2 + leanX, hy + 1, 5, happy ? 0xFFE0 : COLOR_BLACK);
      break;
    }

    case TOON_BASSIE: {
      fillRectFb(cx - 2 + stepX, gy - 2, 1, 2, 0x3E87);
      fillRectFb(cx + 2 - stepX, gy - 2, 1, 2, 0x97F2);
      fillRectFb(cx - 2, gy - 7, 5, 3, 0x99FF);
      drawHLineFb(cx - 3, gy - 4, 7, 0xFC53);
      drawHLineFb(cx - 4, gy - 3, 9, 0xFC53);
      drawHLineFb(cx - 4, gy - 2, 9, 0xF8B8);
      setPx(cx - 2 + leanX, hy - 4, 0xFC53);
      setPx(cx + leanX,     hy - 4, 0xFFE0);
      setPx(cx + 2 + leanX, hy - 4, 0xC5DF);
      drawHLineFb(cx - 4 + leanX, hy - 3, 9, 0xF797);
      drawHLineFb(cx - 4 + leanX, hy - 2, 9, 0xDF10);
      drawHLineFb(cx - 3 + leanX, hy - 1, 7, 0xDF10);
      drawHLineFb(cx - 3 + leanX, hy,     7, 0xDF10);
      drawHLineFb(cx - 2 + leanX, hy + 1, 5, 0xA488);
      drawVLineFb(cx - 5 + leanX, hy - 2, 2, 0x7AA5);
      drawVLineFb(cx + 5 + leanX, hy - 2, 2, 0x7AA5);
      setPx(cx - 2 + leanX, hy - 1, COLOR_BLACK);
      setPx(cx + 2 + leanX, hy - 1, COLOR_BLACK);
      break;
    }

    case TOON_BOBETTE:
    default: {
      fillRectFb(cx - 2 + stepX, gy - 2, 1, 2, 0xF884);
      fillRectFb(cx + 2 - stepX, gy - 2, 1, 2, 0xF884);
      fillEllipseFb(cx, gy - 4, 4, 3, 0x2668);
      drawHLineFb(cx - 3, gy - 7, 7, COLOR_WHITE);
      drawHLineFb(cx - 3, gy - 2, 7, COLOR_WHITE);
      setPx(cx, gy - 4, COLOR_WHITE);
      setPx(cx + leanX, hy - 6, 0xDEFB);
      drawHLineFb(cx - 1 + leanX, hy - 5, 3, 0xDEFB);
      fillCircleFb(cx + leanX, hy, 4, 0xF884);
      setPx(cx - 2 + leanX, hy - 2, COLOR_WHITE);
      setPx(cx - 1 + leanX, hy, COLOR_BLACK);
      setPx(cx + 2 + leanX, hy, COLOR_BLACK);
      break;
    }
  }
}

void DandysWorldClockface::drawSceneAndInteraction()
{
  bool blinking = (_blinkDuration > 0.0f);
  float act = _interactProgress; // 0 when idle, (0..1] during multi-stage in-game action
  float env = presenceEnvelope(act);
  uint8_t var = _activeVariant;  // 0, 1, or 2: which of the 3 buddy acts is running

  // Per-character & per-variant stage choreography (no generic hopping!)
  int16_t mainX = STAGE_CENTER_X;
  int16_t mainGroundY = STAGE_GROUND_Y;
  int16_t buddyX = 57 - static_cast<int16_t>(roundf(env * 10.0f));

  switch (_currentToon) {
    case TOON_DANDY:
      // Dandy stands behind his Shop Counter (var 0/1) or steps left for rainbow show (var 2)
      mainX = STAGE_CENTER_X - static_cast<int16_t>(roundf(env * 10.0f));
      break;

    case TOON_ASTRO: {
      // Astro gracefully levitates off the floor; tiptoes softly during Stealth Cloak (var 1)
      mainX = STAGE_CENTER_X - static_cast<int16_t>(roundf(env * 8.0f))
              + static_cast<int16_t>(roundf(sinf(_animTime * 1.5f) * 1.5f));
      float hover = (var == 1 && act > 0.0f)
                    ? (1.0f + sinf(_animTime * 2.0f))
                    : (2.0f + sinf(_animTime * 2.2f) * 1.5f + env * 3.5f);
      mainGroundY = STAGE_GROUND_Y - static_cast<int16_t>(roundf(hover));
      break;
    }

    case TOON_PEBBLE: {
      if (act > 0.0f) {
        if (var == 2) {
          // Var 2: Zoomies Distractor Run — smooth continuous entry/exit via env!
          float zoom = sinf(act * 4.0f * PI_F);
          mainX = STAGE_CENTER_X - static_cast<int16_t>(roundf(env * 7.0f))
                  + static_cast<int16_t>(roundf(env * zoom * 10.0f));
        } else if (act < 0.28f) {
          float t = smoothStep(act / 0.28f);
          mainX = STAGE_CENTER_X - static_cast<int16_t>(roundf(t * 11.0f));
        } else if (act < 0.52f) {
          mainX = STAGE_CENTER_X - 11;
        } else if (act < 0.78f) {
          float t = smoothStep((act - 0.52f) / 0.26f);
          mainX = (STAGE_CENTER_X - 11) + static_cast<int16_t>(roundf(t * 15.0f));
        } else {
          float t = smoothStep((act - 0.78f) / 0.22f);
          mainX = (STAGE_CENTER_X + 4) - static_cast<int16_t>(roundf(t * 4.0f));
        }
      } else {
        mainX = STAGE_CENTER_X + static_cast<int16_t>(roundf(sinf(_animTime * 1.1f) * 4.0f));
      }
      break;
    }

    case TOON_SHELLY:
      mainX = STAGE_CENTER_X - static_cast<int16_t>(roundf(env * 10.0f));
      break;

    case TOON_SPROUT:
      // Var 1 (Overprotective): Smoothly shifts left via env, then rushes toward Shelly!
      if (act > 0.0f && var == 1) {
        float rush = presenceEnvelope((act - 0.14f) / 0.68f);
        mainX = STAGE_CENTER_X - static_cast<int16_t>(roundf(env * 10.0f))
                + static_cast<int16_t>(roundf(rush * 12.0f));
      } else {
        mainX = STAGE_CENTER_X - static_cast<int16_t>(roundf(env * 10.0f));
      }
      break;

    case TOON_VEE:
      mainX = STAGE_CENTER_X - static_cast<int16_t>(roundf(env * 8.0f))
              + static_cast<int16_t>(roundf(sinf(_animTime * 1.6f) * 3.0f * (1.0f - env)));
      break;

    case TOON_GOURDY:
      mainX = STAGE_CENTER_X - static_cast<int16_t>(roundf(env * 8.0f));
      break;

    case TOON_BASSIE: {
      // Smooth continuous motion for all 3 variants (zero teleport when buddy leaves!)
      float baseShift = env * 9.0f;
      float twirl = (var == 2) ? (env * sinf(act * 3.0f * PI_F) * 4.0f) : 0.0f;
      mainX = STAGE_CENTER_X - static_cast<int16_t>(roundf(baseShift - twirl));
      break;
    }

    case TOON_BOBETTE: {
      // Smooth continuous carry-and-step-back motion (zero jump at act=0 or act=0.85!)
      if (act > 0.0f && var == 0) {
        float carry = presenceEnvelope(act / 0.48f); // Smoothly steps slightly right to place gift
        mainX = STAGE_CENTER_X - static_cast<int16_t>(roundf(env * 10.0f))
                + static_cast<int16_t>(roundf(carry * 8.0f));
      } else {
        mainX = STAGE_CENTER_X - static_cast<int16_t>(roundf(env * 9.0f));
      }
      break;
    }
  }

  // Ground shadow beneath spotlight Toon
  int16_t shadowW = (_currentToon == TOON_ASTRO) ? 7 : 10;
  fillEllipseFb(mainX, STAGE_GROUND_Y + 1, shadowW, 2, COLOR_BLACK);

  // Background ability effects (expanding rings / radar / spotlights / aura)
  if (act > 0.18f && act < 0.88f) {
    float waveT = (act - 0.18f) / 0.70f;
    if (_currentToon == TOON_ASTRO) {
      if (var == 0) {
        // Var 0: Nap Time aqua stamina rings
        int16_t r1 = 6 + static_cast<int16_t>(waveT * 26.0f);
        int16_t r2 = 2 + static_cast<int16_t>(waveT * 18.0f);
        drawCircleFb(mainX, mainGroundY - 14, r1, 0x87FF);
        drawCircleFb(mainX, mainGroundY - 14, r2, 0xDFFF);
      } else if (var == 1) {
        // Var 1: Stealth Cloak shimmering dotted rings around both Astro & Pebble
        drawCircleFb(mainX, mainGroundY - 14, 13, 0x4C5F);
        drawCircleFb(buddyX, STAGE_GROUND_Y - 7, 9, 0x87FF);
      } else {
        // Var 2: Starlight Lullaby floating crescent & sparkle arc
        int16_t sx = mainX + 10 + static_cast<int16_t>(waveT * 14.0f);
        int16_t sy = 22 - static_cast<int16_t>(sinf(waveT * 2.0f * PI_F) * 4.0f);
        fillCircleFb(sx, sy, 2, 0xFFE0);
        setPx(sx + 1, sy, 0x1002);
      }
    } else if (_currentToon == TOON_PEBBLE) {
      if (var == 0 && act >= 0.28f && act <= 0.54f) {
        float barkT = (act - 0.28f) / 0.26f;
        int16_t r1 = 5 + static_cast<int16_t>(fmodf(barkT * 2.0f, 1.0f) * 18.0f);
        drawCircleFb(mainX + 4, mainGroundY - 14, r1, 0x07FF);
        drawCircleFb(mainX + 4, mainGroundY - 14, r1 - 2, COLOR_WHITE);
      } else if (var == 2) {
        // Var 2: Zoomies speed lines trailing behind Pebble!
        drawHLineFb(mainX - 16, mainGroundY - 14, 7, 0x07FF);
        drawHLineFb(mainX - 14, mainGroundY - 10, 6, COLOR_WHITE);
        drawHLineFb(mainX - 15, mainGroundY - 6,  5, 0x07FF);
      }
    } else if (_currentToon == TOON_SHELLY && var == 1) {
      // Var 1: Inspiration golden gear/boost wave toward Sprout!
      int16_t r1 = 5 + static_cast<int16_t>(waveT * 24.0f);
      drawCircleFb(mainX + 4, mainGroundY - 16, r1, 0xFFE0);
    } else if (_currentToon == TOON_VEE) {
      if (var == 0) {
        // Var 0: Mic Check lime-green sonar scan + Ichor Machine hologram
        int16_t r1 = 4 + static_cast<int16_t>(waveT * 30.0f);
        drawCircleFb(mainX + 6, mainGroundY - 26, r1, 0x5FE0);
        drawCircleFb(mainX + 6, mainGroundY - 26, r1 - 1, 0xB7E8);
        if (waveT > 0.22f) {
          drawIchorMachine(47, STAGE_GROUND_Y - 15, 0.78f, true, _animTime * 4.0f);
        }
      } else if (var == 1) {
        // Var 1: Game Show Quiz sweeping lime & gold spotlights!
        int16_t beamX = 16 + static_cast<int16_t>(roundf((0.5f + 0.5f * sinf(_animTime * 5.0f)) * 32.0f));
        drawLineFb(STAGE_CENTER_X, CAB_TOP + 1, beamX, FLOOR_LINE_Y, 0x5FE0);
        drawLineFb(STAGE_CENTER_X, CAB_TOP + 1, 64 - beamX, FLOOR_LINE_Y, 0xFFE0);
      } else {
        // Var 2: Camera Highlight shutter flash + highlighted Medkit on floor!
        if (act > 0.35f && act < 0.45f) {
          drawCircleFb(mainX, mainGroundY - 22, 18, COLOR_WHITE);
        }
        drawCircleFb(35, STAGE_GROUND_Y - 3, 7, 0x5FE0);
      }
    } else if (_currentToon == TOON_GOURDY && var == 1) {
      // Var 1: Warm glowing Pumpkin Lantern light aura!
      int16_t r1 = 10 + static_cast<int16_t>(sinf(_animTime * 5.0f) * 3.0f);
      drawCircleFb(mainX, mainGroundY - 18, r1, 0xFFE0);
      drawCircleFb(mainX, mainGroundY - 18, r1 + 5, 0xFB20);
    } else if (_currentToon == TOON_BOBETTE && var == 0 && act > 0.50f) {
      // Var 0: Warm golden Festive Aura ring when gift opens
      int16_t r1 = 6 + static_cast<int16_t>((act - 0.50f) * 42.0f);
      drawCircleFb(33, STAGE_GROUND_Y - 8, r1, 0xFFE0);
    }
  }

  // Draw spotlight Toon with their active variant pose
  switch (_currentToon) {
    case TOON_DANDY:   drawDandy(mainX, mainGroundY, blinking, act, var);   break;
    case TOON_ASTRO:   drawAstro(mainX, mainGroundY, blinking, act, var);   break;
    case TOON_PEBBLE:  drawPebble(mainX, mainGroundY, blinking, act, var);  break;
    case TOON_SHELLY:  drawShelly(mainX, mainGroundY, blinking, act, var);  break;
    case TOON_SPROUT:  drawSprout(mainX, mainGroundY, blinking, act, var);  break;
    case TOON_VEE:     drawVee(mainX, mainGroundY, blinking, act, var);     break;
    case TOON_GOURDY:  drawGourdy(mainX, mainGroundY, blinking, act, var);  break;
    case TOON_BASSIE:  drawBassie(mainX, mainGroundY, blinking, act, var);  break;
    case TOON_BOBETTE: drawBobette(mainX, mainGroundY, blinking, act, var); break;
    default:           drawDandy(mainX, mainGroundY, blinking, act, var);   break;
  }

  // Draw paired buddy & variant-specific interactive props (27 distinct buddy acts!)
  if (env > 0.05f) {
    uint8_t buddy = TOON_THEMES[_currentToon].buddies[var % 3];
    bool buddyHappy = (act >= 0.55f && act <= 0.88f);
    drawMiniBuddy(buddy, buddyX, STAGE_GROUND_Y, buddyHappy, act);

    switch (_currentToon) {
      case TOON_DANDY:
        if (var == 0) {
          // Act 0 (Pebble): Shop Counter + Tape slide
          drawShopCounter(mainX, STAGE_GROUND_Y, false);
          if (act >= 0.25f && act <= 0.72f) {
            float t = smoothStep((act - 0.25f) / 0.42f);
            int16_t tx = mainX + 8 + static_cast<int16_t>(roundf(t * (buddyX - mainX - 10)));
            int16_t ty = STAGE_GROUND_Y - 12 - static_cast<int16_t>(roundf(sinf(t * PI_F) * 6.0f));
            drawTapeItem(tx, ty);
          }
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_HEART, 0xF800);
        } else if (var == 1) {
          // Act 1 (Sprout): Shop Counter + Medkit handoff!
          drawShopCounter(mainX, STAGE_GROUND_Y, false);
          if (act >= 0.22f && act <= 0.76f) {
            float t = smoothStep((act - 0.22f) / 0.46f);
            int16_t mx = mainX + 7 + static_cast<int16_t>(roundf(t * (buddyX - mainX - 9)));
            int16_t my = STAGE_GROUND_Y - 14 - static_cast<int16_t>(roundf(sinf(t * PI_F) * 8.0f));
            drawMedkit(mx, my);
          }
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_STAR, 0xF800);
        } else {
          // Act 2 (Vee): Rainbow Speed Candy toss!
          if (act >= 0.22f && act <= 0.74f) {
            float t = smoothStep((act - 0.22f) / 0.44f);
            int16_t cxp = mainX + 7 + static_cast<int16_t>(roundf(t * (buddyX - mainX - 9)));
            int16_t cyp = 34 - static_cast<int16_t>(roundf(sinf(t * PI_F) * 11.0f));
            fillRectFb(cxp - 1, cyp - 1, 3, 3, 0xFFE0);
            setPx(cxp - 2, cyp, 0xF800);
            setPx(cxp + 2, cyp, 0x07FF);
          }
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_NOTE, 0x5FE0);
        }
        break;

      case TOON_ASTRO:
        if (var == 0) {
          // Act 0 (Dandy): Nap Time refills Dandy's stamina bar
          float stam = 0.20f + smoothStep((act - 0.25f) / 0.45f) * 0.80f;
          drawStaminaBar(buddyX, 31, stam);
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_ZZZ, 0x04BF);
        } else if (var == 1) {
          // Act 1 (Pebble): Stealth Cloak quiet hide together
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_STAR, 0x87FF);
        } else {
          // Act 2 (Sprout): Starlight Lullaby
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_NOTE, 0x87FF);
        }
        break;

      case TOON_PEBBLE:
        if (var == 0) {
          // Act 0 (Shelly): Speak! + Golden Tape fetch
          if (act < 0.75f) {
            int16_t tapeX = (act < 0.62f) ? 35 : (mainX + 7);
            drawTapeItem(tapeX, STAGE_GROUND_Y - 2);
          }
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_EXCL, 0xFC00);
        } else if (var == 1) {
          // Act 1 (Dandy): Sniffs & digs up a Bottle of Pop!
          if (act >= 0.35f && act < 0.82f) {
            int16_t popX = (act < 0.62f) ? 35 : (mainX + 7);
            drawPopBottle(popX, STAGE_GROUND_Y - 2);
          }
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_HEART, 0x07FF);
        } else {
          // Act 2 (Vee): Zoomies Distractor Run!
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_STAR, 0x5FE0);
        }
        break;

      case TOON_SHELLY:
        if (var == 0) {
          // Act 0 (Vee): Cranks Ichor Machine to 100% + Skill Check
          float fill = smoothStep((act - 0.12f) / 0.56f);
          float crank = (act < 0.68f) ? (_animTime * 11.0f) : 0.0f;
          drawIchorMachine(36, STAGE_GROUND_Y, fill, fill > 0.92f, crank);
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_STAR, 0x5FE0);
        } else if (var == 1) {
          // Act 1 (Sprout): Inspiration boosts Sprout's Ichor Machine rapidly!
          float fill = 0.45f + smoothStep((act - 0.22f) / 0.42f) * 0.55f;
          drawIchorMachine(36, STAGE_GROUND_Y, fill, fill > 0.92f, _animTime * 15.0f);
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_EXCL, 0xFFE0);
        } else {
          // Act 2 (Pebble): Holds up glowing Ammonite Fossil for Show-and-Tell!
          int16_t fx = mainX + 8;
          int16_t fy = STAGE_GROUND_Y - 18 - static_cast<int16_t>(roundf(sinf(_animTime * 4.0f)));
          drawFossilProp(fx, fy);
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_HEART, 0xFFE0);
        }
        break;

      case TOON_SPROUT:
        if (var == 0) {
          // Act 0 (Astro): Baked with Love mixing bowl -> cupcake toss
          if (act < 0.45f) {
            drawMixingBowl(mainX + 9, STAGE_GROUND_Y, _animTime * 12.0f);
          } else if (act <= 0.74f) {
            float t = smoothStep((act - 0.45f) / 0.27f);
            int16_t cxp = mainX + 8 + static_cast<int16_t>(roundf(t * (buddyX - mainX - 10)));
            int16_t cyp = 36 - static_cast<int16_t>(roundf(sinf(t * PI_F) * 12.0f));
            drawCupcake(cxp, cyp);
          }
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_HEART, 0xF810);
        } else if (var == 1) {
          // Act 1 (Shelly): Overprotective Bandage heal!
          if (act >= 0.18f && act <= 0.70f) {
            drawBandage(mainX + 9, STAGE_GROUND_Y - 12);
          }
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_HEART, 0xF800);
        } else {
          // Act 2 (Dandy): Collecting VHS Tapes for baking!
          if (act >= 0.20f && act <= 0.72f) {
            float t = smoothStep((act - 0.20f) / 0.45f);
            int16_t tx = buddyX - 6 - static_cast<int16_t>(roundf(t * (buddyX - mainX - 12)));
            int16_t ty = 35 - static_cast<int16_t>(roundf(sinf(t * PI_F) * 9.0f));
            drawTapeItem(tx, ty);
          }
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_STAR, 0xFFE0);
        }
        break;

      case TOON_VEE:
        if (var == 0) {
          // Act 0 (Shelly): Mic Check radar scan
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_NOTE, 0x5FE0);
        } else if (var == 1) {
          // Act 1 (Dandy): Game Show Quiz!
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_STAR, 0xFFE0);
        } else {
          // Act 2 (Astro): Camera highlights a Medkit on the floor!
          drawMedkit(35, STAGE_GROUND_Y - 3);
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_EXCL, 0x5FE0);
        }
        break;

      case TOON_GOURDY:
        if (var == 0) {
          // Act 0 (Bobette): Pumpkin disguise -> BOO! + vine candy flick
          if (act >= 0.44f && act <= 0.78f) {
            float t = smoothStep((act - 0.44f) / 0.32f);
            int16_t cxp = mainX + 10 + static_cast<int16_t>(roundf(t * (buddyX - mainX - 12)));
            int16_t cyp = 37 - static_cast<int16_t>(roundf(sinf(t * PI_F) * 10.0f));
            fillRectFb(cxp - 1, cyp, 3, 2, 0xFA40);
            setPx(cxp - 2, cyp, 0xD35F);
            setPx(cxp + 2, cyp, 0xD35F);
          }
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_STAR, 0xFA40);
        } else if (var == 1) {
          // Act 1 (Bassie): Cozy glowing Jack-o-Lantern light
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_HEART, 0xFFE0);
        } else {
          // Act 2 (Pebble): Trick-or-Treat Pumpkin Candy Bucket!
          drawPumpkinBucket(35, STAGE_GROUND_Y);
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_EXCL, 0xFA40);
        }
        break;

      case TOON_BASSIE:
        if (var == 0) {
          // Act 0 (Gourdy): Item Drop painted Easter egg -> cracks into flowers
          if (act >= 0.35f) {
            drawEasterEgg(35, STAGE_GROUND_Y, act, act >= 0.62f);
          }
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_HEART, 0xF898);
        } else if (var == 1) {
          // Act 1 (Shelly): Item Drop Bandage supply share!
          if (act >= 0.32f) {
            drawBandage(35, STAGE_GROUND_Y - 2);
          }
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_STAR, 0xF898);
        } else {
          // Act 2 (Bobette): Spring Petal Shower twirl!
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_NOTE, 0xFC53);
        }
        break;

      case TOON_BOBETTE:
        if (var == 0) {
          // Act 0 (Bassie): Carries & opens Gift Box with Festive Aura
          int16_t boxX = (act < 0.38f) ? (mainX + 9) : 33;
          int16_t boxY = (act < 0.38f) ? (STAGE_GROUND_Y - 5) : STAGE_GROUND_Y;
          drawGiftBox(boxX, boxY, act >= 0.50f);
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_HEART, 0xE884);
        } else if (var == 1) {
          // Act 1 (Pebble): Playful Snowball toss!
          if (act >= 0.22f && act <= 0.72f) {
            float t = smoothStep((act - 0.22f) / 0.45f);
            int16_t sx = mainX + 8 + static_cast<int16_t>(roundf(t * (buddyX - mainX - 10)));
            int16_t sy = 36 - static_cast<int16_t>(roundf(sinf(t * PI_F) * 11.0f));
            fillCircleFb(sx, sy, 2, COLOR_WHITE);
            setPx(sx + 1, sy + 1, 0xCE7F);
          }
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_EXCL, 0x87FF);
        } else {
          // Act 2 (Gourdy): Floating glowing Christmas Ornament chime!
          int16_t oy = 31 + static_cast<int16_t>(roundf(sinf(_animTime * 4.5f) * 2.0f));
          drawVLineFb(35, CAB_TOP + 1, oy - CAB_TOP - 4, 0xFFE0);
          fillCircleFb(35, oy, 3, 0xF884);
          setPx(34, oy - 1, COLOR_WHITE);
          drawHLineFb(34, oy - 4, 3, 0xFFE0);
          if (buddyHappy) drawEmoteBubble(buddyX, 17, EMOTE_STAR, 0xFFE0);
        }
        break;
    }
  }
}

// -----------------------------------------------------------------------------
// 0. DANDY — 6 lush overlapping rainbow petals + tapered cartoon torso
// -----------------------------------------------------------------------------
void DandysWorldClockface::drawDandy(int16_t cx, int16_t groundY, bool blinking, float interact, uint8_t variant)
{
  const uint16_t PETALS[6] = {
    0xF800, 0xFC00, 0xFFE0, 0x07E0, 0x04BF, 0xA01F
  };
  const uint16_t BODY_MINT  = 0xCF7A;
  const uint16_t BODY_SHADE = 0x8E93;
  const uint16_t CHEEK_GRN  = 0x67EC;

  int16_t nod = (interact > 0.15f && interact < 0.85f)
                ? static_cast<int16_t>(roundf(sinf(_animTime * 5.0f)))
                : 0;
  int16_t headY = groundY - 22 + nod;

  // Slim cartoon legs & rounded feet
  fillRectFb(cx - 3, groundY - 5, 2, 5, BODY_SHADE);
  fillRectFb(cx + 2, groundY - 5, 2, 5, BODY_SHADE);
  drawHLineFb(cx - 4, groundY, 3, BODY_MINT);
  drawHLineFb(cx + 2, groundY, 3, BODY_MINT);

  // Tapered cartoon torso (narrower shoulders, slightly fuller hips)
  for (int16_t dy = 0; dy < 9; ++dy) {
    int16_t hw = 3 + (dy >= 4 ? 1 : 0);
    drawHLineFb(cx - hw, groundY - 13 + dy, hw * 2 + 1, BODY_MINT);
  }
  drawHLineFb(cx - 2, groundY - 14, 5, BODY_SHADE); // Neck shadow

  // Expressive merchant arms
  if (interact > 0.15f && interact < 0.85f) {
    int16_t gesture = static_cast<int16_t>(roundf(sinf(_animTime * 6.0f) * 2.0f));
    drawLineFb(cx - 4, groundY - 11, cx - 9, groundY - 14 + gesture, BODY_MINT);
    drawLineFb(cx + 4, groundY - 11, cx + 9, groundY - 14 - gesture, BODY_MINT);
    fillCircleFb(cx - 9, groundY - 14 + gesture, 1, COLOR_WHITE);
    fillCircleFb(cx + 9, groundY - 14 - gesture, 1, COLOR_WHITE);
  } else {
    int16_t sway = static_cast<int16_t>(roundf(sinf(_animTime * 2.5f)));
    drawLineFb(cx - 4, groundY - 11, cx - 8, groundY - 8 + sway, BODY_MINT);
    drawLineFb(cx + 4, groundY - 11, cx + 8, groundY - 8 - sway, BODY_MINT);
    fillCircleFb(cx - 8, groundY - 8 + sway, 1, COLOR_WHITE);
    fillCircleFb(cx + 8, groundY - 8 - sway, 1, COLOR_WHITE);
  }

  // 6 lush, overlapping rainbow flower petals with idle clockwise rainbow shimmer glint!
  float spinMult = (variant == 2 && interact > 0.0f) ? 4.0f : 2.0f;
  float petalAngle = sinf(_animTime * 1.4f) * 0.16f + interact * spinMult * PI_F;
  int glintPetal = static_cast<int>(_animTime * 3.5f) % 6;
  for (int i = 0; i < 6; ++i) {
    float a = petalAngle + i * (PI_F / 3.0f) - PI_F / 2.0f;
    int16_t px = cx + static_cast<int16_t>(roundf(cosf(a) * 6.8f));
    int16_t py = headY + static_cast<int16_t>(roundf(sinf(a) * 6.8f));
    fillCircleFb(px, py, 4, PETALS[i]);
    if (i == glintPetal) {
      setPx(px, py, COLOR_WHITE); // Subtle sequential petal sparkle!
    }
  }

  // Round white cartoon flower face
  fillCircleFb(cx, headY, 6, COLOR_WHITE);
  fillRectFb(cx - 4, headY + 1, 2, 1, CHEEK_GRN);
  fillRectFb(cx + 3, headY + 1, 2, 1, CHEEK_GRN);

  if (interact > 0.25f && interact < 0.78f) {
    setPx(cx - 3, headY - 1, COLOR_BLACK);
    setPx(cx - 2, headY - 2, COLOR_BLACK);
    setPx(cx - 1, headY - 1, COLOR_BLACK);
    setPx(cx + 1, headY - 1, COLOR_BLACK);
    setPx(cx + 2, headY - 2, COLOR_BLACK);
    setPx(cx + 3, headY - 1, COLOR_BLACK);
  } else if (blinking) {
    drawHLineFb(cx - 3, headY - 1, 2, COLOR_BLACK);
    drawHLineFb(cx + 2, headY - 1, 2, COLOR_BLACK);
  } else {
    fillRectFb(cx - 3, headY - 2, 2, 3, COLOR_BLACK);
    fillRectFb(cx + 2, headY - 2, 2, 3, COLOR_BLACK);
    setPx(cx - 3, headY - 2, COLOR_WHITE);
    setPx(cx + 2, headY - 2, COLOR_WHITE);
  }
  setPx(cx - 2, headY + 2, COLOR_BLACK);
  drawHLineFb(cx - 1, headY + 3, 3, COLOR_BLACK);
  setPx(cx + 2, headY + 2, COLOR_BLACK);
}

// -----------------------------------------------------------------------------
// 1. ASTRO — Crisp crescent moon face, draped pointed sleep-cap & cozy cloak
// -----------------------------------------------------------------------------
void DandysWorldClockface::drawAstro(int16_t cx, int16_t groundY, bool blinking, float interact, uint8_t variant)
{
  (void)variant;
  const uint16_t MOON_AQUA    = 0x87FF;
  const uint16_t MOON_LIGHT   = 0xFFFF;
  const uint16_t BLANKET_MAIN = 0x4C5F;
  const uint16_t BLANKET_HI   = 0x8E5F;
  const uint16_t BLANKET_SHAD = 0x2254;
  const uint16_t CAP_BLUE     = 0x337D;
  const uint16_t CAP_HI       = 0x6D1F;

  int16_t headY = groundY - 21;
  bool channeling = (interact > 0.20f && interact < 0.85f);

  // Cute dangling legs & rounded feet peeking out beneath Astro's cozy blanket!
  const uint16_t FOOT_BLUE = 0x7CF9; // Soft periwinkle-blue so feet contrast cleanly against dark plum floor
  int16_t footSway = static_cast<int16_t>(roundf(sinf(_animTime * 2.8f)));
  fillRectFb(cx - 4, groundY - 4, 2, 4, 0x2254);
  fillRectFb(cx + 3, groundY - 4, 2, 4, 0x2254);
  drawHLineFb(cx - 5, groundY + (footSway > 0 ? -1 : 0), 3, FOOT_BLUE);
  drawHLineFb(cx + 3, groundY + (footSway < 0 ? -1 : 0), 3, FOOT_BLUE);

  // Cozy cornflower-blue draped blanket cloak gently billowing above his feet
  for (int16_t dy = 0; dy <= 11; ++dy) {
    int16_t billow = static_cast<int16_t>(roundf(sinf(_animTime * 3.0f + dy * 0.25f) * (dy / 11.0f)));
    int16_t halfW = 5 + (dy * 4) / 11;
    int16_t y = groundY - 14 + dy;
    drawHLineFb(cx - halfW + billow, y, halfW * 2 + 1, BLANKET_MAIN);
    setPx(cx - halfW + 1 + billow, y, BLANKET_HI);
    setPx(cx - 2 + billow, y, BLANKET_SHAD);
    setPx(cx + 3 + billow, y, BLANKET_SHAD);
  }
  drawHLineFb(cx - 6, groundY - 14, 13, BLANKET_HI);
  drawHLineFb(cx - 5, groundY - 13, 11, BLANKET_SHAD);

  // Pitch-dark circular head (contrasts strongly with bright white star eye & aqua crescent!)
  fillCircleFb(cx, headY, 8, COLOR_BLACK);

  // Lush light-aqua waning crescent moon on the left (wide enough for his sleepy left eye!)
  for (int16_t dy = -7; dy <= 7; ++dy) {
    for (int16_t dx = -7; dx <= 5; ++dx) {
      int32_t dMain = dx * dx + dy * dy;
      int32_t dCut  = (dx - 6) * (dx - 6) + dy * dy;
      if (dMain <= 54 && dCut >= 34) {
        uint16_t c = (dx <= -5) ? MOON_LIGHT : MOON_AQUA;
        setPx(cx + dx, headY + dy, c);
      }
    }
  }

  // Draped pointed sleep-cap sitting naturally on top of head, curving down to right
  int16_t capSway = static_cast<int16_t>(roundf(sinf(_animTime * 2.4f)));
  drawHLineFb(cx - 5, headY - 7, 11, CAP_HI);
  drawHLineFb(cx - 4, headY - 8, 10, CAP_BLUE);
  drawHLineFb(cx - 2, headY - 9, 9,  CAP_BLUE);
  drawHLineFb(cx + 1, headY - 10, 7, CAP_BLUE);
  drawHLineFb(cx + 6, headY - 9, 4, CAP_BLUE);
  drawHLineFb(cx + 8, headY - 8, 3, CAP_BLUE);
  drawHLineFb(cx + 9, headY - 7 + capSway, 2, CAP_BLUE);
  fillCircleFb(cx + 10, headY - 5 + capSway, 1, MOON_AQUA);

  // BOTH iconic eyes at matching eye-line (headY):
  // 1) Left eye (on light-aqua crescent): sleepy half-lidded dark cartoon eye
  // 2) Right eye (on pitch-black shadow side): glowing white 4-point star/cross eye
  int16_t lx = cx - 4;
  int16_t rx = cx + 3;
  int16_t ey = headY;
  if (blinking) {
    drawHLineFb(lx - 1, ey, 3, COLOR_BLACK);
    drawHLineFb(rx - 1, ey, 3, MOON_AQUA);
  } else {
    // Sleepy half-lidded left eye on aqua crescent
    fillRectFb(lx, ey - 1, 2, 3, COLOR_BLACK);
    drawHLineFb(lx - 1, ey - 2, 4, 0x337D); // Cozy droopy upper eyelid
    setPx(lx, ey - 1, COLOR_WHITE);         // Tiny eye shine

    // Bright white 4-pointed star eye on black right side
    setPx(rx, ey, COLOR_WHITE);
    setPx(rx - 1, ey, COLOR_WHITE);
    setPx(rx + 1, ey, COLOR_WHITE);
    setPx(rx, ey - 1, COLOR_WHITE);
    setPx(rx, ey + 1, COLOR_WHITE);
    if (channeling) {
      setPx(rx - 2, ey, MOON_AQUA);
      setPx(rx + 2, ey, MOON_AQUA);
      setPx(rx, ey - 2, MOON_AQUA);
      setPx(rx, ey + 2, MOON_AQUA);
    }
  }
  // Gentle sleepy smile on the lower crescent
  setPx(cx - 3, headY + 4, COLOR_BLACK);
  drawHLineFb(cx - 2, headY + 5, 2, COLOR_BLACK);
  setPx(cx,     headY + 4, COLOR_BLACK);

  // Idle micro-animation: tiny sleepy aqua 'z' puff drifting up beside Astro!
  if (interact <= 0.0f) {
    float zPhase = fmodf(_animTime * 0.45f, 1.0f);
    if (zPhase < 0.7f) {
      int16_t zx = cx + 10 + static_cast<int16_t>(sinf(zPhase * 6.0f));
      int16_t zy = headY - 4 - static_cast<int16_t>(zPhase * 8.0f);
      drawHLineFb(zx, zy, 3, MOON_AQUA);
      setPx(zx + 1, zy + 1, MOON_AQUA);
      drawHLineFb(zx, zy + 2, 3, MOON_AQUA);
    }
  }
}

// -----------------------------------------------------------------------------
// 2. PEBBLE — Compact 3/4-view faceted pet-rock dog with 4 stubby legs!
// -----------------------------------------------------------------------------
void DandysWorldClockface::drawPebble(int16_t cx, int16_t groundY, bool blinking, float interact, uint8_t variant)
{
  const uint16_t ROCK_DARK   = 0x632C;
  const uint16_t ROCK_MID    = 0x94B2;
  const uint16_t ROCK_LIGHT  = 0xC618;
  const uint16_t ROCK_PALE   = 0xE71C;
  const uint16_t CLOVER_MARK = 0xFFFF;

  bool zoomies  = (interact > 0.0f && variant == 2);
  bool sniffing = (interact > 0.05f && interact < 0.28f && variant != 2) ||
                  (interact >= 0.28f && interact <= 0.50f && variant == 1);
  bool barking  = (interact >= 0.28f && interact <= 0.54f && variant == 0);
  bool dashing  = zoomies || (interact > 0.54f && interact < 0.85f);

  int16_t postureY = sniffing ? 2 : (barking ? -2 : 0);
  int16_t bodyY = groundY - 10 + postureY;

  // Chunky hexagonal rock tail tucked behind his left-rear hip
  float wagSpeed = (barking || dashing) ? 22.0f : 8.0f;
  int16_t wag = static_cast<int16_t>(roundf(sinf(_animTime * wagSpeed) * 1.5f));
  fillRectFb(cx - 11, bodyY - 2 + wag, 3, 3, ROCK_PALE);
  drawHLineFb(cx - 10, bodyY - 3 + wag, 2, ROCK_LIGHT);
  drawHLineFb(cx - 10, bodyY + 1 + wag, 2, ROCK_DARK);

  // 4 symmetrical stubby rock-dog legs (2 back shaded, 2 front pale) solidly inside bodyY + 2
  float trotSpeed = dashing ? 16.0f : 6.0f;
  int16_t stride = barking ? 0 : static_cast<int16_t>(roundf(sinf(_animTime * trotSpeed)));
  int16_t legTop = bodyY + 2;
  int16_t legH   = (groundY - legTop > 2) ? (groundY - legTop + 1) : 3;
  int16_t frontH = barking ? ((legH > 3) ? (legH - 2) : 2) : legH;
  // Back pair (slightly recessed & medium-light gray)
  fillRectFb(cx - 7 - stride, legTop, 3, legH - 1, ROCK_LIGHT);
  fillRectFb(cx + 1 + stride, legTop, 3, legH - 1, ROCK_LIGHT);
  // Front pair (pale gray, squarely planted under shoulders/hips)
  fillRectFb(cx - 5 + stride, legTop, 3, legH,   ROCK_PALE);
  fillRectFb(cx + 4 - stride, legTop, 3, frontH, ROCK_PALE);

  // Authentic compact faceted boulder-dog silhouette (tapered polygonal loaf — NOT a flat brick!)
  // Sculpted row-by-row for smooth, chubby polygonal rock planes
  static const int8_t ROCK_HW[12] = {
    5, 7, 8, 9, 10, 10, 10, 10, 9, 9, 8, 6
  };
  for (int16_t i = 0; i < 12; ++i) {
    int16_t hw = ROCK_HW[i];
    int16_t y = bodyY - 6 + i;
    uint16_t col = (i <= 2) ? ROCK_LIGHT : ((i >= 10) ? ROCK_DARK : ROCK_MID);
    drawHLineFb(cx - hw, y, hw * 2 + 1, col);
    // Subtle dark right/left stone facet edges
    setPx(cx - hw, y, ROCK_DARK);
    setPx(cx + hw, y, ROCK_DARK);
  }
  // Angled top-left bright stone facet plane
  drawHLineFb(cx - 4, bodyY - 5, 7, ROCK_PALE);
  drawHLineFb(cx - 6, bodyY - 4, 6, ROCK_PALE);

  // Big protruding white 3D cartoon eyes
  int16_t eyeY = bodyY - 1 + (sniffing ? 2 : 0);
  if (blinking && !barking) {
    drawHLineFb(cx - 6, eyeY, 4, COLOR_BLACK);
    drawHLineFb(cx + 3, eyeY, 4, COLOR_BLACK);
  } else {
    fillCircleFb(cx - 4, eyeY, 3, COLOR_WHITE);
    fillCircleFb(cx + 4, eyeY, 3, COLOR_WHITE);
    int16_t lookX = (dashing || barking) ? 1 : static_cast<int16_t>(roundf(sinf(_animTime * 1.2f)));
    int16_t lookY = sniffing ? 1 : 0;
    fillRectFb(cx - 4 + lookX, eyeY + lookY, 2, 2, COLOR_BLACK);
    fillRectFb(cx + 4 + lookX, eyeY + lookY, 2, 2, COLOR_BLACK);
  }

  // Round black button nose (with playful idle sniff twitch!) & mouth
  int16_t sniffTwitch = (interact <= 0.0f && fmodf(_animTime, 3.2f) < 0.25f) ? -1 : 0;
  int16_t noseY = bodyY + 1 + (sniffing ? 2 : sniffTwitch);
  fillRectFb(cx - 1, noseY, 2, 2, COLOR_BLACK);
  if (barking) {
    fillRectFb(cx - 2, noseY + 2, 5, 3, COLOR_BLACK);
    fillRectFb(cx - 1, noseY + 3, 3, 2, 0xF9CE);
  } else {
    setPx(cx - 2, noseY + 2, COLOR_BLACK);
    setPx(cx + 2, noseY + 2, COLOR_BLACK);
  }

  // Hollow chalky clover cheek marks
  setPx(cx - 8, bodyY + 2, CLOVER_MARK);
  setPx(cx - 7, bodyY + 1, CLOVER_MARK);
  setPx(cx - 7, bodyY + 3, CLOVER_MARK);
  setPx(cx + 8, bodyY + 2, CLOVER_MARK);
  setPx(cx + 7, bodyY + 1, CLOVER_MARK);
  setPx(cx + 7, bodyY + 3, CLOVER_MARK);
}

// -----------------------------------------------------------------------------
// 3. SHELLY — Smooth coiled ammonite fossil shell (no blocky protrusion!) + skirt
// -----------------------------------------------------------------------------
void DandysWorldClockface::drawShelly(int16_t cx, int16_t groundY, bool blinking, float interact, uint8_t variant)
{
  const uint16_t SHELL_LIGHT = 0xFFBC;
  const uint16_t SHELL_BEIGE = 0xF717;
  const uint16_t SHELL_SHADE = 0xC550;
  const uint16_t SHELL_RIDGE = 0x9C2B;
  const uint16_t SHELL_DARK  = 0x18C3;
  const uint16_t SHIRT_TAN   = 0xDDF3;
  const uint16_t SKIRT_BRN   = 0x72A4;
  const uint16_t BLUSH_ORG   = 0xFC60;

  bool cranking = (interact > 0.12f && interact < 0.68f && variant == 0);
  bool cheering = (interact >= 0.68f && interact < 0.92f) ||
                  (interact > 0.18f && interact < 0.85f && variant != 0);

  int16_t leanX = cranking ? 1 : 0;
  int16_t headY = groundY - 22 + (cranking ? static_cast<int16_t>(roundf(sinf(_animTime * 11.0f))) : 0);

  // Legs (with cheerful idle right-foot tap, top anchored under skirt!)
  int16_t tap = (interact <= 0.0f && fmodf(_animTime * 2.5f, 2.0f) < 0.25f) ? -1 : 0;
  fillRectFb(cx - 3, groundY - 4, 2, 4, SHELL_BEIGE);
  fillRectFb(cx + 2, groundY - 4, 2, 4 + tap, SHELL_BEIGE);

  // Light brown sleeveless undershirt & flared dark brown suspender skirt
  fillRectFb(cx - 4 + leanX, groundY - 13, 9, 5, SHIRT_TAN);
  for (int16_t dy = 0; dy < 6; ++dy) {
    int16_t hw = 4 + (dy * 3) / 5;
    drawHLineFb(cx - hw, groundY - 9 + dy, hw * 2 + 1, SKIRT_BRN);
  }
  drawVLineFb(cx - 3 + leanX, groundY - 13, 5, SKIRT_BRN);
  drawVLineFb(cx + 3 + leanX, groundY - 13, 5, SKIRT_BRN);
  setPx(cx - 3 + leanX, groundY - 9, 0xFFE0);
  setPx(cx + 3 + leanX, groundY - 9, 0xFFE0);
  // Subtle neck separation
  drawHLineFb(cx - 2 + leanX, groundY - 14, 5, SHELL_SHADE);

  // Arms
  if (cranking) {
    int16_t crankY = static_cast<int16_t>(roundf(sinf(_animTime * 11.0f) * 2.0f));
    drawLineFb(cx - 4, groundY - 12, cx - 7, groundY - 9, SHELL_BEIGE);
    drawLineFb(cx + 4, groundY - 11, cx + 9, groundY - 9 + crankY, SHELL_BEIGE);
  } else if (cheering) {
    drawLineFb(cx - 5, groundY - 12, cx - 9, groundY - 17, SHELL_BEIGE);
    drawLineFb(cx + 5, groundY - 12, cx + 9, groundY - 17, SHELL_BEIGE);
  } else {
    drawLineFb(cx - 5, groundY - 12, cx - 8, groundY - 10, SHELL_BEIGE);
    drawLineFb(cx + 5, groundY - 12, cx + 8, groundY - 10, SHELL_BEIGE);
  }

  // Smooth, plump coiled ammonite shell head (NO square block sticking out the left!)
  fillEllipseFb(cx + leanX, headY, 9, 8, SHELL_SHADE);
  fillEllipseFb(cx + leanX, headY, 8, 7, SHELL_BEIGE);
  // Top highlight & curved ammonite spiral ridges sweeping from top-right into coil
  drawHLineFb(cx - 3 + leanX, headY - 6, 7, SHELL_LIGHT);
  drawLineFb(cx + 4 + leanX, headY - 6, cx + 7 + leanX, headY - 3, SHELL_RIDGE);
  drawLineFb(cx + 6 + leanX, headY - 2, cx + 7 + leanX, headY + 2, SHELL_RIDGE);
  drawHLineFb(cx - 3 + leanX, headY - 4, 6, SHELL_RIDGE); // Inner coil line across brow
  // Smooth crescent-shaped dark ammonite opening (aperture) nestled cleanly INSIDE the left curve!
  fillEllipseFb(cx - 6 + leanX, headY, 2, 4, SHELL_DARK);
  drawVLineFb(cx - 4 + leanX, headY - 3, 7, SHELL_RIDGE); // Inner lip rim
  setPx(cx - 7 + leanX, headY - 4, SHELL_SHADE);          // Rounded top rim
  setPx(cx - 7 + leanX, headY + 4, SHELL_SHADE);          // Rounded bottom rim

  // Cute eyes with tiny lower eyelashes
  if (cheering) {
    setPx(cx - 2, headY - 1, COLOR_BLACK);
    setPx(cx - 1, headY - 2, COLOR_BLACK);
    setPx(cx,     headY - 1, COLOR_BLACK);
    setPx(cx + 2, headY - 1, COLOR_BLACK);
    setPx(cx + 3, headY - 2, COLOR_BLACK);
    setPx(cx + 4, headY - 1, COLOR_BLACK);
  } else if (blinking) {
    drawHLineFb(cx - 2 + leanX, headY - 1, 3, COLOR_BLACK);
    drawHLineFb(cx + 3 + leanX, headY - 1, 3, COLOR_BLACK);
  } else {
    fillRectFb(cx - 2 + leanX, headY - 2, 2, 3, COLOR_BLACK);
    fillRectFb(cx + 3 + leanX, headY - 2, 2, 3, COLOR_BLACK);
    setPx(cx - 2 + leanX, headY - 2, COLOR_WHITE);
    setPx(cx + 3 + leanX, headY - 2, COLOR_WHITE);
    setPx(cx - 3 + leanX, headY + 1, COLOR_BLACK);
    setPx(cx + 5 + leanX, headY + 1, COLOR_BLACK);
  }

  fillRectFb(cx - 3 + leanX, headY + 2, 2, 1, BLUSH_ORG);
  fillRectFb(cx + 4 + leanX, headY + 2, 2, 1, BLUSH_ORG);
  setPx(cx + leanX,     headY + 2, COLOR_BLACK);
  setPx(cx + 1 + leanX, headY + 3, COLOR_BLACK);
  setPx(cx + 2 + leanX, headY + 2, COLOR_BLACK);
}

// -----------------------------------------------------------------------------
// 4. SPROUT — True tapered strawberry head, splayed mint leaf crown & striped scarf
// -----------------------------------------------------------------------------
void DandysWorldClockface::drawSprout(int16_t cx, int16_t groundY, bool blinking, float interact, uint8_t variant)
{
  const uint16_t BERRY_RED   = 0xF0A4;
  const uint16_t BERRY_HI    = 0xFA89;
  const uint16_t BERRY_DARK  = 0x9822;
  const uint16_t LEAF_MINT   = 0x57F2;
  const uint16_t LEAF_DARK   = 0x25E8;
  const uint16_t SCARF_WHITE = 0xFFFF;
  const uint16_t SCARF_PINK  = 0xF9CE;

  bool stirring = (interact > 0.10f && interact < 0.45f && variant == 0);
  bool serving  = (interact >= 0.45f && interact < 0.80f && variant == 0) ||
                  (interact > 0.20f && interact < 0.80f && variant != 0);
  int16_t headY = groundY - 22 + (stirring ? 1 : 0);

  // Slim legs & torso
  fillRectFb(cx - 3, groundY - 5, 2, 5, BERRY_DARK);
  fillRectFb(cx + 2, groundY - 5, 2, 5, BERRY_DARK);
  fillRectFb(cx - 4, groundY - 12, 9, 7, BERRY_RED);

  // Arms
  if (stirring) {
    int16_t stir = static_cast<int16_t>(roundf(sinf(_animTime * 12.0f) * 2.0f));
    drawLineFb(cx - 4, groundY - 10, cx - 7, groundY - 8, BERRY_RED);
    drawLineFb(cx + 4, groundY - 10, cx + 9 + stir, groundY - 8, BERRY_RED);
  } else if (serving) {
    drawLineFb(cx - 4, groundY - 10, cx - 8, groundY - 12, BERRY_RED);
    drawLineFb(cx + 4, groundY - 10, cx + 10, groundY - 15, BERRY_RED);
  } else {
    drawLineFb(cx - 4, groundY - 10, cx - 8, groundY - 8, BERRY_RED);
    drawLineFb(cx + 4, groundY - 10, cx + 8, groundY - 8, BERRY_RED);
  }

  // Authentic tapered STRAWBERRY head: broad rounded shoulders tapering to a pointed berry chin!
  static const int8_t BERRY_HW[13] = {
    5, 7, 8, 8, 8, 7, 7, 6, 5, 4, 3, 2, 1
  };
  for (int16_t i = 0; i < 13; ++i) {
    int16_t hw = BERRY_HW[i];
    int16_t y = headY - 6 + i;
    drawHLineFb(cx - hw, y, hw * 2 + 1, BERRY_RED);
    setPx(cx + hw, y, BERRY_DARK); // Subtle right-edge berry shading
  }
  setPx(cx - 5, headY - 4, BERRY_HI);
  setPx(cx - 6, headY - 3, BERRY_HI);

  // Splayed mint-green strawberry calyx leaf crown + pointed top sprout + two bangs
  drawHLineFb(cx - 8, headY - 6, 17, LEAF_DARK);
  drawHLineFb(cx - 7, headY - 7, 15, LEAF_MINT);
  drawHLineFb(cx - 5, headY - 8, 11, LEAF_MINT);
  drawHLineFb(cx - 2, headY - 9, 5,  LEAF_MINT);
  // Pointed sprout leaves at very top (gently wiggling in idle!)
  int16_t leafWig = static_cast<int16_t>(roundf(sinf(_animTime * 3.8f)));
  drawLineFb(cx, headY - 9, cx - 3, headY - 12 + leafWig, LEAF_MINT);
  drawLineFb(cx, headY - 9, cx + 3, headY - 12 - leafWig, LEAF_MINT);
  // Two cute pointed leaf bangs dipping onto his forehead
  fillRectFb(cx - 4, headY - 6, 2, 3, LEAF_MINT);
  setPx(cx - 3, headY - 3, LEAF_MINT);
  fillRectFb(cx + 3, headY - 6, 2, 3, LEAF_MINT);
  setPx(cx + 3, headY - 3, LEAF_MINT);

  if (blinking) {
    drawHLineFb(cx - 4, headY - 1, 3, COLOR_BLACK);
    drawHLineFb(cx + 2, headY - 1, 3, COLOR_BLACK);
  } else {
    fillRectFb(cx - 4, headY - 2, 2, 3, COLOR_BLACK);
    fillRectFb(cx + 3, headY - 2, 2, 3, COLOR_BLACK);
    setPx(cx - 4, headY - 2, COLOR_WHITE);
    setPx(cx + 3, headY - 2, COLOR_WHITE);
  }
  // 3 tiny strawberry freckles per cheek
  setPx(cx - 5, headY + 1, BERRY_DARK);
  setPx(cx - 4, headY + 2, BERRY_DARK);
  setPx(cx - 6, headY + 2, BERRY_DARK);
  setPx(cx + 5, headY + 1, BERRY_DARK);
  setPx(cx + 4, headY + 2, BERRY_DARK);
  setPx(cx + 6, headY + 2, BERRY_DARK);
  setPx(cx - 1, headY + 2, COLOR_BLACK);
  setPx(cx,     headY + 3, COLOR_BLACK);
  setPx(cx + 1, headY + 2, COLOR_BLACK);

  // Iconic thick white winter scarf with pink horizontal stripes + fluttering tail
  fillRectFb(cx - 6, groundY - 14, 13, 4, SCARF_WHITE);
  drawHLineFb(cx - 6, groundY - 13, 13, SCARF_PINK);
  drawHLineFb(cx - 5, groundY - 11, 11, SCARF_PINK);
  int16_t flut = static_cast<int16_t>(roundf(sinf(_animTime * 5.0f)));
  fillRectFb(cx + 5, groundY - 12, 3, 5, SCARF_WHITE);
  drawHLineFb(cx + 5, groundY - 10, 3, SCARF_PINK);
  fillRectFb(cx + 6 + flut, groundY - 8, 3, 2, SCARF_WHITE);
}

// -----------------------------------------------------------------------------
// 5. VEE — Rounded-corner vintage CRT TV with dial knob, clean antennae & mic tail
// -----------------------------------------------------------------------------
void DandysWorldClockface::drawVee(int16_t cx, int16_t groundY, bool blinking, float interact, uint8_t variant)
{
  const uint16_t TV_GREEN    = 0x8F0E;
  const uint16_t TV_HI       = 0xB7B4;
  const uint16_t TV_DARK     = 0x4C26;
  const uint16_t LIMB_GRAY   = 0x6B4D;
  const uint16_t LIME_GLOW   = 0x5FE0;
  const uint16_t LIME_BRIGHT = 0xD7F0;
  const uint16_t BALL_GRAY   = 0xDEFB;

  bool active   = (interact > 0.18f && interact < 0.85f);
  bool scanning = active && (variant == 0);
  int16_t headTop = groundY - 29;

  // Microphone tail swings high overhead during Mic Check!
  if (scanning) {
    drawLineFb(cx + 4, groundY - 10, cx + 11, groundY - 20, LIMB_GRAY);
    drawLineFb(cx + 11, groundY - 20, cx + 8, groundY - 26, LIMB_GRAY);
    fillCircleFb(cx + 8, groundY - 27, 2, LIME_BRIGHT);
  } else {
    int16_t tailWag = static_cast<int16_t>(roundf(sinf(_animTime * 3.0f) * 2.0f));
    drawLineFb(cx + 4, groundY - 8, cx + 11, groundY - 10 + tailWag, LIMB_GRAY);
    fillCircleFb(cx + 12, groundY - 11 + tailWag, 2, BALL_GRAY);
  }

  // Striding legs
  int16_t stride = scanning ? 0 : static_cast<int16_t>(roundf(sinf(_animTime * 3.2f)));
  fillRectFb(cx - 3 + stride, groundY - 5, 2, 5, LIMB_GRAY);
  fillRectFb(cx + 2 - stride, groundY - 5, 2, 5, LIMB_GRAY);

  // Tapered pistachio torso + vibrant lime bow tie
  for (int16_t dy = 0; dy < 9; ++dy) {
    int16_t hw = 3 + (dy >= 5 ? 1 : 0);
    drawHLineFb(cx - hw, groundY - 14 + dy, hw * 2 + 1, TV_GREEN);
    setPx(cx - hw, groundY - 14 + dy, TV_HI);
    setPx(cx + hw, groundY - 14 + dy, TV_DARK);
  }
  if (scanning) {
    drawLineFb(cx - 4, groundY - 12, cx - 8, groundY - 9, LIMB_GRAY);
    drawLineFb(cx + 4, groundY - 12, cx + 9, groundY - 16, LIMB_GRAY);
  } else {
    drawLineFb(cx - 4, groundY - 12, cx - 8, groundY - 9, LIMB_GRAY);
    drawLineFb(cx + 4, groundY - 12, cx + 8, groundY - 9, LIMB_GRAY);
  }
  // Bold lime bow tie
  fillRectFb(cx - 3, groundY - 14, 2, 3, LIME_GLOW);
  fillRectFb(cx + 2, groundY - 14, 2, 3, LIME_GLOW);
  fillRectFb(cx - 1, groundY - 13, 3, 2, LIME_BRIGHT);

  // Cleanly proportioned antennae: LEFT = zigzag, RIGHT = straight, with gray tips
  drawLineFb(cx - 4, headTop, cx - 6, headTop - 2, LIMB_GRAY);
  drawLineFb(cx - 6, headTop - 2, cx - 4, headTop - 4, LIMB_GRAY);
  drawLineFb(cx - 4, headTop - 4, cx - 6, headTop - 6, LIMB_GRAY);
  fillCircleFb(cx - 6, headTop - 6, 1, BALL_GRAY);
  drawLineFb(cx + 4, headTop, cx + 6, headTop - 6, LIMB_GRAY);
  fillCircleFb(cx + 6, headTop - 6, 1, BALL_GRAY);

  // Rounded-corner vintage pistachio TV monitor head (21x15 with chamfered corners)
  fillRectFb(cx - 9,  headTop,     19, 15, TV_DARK);
  fillRectFb(cx - 10, headTop + 1, 21, 13, TV_DARK);
  fillRectFb(cx - 9,  headTop + 1, 19, 13, TV_GREEN);
  drawHLineFb(cx - 8, headTop + 1, 17, TV_HI);
  // Black CRT screen (slightly left-of-center to leave room for vintage TV dial knobs on right!)
  fillRectFb(cx - 8, headTop + 3, 14, 10, COLOR_BLACK);
  // Tiny vintage channel/volume knobs on right TV bevel!
  fillRectFb(cx + 7, headTop + 4, 2, 2, TV_DARK);
  setPx(cx + 7, headTop + 4, BALL_GRAY);
  fillRectFb(cx + 7, headTop + 8, 2, 2, TV_DARK);
  setPx(cx + 7, headTop + 8, LIME_GLOW);

  int16_t scx = cx - 1; // Screen center X
  if (active && variant == 1) {
    drawHLineFb(scx - 2, headTop + 4, 5, 0xFFE0);
    setPx(scx + 2, headTop + 5, 0xFFE0);
    drawHLineFb(scx, headTop + 6, 3, 0xFFE0);
    setPx(scx, headTop + 7, 0xFFE0);
    setPx(scx, headTop + 9, COLOR_WHITE);
  } else if (active && variant == 2) {
    drawCircleFb(scx, headTop + 7, 3, LIME_BRIGHT);
    setPx(scx, headTop + 7, COLOR_WHITE);
    drawVLineFb(scx - 5, headTop + 5, 5, LIME_GLOW);
    drawVLineFb(scx + 5, headTop + 5, 5, LIME_GLOW);
  } else if (scanning) {
    setPx(scx - 4, headTop + 6, LIME_BRIGHT);
    setPx(scx - 5, headTop + 6, LIME_GLOW);
    setPx(scx - 3, headTop + 6, LIME_GLOW);
    setPx(scx - 4, headTop + 5, LIME_GLOW);
    setPx(scx - 4, headTop + 7, LIME_GLOW);
    setPx(scx + 4, headTop + 6, LIME_BRIGHT);
    setPx(scx + 3, headTop + 6, LIME_GLOW);
    setPx(scx + 5, headTop + 6, LIME_GLOW);
    setPx(scx + 4, headTop + 5, LIME_GLOW);
    setPx(scx + 4, headTop + 7, LIME_GLOW);
    setPx(scx - 2, headTop + 9, LIME_GLOW);
    drawHLineFb(scx - 1, headTop + 10, 3, LIME_BRIGHT);
    setPx(scx + 2, headTop + 9, LIME_GLOW);
  } else if (blinking) {
    drawHLineFb(scx - 5, headTop + 6, 3, LIME_GLOW);
    drawHLineFb(scx + 3, headTop + 6, 3, LIME_GLOW);
    drawHLineFb(scx - 2, headTop + 10, 5, LIME_GLOW);
  } else {
    // Subtle gliding CRT scanline + periodic cheeky wink!
    int16_t scanY = headTop + 3 + (static_cast<int16_t>(_animTime * 10.0f) % 10);
    drawHLineFb(cx - 8, scanY, 14, 0x0220);
    bool winking = (interact <= 0.0f && fmodf(_animTime, 4.2f) < 0.35f);
    fillRectFb(scx - 5, headTop + 5, 2, 3, LIME_GLOW);
    setPx(scx - 5, headTop + 5, LIME_BRIGHT);
    if (winking) {
      drawHLineFb(scx + 3, headTop + 6, 3, LIME_BRIGHT); // Cheeky game-show wink!
    } else {
      fillRectFb(scx + 3, headTop + 5, 2, 3, LIME_GLOW);
      setPx(scx + 3, headTop + 5, LIME_BRIGHT);
    }
    drawHLineFb(scx - 2, headTop + 10, 4, LIME_GLOW);
    setPx(scx + 2, headTop + 9, LIME_BRIGHT);
  }
}

// -----------------------------------------------------------------------------
// 6. GOURDY — True 3-lobe scalloped pumpkin head, curved stem & big orange hands
// -----------------------------------------------------------------------------
void DandysWorldClockface::drawGourdy(int16_t cx, int16_t groundY, bool blinking, float interact, uint8_t variant)
{
  const uint16_t PUMP_ORG    = 0xFB20;
  const uint16_t PUMP_HI     = 0xFE04;
  const uint16_t PUMP_DARK   = 0xB200;
  const uint16_t STEM_BRN    = 0x8AA3;
  const uint16_t VINE_GRN    = 0x3666;
  const uint16_t VINE_LIGHT  = 0x77AC;

  bool disguised = (interact > 0.08f && interact < 0.40f && variant == 0);
  bool booPop    = (interact >= 0.40f && interact < 0.85f && variant == 0) ||
                   (interact > 0.18f && interact < 0.85f && variant != 0);

  if (disguised) {
    int16_t wob = static_cast<int16_t>(roundf(sinf(_animTime * 16.0f)));
    int16_t py = groundY - 6;
    drawLineFb(cx + wob, py - 7, cx + 1 + wob, py - 10, STEM_BRN);
    fillEllipseFb(cx + 5 + wob, py - 8, 3, 2, VINE_LIGHT);
    // 3-lobe scalloped pumpkin silhouette!
    fillEllipseFb(cx - 5 + wob, py, 5, 6, PUMP_DARK);
    fillEllipseFb(cx + 5 + wob, py, 5, 6, PUMP_DARK);
    fillEllipseFb(cx - 4 + wob, py, 4, 5, PUMP_ORG);
    fillEllipseFb(cx + 4 + wob, py, 4, 5, PUMP_ORG);
    fillEllipseFb(cx + wob,     py, 5, 6, PUMP_ORG);
    drawVLineFb(cx - 2 + wob, py - 4, 8, PUMP_HI);
    setPx(cx - 3 + wob, py - 1, COLOR_WHITE);
    setPx(cx + 3 + wob, py - 1, COLOR_WHITE);
    return;
  }

  int16_t headY = groundY - 21 - (booPop ? 2 : 0);

  // Curled vine tail
  if (booPop) {
    drawLineFb(cx + 5, groundY - 9, cx + 12, groundY - 14, VINE_GRN);
    fillCircleFb(cx + 13, groundY - 15, 2, VINE_LIGHT);
  } else {
    int16_t tailBob = static_cast<int16_t>(roundf(sinf(_animTime * 3.2f) * 2.0f));
    drawLineFb(cx + 5, groundY - 8, cx + 10, groundY - 10 + tailBob, VINE_GRN);
    drawLineFb(cx + 10, groundY - 10 + tailBob, cx + 12, groundY - 13 + tailBob, VINE_GRN);
    fillCircleFb(cx + 13, groundY - 14 + tailBob, 2, VINE_LIGHT);
  }

  // Legs & round pumpkin torso
  fillRectFb(cx - 3, groundY - 4, 2, 4, PUMP_ORG);
  fillRectFb(cx + 2, groundY - 4, 2, 4, PUMP_ORG);
  fillEllipseFb(cx, groundY - 9, 6, 5, PUMP_ORG);
  drawVLineFb(cx, groundY - 13, 9, PUMP_DARK);

  // Light-green arms with big chunky orange hands
  int16_t handLift = booPop ? -6 : 0;
  drawLineFb(cx - 6, groundY - 10, cx - 10, groundY - 9 + handLift, VINE_LIGHT);
  drawLineFb(cx + 6, groundY - 10, cx + 10, groundY - 9 + handLift, VINE_LIGHT);
  fillCircleFb(cx - 10, groundY - 9 + handLift, 2, PUMP_ORG);
  fillCircleFb(cx + 10, groundY - 9 + handLift, 2, PUMP_ORG);

  // Curved pumpkin stem & curling forest-green leaf
  fillRectFb(cx - 1, headY - 9, 2, 3, STEM_BRN);
  setPx(cx + 1, headY - 10, STEM_BRN);
  drawLineFb(cx + 1, headY - 8, cx + 6, headY - 10, VINE_GRN);
  fillEllipseFb(cx + 6, headY - 9, 3, 2, VINE_LIGHT);

  // True 3-lobe scalloped pumpkin head!
  fillEllipseFb(cx - 5, headY, 5, 6, PUMP_DARK);
  fillEllipseFb(cx + 5, headY, 5, 6, PUMP_DARK);
  fillEllipseFb(cx - 4, headY, 4, 5, PUMP_ORG);
  fillEllipseFb(cx + 4, headY, 4, 5, PUMP_ORG);
  fillEllipseFb(cx,     headY, 5, 7, PUMP_ORG);
  drawVLineFb(cx - 4, headY - 5, 10, PUMP_DARK);
  drawVLineFb(cx + 4, headY - 5, 10, PUMP_DARK);
  drawVLineFb(cx - 1, headY - 5, 10, PUMP_HI);

  // Signature split-jaw jack-o-lantern crease
  drawHLineFb(cx - 7, headY + 2, 15, COLOR_BLACK);
  if (booPop) {
    drawHLineFb(cx - 4, headY + 3, 9, 0xFFE0);
    setPx(cx - 2, headY + 3, COLOR_BLACK);
    setPx(cx + 2, headY + 3, COLOR_BLACK);
  } else {
    drawHLineFb(cx - 3, headY + 3, 7, COLOR_BLACK);
  }

  if (blinking && !booPop) {
    drawHLineFb(cx - 5, headY - 1, 3, COLOR_BLACK);
    drawHLineFb(cx + 3, headY - 1, 3, COLOR_BLACK);
  } else {
    // Subtle warm candle-flicker glint inside Gourdy's big eyes!
    bool warmGlint = (fmodf(_animTime * 5.0f, 3.0f) < 0.3f);
    uint16_t pupilCol = warmGlint ? 0xFFE0 : COLOR_WHITE;
    fillCircleFb(cx - 4, headY - 1, 2, COLOR_BLACK);
    fillCircleFb(cx + 4, headY - 1, 2, COLOR_BLACK);
    setPx(cx - 4, headY - 1, pupilCol);
    setPx(cx - 3, headY - 2, COLOR_WHITE);
    setPx(cx + 4, headY - 1, pupilCol);
    setPx(cx + 5, headY - 2, COLOR_WHITE);
  }
}

// -----------------------------------------------------------------------------
// 7. BASSIE — True trapezoid woven wicker Easter basket + scalloped petal skirt
// -----------------------------------------------------------------------------
void DandysWorldClockface::drawBassie(int16_t cx, int16_t groundY, bool blinking, float interact, uint8_t variant)
{
  const uint16_t WICKER_MAIN = 0xDF10;
  const uint16_t WICKER_HI   = 0xF797;
  const uint16_t WICKER_DARK = 0xA488;
  const uint16_t HANDLE_BRN  = 0x7AA5;
  const uint16_t TOP_PURPLE  = 0x99FF;
  const uint16_t SKIRT_PINK  = 0xFC53;
  const uint16_t SKIRT_DEEP  = 0xF8B8;
  const uint16_t SOCK_GRN    = 0x3E87;
  const uint16_t SOCK_LIGHT  = 0x97F2;

  bool tipping = (interact >= 0.25f && interact <= 0.50f && variant != 2);
  int16_t tiltX = tipping ? 3 : 0;
  int16_t tiltY = tipping ? 2 : 0;
  int16_t headY = groundY - 21 + tiltY;

  // Green-and-light-green striped socks
  int16_t step = (interact > 0.0f && interact < 0.30f) ? static_cast<int16_t>(roundf(sinf(_animTime * 10.0f))) : 0;
  for (int16_t dy = 0; dy < 5; ++dy) {
    uint16_t sc = (dy & 1) ? SOCK_LIGHT : SOCK_GRN;
    fillRectFb(cx - 3 + step, groundY - 4 + dy, 2, 1, sc);
    fillRectFb(cx + 2 - step, groundY - 4 + dy, 2, 1, sc);
  }

  // Purple tank top & bell-shaped scalloped pink flower-petal skirt
  fillRectFb(cx - 4, groundY - 14, 9, 5, TOP_PURPLE);
  int16_t skirtSway = static_cast<int16_t>(roundf(sinf(_animTime * 3.0f)));
  for (int16_t dy = 0; dy < 6; ++dy) {
    int16_t hw = 4 + (dy * 4) / 5;
    int16_t sw = (dy >= 3) ? skirtSway : 0;
    drawHLineFb(cx - hw + sw, groundY - 9 + dy, hw * 2 + 1, SKIRT_PINK);
  }
  for (int16_t px = cx - 7; px <= cx + 7; px += 3) {
    setPx(px + skirtSway, groundY - 3, SKIRT_DEEP);
    setPx(px + 1 + skirtSway, groundY - 4, SKIRT_DEEP);
  }

  // Arms
  if (tipping) {
    drawLineFb(cx - 5, groundY - 13, cx - 7 + tiltX, headY - 1, WICKER_MAIN);
    drawLineFb(cx + 5, groundY - 13, cx + 9 + tiltX, headY - 1, WICKER_MAIN);
  } else {
    drawLineFb(cx - 5, groundY - 13, cx - 8, groundY - 10, WICKER_MAIN);
    drawLineFb(cx + 5, groundY - 13, cx + 8, groundY - 10, WICKER_MAIN);
  }

  // Pastel Easter flowers nestled inside the open top rim (gently bobbing in idle!)
  int16_t flBob = static_cast<int16_t>(roundf(sinf(_animTime * 3.5f)));
  fillCircleFb(cx - 4 + tiltX, headY - 7 + (flBob > 0 ? -1 : 0), 2, SKIRT_PINK);
  setPx(cx - 4 + tiltX, headY - 7 + (flBob > 0 ? -1 : 0), 0xFFE0);
  fillCircleFb(cx + tiltX,     headY - 8, 2, 0xFFE0);
  setPx(cx + tiltX,     headY - 8, COLOR_WHITE);
  fillCircleFb(cx + 4 + tiltX, headY - 7 + (flBob < 0 ? -1 : 0), 2, 0xC5DF);
  setPx(cx + 4 + tiltX, headY - 7 + (flBob < 0 ? -1 : 0), 0xFFE0);

  // Authentic TRAPEZOID woven wicker Easter basket head (wide braided rim -> tapered base!)
  for (int16_t dy = -5; dy <= 5; ++dy) {
    int16_t hw = 8 - ((dy + 5) * 3) / 10; // 8px half-width at rim -> 5px at bottom base
    int16_t y = headY + dy;
    drawHLineFb(cx - hw + tiltX, y, hw * 2 + 1, WICKER_MAIN);
    setPx(cx - hw + tiltX, y, WICKER_DARK);
    setPx(cx + hw + tiltX, y, WICKER_DARK);
  }
  // Thickened braided basket top rim & subtle weave texture
  drawHLineFb(cx - 9 + tiltX, headY - 6, 19, WICKER_HI);
  drawHLineFb(cx - 9 + tiltX, headY - 5, 19, WICKER_DARK);
  drawHLineFb(cx - 5 + tiltX, headY + 5, 11, WICKER_DARK);
  for (int16_t wx = cx - 6; wx <= cx + 6; wx += 3) {
    setPx(wx + tiltX, headY - 4, WICKER_DARK);
    setPx(wx + 1 + tiltX, headY + 4, WICKER_DARK);
  }

  // Clean arched side basket handles tucked neatly against the rim (no big circles!)
  drawLineFb(cx - 9 + tiltX, headY - 5, cx - 10 + tiltX, headY - 2, HANDLE_BRN);
  drawLineFb(cx - 10 + tiltX, headY - 2, cx - 8 + tiltX, headY + 1, HANDLE_BRN);
  drawLineFb(cx + 9 + tiltX, headY - 5, cx + 10 + tiltX, headY - 2, HANDLE_BRN);
  drawLineFb(cx + 10 + tiltX, headY - 2, cx + 8 + tiltX, headY + 1, HANDLE_BRN);

  if (blinking) {
    drawHLineFb(cx - 4 + tiltX, headY - 1, 2, COLOR_BLACK);
    drawHLineFb(cx + 3 + tiltX, headY - 1, 2, COLOR_BLACK);
  } else {
    fillRectFb(cx - 4 + tiltX, headY - 2, 2, 3, COLOR_BLACK);
    fillRectFb(cx + 3 + tiltX, headY - 2, 2, 3, COLOR_BLACK);
    setPx(cx - 4 + tiltX, headY - 2, COLOR_WHITE);
    setPx(cx + 3 + tiltX, headY - 2, COLOR_WHITE);
  }
  setPx(cx - 5 + tiltX, headY + 1, SKIRT_DEEP);
  setPx(cx + 5 + tiltX, headY + 1, SKIRT_DEEP);
  setPx(cx - 2 + tiltX, headY + 2, COLOR_BLACK);
  setPx(cx - 1 + tiltX, headY + 3, COLOR_BLACK);
  setPx(cx + tiltX,     headY + 2, COLOR_BLACK);
  setPx(cx + 1 + tiltX, headY + 3, COLOR_BLACK);
  setPx(cx + 2 + tiltX, headY + 2, COLOR_BLACK);
}

// -----------------------------------------------------------------------------
// 8. BOBETTE — Glossy spherical red Christmas bauble + fluted silver cap & sweater
// -----------------------------------------------------------------------------
void DandysWorldClockface::drawBobette(int16_t cx, int16_t groundY, bool blinking, float interact, uint8_t variant)
{
  const uint16_t BAUBLE_RED  = 0xF884;
  const uint16_t BAUBLE_DARK = 0xA022;
  const uint16_t CAP_SILVER  = 0xDEFB;
  const uint16_t CAP_DARK    = 0x8C51;
  const uint16_t SWEATER_GRN = 0x2668;
  const uint16_t SWEATER_HI  = 0x47CC;
  const uint16_t FUR_WHITE   = 0xFFFF;

  bool carrying = (interact > 0.0f && interact < 0.38f && variant == 0);
  bool clapping = (interact >= 0.50f && interact < 0.88f && variant == 0) ||
                  (interact > 0.20f && interact < 0.85f && variant != 0);

  int16_t waddle = carrying ? static_cast<int16_t>(roundf(sinf(_animTime * 10.0f))) : 0;
  int16_t headY = groundY - 22 + abs(waddle);

  // Legs
  fillRectFb(cx - 3 + waddle, groundY - 3, 2, 3, BAUBLE_RED);
  fillRectFb(cx + 2 - waddle, groundY - 3, 2, 3, BAUBLE_RED);

  // Cozy chubby green Christmas sweater with snowflake motif & fluffy white fur trim
  fillEllipseFb(cx, groundY - 9, 7, 6, SWEATER_GRN);
  drawHLineFb(cx - 5, groundY - 14, 11, FUR_WHITE);
  drawHLineFb(cx - 6, groundY - 4, 13, FUR_WHITE);
  drawHLineFb(cx - 5, groundY - 3, 11, FUR_WHITE);
  setPx(cx,     groundY - 9, FUR_WHITE);
  setPx(cx - 1, groundY - 9, SWEATER_HI);
  setPx(cx + 1, groundY - 9, SWEATER_HI);
  setPx(cx,     groundY - 10, SWEATER_HI);
  setPx(cx,     groundY - 8, SWEATER_HI);
  setPx(cx - 4, groundY - 7, FUR_WHITE);
  setPx(cx + 4, groundY - 7, FUR_WHITE);

  // Arms with white fur cuffs
  if (carrying) {
    drawLineFb(cx + 3, groundY - 11, cx + 8, groundY - 10, SWEATER_GRN);
    drawLineFb(cx + 5, groundY - 8,  cx + 9, groundY - 7,  SWEATER_GRN);
    fillCircleFb(cx + 9, groundY - 9, 1, FUR_WHITE);
  } else if (clapping) {
    int16_t clap = static_cast<int16_t>(roundf(sinf(_animTime * 12.0f) * 2.0f));
    drawLineFb(cx - 7, groundY - 11, cx - 10, groundY - 13 + clap, SWEATER_GRN);
    drawLineFb(cx + 7, groundY - 11, cx + 10, groundY - 13 - clap, SWEATER_GRN);
    fillCircleFb(cx - 10, groundY - 13 + clap, 1, FUR_WHITE);
    fillCircleFb(cx + 10, groundY - 13 - clap, 1, FUR_WHITE);
  } else {
    drawLineFb(cx - 7, groundY - 11, cx - 10, groundY - 8, SWEATER_GRN);
    drawLineFb(cx + 7, groundY - 11, cx + 10, groundY - 8, SWEATER_GRN);
    fillCircleFb(cx - 10, groundY - 8, 1, FUR_WHITE);
    fillCircleFb(cx + 10, groundY - 8, 1, FUR_WHITE);
  }

  // Dainty fluted silver ornament crown & wire hook loop on top
  drawCircleFb(cx, headY - 11, 1, CAP_SILVER);
  fillRectFb(cx - 2, headY - 9, 5, 2, CAP_SILVER);
  drawHLineFb(cx - 3, headY - 8, 7, CAP_DARK);

  // Full spherical glossy red Christmas bauble head!
  fillCircleFb(cx, headY, 8, BAUBLE_DARK);
  fillCircleFb(cx, headY, 7, BAUBLE_RED);
  // Subtle darker red decorative vertical ornament stripes
  drawVLineFb(cx - 5, headY - 4, 8, BAUBLE_DARK);
  drawVLineFb(cx + 5, headY - 4, 8, BAUBLE_DARK);
  // Crisp curved glossy highlight on upper-left of bauble (with twinkling star glint!)
  setPx(cx - 4, headY - 5, COLOR_WHITE);
  setPx(cx - 5, headY - 4, COLOR_WHITE);
  setPx(cx - 3, headY - 5, 0xFBAE);
  setPx(cx - 5, headY - 3, 0xFBAE);
  if (fmodf(_animTime * 2.5f, 3.0f) < 0.35f) {
    setPx(cx - 4, headY - 6, COLOR_WHITE);
    setPx(cx - 6, headY - 4, COLOR_WHITE);
  }

  if (blinking) {
    drawHLineFb(cx - 3, headY - 1, 2, COLOR_BLACK);
    drawHLineFb(cx + 2, headY - 1, 2, COLOR_BLACK);
  } else {
    fillRectFb(cx - 3, headY - 2, 2, 3, COLOR_BLACK);
    fillRectFb(cx + 2, headY - 2, 2, 3, COLOR_BLACK);
    setPx(cx - 3, headY - 2, COLOR_WHITE);
    setPx(cx + 2, headY - 2, COLOR_WHITE);
  }
  setPx(cx - 2, headY + 2, COLOR_BLACK);
  drawHLineFb(cx - 1, headY + 3, 3, COLOR_BLACK);
  setPx(cx + 2, headY + 2, COLOR_BLACK);
}

// -----------------------------------------------------------------------------
// Hourly "Dandy's Shop" Intermission Party!
// -----------------------------------------------------------------------------
void DandysWorldClockface::drawShopPartyScene()
{
  bool blinking = (_blinkDuration > 0.0f);
  // Dandy behind his fully lit rainbow Shop Counter in the center!
  drawDandy(STAGE_CENTER_X, STAGE_GROUND_Y, blinking, 0.5f, 2);
  drawShopCounter(STAGE_CENTER_X, STAGE_GROUND_Y, true);

  // 3 cheering mini buddies visiting together around the shop counter!
  drawMiniBuddy(TOON_PEBBLE, 11, STAGE_GROUND_Y, true);
  drawMiniBuddy(TOON_SPROUT, 48, STAGE_GROUND_Y, true);
  drawMiniBuddy(TOON_ASTRO,  55, STAGE_GROUND_Y - 2, true);

  // Alternating celebratory emote bubbles
  int beat = static_cast<int>(_animTime * 2.0f) % 3;
  if (beat == 0)      drawEmoteBubble(11, 22, EMOTE_HEART, 0xF800);
  else if (beat == 1) drawEmoteBubble(48, 22, EMOTE_STAR,  0xFFE0);
  else                drawEmoteBubble(32, 11, EMOTE_NOTE,  0x5FE0);

  // Raining golden VHS Tapes!
  for (int i = 0; i < 3; ++i) {
    float drop = fmodf(_animTime * 0.55f + i * 0.33f, 1.0f);
    int16_t tx = 14 + i * 18;
    int16_t ty = CAB_TOP + 4 + static_cast<int16_t>(drop * 34.0f);
    drawTapeItem(tx, ty);
  }
}

// -----------------------------------------------------------------------------
// October 29 Birthday Mode — 9 Unique Birthday Animations + Party Hats!
// -----------------------------------------------------------------------------
void DandysWorldClockface::drawBirthdayScene()
{
  bool blinking = (_blinkDuration > 0.0f);
  float act = _interactProgress;
  float cyc = fmodf(_animTime * 0.45f, 1.0f); // Continuous lively birthday cycle!
  int16_t cx = 25;
  int16_t gy = STAGE_GROUND_Y;

  switch (_currentToon) {
    case TOON_DANDY: {
      // 1. Dandy: Rainbow Shop Counter topped with a flickering Birthday Cake!
      drawDandy(cx, gy, blinking, 0.5f, 2);
      drawPartyHat(cx, gy - 30, 0xF800, 0xFFE0);
      drawShopCounter(cx, gy, true);
      drawBirthdayCake(45, gy, false);
      drawBalloon(52, 22 + static_cast<int16_t>(sinf(_animTime * 3.0f) * 2.0f), 0x07FF);
      break;
    }

    case TOON_ASTRO: {
      // 2. Astro: Levitates casting a glowing Birthday Wish Shooting Star!
      int16_t ay = gy - 2 - static_cast<int16_t>(roundf(sinf(_animTime * 2.5f)));
      drawAstro(cx, ay, blinking, 0.5f, 0);
      drawPartyHat(cx - 2, ay - 28, 0x87FF, 0xFFE0);
      // Shooting birthday wish star arcing across the cab!
      int16_t sx = 12 + static_cast<int16_t>(cyc * 42.0f);
      int16_t sy = 26 - static_cast<int16_t>(sinf(cyc * PI_F) * 10.0f);
      drawLineFb(sx - 6, sy + 2, sx, sy, 0x87FF);
      fillCircleFb(sx, sy, 2, 0xFFE0);
      setPx(sx, sy, COLOR_WHITE);
      drawBirthdayCake(47, gy, false);
      break;
    }

    case TOON_PEBBLE: {
      // 3. Pebble: Chases & boops a bouncing floating Birthday Balloon!
      int16_t px = 22 + static_cast<int16_t>(sinf(_animTime * 3.2f) * 9.0f);
      drawPebble(px, gy, blinking, 0.0f, 0);
      drawPartyHat(px, gy - 17, 0x07FF, 0xFFE0);
      int16_t bx = 42 + static_cast<int16_t>(cosf(_animTime * 3.2f) * 4.0f);
      int16_t by = 24 + static_cast<int16_t>(sinf(_animTime * 4.5f) * 4.0f);
      drawBalloon(bx, by, 0xF800);
      drawBalloon(bx + 7, by + 3, 0xFFE0);
      break;
    }

    case TOON_SHELLY: {
      // 4. Shelly: Pops a Birthday Party Popper with golden streamers & cake-topped machine!
      drawShelly(cx, gy, blinking, 0.75f, 1);
      drawPartyHat(cx, gy - 29, 0xFC60, 0xFFE0);
      // Party popper cone in hand + streamer burst!
      drawLineFb(cx + 8, gy - 16, cx + 12, gy - 20, 0xFFE0);
      int16_t r = 4 + static_cast<int16_t>(cyc * 14.0f);
      drawCircleFb(cx + 15, gy - 23, r, 0xFFE0);
      drawCircleFb(cx + 15, gy - 23, r - 2, 0xF81F);
      drawIchorMachine(47, gy, 1.0f, true, _animTime * 8.0f);
      break;
    }

    case TOON_SPROUT: {
      // 5. Sprout: Presents a GIANT frosted Strawberry Birthday Cake with lit candles!
      drawSprout(cx, gy, blinking, 0.6f, 1);
      drawPartyHat(cx, gy - 30, 0x57F2, 0xFBAE);
      drawBirthdayCake(45, gy, true);
      drawEmoteBubble(45, 22, EMOTE_HEART, 0xF810);
      break;
    }

    case TOON_VEE: {
      // 6. Vee: Flashes glowing Birthday Cake / Star lights on TV + sweeping rainbow spotlights!
      int16_t beamX = 12 + static_cast<int16_t>((0.5f + 0.5f * sinf(_animTime * 5.0f)) * 40.0f);
      drawLineFb(STAGE_CENTER_X, CAB_TOP + 1, beamX, FLOOR_LINE_Y, 0xF81F);
      drawLineFb(STAGE_CENTER_X, CAB_TOP + 1, 64 - beamX, FLOOR_LINE_Y, 0x07FF);
      drawVee(32, gy, blinking, 0.5f, 0);
      drawPartyHat(32, gy - 31, 0x5FE0, 0xFFE0);
      drawBalloon(13, 25 + static_cast<int16_t>(sinf(_animTime * 3.0f) * 2.0f), 0x5FE0);
      drawBalloon(51, 27 + static_cast<int16_t>(cosf(_animTime * 3.0f) * 2.0f), 0xFFE0);
      break;
    }

    case TOON_GOURDY: {
      // 7. Gourdy: Pops out of a giant Birthday Present shouting "SURPRISE!"
      bool hidden = (cyc < 0.35f);
      if (hidden) {
        drawGiftBox(32, gy, false);
        drawEmoteBubble(32, 24, EMOTE_EXCL, 0xFFE0);
      } else {
        drawGourdy(32, gy, blinking, 0.6f, 0);
        drawPartyHat(32, gy - 30, 0xD35F, 0xFFE0);
        drawGiftBox(32, gy, true);
        drawBalloon(14, 24, 0xFA40);
        drawBalloon(50, 24, 0xD35F);
      }
      break;
    }

    case TOON_BASSIE: {
      // 8. Bassie: Tips her basket to release floating Birthday Balloons!
      drawBassie(cx, gy, blinking, (cyc < 0.4f) ? 0.35f : 0.7f, 0);
      drawPartyHat(cx, gy - 29, 0xFC53, 0xFFE0);
      int16_t rise = static_cast<int16_t>(cyc * 22.0f);
      drawBalloon(42, 42 - rise, 0xFC53);
      drawBalloon(49, 46 - rise, 0xFFE0);
      drawBalloon(36, 44 - (rise / 2), 0x87FF);
      break;
    }

    case TOON_BOBETTE:
    default: {
      // 9. Bobette: Presents a giant Birthday Gift Box popping open with a balloon bouquet!
      drawBobette(cx, gy, blinking, (cyc < 0.35f) ? 0.2f : 0.65f, 0);
      drawPartyHat(cx, gy - 31, 0xF884, 0xFFFF);
      drawGiftBox(45, gy, cyc >= 0.35f);
      if (cyc >= 0.35f) {
        drawBalloon(45, 25 - static_cast<int16_t>((cyc - 0.35f) * 8.0f), 0xF884);
        drawBalloon(51, 28 - static_cast<int16_t>((cyc - 0.35f) * 6.0f), 0x5FE0);
      }
      break;
    }
  }
  (void)act;
}

// -----------------------------------------------------------------------------
// Sliding Elevator Doors + Gardenview Frame & Floor/Name Header
// -----------------------------------------------------------------------------
void DandysWorldClockface::drawElevatorDoors()
{
  if (_doorOpen >= 0.995f) return;

  const int16_t halfCab = CAB_WIDTH / 2;
  int16_t visibleW = static_cast<int16_t>(roundf((1.0f - _doorOpen) * halfCab));
  if (visibleW <= 0) return;

  // Subtle upward shimmer sweeping across closed doors while traveling between floors!
  int16_t shimmerY = (_phase == PHASE_TRAVEL)
                     ? (CAB_BOTTOM - static_cast<int16_t>(fmodf(_animTime * 48.0f, static_cast<float>(CAB_HEIGHT))))
                     : -10;

  int16_t leftEdge = CAB_LEFT + visibleW - 1;
  for (int16_t x = CAB_LEFT; x <= leftEdge; ++x) {
    int16_t distFromSeam = leftEdge - x;
    uint16_t col = COLOR_DOOR_MID;
    if (distFromSeam == 0)      col = COLOR_BRASS_HI;
    else if (distFromSeam == 1) col = COLOR_BLACK;
    else if (distFromSeam == 5 || distFromSeam == 6) col = COLOR_DOOR_LIGHT;
    else if (distFromSeam == 7) col = COLOR_DOOR_SHINE;
    else if (distFromSeam > 18) col = COLOR_DOOR_DARK;
    drawVLineFb(x, CAB_TOP, CAB_HEIGHT, col);
    if (shimmerY >= CAB_TOP && shimmerY <= CAB_BOTTOM && distFromSeam > 1) {
      setPxAlpha(x, shimmerY, COLOR_BRASS_HI, 110);
    }
  }

  int16_t rightEdge = CAB_RIGHT - visibleW + 1;
  for (int16_t x = rightEdge; x <= CAB_RIGHT; ++x) {
    int16_t distFromSeam = x - rightEdge;
    uint16_t col = COLOR_DOOR_MID;
    if (distFromSeam == 0)      col = COLOR_BRASS_HI;
    else if (distFromSeam == 1) col = COLOR_BLACK;
    else if (distFromSeam == 5 || distFromSeam == 6) col = COLOR_DOOR_LIGHT;
    else if (distFromSeam == 7) col = COLOR_DOOR_SHINE;
    else if (distFromSeam > 18) col = COLOR_DOOR_DARK;
    drawVLineFb(x, CAB_TOP, CAB_HEIGHT, col);
    if (shimmerY >= CAB_TOP && shimmerY <= CAB_BOTTOM && distFromSeam > 1) {
      setPxAlpha(x, shimmerY, COLOR_BRASS_HI, 110);
    }
  }

  if (visibleW >= 8) {
    int16_t cy = CAB_TOP + CAB_HEIGHT / 2 - 2;
    drawLineFb(leftEdge - 4, cy, leftEdge, cy - 4, COLOR_BRASS_HI);
    drawLineFb(leftEdge - 4, cy, leftEdge, cy + 4, COLOR_BRASS_HI);
    drawLineFb(rightEdge + 4, cy, rightEdge, cy - 4, COLOR_BRASS_HI);
    drawLineFb(rightEdge + 4, cy, rightEdge, cy + 4, COLOR_BRASS_HI);
  }
}

void DandysWorldClockface::drawElevatorFrameAndHeader()
{
  const ToonTheme &theme = TOON_THEMES[_currentToon];

  // Top brass header casing (y = 0..9)
  fillRectFb(0, 0, MATRIX_SIZE, HEADER_H, COLOR_BRASS_DARK);
  drawHLineFb(1, 0, MATRIX_SIZE - 2, COLOR_BRASS_MID);
  drawHLineFb(1, HEADER_H - 1, MATRIX_SIZE - 2, COLOR_BRASS_HI);

  // Pure black header readout panel for razor-sharp contrast
  fillRectFb(5, 1, 54, 8, COLOR_HEADER_BG);

  // Side brass elevator pillars
  fillRectFb(0, CAB_TOP, 5, CAB_HEIGHT, COLOR_BRASS_DARK);
  drawVLineFb(1, CAB_TOP, CAB_HEIGHT, COLOR_BRASS_MID);
  drawVLineFb(4, CAB_TOP, CAB_HEIGHT, COLOR_BRASS_HI);

  fillRectFb(59, CAB_TOP, 5, CAB_HEIGHT, COLOR_BRASS_DARK);
  drawVLineFb(59, CAB_TOP, CAB_HEIGHT, COLOR_BRASS_HI);
  drawVLineFb(62, CAB_TOP, CAB_HEIGHT, COLOR_BRASS_MID);

  // Arrival theme-color ripple running down the inner brass pillars (clamped to cab!)
  if (_doorRippleTimer > 0.0f) {
    int16_t ry = CAB_TOP + static_cast<int16_t>((1.0f - _doorRippleTimer) * CAB_HEIGHT);
    for (int16_t dy = -3; dy <= 3; ++dy) {
      int16_t py = ry + dy;
      if (py >= CAB_TOP && py <= CAB_BOTTOM) {
        setPx(4,  py, theme.nameColor);
        setPx(59, py, theme.nameColor);
      }
    }
  }

  // 9 tiny floor-progress LEDs tucked cleanly inside the bottom of the black header (y = 8)
  for (uint8_t i = 0; i < TOON_COUNT; ++i) {
    int16_t lx = 11 + i * 5;
    bool lit = (i < _floorNumber) || _shopPartyActive;
    uint16_t ledCol = lit ? (_isBirthday ? 0xF81F : (i + 1 == _floorNumber ? theme.nameColor : 0x07FF))
                          : 0x2104; // Subtle unlit LED dot on black panel
    drawHLineFb(lx, HEADER_H - 2, 2, ledCol);
  }

  // Elevator call button panel on right pillar
  fillRectFb(60, 27, 3, 10, COLOR_HEADER_BG);
  bool moving = (_phase == PHASE_TRAVEL || _phase == PHASE_CLOSING);
  setPx(61, 29, moving ? COLOR_BTN_UP : COLOR_BULB_WARM);
  setPx(61, 34, COLOR_BTN_IDLE);

  // Indicator bulbs flanking the header display
  uint16_t bulbCol = COLOR_BULB_WARM;
  if (_dingFlash > 0.1f) {
    bulbCol = blend565(COLOR_BULB_WARM, COLOR_BULB_DING, static_cast<uint8_t>(_dingFlash * 255.0f));
  } else if (_blackoutActive) {
    bulbCol = 0xFC00; // Cozy amber blackout indicator
  } else if (moving) {
    bulbCol = (fmodf(_animTime * 6.0f, 1.0f) < 0.5f) ? COLOR_BTN_UP : COLOR_BULB_OFF;
  }
  fillRectFb(7, 4, 2, 2, bulbCol);
  fillRectFb(55, 4, 2, 2, bulbCol);

  if (_phase == PHASE_TRAVEL) {
    uint8_t shownFloor = (_phaseTimer > TRAVEL_SECS * 0.5f)
                         ? static_cast<uint8_t>(_nextToon + 1)
                         : _floorNumber;
    // Animated scrolling upward chevrons flanking FLOOR X!
    int16_t chevY = 5 - (static_cast<int16_t>(_animTime * 8.0f) % 3);
    setPx(11, chevY,     COLOR_BTN_UP);
    setPx(10, chevY + 1, COLOR_BTN_UP);
    setPx(12, chevY + 1, COLOR_BTN_UP);
    setPx(52, chevY,     COLOR_BTN_UP);
    setPx(51, chevY + 1, COLOR_BTN_UP);
    setPx(53, chevY + 1, COLOR_BTN_UP);

    char buf[12];
    if (_shopPartyPending) {
      snprintf(buf, sizeof(buf), "SHOP!");
      drawTinyTextCentered(32, 2, buf, 0xFFE0);
    } else {
      snprintf(buf, sizeof(buf), "FLOOR %u", static_cast<unsigned>(shownFloor));
      drawTinyTextCentered(32, 2, buf, COLOR_BULB_WARM);
    }
  } else if (_shopPartyActive) {
    drawTinyTextCentered(32, 2, "SHOP!", 0xFFE0);
  } else if (_isBirthday && fmodf(_animTime, 4.0f) > 2.2f) {
    drawTinyTextCentered(32, 2, "B-DAY!", 0xFBAE);
  } else {
    drawTinyTextCentered(32, 2, theme.name, theme.nameColor);
  }

  // Bottom threshold strip & pure black clock bar backing
  drawHLineFb(0, 54, MATRIX_SIZE, COLOR_BRASS_DARK);
  fillRectFb(0, 55, MATRIX_SIZE, MATRIX_SIZE - 55, COLOR_BLACK);
}

void DandysWorldClockface::renderFrame(const TimeSnapshot &snap)
{
  if (!_fb) return;

  drawCabBackdrop();
  drawParticles(true);
  if (_shopPartyActive) {
    drawShopPartyScene();
  } else if (_isBirthday) {
    drawBirthdayScene();
  } else {
    drawSceneAndInteraction();
  }
  drawParticles(false);
  drawElevatorDoors();
  drawElevatorFrameAndHeader();

  drawFbCompactTimePill(_fb, MATRIX_SIZE, MATRIX_SIZE,
                        snap.hour, snap.minute, snap.isAM,
                        TIME_PILL_TOP_Y, COLOR_TIME_BG, COLOR_TIME_FG);
  drawFbShortDatePill(_fb, MATRIX_SIZE, MATRIX_SIZE,
                      snap.month, snap.day, DATE_RIGHT_EDGE_X,
                      TIME_PILL_TOP_Y, COLOR_TIME_BG, COLOR_TIME_FG);

  flushFbDiff(_display, _fb, _prevFb, MATRIX_SIZE, MATRIX_SIZE, _forceFullFlush);
  _forceFullFlush = false;
}

void DandysWorldClockface::update()
{
  if (!_display || !_dateTime) return;

  unsigned long now = millis();
  if (_hasLastFrame && (now - _lastFrameMillis) < FRAME_INTERVAL_MS) {
    return;
  }

  float dt = 0.033f;
  if (_hasLastFrame) {
    unsigned long elapsed = now - _lastFrameMillis;
    if (elapsed > 200UL) elapsed = 200UL;
    dt = static_cast<float>(elapsed) * 0.001f;
  }
  _lastFrameMillis = now;
  _hasLastFrame = true;

  TimeSnapshot snap = _dateTime->snapshot();
  updateAnimation(dt, snap);
  renderFrame(snap);
}
