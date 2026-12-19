#include "Magic8BallClockface.h"
#include "ClockfaceCommon.h"
#include "../core/WifiConfig.h"
#include <math.h>
#include <new>
#include <string.h>

namespace {
const float PI_F = 3.14159265f;

// Ball & layout geometry (64x64 matrix — large 53x53 billiard ball above bottom clock bar)
const int16_t BALL_CENTER_X     = 32;
const int16_t BALL_CENTER_Y     = 28;
const int16_t BALL_RADIUS       = 26;
const int16_t WINDOW_RADIUS     = 18;

// Bottom clock bar (matches animated clockfaces)
const int16_t TIME_PILL_TOP_Y   = 55;
const int16_t DATE_RIGHT_EDGE_X = 61;
const uint16_t COLOR_BLACK      = 0x0000;
const uint16_t COLOR_WHITE      = 0xFFFF;
const uint16_t COLOR_TIME_BG    = 0x0000;
const uint16_t COLOR_TIME_FG    = 0xFFFF;

// Mystical Magic 8 Ball palette
const uint16_t COLOR_BG_TOP     = 0x0803; // Deep midnight violet-navy
const uint16_t COLOR_BG_BOT     = 0x0002;
const uint16_t COLOR_LIQUID_DK  = 0x0045; // Murky deep indigo liquid
const uint16_t COLOR_LIQUID_MID = 0x00C9;
const uint16_t COLOR_DIE_BLUE   = 0x1238; // Classic Magic 8 Ball royal blue die
const uint16_t COLOR_DIE_EDGE   = 0x3C7F; // Bright glowing blue triangle rim
const uint16_t COLOR_BUBBLE     = 0x87FF; // Pale aqua liquid bubble
const uint16_t COLOR_PROMPT     = 0x9E7F; // Crisp pale aqua-silver prompt

// Animation timing
const float SHAKE_SECS          = 1.10f;
const float RISE_SECS           = 0.85f;
const float ROLL_SECS           = 1.80f;
const float PROMPT_DELAY_SECS   = 5.0f;
const float SCROLL_SPEED_PX     = 15.0f;

// Full 3x5 uppercase ASCII font (A-Z, 0-9, punctuation)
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
    case 'J': { static const uint8_t g[5] = { 0x1, 0x1, 0x1, 0x5, 0x2 }; return g[row]; }
    case 'K': { static const uint8_t g[5] = { 0x5, 0x5, 0x6, 0x5, 0x5 }; return g[row]; }
    case 'L': { static const uint8_t g[5] = { 0x4, 0x4, 0x4, 0x4, 0x7 }; return g[row]; }
    case 'M': { static const uint8_t g[5] = { 0x11, 0x1B, 0x15, 0x11, 0x11 }; return g[row]; } // 5x5 crisp M
    case 'N': { static const uint8_t g[5] = { 0x6, 0x5, 0x5, 0x5, 0x5 }; return g[row]; }
    case 'O': { static const uint8_t g[5] = { 0x2, 0x5, 0x5, 0x5, 0x2 }; return g[row]; }
    case 'P': { static const uint8_t g[5] = { 0x6, 0x5, 0x6, 0x4, 0x4 }; return g[row]; }
    case 'Q': { static const uint8_t g[5] = { 0x2, 0x5, 0x5, 0x6, 0x3 }; return g[row]; }
    case 'R': { static const uint8_t g[5] = { 0x6, 0x5, 0x6, 0x5, 0x5 }; return g[row]; }
    case 'S': { static const uint8_t g[5] = { 0x3, 0x4, 0x2, 0x1, 0x6 }; return g[row]; }
    case 'T': { static const uint8_t g[5] = { 0x7, 0x2, 0x2, 0x2, 0x2 }; return g[row]; }
    case 'U': { static const uint8_t g[5] = { 0x5, 0x5, 0x5, 0x5, 0x7 }; return g[row]; }
    case 'V': { static const uint8_t g[5] = { 0x5, 0x5, 0x5, 0x5, 0x2 }; return g[row]; }
    case 'W': { static const uint8_t g[5] = { 0x11, 0x11, 0x15, 0x15, 0x0A }; return g[row]; } // 5x5 crisp W
    case 'X': { static const uint8_t g[5] = { 0x5, 0x5, 0x2, 0x5, 0x5 }; return g[row]; }
    case 'Y': { static const uint8_t g[5] = { 0x5, 0x5, 0x2, 0x2, 0x2 }; return g[row]; }
    case 'Z': { static const uint8_t g[5] = { 0x7, 0x1, 0x2, 0x4, 0x7 }; return g[row]; }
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
    case '?': { static const uint8_t g[5] = { 0x6, 0x1, 0x2, 0x0, 0x2 }; return g[row]; }
    case '.': { static const uint8_t g[5] = { 0x0, 0x0, 0x0, 0x0, 0x2 }; return g[row]; }
    case ',': { static const uint8_t g[5] = { 0x0, 0x0, 0x0, 0x2, 0x4 }; return g[row]; }
    case '\'':{ static const uint8_t g[5] = { 0x2, 0x2, 0x0, 0x0, 0x0 }; return g[row]; }
    case '-': { static const uint8_t g[5] = { 0x0, 0x0, 0x7, 0x0, 0x0 }; return g[row]; }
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

float smootherStep(float t)
{
  if (t <= 0.0f) return 0.0f;
  if (t >= 1.0f) return 1.0f;
  return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}
} // namespace

