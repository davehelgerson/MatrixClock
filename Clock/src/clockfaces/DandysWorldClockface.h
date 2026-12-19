#ifndef DandysWorldClockface_h
#define DandysWorldClockface_h

#include <Adafruit_GFX.h>
#include "../core/IClockface.h"
#include "../core/CWDateTime.h"
#include "ClockfaceCommon.h"

/**
 * 64x64 Dandy's World — Gardenview Elevator Showcase Clockface.
 *
 * Styled around the Gardenview Center elevator between floors: brushed-steel
 * doors slide open to spotlight one of 9 Toons (Dandy, Astro, Pebble, Shelly,
 * Sprout, Vee, Gourdy, Bassie, Bobette) against high-contrast dark themed
 * backdrops with crisp outlined pixel art, signature in-game ability props
 * (Ichor machine, Tape shop, Nap Time aura, Speak! bark, Baked with Love
 * cupcake, Mic Check sonar, Pumpkin candy, Easter egg drop, Holiday gift),
 * and cheerful cross-character buddy cameos with emote bubbles.
 */
class DandysWorldClockface : public IClockface {
  public:
    explicit DandysWorldClockface(Adafruit_GFX *display);
    ~DandysWorldClockface() override;
    DandysWorldClockface(const DandysWorldClockface &) = delete;
    DandysWorldClockface &operator=(const DandysWorldClockface &) = delete;

    void setup(CWDateTime *dateTime) override;
    void update() override;
    void teardown() override;

  private:
    static const int16_t MATRIX_SIZE           = 64;
    static const unsigned long FRAME_INTERVAL_MS = 33; // ~30 FPS
    static const uint8_t TOON_COUNT            = 9;
    static const uint8_t PARTICLE_COUNT        = 14;

    enum ToonId : uint8_t {
      TOON_DANDY   = 0,
      TOON_ASTRO   = 1,
      TOON_PEBBLE  = 2,
      TOON_SHELLY  = 3,
      TOON_SPROUT  = 4,
      TOON_VEE     = 5,
      TOON_GOURDY  = 6,
      TOON_BASSIE  = 7,
      TOON_BOBETTE = 8
    };

    enum ElevatorPhase : uint8_t {
      PHASE_OPENING = 0, // Doors sliding open to reveal current Toon
      PHASE_SHOWING = 1, // Toon on stage with idle + interactive buddy/ability acts
      PHASE_CLOSING = 2, // Doors sliding shut before moving to next floor
      PHASE_TRAVEL  = 3  // Doors closed, floor indicator climbing, ding!
    };

    enum EmoteKind : uint8_t {
      EMOTE_HEART = 0,
      EMOTE_STAR  = 1,
      EMOTE_EXCL  = 2,
      EMOTE_ZZZ   = 3,
      EMOTE_NOTE  = 4
    };

    struct Particle {
      float x;
      float y;
      float vx;
      float vy;
      float phase;
      float life;
      float maxLife;
      uint16_t color;
      uint8_t kind; // 0=sparkle, 1=dot/petal, 2=heart, 3=snow
      bool active;
    };

    Adafruit_GFX *_display = nullptr;
    CWDateTime   *_dateTime = nullptr;
    uint16_t     *_fb = nullptr;
    uint16_t     *_prevFb = nullptr;

    unsigned long _lastFrameMillis = 0;
    bool          _hasLastFrame = false;
    bool          _forceFullFlush = true;
    int           _lastMinute = -1;
    int           _lastHour = -1;
    int           _currentMonth = 1;
    int           _currentDay = 1;
    bool          _isBirthday = false; // October 29 special Birthday Mode!

    float         _animTime = 0.0f;
    ElevatorPhase _phase = PHASE_OPENING;
    float         _phaseTimer = 0.0f;
    float         _doorOpen = 0.0f;       // 0.0 = closed, 1.0 = fully open
    uint8_t       _currentToon = TOON_DANDY;
    uint8_t       _nextToon = TOON_ASTRO;
    uint8_t       _floorNumber = 1;
    uint8_t       _floorStepCount = 0;    // Tracks seasonal spotlight cadence

    bool          _shopPartyActive = false;
    bool          _shopPartyPending = false;
    bool          _blackoutActive = false;
    float         _blackoutTimer = 0.0f;
    float         _doorRippleTimer = 0.0f;

    float         _blinkTimer = 3.0f;
    float         _blinkDuration = 0.0f;
    float         _interactTimer = 3.0f;
    float         _interactProgress = 0.0f; // 0 = idle, (0..1] = active character interaction
    uint8_t       _activeVariant = 0;       // 0..2: which of the 3 buddy interactions is playing
    uint8_t       _toonVariant[TOON_COUNT] = {0};
    float         _dingFlash = 0.0f;        // Brief bright glow on header bulbs

