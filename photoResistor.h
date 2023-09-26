#ifndef PHOTORESISTOR_H
#define PHOTORESISTOR_H

#include "config.h"
#include "pid.h"

class PhotoResistor
{
public:
	PhotoResistor(uint8_t pin);
	~PhotoResistor();
    void update();
    uint16_t getValue() { return m_value; };
    uint8_t getBrightness() { return m_brightness; };

private:
	uint8_t m_pin;
    uint16_t m_value;
    uint8_t m_brightness;
    PID* m_pid;

    float getTargetBrightness();
};

#endif
