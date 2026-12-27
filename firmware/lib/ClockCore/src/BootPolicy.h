#pragma once

#include <cstdint>

// Decides when a firmware is trusted and when the clock must go back to the previous one.
// The board has no reachable USB port: this logic is what keeps a bad update recoverable.
namespace bootpolicy {

enum class Reset : uint8_t { Normal, Crash, Brownout };
enum class Action : uint8_t { Continue, Confirm, Rollback };

constexpr uint8_t kMaxCrashes = 3;
constexpr uint32_t kHealthyAfterMs = 60'000;
constexpr uint32_t kOnlineDeadlineMs = 5 * 60'000;

struct State {
    uint8_t crashes = 0;      // consecutive crashes, kept across restarts
    bool confirmed = false;   // this firmware already proved that it works
};

// Called once per start, before anything else.
inline Action onBoot(State& state, Reset reset) {
    // A brownout blames the firmware only while it is on trial: later on, it is the power supply.
    const bool failed = reset == Reset::Crash || (reset == Reset::Brownout && !state.confirmed);
    if (failed && ++state.crashes >= kMaxCrashes) {
        state.crashes = 0;
        return Action::Rollback;
    }
    return Action::Continue;
}

// Called continuously. `setupInUse`: someone is typing new Wi-Fi credentials, do not cut them off.
inline Action onTick(State& state, uint32_t uptimeMs, bool online, bool setupInUse) {
    if (uptimeMs < kHealthyAfterMs) return Action::Continue;
    state.crashes = 0;
    if (state.confirmed) return Action::Continue;
    if (online) {
        state.confirmed = true;
        return Action::Confirm;
    }
    if (uptimeMs >= kOnlineDeadlineMs && !setupInUse) return Action::Rollback;
    return Action::Continue;
}

}  // namespace bootpolicy
