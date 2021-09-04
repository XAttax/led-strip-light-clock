#include <Wire.h>
#include "config.h"
#include "clock.h"
#include "timer.h"
#include "stripLight.h"

Clock* clock;
Timer* timer;
StripLight* ledClock;
StripLight* ledDown;

uint8_t hour;
uint8_t minute;

void setup() {
    Serial.begin(9600);

    clock = new Clock();
    timer = new Timer();
    ledClock = new StripLight(LEDCLOCK_COUNT, LEDCLOCK_PIN);
    ledDown = new StripLight(LEDDOWN_COUNT, LEDDOWN_PIN);
}

void loop() {
    clock->update();
    timer->update();
    
    clock->getHour(hour, minute);

    delay(1000);
}
