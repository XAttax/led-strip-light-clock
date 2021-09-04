#include "timer.h"

Timer::Timer() {
    m_isStarted = false;
    m_seconds = 0;
}

Timer::~Timer() {

}

void Timer::update() {
    if(m_seconds > 0) {
        m_seconds--;
    }
}
