#ifndef SnoopyClockface_h
#define SnoopyClockface_h

#include <Adafruit_GFX.h>
#include "../core/IClockface.h"
#include "../core/CWDateTime.h"
#include "ClockfaceCommon.h"

/**
 * 64x64 "Snoopy" Clockface.
 *
 * A black-and-white beagle naps belly-up on the roof of his classic side-profile
 * red doghouse in an open grassy backyard (sky, sun/moon and clouds follow the time of
 * day). Every so often (much less often than the Christmas face's cameos) one
 * of the neighborhood kids wanders in to get his attention:
 *   - Charlie Brown (yellow zigzag shirt) who stands, looks at him, and sighs
 *   - Sally Brown (blond curls, pink bow and pink dress) who bangs on the
 *     doghouse until it shakes
 *   - Linus Van Pelt (red-and-black striped shirt, dragging his blue security
 *     blanket) who stands and looks up
 *   - Lucy Van Pelt (black bob, blue dress) — two separate interactions:
 *       1) Snoopy gets smitten, sneaks up and plants a slobbery kiss on her
 *          face; she recoils in horror ("BLEAH!") and runs away while he
 *          stands there completely unfazed
 *       2) Lucy walks up with a rare smile, pats his head, then kneels down
 *          for a full hug while he lays his head on her shoulder
 *   - Pig-Pen (messy dusty hair, overalls, swirling brown dust cloud) whose
 *     dust wakes Snoopy up (he turns his nose away)
 *   - Peppermint Patty (shaggy brown hair, freckles, green striped shirt, ice
 *     skates) who takes him ice skating (Dec 1 - Mar 10 only); the roof sits
 *     empty until he wanders back and climbs up for another nap
 *   - Schroeder (blond hair, purple-and-black striped shirt) who drags a baby
 *     grand toy piano out from behind the doghouse and plays until Snoopy dances
 *   - Peppermint Patty & Marcie walking past together: Peppermint Patty strides
 *     out first in her green striped shirt while glasses-wearing Marcie follows
 *     right behind as Snoopy wakes up and watches them pass
 *   - Lucy & Charlie Brown (football gag): Lucy walks out holding a football,
 *     kneels to set it down, then yanks it away just as Charlie charges in to kick;
 *     he flips up and lands flat on his back before trudging off the opposite side
 * Whenever he's awake he stands and walks upright on two flat feet; as the
 * flying ace he sits on the ridge like a pilot.
 * The sky follows the time of day: pitch black 8pm-7am (stars, real-time lunar
 * phase and fireflies; the moon lingers faintly 7-10am and rises faintly 5-8pm),
 * sunrise 7-10am, midday 10am-4pm, low golden sun 4-6pm, sunset 6-8pm.
 * Kids only visit between 7am and 8pm.
 *
 * Noon daydream (12:00 - 13:00): Woodstock lands beside him and chirps him
 * awake, he pulls on a flying helmet, goggles and scarf, and the doghouse
 * lifts off into the sky. For the next hour he flies over the countryside
 * dogfighting the Red Baron's crimson triplane (flak bursts, a smoking
 * near-miss, a chase through the clouds). At 13:00 the scene fades to black
 * and a dream bubble floats over the sleeping beagle for ~10 seconds before
 * the yard fades back in. Like everything else here, it only plays while
 * this face is the selected face.
 *
 * Short daydreams: for the first 2 minutes of 8-11am and 2-7pm he dreams he
 * is an astronaut (rocket doghouse), a deep-sea diver, a cowboy (galloping
 * doghouse) or a racecar driver (doghouse on wheels). Only the noon flying
 * ace gets the full hour and the dream-bubble reveal.
 *
 * Joe Cool school trip: at one random school-session hour per day (9am-4pm,
 * chosen from 9, 10, 11, 1, 2, 3, or 4), instead of that hour's short daydream,
 * Snoopy walks into his doghouse, comes out dressed as Joe Cool (sunglasses
 * and red sweater), and walks to the schoolhouse as the background scrolls.
 * Inside the hallway for 5 minutes, neighborhood kids open/close lockers and
 * walk past while Joe Cool tries to get their attention and gets ignored.
 * Afterward, he is thrown back outside the school, tucks the outfit back into
 * his fur, walks back to his doghouse, and hops back on top to sleep.
 *
 * Meals: Snoopy eats three meals a day—Breakfast at 8:00am, Lunch at 1:00pm
 * (right after the 1pm dream reveal, or right after Joe Cool if 1pm is today's
 * school hour), and Dinner at 6:00pm. Charlie Brown brings out his heaped red
 * dog dish, Snoopy hops down for his happy suppertime dance, gobbles up the
 * meal, stashes the empty dish behind his doghouse, and hops back on top to
 * sleep. Short daydreams scheduled for 8am and 6pm play right after he eats.
 *
 * Some kids come in pairs (Charlie Brown with Sally, or Linus with Lucy).
 * At random daytime times, Woodstock wakes him to write a story on his
 * vintage typewriter atop the doghouse roof, then fetches Charlie Brown,
 * Linus, or Lucy to read it (Charlie Brown and Linus love the story; Lucy
 * hates it and rips it into flying paper scraps).
 * Stray animals wander by too: a squirrel scampering across the
 * grass, a cat he barks at, and a butterfly that lands on his nose. At 7am on
 * October 1 and December 1 he gets up, goes around behind the doghouse and
 * decorates: a jack-o'-lantern for October, string lights on the roof for
 * December (each stays up all month).
 */