Magic8BallClockface::Magic8BallClockface(Adafruit_GFX *display)
  : _display(display)
{
}

Magic8BallClockface::~Magic8BallClockface()
{
  delete[] _fb;
  _fb = nullptr;
  delete[] _prevFb;
  _prevFb = nullptr;
}

void Magic8BallClockface::setup(CWDateTime *dateTime)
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

  WifiConfig::loadMagic8Answers(_answers);
  _answerHoldSecs = static_cast<float>(WifiConfig::loadMagic8HoldSeconds());
  _lastAnswerIndex = -1;
  _currentAnswer = "";
  _lineCount = 0;
  _needsScroll = false;

  _lastFrameMillis = 0;
  _hasLastFrame = false;
  _forceFullFlush = true;
  _animTime = 0.0f;
  _state = STATE_READY;
  _stateTimer = 0.0f;
  _promptDelayTimer = 0.0f;
  _promptFade = 1.0f;
  _scrollOffset = 0.0f;

  for (uint8_t i = 0; i < BUBBLE_COUNT; ++i) {
    _bubbles[i].active = false;
  }

  if (_display) {
    _display->fillRect(0, 0, MATRIX_SIZE, MATRIX_SIZE, COLOR_BLACK);
  }
  update();
}

void Magic8BallClockface::teardown()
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

void Magic8BallClockface::onButtonPress()
{
  // Press in the dial to vigorously shake the Magic 8 Ball!
  pickNextAnswer();
  layoutAnswerText();
  _state = STATE_SHAKING;
  _stateTimer = 0.0f;
  _scrollOffset = 0.0f;
  spawnShakeBubbles();
}

void Magic8BallClockface::setPx(int16_t x, int16_t y, uint16_t color)
{
  if (!_fb || x < 0 || x >= MATRIX_SIZE || y < 0 || y >= MATRIX_SIZE) return;
  _fb[y * MATRIX_SIZE + x] = color;
}

void Magic8BallClockface::setPxAlpha(int16_t x, int16_t y, uint16_t color, uint8_t alpha)
{
  if (!_fb || x < 0 || x >= MATRIX_SIZE || y < 0 || y >= MATRIX_SIZE) return;
  uint16_t &dst = _fb[y * MATRIX_SIZE + x];
  dst = blend565(dst, color, alpha);
}

void Magic8BallClockface::fillRectFb(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color)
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

void Magic8BallClockface::drawLineFb(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color)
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

int16_t Magic8BallClockface::measureTinyText(const char *text) const
{
  if (!text || !*text) return 0;
  int16_t totalW = 0;
  for (const char *p = text; *p; ++p) {
    char c = *p;
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    if (c == ' ') totalW += 3;
    else if (c == 'M' || c == 'W') totalW += 6; // 5 px glyph + 1 px gap
    else totalW += 4;                           // 3 px glyph + 1 px gap
  }
  return (totalW > 0) ? (totalW - 1) : 0;
}

