#include "mario.h"

//***********************************************************************************
Mario::Mario(int x, int y) 
{
  _x = x;
  _y = y;
  _startX = x;
  _startY = y;
  _width = MARIO_IDLE_SIZE[0];
  _height = MARIO_IDLE_SIZE[1];
  _sprite = MARIO_IDLE;
}
//***********************************************************************************
void Mario::move(Direction dir, int times) 
{
  
  if (dir == RIGHT) 
     {
     _x += MARIO_PACE;
     } 
  else if (dir == LEFT) 
     {
     _x -= MARIO_PACE;
     }  

}
//***********************************************************************************
void Mario::jump() 
{
  if (_state != JUMPING && (millis() - lastMillis > 500) ) 
    {
    // Serial.println("Jump - Start");

    _lastState = _state;
    _state = JUMPING;

    Locator::getDisplay()->fillRect(_x, _y, _width, _height, SKY_COLOR);
    
    _width =  MARIO_JUMP_SIZE[0];
    _height = MARIO_JUMP_SIZE[1];
    _sprite = MARIO_JUMP;

    direction = UP;

    _lastY = _y;
    _lastX = _x;
    }  
}
//***********************************************************************************
void Mario::walk(Direction dir)
{
  if (_state == IDLE)
  {
    _lastState = _state;
    _state = WALKING;
    direction = dir;
    _walkStartX = _x;
    _walkStartY = _y;
    _walkFrame = false;
  }
}
//***********************************************************************************
void Mario::idle()
{
  if (_state != IDLE) 
    {
    // Serial.println("Idle - Start");

    _lastState = _state;
    _state = IDLE;

    Locator::getDisplay()->fillRect(_x, _y, _width, _height, SKY_COLOR);

    _width = MARIO_IDLE_SIZE[0];
    _height = MARIO_IDLE_SIZE[1];
    _sprite = MARIO_IDLE;
    }
}
//***********************************************************************************
void Mario::init() 
{
  _x = _startX;
  _y = _startY;
  _state = IDLE;
  _lastState = IDLE;
  _width = MARIO_IDLE_SIZE[0];
  _height = MARIO_IDLE_SIZE[1];
  _sprite = MARIO_IDLE;
  if (Locator::getEventBus()) {
    Locator::getEventBus()->subscribe(this);
  }
  if (Locator::getDisplay()) {
    Locator::getDisplay()->drawRGBBitmap(_x, _y, MARIO_IDLE, MARIO_IDLE_SIZE[0], MARIO_IDLE_SIZE[1]);
  }
}

void Mario::teardown()
{
  if (Locator::getEventBus()) {
    Locator::getEventBus()->unsubscribe(this);
  }
  _x = _startX;
  _y = _startY;
  _state = IDLE;
  _lastState = IDLE;
}
//***********************************************************************************
void Mario::update() 
{
  
  if (_state == IDLE && _state != _lastState) 
    {
    Locator::getDisplay()->drawRGBBitmap(_x, _y, MARIO_IDLE, MARIO_IDLE_SIZE[0], MARIO_IDLE_SIZE[1]);
    _lastState = _state;
    } 
  else if (_state == WALKING)
    {
    if (millis() - lastMillis >= 150)
      {
      _walkFrame = !_walkFrame;
      int bobY = _walkStartY - (_walkFrame ? 2 : 0);
      Locator::getDisplay()->fillRect(_x, _y, _width, _height, SKY_COLOR);
      _y = bobY;
      if (direction == RIGHT)
        {
        _x += MARIO_PACE;
        if (_x >= _walkStartX + MARIO_WALK_DISTANCE) direction = LEFT;
        }
      else
        {
        _x -= MARIO_PACE;
        if (_x <= _walkStartX)
          {
          _x = _walkStartX;
          _y = _walkStartY;
          idle();
          }
        }
      if (_state == WALKING)
        Locator::getDisplay()->drawRGBBitmap(_x, _y, MARIO_IDLE, MARIO_IDLE_SIZE[0], MARIO_IDLE_SIZE[1]);
      lastMillis = millis();
      }
    }
  else if (_state == JUMPING)
    {
    if (millis() - lastMillis >= 50)
      {
      //Serial.println(_y);      
      Locator::getDisplay()->fillRect(_x, _y, _width, _height, SKY_COLOR);     
      _y = _y + (MARIO_PACE * (direction == UP ? -1 : 1));
      Locator::getDisplay()->drawRGBBitmap(_x, _y, _sprite, _width, _height);      
      Locator::getEventBus()->broadcast(MOVE, this);
     
      if (floor(_lastY - _y) >= MARIO_JUMP_HEIGHT) 
        {
        direction = DOWN;
        }

      if (_y+_height >= 56) 
        {
        idle();
        }

      lastMillis = millis();
      }// End if Millis

    }// End Else If
}// End update
//***********************************************************************************
void Mario::execute(EventType event, Sprite* caller) 
{
  if (event == EventType::COLLISION) 
    {
    //Serial.println("MARIO - Collision detected");
    direction = DOWN;
    }
}
//***********************************************************************************
const char* Mario::name() 
{
  return "MARIO";
}
//***********************************************************************************
