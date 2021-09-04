#include "clock.h"

Clock::Clock() {
    Wire.begin();
}

Clock::~Clock() {

}

void Clock::update() {
    m_prevDate = m_date;

    m_year = m_clock.getYear();
    m_month = m_clock.getMonth(m_century);
    m_date = m_clock.getDate();
    m_hour = m_clock.getHour(m_h12Flag, m_pmFlag);
    m_minute = m_clock.getMinute();

    if(m_prevDate != m_date) {
        m_preventTimeChange = false;
    }

    checkTimeChange();
}

void Clock::checkTimeChange() {
    if(m_preventTimeChange)
        return;

    if(m_month == 3 && m_hour == 2 && m_minute == 0 && m_date == 31 - ((5 + m_year + (m_year >> 2)) % 7)) {
        // Passage à l'heure d'été
        m_hour++;
        m_clock.setHour(m_hour);
        m_preventTimeChange = true;
    }
    else if(m_month == 10 && m_hour == 3 && m_minute == 0 && m_date == 31 - ((2 + m_year + (m_year >> 2)) % 7)) {
        // Passage à l'heure d'hiver
        m_hour--;
        m_clock.setHour(m_hour);
        m_preventTimeChange = true;
    }
}
