#include "BootGuard.h"

#include <Arduino.h>
#include <BootPolicy.h>
#include <BuildConfig.h>
#include <Preferences.h>
#include <esp_core_dump.h>
#include <esp_ota_ops.h>

#include <memory>

namespace {

constexpr const char* kStore = "bootguard";
constexpr const char* kCrashes = "crashes";
constexpr const char* kConfirmedSlot = "confirmed";  // flash address of the last trusted firmware
constexpr const char* kLastRollback = "rollback";

#ifdef EMULATED
constexpr uint32_t kTimeScale = 10;  // the real durations are covered by the native tests
#else
constexpr uint32_t kTimeScale = 1;
#endif

bootpolicy::State state;
esp_reset_reason_t resetReason = ESP_RST_UNKNOWN;
uint8_t crashesAtBoot = 0;

const char* resetName(esp_reset_reason_t reason) {
    switch (reason) {
        case ESP_RST_POWERON: return "power-on";
        case ESP_RST_SW: return "restart";
        case ESP_RST_PANIC: return "crash";
        case ESP_RST_INT_WDT: return "interrupt-watchdog";
        case ESP_RST_TASK_WDT: return "task-watchdog";
        case ESP_RST_WDT: return "watchdog";
        case ESP_RST_BROWNOUT: return "brownout";
        default: return "other";
    }
}

bootpolicy::Reset classify(esp_reset_reason_t reason) {
    switch (reason) {
        case ESP_RST_PANIC:
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT: return bootpolicy::Reset::Crash;
        case ESP_RST_BROWNOUT: return bootpolicy::Reset::Brownout;
        default: return bootpolicy::Reset::Normal;
    }
}

void storeCrashes(uint8_t value) {
    Preferences store;
    store.begin(kStore, false);
    if (store.getUChar(kCrashes, 0) != value) store.putUChar(kCrashes, value);
    store.end();
}

void rollback(const char* why) {
    const esp_partition_t* previous = esp_ota_get_next_update_partition(nullptr);
    Preferences store;
    store.begin(kStore, false);
    store.putUChar(kCrashes, 0);
    store.putUInt(kConfirmedSlot, previous->address);  // it had to be confirmed to receive this update
    store.putString(kLastRollback, String(FIRMWARE_VERSION " ") + why);
    store.end();

    // Selects the other slot, after checking that it holds a valid image. This works whatever
    // the age of the bootloader, unlike the rollback built into ESP-IDF.
    if (esp_ota_set_boot_partition(previous) == ESP_OK) {
        Serial.printf("[bootguard] %s: back to the previous firmware\n", why);
        Serial.flush();
        esp_restart();
    }
    Serial.printf("[bootguard] %s, but there is no previous firmware to return to\n", why);
}

void onBoot() {
    Preferences store;
    store.begin(kStore, false);
    state.crashes = store.getUChar(kCrashes, 0);
    state.confirmed = store.getUInt(kConfirmedSlot, 0) == esp_ota_get_running_partition()->address;
    store.end();

    resetReason = esp_reset_reason();
    const uint8_t before = state.crashes;
    const auto action = bootpolicy::onBoot(state, classify(resetReason));
    if (action == bootpolicy::Action::Rollback) rollback(resetName(resetReason));
    crashesAtBoot = state.crashes;
    if (state.crashes != before) storeCrashes(state.crashes);

    // Coming back after a rollback: tell the bootloader at once that this firmware is no longer
    // on trial, or a single hiccup would send the clock back to the bad one.
    if (state.confirmed) esp_ota_mark_app_valid_cancel_rollback();
}

}  // namespace

// Hooks of the Arduino core. The first one tells a recent bootloader to keep this firmware on
// trial until we confirm it: that covers crashes happening even before onBoot().
extern "C" bool verifyRollbackLater() { return true; }
extern "C" void initVariant() { onBoot(); }

namespace bootguard {

void loop(bool online, bool setupInUse) {
    const uint8_t before = state.crashes;
    const auto action = bootpolicy::onTick(state, millis() * kTimeScale, online, setupInUse);
    if (state.crashes != before) storeCrashes(state.crashes);

    if (action == bootpolicy::Action::Confirm) {
        Preferences store;
        store.begin(kStore, false);
        store.putUInt(kConfirmedSlot, esp_ota_get_running_partition()->address);
        store.end();
        esp_ota_mark_app_valid_cancel_rollback();
        Serial.println("[bootguard] firmware confirmed");
    } else if (action == bootpolicy::Action::Rollback) {
        rollback("never got online");
        state.confirmed = true;  // nothing to return to: stop trying
    }
}

bool confirmed() { return state.confirmed; }

int recentCrashes() { return crashesAtBoot; }

void describe(JsonObject out) {
    out["resetReason"] = resetName(resetReason);
    out["crashesAtBoot"] = crashesAtBoot;
    out["confirmed"] = state.confirmed;
    out["slot"] = esp_ota_get_running_partition()->label;

    Preferences store;
    store.begin(kStore, true);
    const String last = store.getString(kLastRollback, "");
    store.end();
    if (last.length()) out["lastRollback"] = last;
}

void describeLastCrash(JsonObject out) {
    std::unique_ptr<esp_core_dump_summary_t> dump(new esp_core_dump_summary_t{});
    if (esp_core_dump_image_check() != ESP_OK || esp_core_dump_get_summary(dump.get()) != ESP_OK) {
        out["found"] = false;
        return;
    }
    out["found"] = true;
    out["task"] = String(dump->exc_task);
    out["pc"] = String(dump->exc_pc, HEX);
    out["cause"] = dump->ex_info.exc_cause;
    char sha[9] = {};
    memcpy(sha, dump->app_elf_sha256, 8);
    out["elf"] = String(sha);
    JsonArray trace = out["backtrace"].to<JsonArray>();
    for (uint32_t i = 0; i < dump->exc_bt_info.depth && i < 16; i++) trace.add(String(dump->exc_bt_info.bt[i], HEX));
}

}  // namespace bootguard
