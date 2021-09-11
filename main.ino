#include "config.h"
#include "clock.h"
#include "downLight.h"

Clock* clock;
DownLight* downLight;

void setup() {
    Serial.begin(9600);

    clock = new Clock(LEDCLOCK_COUNT, LEDCLOCK_PIN);
    downLight = new DownLight(LEDDOWN_COUNT, LEDDOWN_PIN);
}

void loop() {
    clock->update();

    delay(1000);
}
