#pragma once

#include <algorithm>
#include <cstdint>

// The kitchen timer. Times are in milliseconds since startup, which wraps around after 49 days.
class Countdown {
public:
    enum class State : uint8_t { Idle, Running, Paused, Done };

    static constexpr uint32_t kMostSeconds = 24 * 3600 - 1;
    static constexpr uint32_t kDoneMs = 60'000;  // the clock says that it is over for one minute

    struct View {
        State state = State::Idle;
        uint32_t durationMs = 0;  // the whole countdown, extra minutes included
        uint32_t leftMs = 0;
    };

    void start(uint32_t seconds, uint32_t now) {
        m_state = State::Running;
        m_duration = std::min(seconds, kMostSeconds) * 1000;
        m_mark = now + m_duration;
    }

    void stop() { m_state = State::Idle; }

    // These return false when there is nothing to change.
    bool pause(uint32_t now) {
        update(now);
        if (m_state != State::Running) return false;
        m_left = m_mark - now;
        m_state = State::Paused;
        return true;
    }

    bool resume(uint32_t now) {
        if (m_state != State::Paused) return false;
        m_mark = now + m_left;
        m_state = State::Running;
        return true;
    }

    // Once the time is up, it starts again with what is added.
    bool add(uint32_t seconds, uint32_t now) {
        update(now);
        if (m_state == State::Idle) return false;
        if (m_state == State::Done) {
            start(seconds, now);
            return true;
        }
        const uint32_t left = view(now).leftMs;
        const uint32_t more = std::min(seconds * 1000, kMostSeconds * 1000 - left);
        m_duration = std::min(m_duration + more, kMostSeconds * 1000);
        if (m_state == State::Paused) m_left += more;
        else m_mark += more;
        return true;
    }

    // To be called often. True when the time is up, and later when the clock goes back to the time.
    bool update(uint32_t now) {
        if (m_state == State::Running && reached(m_mark, now)) {
            m_state = State::Done;
            m_mark += kDoneMs;
            return true;
        }
        if (m_state == State::Done && reached(m_mark, now)) {
            m_state = State::Idle;
            return true;
        }
        return false;
    }

    View view(uint32_t now) const {
        if (m_state == State::Idle) return {};
        uint32_t left = 0;
        if (m_state == State::Paused) left = m_left;
        else if (m_state == State::Running && !reached(m_mark, now)) left = m_mark - now;
        return {m_state, m_duration, left};
    }

private:
    static bool reached(uint32_t mark, uint32_t now) { return static_cast<int32_t>(now - mark) >= 0; }

    State m_state = State::Idle;
    uint32_t m_duration = 0;
    uint32_t m_mark = 0;  // when it ends (Running), or when the clock goes back to the time (Done)
    uint32_t m_left = 0;  // Paused
};