void Magic8BallClockface::drawTinyText(int16_t x, int16_t y, const char *text, uint16_t color,
                                       int16_t clipMinX, int16_t clipMaxX)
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
    uint8_t glyphW = (c == 'M' || c == 'W') ? 5 : 3;
    uint8_t topBit = static_cast<uint8_t>(1U << (glyphW - 1));
    for (uint8_t row = 0; row < 5; ++row) {
      uint8_t bits = tinyGlyphRow(c, row);
      for (uint8_t col = 0; col < glyphW; ++col) {
        if (bits & (topBit >> col)) {
          int16_t px = cursor + col;
          if (px >= clipMinX && px <= clipMaxX) {
            setPx(px, y + row, color);
          }
        }
      }
    }
    cursor += glyphW + 1;
  }
}

void Magic8BallClockface::drawTinyTextCentered(int16_t centerX, int16_t y, const char *text, uint16_t color)
{
  int16_t w = measureTinyText(text);
  drawTinyText(centerX - w / 2, y, text, color);
}

void Magic8BallClockface::pickNextAnswer()
{
  if (_answers.empty()) {
    WifiConfig::loadDefaultMagic8Answers(_answers);
  }
  if (_answers.empty()) {
    _currentAnswer = "YES";
    return;
  }
  int count = static_cast<int>(_answers.size());
  int idx = random(0, count);
  if (count > 1 && idx == _lastAnswerIndex) {
    idx = (idx + 1 + random(0, count - 1)) % count;
  }
  _lastAnswerIndex = idx;
  _currentAnswer = _answers[idx];
  _currentAnswer.toUpperCase();
}

void Magic8BallClockface::layoutAnswerText()
{
  // Try wrapping into up to 3 lines that fit crisply inside the 37px circular window (<= 30 px wide).
  // If any word is too long or it exceeds 3 lines, fall back to smooth horizontal scroll!
  _lineCount = 0;
  _needsScroll = false;
  for (int i = 0; i < 3; ++i) _lines[i] = "";

  const int16_t maxLineW = 30;
  int pos = 0;
  int len = _currentAnswer.length();

  while (pos < len) {
    while (pos < len && _currentAnswer[pos] == ' ') ++pos;
    if (pos >= len) break;
    int end = pos;
    while (end < len && _currentAnswer[end] != ' ') ++end;
    String word = _currentAnswer.substring(pos, end);
    pos = end;

    if (measureTinyText(word.c_str()) > maxLineW) {
      _needsScroll = true;
      return;
    }

    if (_lineCount == 0) {
      _lines[0] = word;
      _lineCount = 1;
    } else {
      String candidate = _lines[_lineCount - 1] + " " + word;
      if (measureTinyText(candidate.c_str()) <= maxLineW) {
        _lines[_lineCount - 1] = candidate;
      } else if (_lineCount < 3) {
        _lines[_lineCount] = word;
        ++_lineCount;
      } else {
        _needsScroll = true;
        return;
      }
    }
  }

  if (_lineCount == 0) {
    _lines[0] = "YES";
    _lineCount = 1;
  }
}

void Magic8BallClockface::spawnShakeBubbles()
{
  for (uint8_t i = 0; i < BUBBLE_COUNT; ++i) {
    Bubble &b = _bubbles[i];
    b.active = true;
    float a = randFloat(0.0f, 2.0f * PI_F);
    float r = randFloat(1.0f, WINDOW_RADIUS - 3.0f);
    b.x = cosf(a) * r;
    b.y = sinf(a) * r;
    b.vx = randFloat(-10.0f, 10.0f);
    b.vy = randFloat(-12.0f, -4.0f);
    b.life = 0.0f;
    b.maxLife = randFloat(0.7f, 1.5f);
  }
}

