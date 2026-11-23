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
 * At the top of every hour (or continuously in Demo Mode), Santa's sleigh and
 * reindeer fly past the snowy window; 10 seconds later the fire extinguishes,
 * the fireplace magically expands, Santa descends the chimney, walks across
 * the rug to the Christmas tree, looks around, crouches to leave a gift, walks
 * back and rises up the chimney, and the fireplace reverts to its original
 * size as the fire starts again.
 */
class ChristmasClockface : public IClockface {
  private:
    static const int16_t MATRIX_SIZE         = 64;
    static const unsigned long FRAME_INTERVAL_MS = 33; // ~30 FPS

    static const uint8_t SNOW_COUNT          = 22;
    static const uint8_t STAR_COUNT          = 6;
    static const uint8_t WIN_PUFF_COUNT      = 6;
    static const uint8_t NOTE_COUNT          = 4;
    static const uint8_t EMBER_COUNT         = 8;
    static const uint8_t SPARK_COUNT         = 14;
    static const uint8_t SMOKE_COUNT         = 6;
    static const uint8_t TREE_LIGHT_COUNT    = 12;

    // Timing constants
    static constexpr float SLEIGH_TO_FIRE_DELAY_S      = 10.0f;
    static constexpr float GRINCH_AFTER_SANTA_DELAY_S  = 30.0f * 60.0f; // 30 minutes after Santa
    static constexpr float DEMO_GAP_S                  = 5.0f;
    static constexpr float DEMO_FIRST_DELAY_S          = 2.0f;
    static const uint8_t DEMO_STEP_COUNT               = 9;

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

    enum GrinchPhase : uint8_t {
      GRINCH_IDLE        = 0,
      GRINCH_SNEAK_IN    = 1,
      GRINCH_LOOK_AROUND = 2,
      GRINCH_GRAB_GIFT   = 3,
      GRINCH_SNEAK_OUT   = 4
    };

    enum GrinchPose : uint8_t {
      GRINCH_POSE_STAND       = 0,
      GRINCH_POSE_SNEAK       = 1,
      GRINCH_POSE_GRAB        = 2,
      GRINCH_POSE_LOOK_WINDOW = 3
    };

    enum KidsPhase : uint8_t {
      KIDS_IDLE    = 0,
      KIDS_RUN_IN  = 1,
      KIDS_JUMP    = 2,
      KIDS_RUN_OUT = 3
    };

    enum ElfMischiefPhase : uint8_t {
      ELF_M_IDLE          = 0,
      ELF_M_HOP_DOWN      = 1,
      ELF_M_RUN_TO_TREE   = 2,
      ELF_M_PLAY          = 3,
      ELF_M_SCRAMBLE_BACK = 4,
      ELF_M_HOP_UP        = 5
    };

    enum CatPhase : uint8_t {
      CAT_IDLE         = 0,
      CAT_WALK_TO_TREE = 1,
      CAT_BAT_ORNAMENT = 2,
      CAT_WALK_TO_RUG  = 3,
      CAT_NAP          = 4,
      CAT_STRETCH      = 5,
      CAT_WALK_OUT     = 6
    };

    enum GingerPhase : uint8_t {
      GINGER_IDLE       = 0,
      GINGER_MARCH_OUT  = 1,
      GINGER_SPIN_DANCE = 2,
      GINGER_RUN_BACK   = 3
    };

    enum CarolersPhase : uint8_t {
      CAROLERS_IDLE     = 0,
      CAROLERS_WALK_IN  = 1,
      CAROLERS_SING     = 2,
      CAROLERS_WALK_OUT = 3
    };

    struct MusicNote {
      float x;
      float y;
      float vy;
      float phase;
      float life;
      float maxLife;
      bool active;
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
    MusicNote _notes[NOTE_COUNT];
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

    GrinchPhase _grinchPhase = GRINCH_IDLE;
    float _grinchTimer = 0.0f;
    float _grinchX = 68.0f;
    float _grinchWalkPhase = 0.0f;
    int8_t _grinchDir = -1;
    bool _grinchHasGift = false;
    bool _grinchScheduled = false;
    float _grinchDelayTimer = 0.0f;
    bool _grinchPausedForSnowman = false;
    float _grinchWatchTimer = 0.0f;

    KidsPhase _kidsPhase = KIDS_IDLE;
    float _kidsTimer = 0.0f;
    float _kidsX = 68.0f;
    float _kidsAnimPhase = 0.0f;
    int8_t _kidsDir = -1;
    bool _kidsPending = false;
    bool _kidsPausedForSnowman = false;
    float _kidsWatchTimer = 0.0f;

    float _elfHideT = 0.0f; // 0.0 = sitting on mantel ledge, 1.0 = hiding inside left stocking
    ElfMischiefPhase _elfMischief = ELF_M_IDLE;
    float _elfTimer = 0.0f;
    float _elfX = 46.0f;
    float _elfY = 24.0f;
    float _elfAnimPhase = 0.0f;
    int8_t _elfDir = -1;
    bool _elfMischiefPending = false;
    bool _elfPausedForSnowman = false;