class SnoopyClockface : public IClockface {
  private:
    static const int16_t MATRIX_SIZE             = 64;
    static const unsigned long FRAME_INTERVAL_MS = 33; // ~30 FPS

    static const uint8_t CLOUD_COUNT       = 3;
    static const uint8_t STAR_COUNT        = 16;
    static const uint8_t FIREFLY_COUNT     = 5;
    static const uint8_t PARTICLE_COUNT    = 28;
    static const uint8_t TUFT_COUNT        = 26;
    static const uint8_t HALL_LOCKER_COUNT = 6;
    static const uint8_t HALL_KID_COUNT    = 3;
    static const int16_t MOON_DIAM         = 9;  // -4..+4 precomputed lunar disc mask

    // Random visit timing (seconds). Deliberately much rarer than the
    // Christmas face's random cameos (which recur every ~2.5-8 minutes).
    static constexpr float FIRST_VISIT_MIN_S = 120.0f;
    static constexpr float FIRST_VISIT_MAX_S = 300.0f;
    static constexpr float VISIT_GAP_MIN_S   = 900.0f;   // 15 minutes
    static constexpr float VISIT_GAP_MAX_S   = 1800.0f;  // 30 minutes

    // Daydream timeline (seconds after 12:00:00)
    static constexpr float AIR_INTRO_S       = 15.0f;    // bird, wake-up, liftoff
    static constexpr float AIR_CYCLE_S       = 40.0f;    // dogfight choreography loop
    // Dream reveal timeline (seconds after 13:00:00)
    static constexpr float DREAM_FADE_OUT_S  = 2.0f;
    static constexpr float DREAM_BUBBLE_END_S = 12.0f;
    static constexpr float DREAM_FADE_IN_END_S = 15.0f;

    enum Scene : uint8_t {
      SCENE_YARD   = 0,
      SCENE_AIR    = 1,
      SCENE_DREAM  = 2,
      SCENE_SHORT  = 3,   // 2-minute top-of-the-hour daydreams
      SCENE_SCHOOL = 4,   // Joe Cool school trip (random hour 9am-4pm)
      SCENE_MEAL   = 5    // Breakfast (8am), Lunch (1pm), Dinner (6pm)
    };

    enum MealType : uint8_t {
      MEAL_BREAKFAST = 0,
      MEAL_LUNCH     = 1,
      MEAL_DINNER    = 2
    };