void Magic8BallClockface::updateBubbles(float dt)
{
  for (uint8_t i = 0; i < BUBBLE_COUNT; ++i) {
    Bubble &b = _bubbles[i];
    if (!b.active) continue;
    b.life += dt;
    if (b.life >= b.maxLife) {
      if (_state == STATE_SHAKING) {
        // Respawn swirling bubbles while shaking
        b.life = 0.0f;
        float a = randFloat(0.0f, 2.0f * PI_F);
        float r = randFloat(2.0f, WINDOW_RADIUS - 3.0f);
        b.x = cosf(a) * r;
        b.y = sinf(a) * r;
        b.vx = randFloat(-10.0f, 10.0f);
        b.vy = randFloat(-10.0f, -3.0f);
      } else {
        b.active = false;
      }
      continue;
    }
    b.x += b.vx * dt;
    b.y += b.vy * dt;
    float d2 = b.x * b.x + b.y * b.y;
    float maxR = static_cast<float>(WINDOW_RADIUS - 2);
    if (d2 > maxR * maxR) {
      b.vx = -b.vx * 0.5f;
      b.vy = -b.vy * 0.5f;
    }
  }
}

void Magic8BallClockface::updateAnimation(float dt)
{
  _animTime += dt;
  if (_animTime >= 3600.0f) {
    _animTime -= 3600.0f;
  }

  switch (_state) {
    case STATE_READY:
      if (_promptDelayTimer > 0.0f) {
        _promptDelayTimer -= dt;
        if (_promptDelayTimer < 0.0f) _promptDelayTimer = 0.0f;
        _promptFade = 0.0f;
      } else if (_promptFade < 1.0f) {
        _promptFade += dt * 2.0f;
        if (_promptFade > 1.0f) _promptFade = 1.0f;
      }
      break;

    case STATE_SHAKING:
      _stateTimer += dt;
      if (_stateTimer >= SHAKE_SECS) {
        _state = STATE_RISING;
        _stateTimer = 0.0f;
      }
      break;

    case STATE_RISING:
      _stateTimer += dt;
      if (_stateTimer >= RISE_SECS) {
        _state = STATE_ANSWER;
        _stateTimer = 0.0f;
        _scrollOffset = 0.0f;
        for (uint8_t i = 0; i < BUBBLE_COUNT; ++i) {
          _bubbles[i].active = false;
        }
      }
      break;

    case STATE_ANSWER:
      _stateTimer += dt;
      if (_needsScroll) {
        int16_t textW = measureTinyText(_currentAnswer.c_str());
        float totalSpan = static_cast<float>(textW + 44);
        _scrollOffset += SCROLL_SPEED_PX * dt;
        if (_scrollOffset >= totalSpan) {
          _scrollOffset -= totalSpan;
        }
      }
      if (_stateTimer >= _answerHoldSecs) {
        _state = STATE_ROLLING;
        _stateTimer = 0.0f;
        // Pick a random roll direction (8-way: N, NE, E, SE, S, SW, W, NW)
        float angle = static_cast<float>(random(0, 8)) * (PI_F * 0.25f);
        _rollDirX = cosf(angle);
        _rollDirY = sinf(angle);
      }
      break;

    case STATE_ROLLING:
      _stateTimer += dt;
      if (_stateTimer >= ROLL_SECS) {
        _state = STATE_READY;
        _stateTimer = 0.0f;
        _promptDelayTimer = PROMPT_DELAY_SECS;
        _promptFade = 0.0f;
      }
      break;
  }

  updateBubbles(dt);
}

void Magic8BallClockface::drawBackdrop()
{
  // Deep mystical indigo backdrop (y = 0..54) + pure black bottom clock bar
  for (int16_t y = 0; y < TIME_PILL_TOP_Y; ++y) {
    uint8_t frac = static_cast<uint8_t>((y * 255) / TIME_PILL_TOP_Y);
    uint16_t col = blend565(COLOR_BG_TOP, COLOR_BG_BOT, frac);
    uint16_t *row = _fb + y * MATRIX_SIZE;
    for (int16_t x = 0; x < MATRIX_SIZE; ++x) {
      row[x] = col;
    }
  }
  fillRectFb(0, TIME_PILL_TOP_Y, MATRIX_SIZE, MATRIX_SIZE - TIME_PILL_TOP_Y, COLOR_BLACK);

  // Subtle twinkling mystical stars in the corners
  static const int8_t STARS[4][2] = {
    {3, 5}, {60, 6}, {3, 48}, {60, 49}
  };
  for (uint8_t i = 0; i < 4; ++i) {
    float tw = 0.4f + 0.6f * sinf(_animTime * 2.4f + i * 1.4f);
    setPxAlpha(STARS[i][0], STARS[i][1], 0x87FF, static_cast<uint8_t>(60 + tw * 140));
  }
}