    DemoScheduler _demo;
    Particle      _particles[PARTICLE_COUNT];
    float         _particleSpawnTimer = 0.0f;

    // Framebuffer drawing primitives (all bounds-checked to 0..63)
    void setPx(int16_t x, int16_t y, uint16_t color);
    void setPxAlpha(int16_t x, int16_t y, uint16_t color, uint8_t alpha);
    void fillRectFb(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
    void drawHLineFb(int16_t x, int16_t y, int16_t w, uint16_t color);
    void drawVLineFb(int16_t x, int16_t y, int16_t h, uint16_t color);
    void fillCircleFb(int16_t cx, int16_t cy, int16_t r, uint16_t color);
    void drawCircleFb(int16_t cx, int16_t cy, int16_t r, uint16_t color);
    void fillEllipseFb(int16_t cx, int16_t cy, int16_t rx, int16_t ry, uint16_t color);
    void drawLineFb(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color);
    void drawTinyText(int16_t x, int16_t y, const char *text, uint16_t color);
    void drawTinyTextCentered(int16_t centerX, int16_t y, const char *text, uint16_t color);

    // Scene & state management
    uint8_t pickNextToon();
    void triggerNextFloor(uint8_t targetToon, bool shopParty);
    void resetParticles();
    void spawnParticle(bool burst, int16_t originX, int16_t originY);
    void updateParticles(float dt);
    void updateAnimation(float dt, const TimeSnapshot &snap);

    // Rendering layers
    void renderFrame(const TimeSnapshot &snap);
    void drawCabBackdrop();
    void drawParticles(bool behindToon);
    void drawShopPartyScene();
    void drawBirthdayScene();
    void drawSceneAndInteraction();
    void drawElevatorDoors();
    void drawElevatorFrameAndHeader();

    // Shared in-game props & birthday/party helpers
    void drawIchorMachine(int16_t x, int16_t groundY, float fillFrac, bool skillGlow, float crankPhase);
    void drawShopCounter(int16_t cx, int16_t groundY, bool festive);
    void drawMixingBowl(int16_t cx, int16_t groundY, float stirPhase);
    void drawStaminaBar(int16_t cx, int16_t y, float fillFrac);
    void drawMedkit(int16_t cx, int16_t cy);
    void drawBandage(int16_t cx, int16_t cy);
    void drawPopBottle(int16_t cx, int16_t cy);
    void drawFossilProp(int16_t cx, int16_t cy);
    void drawPumpkinBucket(int16_t cx, int16_t groundY);
    void drawBirthdayCake(int16_t cx, int16_t groundY, bool giant);
    void drawBalloon(int16_t cx, int16_t cy, uint16_t color);
    void drawPartyHat(int16_t cx, int16_t baseY, uint16_t color, uint16_t trim);
    void drawTapeItem(int16_t cx, int16_t cy);
    void drawCupcake(int16_t cx, int16_t cy);
    void drawGiftBox(int16_t cx, int16_t groundY, bool opened);
    void drawEasterEgg(int16_t cx, int16_t groundY, float wobble, bool cracked);
    void drawEmoteBubble(int16_t cx, int16_t topY, EmoteKind kind, uint16_t accentColor);
    void drawMiniBuddy(uint8_t buddyToon, int16_t cx, int16_t groundY, bool happy, float act = 0.5f);

    // Individual spotlight Toon renderers (each with 3 distinct in-game action variants)
    void drawDandy(int16_t cx, int16_t groundY, bool blinking, float interact, uint8_t variant);
    void drawAstro(int16_t cx, int16_t groundY, bool blinking, float interact, uint8_t variant);
    void drawPebble(int16_t cx, int16_t groundY, bool blinking, float interact, uint8_t variant);
    void drawShelly(int16_t cx, int16_t groundY, bool blinking, float interact, uint8_t variant);
    void drawSprout(int16_t cx, int16_t groundY, bool blinking, float interact, uint8_t variant);
    void drawVee(int16_t cx, int16_t groundY, bool blinking, float interact, uint8_t variant);
    void drawGourdy(int16_t cx, int16_t groundY, bool blinking, float interact, uint8_t variant);
    void drawBassie(int16_t cx, int16_t groundY, bool blinking, float interact, uint8_t variant);
    void drawBobette(int16_t cx, int16_t groundY, bool blinking, float interact, uint8_t variant);
};

#endif