    enum ShortDream : uint8_t {
      SHORT_SPACE = 0,
      SHORT_SEA   = 1,
      SHORT_WEST  = 2,
      SHORT_RACE  = 3
    };

    enum CritterType : uint8_t {
      CRITTER_NONE      = 0,
      CRITTER_SQUIRREL  = 1,
      CRITTER_CAT       = 2,
      CRITTER_BUTTERFLY = 3
    };

    // Stray animal timing (seconds), independent of the kids' visits
    static constexpr float FIRST_CRITTER_MIN_S = 240.0f;
    static constexpr float FIRST_CRITTER_MAX_S = 480.0f;
    static constexpr float CRITTER_GAP_MIN_S   = 600.0f;   // 10 minutes
    static constexpr float CRITTER_GAP_MAX_S   = 1200.0f;  // 20 minutes
    // Typewriter story timing (seconds), daytime random routine
    static constexpr float FIRST_WRITER_MIN_S  = 360.0f;   // 6 minutes
    static constexpr float FIRST_WRITER_MAX_S  = 720.0f;   // 12 minutes
    static constexpr float WRITER_GAP_MIN_S    = 1200.0f;  // 20 minutes
    static constexpr float WRITER_GAP_MAX_S    = 2400.0f;  // 40 minutes
    static constexpr float SHORT_DREAM_S       = 120.0f;
    static constexpr float SHORT_DREAM_DEMO_S  = 24.0f;   // Demo Mode length
    static constexpr float SCHOOL_INTRO_S      = 15.0f;   // dress up + scroll to school
    static constexpr float SCHOOL_HALL_S       = 300.0f;  // 5 minutes inside school
    static constexpr float SCHOOL_HALL_DEMO_S  = 24.0f;   // Demo Mode length inside school
    static constexpr float SCHOOL_OUTRO_S      = 14.5f;   // thrown out + walk home + sleep
    static constexpr float MEAL_DURATION_S     = 20.0f;   // full mealtime sequence

    enum VisitorType : uint8_t {
      VISITOR_STARE     = 0,  // Charlie Brown
      VISITOR_SALLY   = 1,  // Sally Brown
      VISITOR_TEDDY     = 2,  // Linus Van Pelt with his blue security blanket
      VISITOR_LUCY_KISS = 3,  // Lucy: smitten kiss -> BLEAH! runs away
      VISITOR_LUCY_HUG  = 4,  // Lucy: rare smile, head pat, kneeling full hug
      VISITOR_STINKY    = 5,  // Pig-Pen with swirling dust cloud
      VISITOR_SKATER       = 6,  // Peppermint Patty (ice skater, Dec 1 - Mar 10)
      VISITOR_PIANO        = 7,  // Schroeder with baby grand piano
      VISITOR_FOOTBALL     = 8,  // Lucy & Charlie Brown: classic football pull-away gag
      VISITOR_PATTY_MARCIE = 9,  // Peppermint Patty walking past with Marcie following
      VISITOR_TYPE_COUNT   = 10
    };

    enum VisitorPhase : uint8_t {
      V_IDLE  = 0,
      V_ENTER = 1,
      V_CALL  = 2,
      V_PLAY  = 3,
      V_EXIT  = 4
    };

    enum DogMode : uint8_t {
      DOG_SLEEP      = 0,  // belly-up on the roof
      DOG_AWAKE      = 1,  // standing upright on the roof, alert
      DOG_JUMP       = 2,  // mid-air between roof and grass
      DOG_SNEAK      = 3,  // tiptoeing up to Lucy for a surprise kiss
      DOG_STAND      = 4,  // standing on the grass
      DOG_WALK_OFF   = 5,  // trotting off-screen to go skating
      DOG_AWAY       = 6,  // out skating; roof is empty
      DOG_WALK_BACK  = 7,  // trotting home
      DOG_DECOR_WALK = 8,  // walking behind the doghouse while decorating
      DOG_INSIDE     = 9,  // inside the doghouse
      DOG_HUG        = 10, // leaning head on Lucy's shoulder during full hug
      DOG_TYPING     = 11  // seated on the roof typing on his typewriter
    };

