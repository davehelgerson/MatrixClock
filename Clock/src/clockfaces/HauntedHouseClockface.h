#ifndef HauntedHouseClockface_h
#define HauntedHouseClockface_h

#include <Adafruit_GFX.h>
#include "../core/IClockface.h"
#include "../core/CWDateTime.h"

/**
 * 64x64 Haunted House Clockface.
 *
 * Features a moonlit gothic haunted house with a pointed turret, crooked
 * smoking chimney, flickering candlelit windows (which periodically morph
 * into a giant looking eye that scares the skeleton away), a two-gravestone
 * graveyard with creeping mist on the right, an animated walking skeleton,
 * and rotating spooky cameos: a broom-riding witch,
 * perching raven, scampering goblin, grave-rising zombie, shoulder-height
 * trick-or-treaters, giant crawling spider, moon-howling hellhound, swooping
 * bats, lightning flashes, and a rising graveyard ghost.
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
    static const uint8_t SPARK_COUNT  = 6;
    static const int16_t MOON_DIAM    = 15; // -7..+7 precomputed moon + halo sprite
    static const int16_t SKY_ROWS     = 56; // Sky only visible above ground (y = 0..55)

    // Demo mode: play every event in turn, DEMO_GAP_S after the last one ends.
    // Normal cooldowns are parked at DEMO_NEVER so they never fire.
    static constexpr float DEMO_GAP_S         = 5.0f;
    static constexpr float DEMO_FIRST_DELAY_S = 2.0f;
    static constexpr float DEMO_NEVER         = 1.0e9f;
    static const uint8_t DEMO_STEP_COUNT      = 12;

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

    struct Sparkle {
      float x;
      float y;
      float vy;
      float life;
      float maxLife;
      uint16_t color;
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

    // --- Walking Skeleton (gets scared & runs away when the giant house eye opens!) ---
    enum SkeletonPhase : uint8_t {
      SKEL_HIDDEN       = 0,
      SKEL_DOOR_OPEN    = 1,
      SKEL_WALKING      = 2,
      SKEL_PAUSING      = 3,
      SKEL_DOOR_CLOSE   = 4,
      SKEL_SCARED       = 5,
      SKEL_RUNNING_AWAY = 6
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

    // --- Sky Cameos: Witch on Broom & Perching Raven ---
    enum SkyEventType : uint8_t {
      SKY_NONE  = 0,
      SKY_WITCH = 1,
      SKY_RAVEN = 2
    };

    enum RavenPhase : uint8_t {
      RAVEN_FLY_IN  = 0,
      RAVEN_PERCHED = 1,
      RAVEN_FLY_OUT = 2
    };

    struct SkyEvent {
      SkyEventType type = SKY_NONE;
      RavenPhase ravenPhase = RAVEN_FLY_IN;
      float x = 0.0f;
      float y = 0.0f;
      float startX = 0.0f;
      float startY = 0.0f;
      float targetX = 44.0f;
      float targetY = 41.0f;
      float vx = 0.0f;
      float baseY = 12.0f;
      float phase = 0.0f;
      float timer = 0.0f;
      float cawTimer = 0.0f;
      int8_t dir = 1;
    };

    // --- Yard Cameos: Goblin, Grave-Rising Zombie, Trick-or-Treaters, Hellhound ---
    enum YardEventType : uint8_t {
      YARD_NONE       = 0,
      YARD_GOBLIN     = 1,
      YARD_ZOMBIE     = 2,
      YARD_TRICK_OR_T = 3,
      YARD_HELLHOUND  = 4
    };

    struct YardEvent {
      YardEventType type = YARD_NONE;
      uint8_t subPhase = 0;
      float x = 0.0f;
      float y = 0.0f;
      float vx = 0.0f;
      float phase = 0.0f;
      float timer = 0.0f;
      float progress = 0.0f; // Rise height for zombie or leap arc t for hellhound
      int8_t dir = 1;
      int16_t graveX = 44;
    };

    // --- House Facade Cameos: Giant Crawling Spider & 3-Window Morphing Giant Eye ---
    enum HouseEventType : uint8_t {
      HOUSE_NONE   = 0,
      HOUSE_SPIDER = 1,
      HOUSE_EYE    = 2
    };

    enum SpiderPhase : uint8_t {
      SPIDER_CRAWL_ROOF = 0,
      SPIDER_DROP_SILK  = 1,
      SPIDER_DANGLE     = 2,
      SPIDER_CLIMB_UP   = 3,
      SPIDER_EXIT       = 4
    };

    enum EyePhase : uint8_t {
      EYE_MORPH_IN  = 0,
      EYE_LOOKING   = 1,
      EYE_MORPH_OUT = 2
    };

    struct HouseEvent {
      HouseEventType type = HOUSE_NONE;
      SpiderPhase spiderPhase = SPIDER_CRAWL_ROOF;
      EyePhase eyePhase = EYE_MORPH_IN;
      float x = 0.0f;
      float y = 0.0f;
      float anchorY = 24.0f;
      float dropX = 24.0f;
      int8_t spiderDir = 1;
      float phase = 0.0f;
      float timer = 0.0f;
      float morph = 0.0f;     // 0 = normal 3 windows, 1 = full giant eye
      float lookX = 0.0f;     // -1..+1 pupil horizontal offset
      float lookY = 0.0f;     // -1..+1 pupil vertical offset
      float targetLookX = 0.0f;
      float targetLookY = 0.0f;
      float gazeTimer = 0.0f;
      float blinkTimer = 0.0f;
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
    uint16_t _skyColors[SKY_ROWS];
    uint16_t _moonDisc[MOON_DIAM * MOON_DIAM];
    uint8_t  _moonHaloAlpha[MOON_DIAM * MOON_DIAM]; // 255 = opaque disc pixel, 1..254 = halo blend, 0 = empty
    Star _stars[STAR_COUNT];
    Cloud _clouds[CLOUD_COUNT];
    SmokePuff _smoke[SMOKE_COUNT];
    Sparkle _sparks[SPARK_COUNT];
    WindowState _windows[WINDOW_COUNT];
    Bat _bats[BAT_COUNT];
    MistWisp _mist[MIST_COUNT];
    Skeleton _skeleton;
    SkyEvent _skyEvent;
    YardEvent _yardEvent;
    HouseEvent _houseEvent;
    Ghost _ghost;
    Lightning _lightning;

    unsigned long _lastFrameMillis = 0;
    bool _hasLastFrame = false;
    float _animTime = 0.0f;
    float _smokeSpawnTimer = 0.0f;
    float _sparkSpawnTimer = 0.0f;
    float _batCooldown = 0.0f;
    float _ravenCooldown = 0.0f;
    float _goblinCooldown = 0.0f;
    float _spiderCooldown = 0.0f;
    float _hellhoundCooldown = 0.0f;
    float _witchCooldown = 0.0f;
    float _skeletonCooldown = 0.0f;
    float _zombieCooldown = 0.0f;
    float _trickOrTreatCooldown = 0.0f;
    float _ghostCooldown = 0.0f;
    bool _eyePending = false;
    float _doorOpenAmount = 0.0f;
    float _moonPhase = 0.5f; // 0.0 = New, 0.25 = First Quarter, 0.5 = Full, 0.75 = Last Quarter
    int _lastHour = -1;
    int _lastMoonDay = -1;
    int _lastMoonHour = -1;
    bool _southernHemisphere = false;
    bool _forceFullFlush = true;
    bool _demoMode = false;
    uint8_t _demoStep = 0;
    float _demoWait = 0.0f;

    void initScene();
    void updateMoonPhase(const TimeSnapshot &snap);
    void rebuildMoonSprite();
    void startSkeletonWalk();
    void startSkyEvent(SkyEventType type);
    void startYardEvent(YardEventType type);
    void startHouseEvent(HouseEventType type);
    void triggerLightning();
    void spawnBats();
    void spawnGhost();
    void spawnSpark(float x, float y, float vy, float maxLife, uint16_t col);

    void updateDemo(float dt);
    void updateAtmosphere(float dt, int hour);
    void updateWindows(float dt);
    void updateSkeleton(float dt);
    void updateSkyEvent(float dt);
    void updateYardEvent(float dt);
    void updateHouseEvent(float dt);
    void updateGhost(float dt);
    void updateLightning(float dt);

    void renderSkyAndMoon();
    void renderLightningBolt();
    void renderCloudsAndBats();
    void renderSmokeAndSparks();
    void renderHouse();
    void renderHouseEye();
    void renderSpider();
    void renderGravestones();
    void renderSkyEvent();
    void renderGhost();
    void renderGround();
    void renderYardEvent();
    void renderSkeleton();
    void renderMist();

    void drawWindow(int16_t x, int16_t y, int16_t w, int16_t h, bool arched,
                    bool hasCrossMuntin, const WindowState &ws);
    void drawWitch(int16_t cx, int16_t cy, int8_t dir, float phase);
    void drawRaven(int16_t cx, int16_t cy, int8_t dir, bool flying, bool wingsUp, bool cawing);
    void drawGoblin(int16_t cx, int16_t footY, int8_t dir, uint8_t frame, bool paused);
    void drawZombie(int16_t cx, int16_t footY, int8_t dir, uint8_t frame, int16_t clipMaxY);
    void drawTrickOrTreater(int16_t cx, int16_t footY, int8_t dir, uint8_t frame, bool isPumpkinKid, int16_t bounceY);
    void drawHellhound(int16_t cx, int16_t footY, int8_t dir, bool howling, bool leaping, float phase);

    inline void setFbPixel(int16_t x, int16_t y, uint16_t color);
    inline void blendFbPixel(int16_t x, int16_t y, uint16_t color, uint8_t alpha);
    inline void setFbPixelClipY(int16_t x, int16_t y, int16_t maxY, uint16_t color);

  public:
    HauntedHouseClockface(Adafruit_GFX *display);
    ~HauntedHouseClockface() override;
    HauntedHouseClockface(const HauntedHouseClockface &) = delete;
    HauntedHouseClockface &operator=(const HauntedHouseClockface &) = delete;
    void setup(CWDateTime *dateTime) override;
    void update() override;
    void teardown() override;
};

#endif