void Magic8BallClockface::drawGlossyBall(int16_t cx, int16_t cy)
{
  // 3D-shaded glossy black billiard ball with upper-left specular highlight & cool rim light
  const int32_t r2 = static_cast<int32_t>(BALL_RADIUS) * BALL_RADIUS;
  for (int16_t dy = -BALL_RADIUS; dy <= BALL_RADIUS; ++dy) {
    int16_t py = cy + dy;
    if (py < 0 || py >= TIME_PILL_TOP_Y) continue; // Never bleed into bottom clock bar
    for (int16_t dx = -BALL_RADIUS; dx <= BALL_RADIUS; ++dx) {
      int32_t d2 = dx * dx + dy * dy;
      if (d2 > r2) continue;

      uint16_t col = 0x0842; // Deep obsidian charcoal
      if (d2 >= (BALL_RADIUS - 1) * (BALL_RADIUS - 1)) {
        col = (dx + dy < 0) ? 0x52AA : 0x2146;
      } else {
        // Soft diffuse highlight toward upper-left (-10, -10)
        int32_t lx = dx + 10;
        int32_t ly = dy + 10;
        int32_t ld2 = lx * lx + ly * ly;
        if (ld2 < 24) {
          col = 0xBDF7; // Crisp glossy specular shine
        } else if (ld2 < 60) {
          col = 0x52AA; // Mid gloss halo
        } else if (ld2 < 160) {
          col = 0x2126; // Soft upper-left sheen
        } else if (ld2 < 320) {
          col = 0x10A4;
        }
      }
      setPx(cx + dx, py, col);
    }
  }
}

void Magic8BallClockface::drawClassicEight(int16_t cx, int16_t cy, float scaleX, float scaleY)
{
  if (scaleX < 0.08f || scaleY < 0.08f) return;
  // Iconic white circle badge + bold black "8" (supports 2D foreshortening when rolling!)
  const float rxOuter = 12.0f * scaleX;
  const float ryOuter = 12.0f * scaleY;
  const float rxInner = 11.0f * scaleX;
  const float ryInner = 11.0f * scaleY;
  const int16_t maxDx = static_cast<int16_t>(ceilf(rxOuter));
  const int16_t maxDy = static_cast<int16_t>(ceilf(ryOuter));
  const int32_t ballR2 = static_cast<int32_t>(BALL_RADIUS - 1) * (BALL_RADIUS - 1);

  for (int16_t dy = -maxDy; dy <= maxDy; ++dy) {
    int16_t py = cy + dy;
    if (py < 0 || py >= TIME_PILL_TOP_Y) continue;
    float nyO = static_cast<float>(dy) / (ryOuter > 0.5f ? ryOuter : 0.5f);
    float nyI = static_cast<float>(dy) / (ryInner > 0.5f ? ryInner : 0.5f);
    for (int16_t dx = -maxDx; dx <= maxDx; ++dx) {
      int16_t px = cx + dx;
      int32_t bd2 = (px - BALL_CENTER_X) * (px - BALL_CENTER_X) +
                    (py - BALL_CENTER_Y) * (py - BALL_CENTER_Y);
      if (bd2 > ballR2) continue;
      float nxO = static_cast<float>(dx) / (rxOuter > 0.5f ? rxOuter : 0.5f);
      if (nxO * nxO + nyO * nyO <= 1.0f) {
        float nxI = static_cast<float>(dx) / (rxInner > 0.5f ? rxInner : 0.5f);
        setPx(px, py, (nxI * nxI + nyI * nyI <= 1.0f) ? COLOR_WHITE : 0xCE79);
      }
    }
  }

  // Bold 9x13 classic billiard "8" scaled by (scaleX, scaleY)
  auto drawBar = [&](int16_t rx, int16_t ry, int16_t w, int16_t h) {
    int16_t x0 = cx + static_cast<int16_t>(roundf(rx * scaleX));
    int16_t x1 = cx + static_cast<int16_t>(roundf((rx + w) * scaleX));
    int16_t y0 = cy + static_cast<int16_t>(roundf(ry * scaleY));
    int16_t y1 = cy + static_cast<int16_t>(roundf((ry + h) * scaleY));
    if (x1 <= x0) x1 = x0 + 1;
    if (y1 <= y0) y1 = y0 + 1;
    fillRectFb(x0, y0, x1 - x0, y1 - y0, COLOR_BLACK);
  };
  drawBar(-3, -6, 7, 2);
  drawBar(-4, -5, 2, 4);
  drawBar( 3, -5, 2, 4);
  drawBar(-3, -1, 7, 2);
  drawBar(-4,  1, 2, 4);
  drawBar( 3,  1, 2, 4);
  drawBar(-3,  5, 7, 2);
}

