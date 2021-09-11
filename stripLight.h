#ifndef STRIPLIGHT_H
#define STRIPLIGHT_H

#include <Adafruit_NeoPixel.h>

class StripLight
{
public:
	StripLight(uint16_t count, uint16_t pin);
	~StripLight();
	void clear() { m_light->clear(); }
	void setBrightness(uint8_t value) { m_light->setBrightness(value); }; // 0 to 255
	void displayDigit(uint8_t digit, uint8_t position, uint32_t color);
	void set(uint8_t index, uint32_t color) { m_light->fill(color, index, 1); }

private:
    Adafruit_NeoPixel* m_light;
	uint16_t m_count;
	uint16_t m_pin;
};

#endif
