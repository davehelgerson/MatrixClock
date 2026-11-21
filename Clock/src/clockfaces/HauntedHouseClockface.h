#ifndef HauntedHouseClockface_h
#define HauntedHouseClockface_h

#include <Adafruit_GFX.h>
#include "../core/IClockface.h"
#include "../core/CWDateTime.h"

/**
 * 64x64 Haunted House Clockface.
 *
 * Features a moonlit gothic haunted house with a pointed turret, crooked
 * smoking chimney, flickering candlelit windows (with occasional ghostly green
 * glow or peeking eyes), a two-gravestone graveyard with a wrought-iron fence
 * and drifting mist on the right, ambient twinkling stars, drifting clouds,
 * swooping bats, occasional lightning flashes, a rising graveyard ghost cameo,
 * an animated walking skeleton that strolls between the house and graveyard,
 * and a lower-left HH:MM AM/PM readout.
 */
class HauntedHouseClockface : public IClockface {
  private:
    static const int16_t MATRIX_SIZE = 64;
    static const unsigned long FRAME_INTERVAL_MS = 33; // ~30 FPS

    static const uint8_t STAR_COUNT   = 8;
    static const uint8_t CLOUD_COUNT  = 2;
    static const uint8_t SMOKE_COUNT  = 6;
    static const uint8_t WINDOW_COUNT = 6;
    static const uint8_t BAT_COUNT    = 2;
    static const uint8_t MIST_COUNT   = 5;
    static const uint8_t BOLT_SEGS    = 8;

    struct Star {
      int8_t x;
      int8_t y;
      float phase;
      float speed;
    };

    struct Cloud {
      float x;
      int8_t y;
      float speed;
      uint8_t width;
    };

    struct SmokePuff {
      float x;
      float y;
      float vx;
      float vy;
      float life;
      float maxLife;
      bool active;
    };

    enum WindowMode : uint8_t {
      WIN_WARM  = 0,
      WIN_DARK  = 1,
      WIN_GREEN = 2,
      WIN_EYES  = 3
    };

    struct WindowState {
      WindowMode mode;
      float modeTimer;
      float flickerPhase;
      float flickerSpeed;
    };

    struct Bat {
      float x;
      float y;
      float vx;
      float baseY;
      float phase;
      int8_t dir;
      bool active;
    };

    struct MistWisp {
      float x;
      int8_t y;
      float speed;
      uint8_t length;
    };

    enum SkeletonPhase : uint8_t {
      SKEL_HIDDEN      = 0,
      SKEL_DOOR_OPEN   = 1,
      SKEL_WALKING     = 2,
      SKEL_PAUSING     = 3,
      SKEL_DOOR_CLOSE  = 4
    };

    enum SkeletonRoute : uint8_t {
      ROUTE_DOOR_TO_RIGHT = 0,
      ROUTE_RIGHT_TO_LEFT = 1,
      ROUTE_RIGHT_TO_DOOR = 2
    };

    struct Skeleton {
      SkeletonPhase phase = SKEL_HIDDEN;
      SkeletonRoute route = ROUTE_DOOR_TO_RIGHT;
      float x = 23.0f;
      float speed = 7.2f;
      float animPhase = 0.0f;
      float stateTimer = 0.0f;
      float pauseAtX = 49.0f;
      bool hasPaused = false;
      int8_t dir = 1;
      uint8_t nextRouteIndex = 0;
    };

    struct Ghost {
      bool active = false;
      float x = 44.0f;
      float baseX = 44.0f;
      float y = 46.0f;
      float phase = 0.0f;
      float alpha = 0.0f;
    };

    struct Lightning {
      bool active = false;
      float timer = 0.0f;
      float intensity = 0.0f;
      int8_t boltX[BOLT_SEGS + 1];
      int8_t boltY[BOLT_SEGS + 1];
    };

    Adafruit_GFX *_display;
    CWDateTime *_dateTime = nullptr;

    uint16_t *_fb = nullptr;
    uint16_t *_prevFb = nullptr;

    int8_t _groundTop[MATRIX_SIZE];
    Star _stars[STAR_COUNT];
    Cloud _clouds[CLOUD_COUNT];
    SmokePuff _smoke[SMOKE_COUNT];
    WindowState _windows[WINDOW_COUNT];
    Bat _bats[BAT_COUNT];
    MistWisp _mist[MIST_COUNT];
    Skeleton _skeleton;
    Ghost _ghost;
    Lightning _lightning;

    unsigned long _lastFrameMillis = 0;
    float _animTime = 0.0f;
    float _smokeSpawnTimer = 0.0f;
    float _batCooldown = 0.0f;
    float _lightningCooldown = 0.0f;
    float _ghostCooldown = 0.0f;
    float _skeletonCooldown = 0.0f;
    float _doorOpenAmount = 0.0f;
    int _lastMinute = -1;
    int _lastHour = -1;
    bool _forceFullFlush = true;

    void initScene();
    void startSkeletonWalk();
    void triggerLightning();
    void spawnBats();
    void spawnGhost();

    void updateAtmosphere(float dt, int minute, int hour);
    void updateWindows(float dt);
    void updateSkeleton(float dt, int minute);
    void updateGhost(float dt);
    void updateLightning(float dt);

    void renderSkyAndMoon();
    void renderLightningBolt();
    void renderCloudsAndBats();
    void renderSmoke();
    void renderFence();
    void renderHouse();
    void renderGravestones();
    void renderGhost();
    void renderGround();
    void renderSkeleton();
    void renderMist();
    void renderTime(const TimeSnapshot &snap);
    void flushFramebuffer();

    void drawWindow(int16_t x, int16_t y, int16_t w, int16_t h, bool arched,
                    bool hasCrossMuntin, const WindowState &ws);
    inline void setFbPixel(int16_t x, int16_t y, uint16_t color);
    inline void blendFbPixel(int16_t x, int16_t y, uint16_t color, uint8_t alpha);

  public:
    HauntedHouseClockface(Adafruit_GFX *display);
    void setup(CWDateTime *dateTime) override;
    void update() override;
    void teardown() override;
};

#endif