    enum ParticleType : uint8_t {
      P_NONE    = 0,
      P_Z       = 1,
      P_HEART   = 2,
      P_BANG    = 3,
      P_DOTS    = 4,
      P_STINK   = 5,
      P_POW     = 6,
      P_NOTE    = 7,
      P_SMOKE   = 8,
      P_FLAK    = 9,
      P_SPARK   = 10,
      P_BUBBLE  = 11,
      P_STREAK  = 12,
      P_BLEAH   = 13,
      P_SLOBBER = 14,
      P_PAPER   = 15
    };

    struct Cloud {
      float x;
      int16_t y;
      uint8_t w;
    };

    struct Star {
      int16_t x;
      int16_t y;
      float phase;
    };

    struct Firefly {
      float x;
      float y;
      float phase;
      float speed;
    };

    struct Particle {
      ParticleType type;
      float x;
      float y;
      float vx;
      float vy;
      float life;
      float maxLife;
      uint16_t color;
    };

    struct Tuft {
      int16_t x;
      int16_t y;
      uint8_t kind; // 0 dark blade, 1 light blade, 2..4 flower colors
    };

    struct HallLocker {
      float openAmt;     // 0.0 closed .. 1.0 open
      uint16_t bookColA;
      uint16_t bookColB;
    };

    struct HallKid {
      bool active;
      VisitorType type;
      float x;
      int8_t face;
      int8_t dir;        // +1 moving right, -1 moving left
      float speed;
      float walkPhase;
      bool usesLocker;   // true = stops at a locker; false = walks through
      int8_t lockerIdx;
      uint8_t stage;     // 0 walk in, 1 open, 2 rummage, 3 close, 4 walk out
      float timer;
      bool hasBook;
      uint16_t bookCol;
    };

    Adafruit_GFX *_display = nullptr;
    CWDateTime *_dateTime = nullptr;
    uint16_t *_fb = nullptr;
    uint16_t *_prevFb = nullptr;
    bool _forceFullFlush = true;
    bool _nightDim = false;

    unsigned long _lastFrameMillis = 0;
    bool _hasLastFrame = false;
    float _animTime = 0.0f;

    Cloud _clouds[CLOUD_COUNT];
    Star _stars[STAR_COUNT];
    Firefly _fireflies[FIREFLY_COUNT];
    Particle _particles[PARTICLE_COUNT];
    Tuft _tufts[TUFT_COUNT];

    // Daydream scene state
    Scene _scene = SCENE_YARD;
    int _lastSecond = -1;
    unsigned long _secAnchorMillis = 0;
    float _fieldScroll = 0.0f;
    float _cloudSpeed = 0.9f;
    float _airFxTimer = 0.0f;
    float _chirpTimer = 0.0f;
    float _airEndElapsed = 3600.0f;
    bool _wakeBangShown = false;
    bool _suitUpShown = false;

    // Time of day (see SKY_* in the .cpp): midday, sunrise, pitch black,
    // low sun, sunset. _skyHour is the fractional hour, used to move the sun.
    uint8_t _skyMode = 0;
    float _skyHour = 12.0f;
    bool _skatingSeason = false;
    float _moonPhase = 0.5f;
    float _moonIllum = 1.0f;
    int _lastMoonKey = -1;
    bool _southernHemisphere = false;
    uint8_t _moonLitAlpha[MOON_DIAM * MOON_DIAM];

    // Beagle state
    DogMode _dogMode = DOG_SLEEP;
    DogMode _dogAfterJump = DOG_AWAKE;
    int8_t _dogLandFace = 1;
    float _dogTimer = 0.0f;
    int8_t _dogFace = 1;       // +1 facing right, -1 facing left
    float _dogX = 32.0f;       // sprite centre column
    float _dogY = 0.0f;        // sprite bottom row
    float _dogJumpFromX = 0.0f;
    float _dogJumpToX = 0.0f;
    float _dogJumpFromY = 0.0f;
    float _dogJumpToY = 0.0f;
    float _dogHop = 0.0f;      // hop offset (pixels, upward)
    float _dogWalkPhase = 0.0f;
    float _wagPhase = 0.0f;
    float _zTimer = 0.0f;
    float _sleepDelay = -1.0f; // >0 counting down to falling back asleep
    int8_t _skateSide = -1;    // side of the screen he left by to go skating

