#include <Arduino.h>
#include <ArduinoJson.h>
#include <BuildConfig.h>
#include <LocalTime.h>
#include <WiFi.h>
#include <esp_ota_ops.h>
#include <esp_task_wdt.h>
#ifdef EMULATED
#include <Emulator.h>
#endif

#include "BootGuard.h"
#include "Display.h"
#include "FirmwareUpdate.h"
#include "Http.h"
#include "Network.h"

namespace {

#ifdef EMULATED
constexpr uint32_t kWatchdogSeconds = 8;
#else
constexpr uint32_t kWatchdogSeconds = 15;
#endif

http::Server server;
Network network;
FirmwareUpdate firmwareUpdate;
Display display;

esp_err_t sendState(httpd_req_t* request) {
    JsonDocument doc;
    doc["version"] = FIRMWARE_VERSION;
    doc["uptime"] = millis() / 1000;

    const time_t now = time(nullptr);
    struct tm local {};
    localtime_r(&now, &local);
    char text[32];
    strftime(text, sizeof text, "%Y-%m-%dT%H:%M:%S%z", &local);
    doc["time"] = text;

    JsonObject light = doc["light"].to<JsonObject>();
    light["sensor"] = lroundf(display.ambient().reading());
    light["brightness"] = display.brightness();
    light["night"] = display.ambient().night();

    JsonObject wifi = doc["wifi"].to<JsonObject>();
    wifi["ip"] = WiFi.localIP().toString();
    wifi["mac"] = WiFi.macAddress();
    wifi["rssi"] = WiFi.RSSI();

    JsonObject memory = doc["memory"].to<JsonObject>();
    memory["free"] = ESP.getFreeHeap();
    memory["lowest"] = ESP.getMinFreeHeap();
    memory["largestBlock"] = ESP.getMaxAllocHeap();

    bootguard::describe(doc["boot"].to<JsonObject>());

    JsonObject board = doc["board"].to<JsonObject>();
    board["chip"] = ESP.getChipModel();
    board["revision"] = ESP.getChipRevision();
    board["flash"] = ESP.getFlashChipSize();
    JsonArray partitions = board["partitions"].to<JsonArray>();
    for (auto it = esp_partition_find(ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, nullptr); it;
         it = esp_partition_next(it)) {
        const esp_partition_t* p = esp_partition_get(it);
        JsonObject entry = partitions.add<JsonObject>();
        entry["label"] = String(p->label);
        entry["address"] = p->address;
        entry["size"] = p->size;
    }
    return http::sendJson(request, doc);
}

esp_err_t sendCrash(httpd_req_t* request) {
    JsonDocument doc;
    bootguard::describeLastCrash(doc.to<JsonObject>());
    return http::sendJson(request, doc);
}

}  // namespace

void setup() {
    Serial.begin(115200);
    esp_task_wdt_init(kWatchdogSeconds, true);
    enableLoopWDT();

    display.begin();
    network.begin();
    server.begin();
    server.on(HTTP_GET, "/api/v1/state", sendState);
    server.on(HTTP_GET, "/api/v1/crash", sendCrash);
    network.serve(server);
    firmwareUpdate.begin(server);
    configTzTime(kTimezone, "pool.ntp.org", "time.google.com");
}

void loop() {
#ifdef EMULATED
    emulator::misbehave();
#endif
    network.loop();
    firmwareUpdate.loop();
    display.loop();
    bootguard::loop(network.online(), network.setupInUse());
    delay(2);
}
