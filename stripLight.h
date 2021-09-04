#ifndef STRIPLIGHT_H
#define STRIPLIGHT_H

#include <Adafruit_NeoPixel.h>

class StripLight
{
public:
	StripLight(uint16_t count, uint16_t pin);
	~StripLight();
	void setBrightness(uint8_t value) { if(m_light != nullptr) { m_light->setBrightness(value); } }; // 0 to 255

private:
    Adafruit_NeoPixel* m_light;
	uint16_t m_count;
	uint16_t m_pin;
};

#endif
