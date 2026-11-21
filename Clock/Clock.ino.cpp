# 1 "/tmp/tmp0vx2bybi"
#include <Arduino.h>
# 1 "/home/dadmin/Documents/Workspace/personal/MatrixClock/Clock/Clock.ino"
# 17 "/home/dadmin/Documents/Workspace/personal/MatrixClock/Clock/Clock.ino"
#include "src/app/ClockApp.h"
void setup();
void loop();
#line 19 "/home/dadmin/Documents/Workspace/personal/MatrixClock/Clock/Clock.ino"
void setup()
{
  clockApp.begin();
}

void loop()
{

  vTaskDelete(nullptr);
}