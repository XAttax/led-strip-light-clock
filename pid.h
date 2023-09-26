#ifndef PID_H
#define PID_H

class PID
{
public:
	PID(float kp, float ki, float kd);
	~PID();

    void update();

    void setPID(float kp, float ki, float kd) { m_kp = kp; m_ki = ki; m_kd = kd; };
    void setInput(float input) { m_input = input; };
    void setTarget(float target);
    float getTarget() { return m_target; };
    float getOutput() { return m_output; };

private:
    float m_input; // From sensor
    float m_target;
    float m_kp, m_ki, m_kd;
    float m_error, m_previousError, m_sumErrors;
    float m_output; // Correction
};

#endif
