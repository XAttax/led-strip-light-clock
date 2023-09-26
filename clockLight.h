#ifndef CLOCKLIGHT_H
#define CLOCKLIGHT_H

#include "config.h"
#include "PhotoResistor.h"
#include "stripLight.h"
#include <stdint.h>
#include <time.h>

enum ClockLightMode { CLOCK, TIMER, CUSTOM };

struct LightNumber {
    bool enabled;
    uint32_t color;
    uint8_t value;
};

class ClockLight : public StripLight
{
public:
	ClockLight(uint16_t count, uint16_t pin);
	~ClockLight();

    void update();
	void displayDigit(uint8_t position);
    ClockLightMode getMode() { return m_mode; };
    LightNumber* getNumbers() { return m_numbers; }

private:
    ClockLightMode m_mode;
    LightNumber m_numbers[4];
    bool m_leadingZero;
	
	static const uint8_t NB_LEDS_PER_SEGMENT;
	static const uint8_t NB_LEDS_PER_NUMBER;
};

#endif
