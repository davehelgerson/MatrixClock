#ifndef ChristmasClockface_h
#define ChristmasClockface_h

#include <Adafruit_GFX.h>
#include "../core/IClockface.h"
#include "../core/CWDateTime.h"

/**
 * 64x64 Christmas Clockface.
 *
 * Features a warm, cozy living room with wood wainscoting, a crackling brick
 * fireplace with garland and hanging stockings, a twinkling Christmas tree
 * with wrapped presents on the left, and a snowy night window looking out onto
 * a moonlit winter landscape with falling snow.
 *
 * At the top of every hour (and on startup for testing, or continuously in
 * Demo Mode), Santa's sleigh and reindeer fly past the snowy window; 10 seconds
 * later the fire extinguishes, the fireplace magically expands, Santa descends
 * the chimney, walks across the rug to the Christmas tree, looks around,
 * crouches to leave a gift, walks back and rises up the chimney, and the
 * fireplace reverts to its original size as the fire starts again.
 */
class ChristmasClockface : public IClockface {
  private:
    static const int16_t MATRIX_SIZE         = 64;
    static const unsigned long FRAME_INTERVAL_MS = 33; // ~30 FPS

    static const uint8_t SNOW_COUNT          = 22;
    static const uint8_t STAR_COUNT          = 6;
    static const uint8_t WIN_PUFF_COUNT      = 6;
    static const uint8_t EMBER_COUNT         = 8;
    static const uint8_t SPARK_COUNT         = 14;
    static const uint8_t SMOKE_COUNT         = 6;
    static const uint8_t TREE_LIGHT_COUNT    = 12;

    // Timing constants
    static constexpr float STARTUP_DELAY_S        = 1.0f;
    static constexpr float SLEIGH_TO_FIRE_DELAY_S = 10.0f;
    static constexpr float DEMO_GAP_S             = 5.0f;
    static constexpr float DEMO_FIRST_DELAY_S     = 1.0f;
    static const uint8_t DEMO_STEP_COUNT          = 2;

    enum SantaPhase : uint8_t {
      SANTA_IDLE              = 0,
      SANTA_SLEIGH            = 1,
      SANTA_WAIT_AFTER_SLEIGH = 2,
      SANTA_FIRE_OUT          = 3,
      SANTA_FP_EXPAND         = 4,
      SANTA_DESCEND           = 5,
      SANTA_WALK_TO_TREE      = 6,
      SANTA_LOOK_AROUND       = 7,
      SANTA_CROUCH            = 8,
      SANTA_WALK_TO_FP        = 9,
      SANTA_ASCEND            = 10,
      SANTA_FP_REVERT         = 11,
      SANTA_FIRE_START        = 12
    };

    enum SantaPose : uint8_t {
      POSE_STAND       = 0,
      POSE_WALK        = 1,
      POSE_CROUCH      = 2,
      POSE_WAVE        = 3,
      POSE_LOOK_WINDOW = 4
    };

    enum SnowmanPhase : uint8_t {
      SNOWMAN_IDLE   = 0,
      SNOWMAN_EMERGE = 1,
      SNOWMAN_DANCE  = 2,
      SNOWMAN_SINK   = 3
    };

    struct WinSnowPuff {
      float x;
      float y;
      float vx;
      float vy;
      float life;
      float maxLife;
      bool active;
    };

    struct Snowflake {
      float x;
      float y;
      float vx;
      float vy;
      float phase;
      bool bright;
    };

    struct WindowStar {
      int8_t x;
      int8_t y;
      float phase;
      float speed;
    };

    struct Ember {
      float x;
      float y;
      float vx;
      float vy;
      float life;
      float maxLife;
      bool active;
    };

    struct Spark {
      float x;
      float y;
      float vx;
      float vy;
      float life;
      float maxLife;
      uint16_t color;
      bool active;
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

    struct TreeLight {
      int8_t x;
      int8_t y;
      uint16_t color;
      float phase;
      float speed;
    };

    struct FireplaceGeom {
      int16_t boxL;
      int16_t boxR;
      int16_t boxTop;
      int16_t boxBottom;
      int16_t surroundL;
      int16_t surroundR;
      int16_t surroundTop;
      int16_t mantelL;
      int16_t mantelR;
      int16_t mantelTop;
      int16_t mantelBottom;
      int16_t chimL;
      int16_t chimR;
      int16_t wreathY;
    };

