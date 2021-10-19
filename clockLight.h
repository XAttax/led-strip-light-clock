#ifndef CLOCKLIGHT_H
#define CLOCKLIGHT_H

#include "config.h"
#include "stripLight.h"

#include <stdint.h>
#include <time.h>

enum ClockLightMode { CLOCK, TIMER };

struct LightNumber {
    uint32_t color;
    uint8_t value;
};

class ClockLight : public StripLight
{
public:
	ClockLight(uint16_t count, uint16_t pin);
	~ClockLight();

    void update();
	void displayDigit(uint8_t digit, uint8_t position, uint32_t color);

private:
    bool m_leadingZero;
    LightNumber m_numbers[4];
};

#endif