void Magic8BallClockface::drawLiquidWindow(int16_t cx, int16_t cy, float scaleX, float scaleY)
{
  if (scaleX < 0.08f || scaleY < 0.08f) return;
  // Recessed silver/indigo window ring + deep murky blue liquid (supports 2D rolling foreshortening!)
  const float rxRing = static_cast<float>(WINDOW_RADIUS + 1) * scaleX;
  const float ryRing = static_cast<float>(WINDOW_RADIUS + 1) * scaleY;
  const float rxWin  = static_cast<float>(WINDOW_RADIUS) * scaleX;
  const float ryWin  = static_cast<float>(WINDOW_RADIUS) * scaleY;
  const int16_t maxDx = static_cast<int16_t>(ceilf(rxRing));
  const int16_t maxDy = static_cast<int16_t>(ceilf(ryRing));
  const int32_t ballR2 = static_cast<int32_t>(BALL_RADIUS - 1) * (BALL_RADIUS - 1);

  for (int16_t dy = -maxDy; dy <= maxDy; ++dy) {
    int16_t py = cy + dy;
    if (py < 0 || py >= TIME_PILL_TOP_Y) continue;
    float nyR = static_cast<float>(dy) / (ryRing > 0.5f ? ryRing : 0.5f);
    float nyW = static_cast<float>(dy) / (ryWin  > 0.5f ? ryWin  : 0.5f);
    for (int16_t dx = -maxDx; dx <= maxDx; ++dx) {
      int16_t px = cx + dx;
      int32_t bd2 = (px - BALL_CENTER_X) * (px - BALL_CENTER_X) +
                    (py - BALL_CENTER_Y) * (py - BALL_CENTER_Y);
      if (bd2 > ballR2) continue;
      float nxR = static_cast<float>(dx) / (rxRing > 0.5f ? rxRing : 0.5f);
      if (nxR * nxR + nyR * nyR > 1.0f) continue;

      float nxW = static_cast<float>(dx) / (rxWin > 0.5f ? rxWin : 0.5f);
      float winDist2 = nxW * nxW + nyW * nyW;
      if (winDist2 > 1.0f) {
        setPx(px, py, 0x31A8);
        continue;
      }
      uint16_t col = (winDist2 < 0.38f) ? COLOR_LIQUID_MID : COLOR_LIQUID_DK;
      if (_state == STATE_SHAKING) {
        float sw = sinf(dx * 0.35f + _animTime * 14.0f) * cosf(dy * 0.35f - _animTime * 11.0f);
        if (sw > 0.35f) col = blend565(col, 0x2278, 120);
      }
      setPx(px, py, col);
    }
  }

  // Swirling liquid bubbles (only when upright)
  if (scaleX > 0.85f && scaleY > 0.85f) {
    for (uint8_t i = 0; i < BUBBLE_COUNT; ++i) {
      const Bubble &b = _bubbles[i];
      if (!b.active) continue;
      int16_t bx = cx + static_cast<int16_t>(roundf(b.x));
      int16_t by = cy + static_cast<int16_t>(roundf(b.y));
      float fade = 1.0f - (b.life / b.maxLife);
      setPxAlpha(bx, by, COLOR_BUBBLE, static_cast<uint8_t>(fade * 230.0f));
      setPxAlpha(bx + 1, by, COLOR_WHITE, static_cast<uint8_t>(fade * 140.0f));
    }
  }
}

