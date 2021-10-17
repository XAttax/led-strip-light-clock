#ifndef CLOCKLIGHT_H
#define CLOCKLIGHT_H

#include "config.h"
#include "stripLight.h"

#include <stdint.h>
#include <time.h>

enum ClockLightMode { CLOCK, TIMER };

class ClockLight : public StripLight
{
public:
	ClockLight();
	~ClockLight();

    void update();
    //void getHour(uint8_t &hour, uint8_t &minute) { hour = m_hour; minute = m_minute; };

private:
};

#endif
