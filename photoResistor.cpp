#include "photoResistor.h"

#include "Arduino.h"

PhotoResistor::PhotoResistor(uint8_t pin) {
    m_pin = pin;
    
    m_value = 0;
    m_brightness = 30;
    m_pid = new PID(BRIGHTNESS_PID_P, BRIGHTNESS_PID_I, BRIGHTNESS_PID_D);
}

PhotoResistor::~PhotoResistor() {
    delete m_pid;
}

void PhotoResistor::update() {
    m_value = analogRead(m_pin);

    /*m_pid->setInput(m_brightness);
    m_pid->setTarget(getTargetBrightness());
    m_pid->update();*/

    //m_brightness = (uint8_t)constrain(m_pid->getOutput(), BRIGHTNESS_MIN, BRIGHTNESS_MAX);
    m_brightness = (uint8_t)constrain(getTargetBrightness(), BRIGHTNESS_MIN, BRIGHTNESS_MAX);
}

float PhotoResistor::getTargetBrightness() {
    // Sigmoid function
    return (((BRIGHTNESS_MAX - BRIGHTNESS_MIN) / (1 + exp(0.003f*(m_value-((PHOTORESISTOR_MAX_VALUE-PHOTORESISTOR_MIN_VALUE)/2))))) + BRIGHTNESS_MIN);
}
