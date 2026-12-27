#include "Emulator.h"

#include <Arduino.h>
#include <esp_eth.h>
#include <esp_event.h>
#include <esp_netif.h>
#include <esp_ota_ops.h>
#include <soc/soc.h>

extern "C" esp_eth_mac_t* esp_eth_mac_new_openeth(const eth_mac_config_t* config);

namespace {

volatile bool gotAddress = false;

// Works around a QEMU bug: resetting its Ethernet card (open_eth_reset) clears the interrupt
// registers without lowering the interrupt line. If a packet was pending at that moment, the
// interrupt then fires for ever and starves the main loop. Masking it first lowers the line.
void IRAM_ATTR silenceEthernet() {
    constexpr uint32_t kBase = 0x3ff69000, kMode = kBase, kInterruptMask = kBase + 8;
    REG_WRITE(kInterruptMask, 0);
    REG_WRITE(kMode, 0xa000);  // its reset value: receiver and transmitter off
}
char fault[16] = "";
volatile uint16_t sensor = 2000;  // a steady, moderately lit room

void readFault() {
    // The data partition is unused by the emulated firmware: one 16-byte name per slot.
    const auto* running = esp_ota_get_running_partition();
    const auto* data = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
    if (!data) return;
    const size_t slot = running->subtype - ESP_PARTITION_SUBTYPE_APP_OTA_0;
    esp_partition_read(data, slot * sizeof fault, fault, sizeof fault);
    fault[sizeof fault - 1] = 0;
    if (static_cast<uint8_t>(fault[0]) == 0xff) fault[0] = 0;
    Serial.printf("[emulator] slot %s, fault '%s'\n", running->label, fault);
}

}  // namespace

namespace emulator {

void startNetwork() {
    readFault();
    silenceEthernet();
    ESP_ERROR_CHECK(esp_netif_init());
    esp_event_loop_create_default();
    esp_netif_config_t config = ESP_NETIF_DEFAULT_ETH();
    esp_netif_t* netif = esp_netif_new(&config);
    eth_mac_config_t macConfig = ETH_MAC_DEFAULT_CONFIG();
    eth_phy_config_t phyConfig = ETH_PHY_DEFAULT_CONFIG();
    phyConfig.phy_addr = 1;
    phyConfig.reset_gpio_num = -1;
    phyConfig.autonego_timeout_ms = 100;
    esp_eth_config_t ethConfig =
        ETH_DEFAULT_CONFIG(esp_eth_mac_new_openeth(&macConfig), esp_eth_phy_new_dp83848(&phyConfig));
    esp_eth_handle_t handle = nullptr;
    ESP_ERROR_CHECK(esp_eth_driver_install(&ethConfig, &handle));
    ESP_ERROR_CHECK(esp_netif_attach(netif, esp_eth_new_netif_glue(handle)));
    esp_event_handler_register(
        IP_EVENT, IP_EVENT_ETH_GOT_IP, [](void*, esp_event_base_t, int32_t, void*) { gotAddress = true; }, nullptr);
    ESP_ERROR_CHECK(esp_eth_start(handle));
}

bool online() { return gotAddress && strcmp(fault, "offline") != 0; }

void misbehave(bool defaults) {
    if (millis() < 1000) return;
    if (strcmp(fault, "crash") == 0) abort();
    if (strcmp(fault, "settings") == 0 && !defaults) abort();
    // Blocked for ever rather than spinning: a busy loop also starves QEMU's own input and output,
    // which then makes the healthy firmware look faulty.
    if (strcmp(fault, "hang") == 0) vTaskDelay(portMAX_DELAY);
}

void setSensor(int reading) { sensor = reading; }

}  // namespace emulator

extern "C" uint16_t analogRead(uint8_t) { return sensor; }
extern "C" void analogReadResolution(uint8_t) {}

// -Wl,--wrap=espShow: the frame is ready, there is just no LED to receive it.
extern "C" void __wrap_espShow(uint8_t, uint8_t*, uint32_t, boolean) {
    if (strcmp(fault, "blind") == 0) vTaskDelay(portMAX_DELAY);
}

// -Wl,--wrap=esp_restart_noos: every restart, crash included, ends up here.
extern "C" void __real_esp_restart_noos();
extern "C" void IRAM_ATTR __wrap_esp_restart_noos() {
    silenceEthernet();
    __real_esp_restart_noos();
}
