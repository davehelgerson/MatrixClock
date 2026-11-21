#ifndef Mario_h
#define Mario_h

#include "../core/Game.h"
#include "../core/Locator.h"
#include "../core/EventBus.h"
#include "../assets/assets.h"


const uint8_t MARIO_PACE = 3;
const uint8_t MARIO_JUMP_HEIGHT = 14;


class Mario: public Sprite, public EventTask {
  private:

    enum State {
      IDLE,
      WALKING,
      JUMPING
    };

    Direction direction;

    int _startX = 0;
    int _startY = 0;
    int _lastX = 0;
    int _lastY = 0;
    int _walkStartX = 0;
    int _walkStartY = 0;
    bool _walkFrame = false;
    static const uint8_t MARIO_WALK_DISTANCE = 6;

    const unsigned short* _sprite = nullptr;
    unsigned long lastMillis = 0;
    State _state = IDLE; 
    State _lastState = IDLE; 
    
    void idle();

  public:
    Mario(int x, int y);
    void init();
    void teardown();
    void move(Direction dir, int times);
    void jump();
    void walk(Direction dir);
    void update();
    const char* name();
    void execute(EventType event, Sprite* caller);
    
};


#endif