    CatPhase _catPhase = CAT_IDLE;
    float _catTimer = 0.0f;
    float _catX = 68.0f;
    float _catAnimPhase = 0.0f;
    int8_t _catDir = -1;
    float _catCooldown = 210.0f;
    bool _catPausedForSnowman = false;

    GingerPhase _gingerPhase = GINGER_IDLE;
    float _gingerTimer = 0.0f;
    float _gingerX = 12.0f;
    float _gingerAnimPhase = 0.0f;
    int8_t _gingerDir = 1;
    float _gingerCooldown = 290.0f;
    bool _gingerPausedForSnowman = false;

    CarolersPhase _carolersPhase = CAROLERS_IDLE;
    float _carolersTimer = 0.0f;
    float _carolersX = 6.0f;
    float _carolersAnimPhase = 0.0f;
    float _noteSpawnTimer = 0.0f;
    float _carolersCooldown = 260.0f;

    bool _auroraActive = false;
    float _auroraTimer = 0.0f;
    float _auroraCooldown = 320.0f;
    bool _shootingStarActive = false;
    bool _shootingStarFired = false;
    float _shootX = 0.0f;
    float _shootY = 0.0f;

    bool _rudolphThisVisit = false;
    bool _rudolphNextVisit = true; // First Santa sequence always has Rudolph; then every other hour
    float _rudolphRise = 0.0f;     // 0.0 = hidden below sill, 1.0 = peeking in lower-left window pane
    float _rudolphBlinkTimer = 2.4f;

    float _emberSpawnTimer = 0.0f;
    float _smokeSpawnTimer = 0.0f;
    float _sparkSpawnTimer = 0.0f;

    int _lastHour = -1;
    int _lastMinute = -1;
    bool _santaVisitPending = false;
    bool _demoMode = false;
    uint8_t _demoStep = 0;
    float _demoWait = DEMO_FIRST_DELAY_S;
    bool _forceFullFlush = true;

    void initScene();
    bool isFloorBusy() const;
    bool isWindowForegroundBusy() const;
    void startSantaVisit(bool triggerSnowmanMidWalk = false);
    void startSnowman();
    void startKids();
    void startGrinch();
    void startElfMischief();
    void startCat();
    void startGingerbread();
    void startCarolers();
    void startAurora();
    void spawnWinSnowPuff(float x, float y);
    void spawnMusicNote(float x, float y);
    void spawnEmber(const FireplaceGeom &fp);
    void spawnSmoke(float x, float y);
    void spawnSpark(float x, float y, float vx, float vy, float maxLife, uint16_t color);
    FireplaceGeom computeFireplaceGeom() const;

    void updateSnowAndStars(float dt);
    void updateSnowman(float dt);
    void updateRudolph(float dt);
    void updateCarolers(float dt);
    void updateAurora(float dt);
    void updateKids(float dt, int minute);
    void updateGrinch(float dt);
    void updateElf(float dt, int minute, const FireplaceGeom &fp);
    void updateCat(float dt);
    void updateGingerbread(float dt);
    void updateParticles(float dt, const FireplaceGeom &fp);
    void updateSantaSequence(float dt, int hour);
    void updateDemo(float dt);

    void renderRoom(const FireplaceGeom &fp);
    void renderWindow();
    void renderAuroraInWindow();
    void renderSleighInWindow();
    void renderCarolersInWindow();
    void renderSnowmanInWindow();
    void renderRudolphInWindow();
    void renderFireplace(const FireplaceGeom &fp);
    void renderElf(const FireplaceGeom &fp);
    void renderFire(const FireplaceGeom &fp);
    void renderTreeAndPresents();
    void renderSanta(const FireplaceGeom &fp);
    void renderKids();
    void renderGrinch();
    void renderCat();
    void renderGingerbread();
    void renderParticles();

    void drawStocking(int16_t x, int16_t y, uint16_t bodyColor, int8_t toeDir);
    void drawGiftBox(int16_t x, int16_t y, int16_t w, int16_t h,
                     uint16_t boxColor, uint16_t shadeColor, uint16_t ribbonColor);
    void drawSantaSprite(int16_t cx, int16_t footY, int8_t dir,
                         SantaPose pose, float walkPhase, bool withSack,
                         int16_t clipMinY, int16_t clipMaxY);
    void drawKidSprite(int16_t cx, int16_t footY, int8_t dir,
                       uint16_t pjColor, uint16_t pjShade, uint16_t hairColor,
                       bool smaller, bool jumping, bool lookingWindow, float animPhase);
    void drawGrinchSprite(int16_t cx, int16_t footY, int8_t dir,
                          GrinchPose pose, float walkPhase, bool carryingGift);
    void drawElfStanding(int16_t cx, int16_t footY, int8_t dir,
                         bool running, bool upsideDown, bool waving, bool startled, float animPhase);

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
