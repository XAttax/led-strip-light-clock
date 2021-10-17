#ifndef PHOTORESISTOR_H
#define PHOTORESISTOR_H

#include "config.h"

class PhotoResistor
{
public:
	PhotoResistor(uint8_t pin);
	~PhotoResistor();
    void update();
    int getValue() { return m_value; };

private:
	uint8_t m_pin;
    int m_value;
};

#endif
