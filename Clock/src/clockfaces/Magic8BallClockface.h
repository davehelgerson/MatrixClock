#ifndef Magic8BallClockface_h
#define Magic8BallClockface_h

#include <Adafruit_GFX.h>
#include <vector>
#include "../core/IClockface.h"
#include "../core/CWDateTime.h"
#include "ClockfaceCommon.h"

/**
 * 64x64 Magic 8 Ball Clockface.
 *
 * Displays a classic 3D-shaded glossy black Magic 8 Ball with a "PRESS TO SHAKE"
 * prompt and bottom time/date bar. Pressing in the rotary encoder dial shakes
 * the ball with swirling liquid bubbles and raises a floating royal-blue
 * triangle die revealing one of the 20 classic answers (or custom answers
 * configured in Settings -> Magic 8 Ball). After the configured display time
 * (default 13 s), rolls smoothly back to the "8" from a random direction.
 */
class Magic8BallClockface : public IClockface {
  public:
    explicit Magic8BallClockface(Adafruit_GFX *display);
    ~Magic8BallClockface() override;
    Magic8BallClockface(const Magic8BallClockface &) = delete;
    Magic8BallClockface &operator=(const Magic8BallClockface &) = delete;

    void setup(CWDateTime *dateTime) override;
    void update() override;
    void teardown() override;
    void onButtonPress() override;

  private:
    static const int16_t MATRIX_SIZE             = 64;
    static const unsigned long FRAME_INTERVAL_MS = 33; // ~30 FPS
    static const uint8_t BUBBLE_COUNT            = 10;

    enum BallState : uint8_t {
      STATE_READY   = 0, // Classic white circle + bold "8" waiting for press
      STATE_SHAKING = 1, // Vigorous shake + swirling bubbles
      STATE_RISING  = 2, // Blue triangle die emerging from dark indigo liquid
      STATE_ANSWER  = 3, // Floating triangle displaying answer (default 13 s, configurable)
      STATE_ROLLING = 4  // 3D roll animation turning the ball back to the "8"
    };

    struct Bubble {
      float x;
      float y;
      float vx;
      float vy;
      float life;
      float maxLife;
      bool  active;
    };

    Adafruit_GFX *_display = nullptr;
    CWDateTime   *_dateTime = nullptr;
    uint16_t     *_fb = nullptr;
    uint16_t     *_prevFb = nullptr;

    unsigned long _lastFrameMillis = 0;
    bool          _hasLastFrame = false;
    bool          _forceFullFlush = true;

    float     _animTime = 0.0f;
    BallState _state = STATE_READY;
    float     _stateTimer = 0.0f;
    float     _answerHoldSecs = 13.0f;
    float     _promptDelayTimer = 0.0f; // Waits 5 s after roll-back before showing "PRESS TO SHAKE"
    float     _promptFade = 1.0f;
    float     _rollDirX = 0.0f;         // Unit vector for randomized 8-way roll direction
    float     _rollDirY = -1.0f;
    float     _scrollOffset = 0.0f;

    std::vector<String> _answers;
    int    _lastAnswerIndex = -1;
    String _currentAnswer;
    // Wrapped lines when answer fits statically inside the window (up to 3 lines)
    String _lines[3];
    uint8_t _lineCount = 0;
    bool   _needsScroll = false;

    Bubble _bubbles[BUBBLE_COUNT];

    void setPx(int16_t x, int16_t y, uint16_t color);
    void setPxAlpha(int16_t x, int16_t y, uint16_t color, uint8_t alpha);
    void fillRectFb(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
    void drawLineFb(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color);
    void drawTinyText(int16_t x, int16_t y, const char *text, uint16_t color,
                      int16_t clipMinX = 0, int16_t clipMaxX = MATRIX_SIZE - 1);
    int16_t measureTinyText(const char *text) const;
    void drawTinyTextCentered(int16_t centerX, int16_t y, const char *text, uint16_t color);

    void pickNextAnswer();
    void layoutAnswerText();
    void spawnShakeBubbles();
    void updateBubbles(float dt);
    void updateAnimation(float dt);

    void renderFrame(const TimeSnapshot &snap);
    void drawBackdrop();
    void drawGlossyBall(int16_t cx, int16_t cy);
    void drawClassicEight(int16_t cx, int16_t cy, float scaleX = 1.0f, float scaleY = 1.0f);
    void drawLiquidWindow(int16_t cx, int16_t cy, float scaleX = 1.0f, float scaleY = 1.0f);
    void drawTriangleDie(int16_t cx, int16_t cy, int16_t winCx, int16_t winCy, uint8_t alpha);
    void drawAnswerText(int16_t cx, int16_t cy, uint8_t alpha);
};

#endif