    Adafruit_GFX *_display;
    CWDateTime *_dateTime = nullptr;

    uint16_t *_fb = nullptr;
    uint16_t *_prevFb = nullptr;

    Snowflake _snow[SNOW_COUNT];
    WindowStar _stars[STAR_COUNT];
    WinSnowPuff _winPuffs[WIN_PUFF_COUNT];
    Ember _embers[EMBER_COUNT];
    Spark _sparks[SPARK_COUNT];
    SmokePuff _smoke[SMOKE_COUNT];
    TreeLight _treeLights[TREE_LIGHT_COUNT];

    unsigned long _lastFrameMillis = 0;
    bool _hasLastFrame = false;
    float _animTime = 0.0f;
    float _fireIntensity = 1.0f;
    float _fireFlicker = 0.0f;
    float _fpExpand = 0.0f;

    SantaPhase _santaPhase = SANTA_IDLE;
    float _phaseTimer = 0.0f;
    float _sleighX = 0.0f;
    float _santaX = 53.0f;
    float _santaY = 49.0f;
    float _santaWalkPhase = 0.0f;
    int8_t _santaDir = -1;
    bool _santaVisible = false;
    bool _santaHasSack = true;
    bool _giftDelivered = false;
    bool _landingPuffDone = false;

    SnowmanPhase _snowmanPhase = SNOWMAN_IDLE;
    float _snowmanTimer = 0.0f;
    float _snowmanRise = 0.0f;
    float _snowmanDancePhase = 0.0f;
    float _snowmanCooldown = 180.0f;
    bool _snowmanTriggerOnWalk = false;
    bool _santaPausedForSnowman = false;
    float _santaWatchTimer = 0.0f;

    float _emberSpawnTimer = 0.0f;
    float _smokeSpawnTimer = 0.0f;
    float _sparkSpawnTimer = 0.0f;

    int _lastHour = -1;
    bool _startupTriggerPending = true;
    float _startupTriggerDelay = STARTUP_DELAY_S;
    bool _santaVisitPending = false;
    bool _demoMode = false;
    uint8_t _demoStep = 0;
    float _demoWait = DEMO_FIRST_DELAY_S;
    bool _forceFullFlush = true;

    void initScene();
    void startSantaVisit(bool triggerSnowmanMidWalk = false);
    void startSnowman();
    void spawnWinSnowPuff(float x, float y);
    void spawnEmber(const FireplaceGeom &fp);
    void spawnSmoke(float x, float y);
    void spawnSpark(float x, float y, float vx, float vy, float maxLife, uint16_t color);
    FireplaceGeom computeFireplaceGeom() const;

    void updateSnowAndStars(float dt);
    void updateSnowman(float dt);
    void updateParticles(float dt, const FireplaceGeom &fp);
    void updateSantaSequence(float dt, int hour);
    void updateDemo(float dt);

    void renderRoom(const FireplaceGeom &fp);
    void renderWindow();
    void renderSleighInWindow();
    void renderSnowmanInWindow();
    void renderFireplace(const FireplaceGeom &fp);
    void renderFire(const FireplaceGeom &fp);
    void renderTreeAndPresents();
    void renderSanta(const FireplaceGeom &fp);
    void renderParticles();

    void drawStocking(int16_t x, int16_t y, uint16_t bodyColor, int8_t toeDir);
    void drawGiftBox(int16_t x, int16_t y, int16_t w, int16_t h,
                     uint16_t boxColor, uint16_t shadeColor, uint16_t ribbonColor);
    void drawSantaSprite(int16_t cx, int16_t footY, int8_t dir,
                         SantaPose pose, float walkPhase, bool withSack,
                         int16_t clipMinY, int16_t clipMaxY);

    inline void setFbPixel(int16_t x, int16_t y, uint16_t color);
    inline void blendFbPixel(int16_t x, int16_t y, uint16_t color, uint8_t alpha);
    inline void setWindowPixel(int16_t x, int16_t y, uint16_t color);
    inline void blendWindowPixel(int16_t x, int16_t y, uint16_t color, uint8_t alpha);

  public:
    ChristmasClockface(Adafruit_GFX *display);
    ~ChristmasClockface() override;
    ChristmasClockface(const ChristmasClockface &) = delete;
    ChristmasClockface &operator=(const ChristmasClockface &) = delete;
    void setup(CWDateTime *dateTime) override;
    void update() override;
    void teardown() override;
};

#endif
