#pragma once

#include <ArduinoJson.h>

// Returns to the previous firmware when the current one crashes repeatedly or never gets online.
// It starts by itself, before setup(). The rules live in ClockCore/BootPolicy.h.
namespace bootguard {

// Call on every loop. `setupInUse`: someone is entering Wi-Fi credentials.
void loop(bool online, bool setupInUse);

// True once this firmware has proved that it works. Until then the other slot holds the only
// known good firmware, and must not be overwritten.
bool confirmed();

// How many times in a row this firmware has just crashed.
int recentCrashes();

void describe(JsonObject out);
void describeLastCrash(JsonObject out);

}  // namespace bootguard
