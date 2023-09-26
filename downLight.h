#ifndef DOWNLIGHT_H
#define DOWNLIGHT_H

#include "stripLight.h"

#include "config.h"

class DownLight : public StripLight
{
public:
	DownLight(uint16_t count, uint16_t pin);
	~DownLight();

	uint32_t* getColors() { return m_colors; };
	void display();
	void set(uint8_t index, uint32_t color);

private:
	uint32_t m_colors[14];
};

#endif
