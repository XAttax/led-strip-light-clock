#ifndef CLOCK_H
#define CLOCK_H

#include "stripLight.h"

#include "config.h"
#include <Wire.h>
#include <DS3231.h>

class Clock : public StripLight
{
public:
	Clock(uint16_t count, uint16_t pin);
	~Clock();

    void update();
    void getHour(uint8_t &hour, uint8_t &minute) { hour = m_hour; minute = m_minute; };

private:
    void checkTimeChange();
    void displayClock();

    DS3231 m_clock;
    DateTime m_datetime;

    bool m_century = false;
    bool m_h12Flag;
    bool m_pmFlag;
    bool m_preventTimeChange = false;

    byte m_prevDate;
    byte m_year;
    byte m_month;
    byte m_date;
    byte m_hour;
    byte m_minute;
};

#endif