void Magic8BallClockface::drawTriangleDie(int16_t cx, int16_t cy, int16_t winCx, int16_t winCy, uint8_t alpha)
{
  // Classic downward-pointing royal-blue triangle die sized & strictly clipped inside WINDOW_RADIUS!
  const int16_t topY = cy - 9;
  const int16_t botY = cy + 12;
  const int16_t height = botY - topY;
  const int32_t maxWinR2 = static_cast<int32_t>(WINDOW_RADIUS - 1) * (WINDOW_RADIUS - 1);
  for (int16_t y = topY; y <= botY; ++y) {
    int16_t progress = y - topY;
    int16_t halfW = ((height - progress) * 12) / height;
    int32_t wdy = y - winCy;
    for (int16_t x = cx - halfW; x <= cx + halfW; ++x) {
      int32_t wdx = x - winCx;
      if (wdx * wdx + wdy * wdy > maxWinR2) continue;
      bool isEdge = (y == topY || x == cx - halfW || x == cx + halfW);
      uint16_t col = isEdge ? COLOR_DIE_EDGE : COLOR_DIE_BLUE;
      setPxAlpha(x, y, col, alpha);
    }
  }
}

void Magic8BallClockface::drawAnswerText(int16_t cx, int16_t cy, uint8_t alpha)
{
  if (alpha < 30) return;
  uint16_t textCol = blend565(COLOR_DIE_BLUE, COLOR_WHITE, alpha);

  if (_needsScroll) {
    // Solid dark-blue reading band clipped cleanly inside the circular window (zero shimmer!)
    int16_t bandY = cy - 3;
    for (int16_t y = bandY; y <= bandY + 6; ++y) {
      for (int16_t x = cx - 16; x <= cx + 16; ++x) {
        setPxAlpha(x, y, COLOR_BLACK, alpha);
      }
    }
    int16_t startX = (cx + 16) - static_cast<int16_t>(roundf(_scrollOffset));
    drawTinyText(startX, cy - 2, _currentAnswer.c_str(), textCol, cx - 15, cx + 15);
  } else {
    // 1..3 cleanly centered wrapped lines on a pure black backing clipped inside the window
    const int32_t maxWinR2 = static_cast<int32_t>(WINDOW_RADIUS - 1) * (WINDOW_RADIUS - 1);
    int16_t totalH = _lineCount * 6 - 1;
    int16_t startY = cy - totalH / 2 - 1;
    for (uint8_t i = 0; i < _lineCount; ++i) {
      int16_t y = startY + i * 6;
      int16_t w = measureTinyText(_lines[i].c_str());
      int16_t x0 = cx - w / 2;
      for (int16_t py = y - 1; py <= y + 5; ++py) {
        int32_t wdy = py - BALL_CENTER_Y;
        for (int16_t px = x0 - 1; px <= x0 + w; ++px) {
          int32_t wdx = px - BALL_CENTER_X;
          if (wdx * wdx + wdy * wdy <= maxWinR2) {
            setPxAlpha(px, py, COLOR_BLACK, alpha);
          }
        }
      }
      drawTinyText(x0, y, _lines[i].c_str(), textCol);
    }
  }
}

