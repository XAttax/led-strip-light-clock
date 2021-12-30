#include "config.h"
#include "photoResistor.h"
#include "clockLight.h"
#include "downLight.h"
#include "controller.h"

PhotoResistor* photoResistor; 
ClockLight* clockLight;
DownLight* downLight;
Controller* controller;

void setup() {
    Serial.begin(9600);
    delay(1000);

    photoResistor = new PhotoResistor(PHOTORESISTOR_PIN);
    clockLight = new ClockLight(LEDCLOCK_COUNT, LEDCLOCK_PIN);
    downLight = new DownLight(LEDDOWN_COUNT, LEDDOWN_PIN);
    controller = new Controller(clockLight, downLight, photoResistor);
}

void loop() {
    photoResistor->update();
    controller->update();
    clockLight->update();

    delay(1000);
}
