#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>

class Timer
{
public:
	Timer();
	~Timer();

    void update();
    void start() { m_isStarted = true; };
    void pause() { m_isStarted = false; };
    bool isStarted() { return m_isStarted; };
    void setSeconds(uint16_t seconds) { m_seconds = seconds; };
    uint16_t getSeconds() { return m_seconds; };

private:
    uint16_t m_seconds;
    bool m_isStarted;
};

#endif
