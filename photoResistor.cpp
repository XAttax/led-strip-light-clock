#include "photoResistor.h"

#include "Arduino.h"

PhotoResistor::PhotoResistor(uint8_t pin) {
    m_pin = pin;
    m_value = 4096;
}

PhotoResistor::~PhotoResistor() {
    
}

void PhotoResistor::update() {
    m_value = analogRead(m_pin);
}