    // Visitor state
    VisitorType _visitorType = VISITOR_STARE;
    VisitorPhase _visitorPhase = V_IDLE;
    float _visitorTimer = 0.0f;
    float _visitCooldown = 0.0f;
    float _kidX = -10.0f;
    int8_t _kidFace = 1;
    int8_t _kidSide = -1;      // -1 entered from the left, +1 from the right
    float _kidStopX = 10.0f;
    float _kidWalkPhase = 0.0f;
    bool _dogWoken = false;
    bool _dogJumped = false;
    bool _dotsShown = false;
    float _fxTimer = 0.0f;     // per-visit effect cadence (bangs, stink, hearts)
    float _shakeTimer = 0.0f;
    float _kidHop = 0.0f;
    bool _kidArmForward = false;
    bool _kidRunAway = false;
    bool _kidScream = false;
    bool _kidSmile = false;
    bool _kidKneel = false;
    bool _kidPatHead = false;
    uint8_t _lucyStage = 0;
    // Piano kid: 0 behind the doghouse, 1 dragging the piano out, 2 playing,
    // 3 pushing it back behind the doghouse
    uint8_t _pianoStage = 0;
    float _pianoX = 0.0f;
    // Football gag (VISITOR_FOOTBALL): 0 walk out, 1 run-up, 2 yank/whiff,
    // 3 airborne onto back, 4 on back while Lucy walks away, 5 get up & exit opposite
    uint8_t _fbStage = 0;
    float _fbLucyX = 0.0f;
    float _fbLucyWalkPhase = 0.0f;
    int8_t _fbLucyFace = -1;
    bool _fbLucyDone = false;
    // Peppermint Patty & Marcie walk-past state (VISITOR_PATTY_MARCIE)
    float _pmMarcieX = 0.0f;
    float _pmMarcieWalkPhase = 0.0f;
    uint8_t _lastVisitorType = 255;
    bool _hasCompanion = false;
    VisitorType _companionType = VISITOR_STARE;

    // Stray animals
    CritterType _critter = CRITTER_NONE;
    CritterType _lastCritter = CRITTER_NONE;
    uint8_t _critterPhase = 0;
    float _critterTimer = 0.0f;
    float _critterCooldown = 0.0f;
    float _critterX = 0.0f;
    float _critterY = 0.0f;
    int8_t _critterSide = -1;
    int8_t _critterDir = 1;
    float _critterStartX = 0.0f;
    float _critterStartY = 0.0f;
    uint16_t _critterColor = 0;

    // Holiday decorations: 1 = December lights, 2 = October jack-o'-lantern
    uint8_t _decorKind = 0;
    bool _decorAllowed = false;
    uint8_t _decorStage = 0;    // 0 idle, 1-5 the 7am decorating routine
    float _decorTimer = 0.0f;
    float _decorFx = 0.0f;
    uint8_t _decorShown = 0;    // bulbs (or pumpkin) revealed so far
    bool _decorDogOut = false;
    float _pumpkinX = 0.0f;
    int _decorDoneKey = -1;

