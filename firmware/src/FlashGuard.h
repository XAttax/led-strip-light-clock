#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

// While the flash is written, the ESP32 cannot run the interrupt that feeds the LEDs, and an image
// sent at that moment would be garbled. Whoever writes to flash or lights the LEDs takes this first.
class FlashGuard {
public:
    explicit FlashGuard(TickType_t wait = portMAX_DELAY) : m_held(take(wait)) {}
    ~FlashGuard() {
        if (m_held) release();
    }
    FlashGuard(const FlashGuard&) = delete;
    FlashGuard& operator=(const FlashGuard&) = delete;

    explicit operator bool() const { return m_held; }

    static bool take(TickType_t wait = portMAX_DELAY) { return xSemaphoreTake(handle(), wait) == pdTRUE; }
    static void release() { xSemaphoreGive(handle()); }

private:
    static SemaphoreHandle_t handle() {
        static const SemaphoreHandle_t mutex = xSemaphoreCreateMutex();
        return mutex;
    }
    const bool m_held;
};