void Magic8BallClockface::renderFrame(const TimeSnapshot &snap)
{
  if (!_fb) return;

  drawBackdrop();

  // Steady on STATE_READY (no start wiggle); vigorous shake when pressed!
  int16_t bx = BALL_CENTER_X;
  int16_t by = BALL_CENTER_Y;
  if (_state == STATE_SHAKING) {
    float decay = 1.0f - (_stateTimer / SHAKE_SECS) * 0.55f;
    bx += static_cast<int16_t>(roundf(sinf(_stateTimer * 46.0f) * 4.0f * decay));
    by += static_cast<int16_t>(roundf(cosf(_stateTimer * 35.0f) * 1.5f * decay));
    drawLineFb(bx - BALL_RADIUS - 2, by - 6, bx - BALL_RADIUS - 3, by + 6, 0x52AA);
    drawLineFb(bx + BALL_RADIUS + 2, by - 6, bx + BALL_RADIUS + 3, by + 6, 0x52AA);
  }

  drawGlossyBall(bx, by);

  if (_state == STATE_READY) {
    drawClassicEight(bx, by, 1.0f);
    // "PRESS TO SHAKE" overlays the top of the ball (steady once faded in — zero flicker!)
    if (_promptFade > 0.02f) {
      uint8_t bgAlpha = static_cast<uint8_t>(_promptFade * 210.0f);
      for (int16_t y = 2; y <= 8; ++y) {
        for (int16_t x = 3; x <= 60; ++x) {
          setPxAlpha(x, y, COLOR_BLACK, bgAlpha);
        }
      }
      uint8_t promptAlpha = static_cast<uint8_t>(_promptFade * 255.0f);
      uint16_t promptCol = blend565(COLOR_BLACK, COLOR_PROMPT, promptAlpha);
      drawTinyTextCentered(32, 3, "PRESS TO SHAKE", promptCol);
    }
  } else if (_state == STATE_ROLLING) {
    // Slow, silky-smooth 3D roll in a random 8-way direction turning back to the classic "8"!
    float t = smootherStep(_stateTimer / ROLL_SECS);
    if (t < 0.5f) {
      float p = t * 2.0f; // 0 -> 1 as window rolls away along (_rollDirX, _rollDirY)
      float angle = p * (PI_F * 0.5f);
      float disp = sinf(angle) * 18.0f;
      int16_t wx = bx + static_cast<int16_t>(roundf(_rollDirX * disp));
      int16_t wy = by + static_cast<int16_t>(roundf(_rollDirY * disp));
      float compress = 1.0f - cosf(angle);
      float scaleX = 1.0f - compress * fabsf(_rollDirX);
      float scaleY = 1.0f - compress * fabsf(_rollDirY);
      drawLiquidWindow(wx, wy, scaleX, scaleY);
      if (cosf(angle) > 0.45f) {
        drawTriangleDie(wx, wy, wx, wy, static_cast<uint8_t>((1.0f - p) * 200.0f));
      }
    } else {
      float p = (t - 0.5f) * 2.0f; // 0 -> 1 as "8" rolls smoothly in from the opposite side
      float angle = (1.0f - p) * (PI_F * 0.5f);
      float disp = sinf(angle) * 18.0f;
      int16_t ex = bx - static_cast<int16_t>(roundf(_rollDirX * disp));
      int16_t ey = by - static_cast<int16_t>(roundf(_rollDirY * disp));
      float compress = 1.0f - cosf(angle);
      float scaleX = 1.0f - compress * fabsf(_rollDirX);
      float scaleY = 1.0f - compress * fabsf(_rollDirY);
      drawClassicEight(ex, ey, scaleX, scaleY);
    }
  } else {
    drawLiquidWindow(bx, by);
    if (_state == STATE_RISING) {
      float t = smoothStep(_stateTimer / RISE_SECS);
      uint8_t alpha = static_cast<uint8_t>(t * 255.0f);
      int16_t driftY = static_cast<int16_t>(roundf((1.0f - t) * 4.0f));
      drawTriangleDie(bx, by + driftY, bx, by, alpha);
      if (t > 0.35f) {
        uint8_t textAlpha = static_cast<uint8_t>(smoothStep((t - 0.35f) / 0.65f) * 255.0f);
        drawAnswerText(bx, by + driftY, textAlpha);
      }
    } else if (_state == STATE_ANSWER) {
      // Hold triangle & answer completely steady so letters never shimmer or flicker
      drawTriangleDie(bx, by, bx, by, 255);
      drawAnswerText(bx, by, 255);
    }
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

void Magic8BallClockface::update()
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
  updateAnimation(dt);
  renderFrame(snap);
}
