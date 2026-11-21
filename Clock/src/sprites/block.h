#ifndef BlockSprite_h
#define BlockSprite_h

#include "../core/Game.h"
#include "../core/Locator.h"
#include "../core/EventTask.h"
#include "../assets/assets.h"

const uint8_t MOVE_PACE = 2;
const uint8_t MAX_MOVE_HEIGHT = 4;

class Block: public Sprite, public EventTask {
  private:
    enum State {
      IDLE,
      HIT
    };   

    Direction direction; 

    String _text;

    unsigned long lastMillis = 0;
    State _state = IDLE; 
    State _lastState = IDLE; 
    uint8_t _lastY;
    uint8_t _firstY;
    
    void idle();
    void hit();
    void setTextBlock();

  public:
    Block(int x, int y);
    void setText(String text);
    void init();
    void teardown();
    void update();    
    const char* name();
    void execute(EventType event, Sprite* caller);

};


#endif
