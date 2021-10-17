#ifndef LIGHT_H
#define LIGHT_H

#include <stdint.h>
#include <FastLED.h>

struct Light {
	uint32_t color;
	bool enabled;
};

class StripLight
{
public:
	StripLight();
	~StripLight();
	void clear(uint8_t start, uint8_t end);
	void clear() { clear(0, sizeof(uint8_t)); }
	void setBrightness(uint8_t value); // 0 to 255
	void displayDigit(uint8_t digit, uint8_t position, uint32_t color);
	void set(uint8_t index, uint32_t color) { m_leds[index] = CRGB(color); }

protected:
    CRGB m_leds[sizeof(uint8_t)]; // Max 256 leds per pin

private:
	static const uint8_t NB_LEDS_PER_SEGMENT;
	static const uint8_t NB_LEDS_PER_NUMBER;
};

#endif