    // World-Famous Author (typewriter + Woodstock + Charlie Brown / Linus / Lucy)
    uint8_t _writerStage = 0;       // 0 idle, 1 wake, 2 type, 3 fetch kid, 4 deliver/read, 5 react, 6 exit
    uint8_t _writerReader = 0;      // 0 Charlie Brown, 1 Linus, 2 Lucy
    uint8_t _writerLastReader = 255;
    float _writerTimer = 0.0f;
    float _writerCooldown = 0.0f;
    float _writerFxTimer = 0.0f;
    float _writerTypeAmt = 0.0f;    // 0 hidden .. 1 resting on roof ridge
    float _writerPaperAmt = 0.0f;   // 0..1 paper progress rising from typewriter
    bool _writerTyping = false;
    bool _writerPaperInMachine = false;
    bool _writerPageFlying = false;
    float _writerPageX = 0.0f;
    float _writerPageY = 0.0f;
    bool _writerKidVisible = false;
    bool _writerKidHasPage = false;
    float _writerKidX = 70.0f;
    int8_t _writerKidFace = -1;
    float _writerKidWalkPhase = 0.0f;
    float _writerKidHop = 0.0f;
    bool _writerBirdVisible = false;
    float _writerBirdX = -6.0f;
    float _writerBirdY = 10.0f;
    int8_t _writerBirdFace = 1;
    bool _writerBirdFlap = false;
    uint8_t _writerSub = 0;

    // Short daydream
    ShortDream _shortType = SHORT_SPACE;
    float _shortFxTimer = 0.0f;
    float _shortLen = 120.0f;      // seconds (shorter in Demo Mode)
    float _skateAwayS = 40.0f;     // empty roof while out skating (shorter in Demo Mode)

    // Joe Cool school trip state
    float _schoolHallLen = SCHOOL_HALL_S;
    float _schoolPrevElapsed = -1.0f;
    HallLocker _lockers[HALL_LOCKER_COUNT];
    HallKid _hallKids[HALL_KID_COUNT];
    float _hallSpawnTimer = 0.0f;
    uint8_t _hallLastKid = 255;
    int8_t _joeFace = 1;
    uint8_t _joeAction = 0;        // 0 cool lean, 1 wave/get attention, 2 swagger dance, 3 ignored (...)
    float _joeActionTimer = 0.0f;
    float _joeCooldown = 0.0f;

    // Mealtime state (Breakfast 8am, Lunch 1pm, Dinner 6pm)
    MealType _mealType = MEAL_BREAKFAST;
    float _mealPrevElapsed = -1.0f;

    // Demo Mode: cycles through every animation back to back (shared pacing)
    DemoScheduler _demo;
    float _demoTimer = 0.0f;
    bool _demoRunning = false;     // false while in the gap between steps
    float _demoHold = 0.0f;        // extra time to admire a finished step
    uint8_t _demoDecorKind = 0;
    float _demoSkyHour = 11.0f;

    static bool isDaydreamTime(const TimeSnapshot &snap);
    static bool isShortDreamTime(const TimeSnapshot &snap, float frac, float &elapsed);
    static uint8_t schoolHourForDay(const TimeSnapshot &snap);
    bool isSchoolTripTime(const TimeSnapshot &snap, float frac, float &elapsed) const;
    bool isMealTime(const TimeSnapshot &snap, float frac, MealType &meal, float &elapsed) const;

