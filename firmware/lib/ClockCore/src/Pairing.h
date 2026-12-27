#pragma once

#include <cstdint>

// To pair a phone, the clock shows a 4-digit code, that must be typed in the app: only someone who
// can see the clock can take control of it.
class Pairing {
public:
    static constexpr uint32_t kLifeMs = 60'000;
    static constexpr int kAttempts = 5;

    enum class Result : uint8_t { Accepted, Wrong, Closed };

    // Asking again while a code is shown keeps the same one. After 5 wrong guesses, the clock refuses
    // to show another code until the minute is over: guessing would take days, in full view.
    bool open(uint32_t random, uint32_t now) {
        if (active(now)) return true;
        if (m_exhausted && now - m_openedAt < kLifeMs) return false;
        m_code = static_cast<int>(random % 10000);
        m_openedAt = now;
        m_attempts = kAttempts;
        m_exhausted = false;
        return true;
    }

    bool active(uint32_t now) const { return m_attempts > 0 && now - m_openedAt < kLifeMs; }
    int code() const { return m_code; }
    float timeLeft(uint32_t now) const {  // 1..0
        return active(now) ? 1 - (now - m_openedAt) / static_cast<float>(kLifeMs) : 0;
    }

    Result submit(int code, uint32_t now) {
        if (!active(now)) return Result::Closed;
        if (code == m_code) {
            m_attempts = 0;  // single use
            return Result::Accepted;
        }
        m_exhausted = --m_attempts == 0;
        return m_exhausted ? Result::Closed : Result::Wrong;
    }

private:
    int m_code = 0;
    uint32_t m_openedAt = 0;
    int m_attempts = 0;
    bool m_exhausted = false;
};
