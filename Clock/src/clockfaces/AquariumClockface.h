#ifndef AquariumClockface_h
#define AquariumClockface_h

#include <Adafruit_GFX.h>
#include "../core/IClockface.h"
#include "../core/CWDateTime.h"

/**
 * 64x64 Aquarium Clockface.
 *
 * Features a deep-ocean water gradient, textured sandy seabed with a bubbling
 * treasure chest on minute changes, swaying seaweed, rising bubbles, schooling
 * tropical fish driven by a 2D boids flocking algorithm with threat avoidance,
 * periodic marine visitors (scuttling crab, glowing jellyfish, gliding manta
 * ray, cruising shark, and hourly yellow submarine), alternating half-hourly
 * surface boat events (fishing boat with baited line and salvage dive boat
 * with a brass-helmet diver who inspects the chest), and a lower-left
 * HH:MM AM/PM readout.
 */
class AquariumClockface : public IClockface {
  private:
    static const int16_t MATRIX_SIZE        = 64;
    static const int16_t WATER_ROWS         = 55; // Water only visible above sand (y = 0..54)
    static const uint8_t FISH_COUNT         = 5;
    static const uint8_t WEED_COUNT         = 5;
    static const uint8_t BUBBLE_COUNT       = 4;
    static const uint8_t CHEST_BUBBLE_COUNT = 8;
    static const uint8_t SUB_BUBBLE_COUNT   = 6;
    static const uint8_t DIVER_BUBBLE_COUNT = 4;
    static const int16_t CHEST_X            = 46;
    static const unsigned long FRAME_INTERVAL_MS = 33; // ~30 FPS
    static const unsigned long CRAB_INTERVAL_MS  = 2UL * 60000UL;
    static const unsigned long JELLY_INTERVAL_MS = 2UL * 60000UL;
    static const unsigned long MANTA_INTERVAL_MS = 10UL * 60000UL;
    static const unsigned long SHARK_INTERVAL_MS = 20UL * 60000UL;
    static const unsigned long LARGE_SEA_GAP_MS  = 3UL * 60000UL;
    // Demo mode: play every event in turn, DEMO_GAP_S after the last one ends
    static constexpr float DEMO_GAP_S         = 5.0f;
    static constexpr float DEMO_FIRST_DELAY_S = 2.0f;
    static const uint8_t DEMO_STEP_COUNT      = 8;

    enum BoatType : uint8_t {
      BOAT_TYPE_FISHING = 0,
      BOAT_TYPE_DIVER   = 1
    };

    enum BoatPhase : uint8_t {
      BOAT_INACTIVE         = 0,
      BOAT_ENTERING         = 1,
      BOAT_DROPPING         = 2,
      BOAT_FISHING          = 3,
      BOAT_REELING          = 4,
      BOAT_LEAVING          = 5,
      DIVER_DESCEND         = 6,
      DIVER_WALK_TO_CHEST   = 7,
      DIVER_INSPECT_CHEST   = 8,
      DIVER_WALK_BACK       = 9,
      DIVER_TUG_ROPE        = 10,
      DIVER_ASCEND          = 11
    };

    struct BoatEvent {
      BoatType type = BOAT_TYPE_FISHING;
      BoatPhase phase = BOAT_INACTIVE;
      float x = -14.0f;
      float lineDepth = 2.0f;
      float diverX = 26.0f;
      float diverY = 4.0f;
      float timer = 0.0f;
      float animPhase = 0.0f;
      int8_t dir = 1;
      int8_t diverDir = 1;
    };

    struct Fish {
      float x;
      float y;
      float vx;
      float vy;
      float minSpeed;
      float maxSpeed;
      float maxTurnRate;
      float wanderAngle;
      float idleTimer;
      bool  idling;
      bool  big;
      uint16_t bodyColor;
      uint16_t accentColor;
      uint8_t tailPhase;
    };

    struct Seaweed {
      int8_t baseX;
      uint8_t height;
      float phase;
      float speed;
      uint16_t color;
      uint16_t tipColor;
    };

    struct Bubble {
      float x;
      float y;
      float speed;
      float wobblePhase;
      bool  active;
    };

    enum EventType : uint8_t {
      EVENT_NONE      = 0,
      EVENT_CRAB      = 1,
      EVENT_JELLYFISH = 2,
      EVENT_MANTA     = 3,
      EVENT_SHARK     = 4,
      EVENT_SUBMARINE = 5
    };

    struct BgEvent {
      EventType type = EVENT_NONE;
      float x = 0.0f;
      float y = 0.0f;
      float vx = 0.0f;
      float vy = 0.0f;
      float phase = 0.0f;
      float pauseTimer = 0.0f;
      int8_t dir = 1;
    };

    Adafruit_GFX *_display;
    CWDateTime *_dateTime = nullptr;

    uint16_t *_fb = nullptr;
    uint16_t *_prevFb = nullptr;

    Fish _fish[FISH_COUNT];
    Seaweed _weeds[WEED_COUNT];
    Bubble _bubbles[BUBBLE_COUNT];
    Bubble _chestBubbles[CHEST_BUBBLE_COUNT];
    Bubble _subBubbles[SUB_BUBBLE_COUNT];
    Bubble _diverBubbles[DIVER_BUBBLE_COUNT];
    int8_t _sandTop[MATRIX_SIZE];
    uint16_t _waterColors[WATER_ROWS];
    BgEvent _event;
    BoatEvent _boat;

    unsigned long _lastFrameMillis = 0;
    bool _hasLastFrame = false;
    unsigned long _lastCrabMillis = 0;
    unsigned long _lastJellyMillis = 0;
    unsigned long _lastMantaMillis = 0;
    unsigned long _lastSharkMillis = 0;
    unsigned long _lastLargeSeaMillis = 0;
    bool _hasLargeSea = false;
    float _animTime = 0.0f;
    float _chestOpenTimer = 0.0f;
    float _chestBubbleSpawnTimer = 0.0f;
    float _subBubbleSpawnTimer = 0.0f;
    float _diverBubbleSpawnTimer = 0.0f;
    int _lastMinute = -1;
    int _lastHour = -1;
    bool _subPending = false;
    bool _fishingBoatPending = false;
    bool _diverBoatPending = false;
    bool _forceFullFlush = true;
    bool _demoMode = false;
    uint8_t _demoStep = 0;
    float _demoWait = 0.0f;

    void initScene();
    void updateSeaweed(float dt);
    void updateBoids(float dt);
    void updateBubbles(float dt);
    void openChest();
    void updateChest(float dt, int hour, int minute);
    void updateDemo(float dt);
    void updateBoat(float dt);
    void updateBgEvent(float dt, unsigned long now, int hour);
    void spawnBoat(BoatType type);
    void spawnCrab();
    void spawnJellyfish();
    void spawnSubmarine();
    void spawnManta();
    void spawnShark();

    void renderWaterAndSand();
    void renderSeaweed();
    void renderTreasureChest();
    void renderBubbles();
    void renderFish();
    void renderBoat();
    void renderDiveBoat(int16_t cx, int8_t d, int16_t bob);
    void renderFishingBoat(int16_t cx, int8_t d, int16_t bob);
    void renderBgEvent();
    inline void setFbPixel(int16_t x, int16_t y, uint16_t color);

  public:
    AquariumClockface(Adafruit_GFX *display);
    ~AquariumClockface() override;
    AquariumClockface(const AquariumClockface &) = delete;
    AquariumClockface &operator=(const AquariumClockface &) = delete;
    void setup(CWDateTime *dateTime) override;
    void update() override;
    void teardown() override;
};

#endif