    void initScene();
    void updateMoonPhase(const TimeSnapshot &snap);
    void rebuildMoonSprite();
    void updateSky(int hour24, int minute);
    void refreshDecorAllowed(const TimeSnapshot &snap);
    void updateAmbient(float dt);
    void updateVisitor(float dt, bool daytime);
    void updatePianoVisitor(float dt);
    void updateFootballVisitor(float dt);
    void updatePattyMarcieVisitor(float dt);
    void renderPiano(int16_t cx, int8_t keysDir);
    void renderFootballVisitor();
    void renderPattyMarcieVisitor();
    void drawFootball(int16_t cx, int16_t bottomY);
    void drawHorizKid(int16_t cx, int16_t bottomY, int8_t face, VisitorType type,
                      const char *const *rows, uint8_t h);
    void drawBlanket(int16_t kx, int8_t face);
    void startCritter(int forced = -1);
    void updateCritter(float dt, bool daytime);
    void renderCritter(bool front);
    void updateDecor(float dt, const TimeSnapshot &snap);
    void renderDecorations(bool glowPass, int16_t shakeX = 0, int16_t worldOffsetX = 0);
    void startWriter(int forcedReader = -1);
    void updateWriter(float dt, bool daytime);
    void renderTypewriter(int16_t shakeX);
    void renderWriter();
    void updateShort(float dt, float s);
    void renderShort(float s);
    void renderSpaceDream(float s);
    void renderSeaDream(float s);
    void renderWestDream(float s);
    void renderRaceDream(float s);
    void drawSeated(int16_t cx, int16_t seatY, uint8_t hat);
    void initSchoolHall();
    void spawnHallKid(bool forceLocker = false, float startOffset = 0.0f);
    void updateSchool(float dt, float elapsed);
    void updateSchoolHall(float dt);
    void renderSchool(float elapsed);
    void renderSchoolOutside(float camX, float doorOpen);
    void renderSchoolHall();
    void drawSchoolBuilding(int16_t leftX, float doorOpen);
    void drawFoodBowl(int16_t cx, int16_t bottomY, uint8_t foodLevel, MealType meal);
    void updateMeal(float dt, float elapsed);
    void renderMeal(float elapsed);
    void updateDog(float dt);
    void updateParticles(float dt);
    // forcedType < 0 picks at random; companionMode: -1 random, 0 none, 1 pair
    void startVisit(int forcedType = -1, int companionMode = -1);
    void startDecor();
    void updateDemo(float dt, Scene &want, float &elapsed);
    void wakeDog(int8_t face);
    void jumpDog(float toX, float toY, int8_t face, DogMode after, int8_t landFace = 0);
    void spawnParticle(ParticleType type, float x, float y, float vx, float vy,
                       float life, uint16_t color);
    float dogHeadX() const;
    float dogHeadY() const;
    bool dogOnRoof() const;

    void enterScene(Scene scene);
    void renderYardScene(int16_t shakeX);
    void updateAir(float dt, float elapsed);
    void renderAir(float elapsed);
    void renderDream(float sinceOne);
    void renderFields(int16_t topY);
    void renderBiplane(int16_t cx, int16_t cy, int8_t face, bool large = false);
    void renderBird(int16_t x, int16_t y, int8_t face, bool wingUp);
    void renderPilot(int16_t cx, int16_t bottomY, float elapsed);
    void fadeToBlack(float amount);

    void renderSky();
    void renderYard(int16_t yOffset = 0);
    void renderDoghouse(int16_t shakeX, int16_t yOffset = 0);
    void renderDog(int16_t shakeX);
    void renderVisitor();
    void renderParticles();
    void renderFireflies();
    void renderNightSky();
    void drawMoon(int16_t cx, int16_t cy, uint8_t alpha, bool nightMode);

    void drawDogSprite(const char *const *rows, uint8_t h, int16_t cx, int16_t bottomY, int8_t face);
    void drawKid(int16_t cx, int16_t footY, int8_t face, VisitorType type,
                 float walkPhase, bool walking, bool armUp, bool armWave, bool armForward,
                 bool scream = false, bool smile = false, bool kneel = false, bool patHead = false,
                 const char *const *customBody = nullptr, uint8_t customBodyRows = 0);
    void drawTail(int16_t baseX, int16_t baseY, int8_t face, float angle);
    void drawGlyph(const char *const *rows, uint8_t h, int16_t x, int16_t y,
                   uint16_t color, uint8_t alpha);
    void drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color, uint8_t alpha);
    void fillCircle(int16_t cx, int16_t cy, int16_t r, uint16_t color, uint8_t alpha);

    inline void setFbPixel(int16_t x, int16_t y, uint16_t color);
    inline void blendFbPixel(int16_t x, int16_t y, uint16_t color, uint8_t alpha);

  public:
    SnoopyClockface(Adafruit_GFX *display);
    ~SnoopyClockface() override;
    SnoopyClockface(const SnoopyClockface &) = delete;
    SnoopyClockface &operator=(const SnoopyClockface &) = delete;
    void setup(CWDateTime *dateTime) override;
    void update() override;
    void teardown() override;
};

#endif
