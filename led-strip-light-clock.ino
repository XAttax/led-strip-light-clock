#include "config.h"
#include "photoResistor.h"
#include "clockLight.h"
//#include "downLight.h"
#include "controller.h"

PhotoResistor* photoResistor; 
ClockLight* clockLight;
//DownLight* downLight;
Controller* controller;

/*void onClockLightChange(ClockLightMode mode, Light number[4]) {
    
}

void onDownLightChange(Light lights[14]) {

}*/

void setup() {
    Serial.begin(9600);
    delay(1000);

    photoResistor = new PhotoResistor(PHOTORESISTOR_PIN);
    clockLight = new ClockLight(LEDCLOCK_COUNT, LEDCLOCK_PIN);
    //downLight = new DownLight(LEDDOWN_COUNT, LEDDOWN_PIN);
    controller = new Controller(/*&onClockLightChange, &onDownLightChange*/);
}

void loop() {
    photoResistor->update();
    controller->update();
    clockLight->update();

    //Serial.println(photoResistor->getValue());

    delay(1000);
}