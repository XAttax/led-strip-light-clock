#include "pid.h"

PID::PID(float kp, float ki, float kd) : m_kp(kp), m_ki(ki), m_kd(kd) {
    m_input = 0;
    m_target = 0;
    m_error = 0;
    m_previousError = 0;
    m_sumErrors = 0;
    m_output = 0;
}

PID::~PID() {
}

void PID::update() {
    m_error = m_target-m_input;

    // Proportional
    m_output = m_kp*m_error;
    // Integral
    m_output += m_ki*m_sumErrors;
    // Derivative
    m_output += m_kd*(m_error-m_previousError);

    m_previousError = m_error;
    m_sumErrors += m_error;
}

void PID::setTarget(float target) {
    m_target = target;
    m_previousError = 0;
    m_sumErrors = 0;
}
