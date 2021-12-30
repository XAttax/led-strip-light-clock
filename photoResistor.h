#ifndef PHOTORESISTOR_H
#define PHOTORESISTOR_H

#include "config.h"

class PhotoResistor
{
public:
	PhotoResistor(uint8_t pin);
	~PhotoResistor();
    void update();
    uint16_t getValue() { return m_value; };

private:
	uint8_t m_pin;
    uint16_t m_value;
};

#endif
