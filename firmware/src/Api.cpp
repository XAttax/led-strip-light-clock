#include "Api.h"

#include <Arduino.h>
#include <BuildConfig.h>
#include <WiFi.h>
#include <esp_ota_ops.h>

#include <cmath>

#include "BootGuard.h"

namespace {

constexpr const char* kScenes = "/api/v1/scenes/";

std::string sceneId(httpd_req_t* request) {
    std::string id = request->uri + strlen(kScenes);
    return id.substr(0, id.find('?'));
}

esp_err_t answer(httpd_req_t* request, const char* error) {
    return error ? http::sendError(request, HTTPD_400, error) : http::sendOk(request);
}

float rounded(float value, float precision) { return roundf(value * precision) / precision; }

}  // namespace

void Api::begin(http::Server& server) {
    server.on(HTTP_GET, "/api/v1/state", [this](httpd_req_t* r) { return sendState(r); });
    server.on(HTTP_GET, "/api/v1/crash", [](httpd_req_t* r) {
        JsonDocument doc;
        bootguard::describeLastCrash(doc.to<JsonObject>());
        return http::sendJson(r, doc);
    });
    server.on(HTTP_GET, "/api/v1/scenes", [this](httpd_req_t* r) {
        JsonDocument doc;
        m_model.describeScenes(doc.to<JsonObject>());
        return http::sendJson(r, doc);
    });
    server.on(HTTP_PATCH, "/api/v1/settings", [this](httpd_req_t* r) { return patchSettings(r); });
    server.on(HTTP_PUT, "/api/v1/scenes/*", [this](httpd_req_t* r) { return putScene(r); });
    server.on(HTTP_DELETE, "/api/v1/scenes/*", [this](httpd_req_t* r) { return deleteScene(r); });
    server.on(HTTP_PUT, "/api/v1/calibration", [this](httpd_req_t* r) { return putCalibration(r); });
    server.on(HTTP_POST, "/api/v1/calibration/light", [this](httpd_req_t* r) { return lightBox(r); });
}

esp_err_t Api::sendState(httpd_req_t* request) {
    JsonDocument doc;
    doc["version"] = FIRMWARE_VERSION;
    doc["uptime"] = millis() / 1000;
    doc["paired"] = m_access.knows(request);

    const time_t now = time(nullptr);
    struct tm local {};
    localtime_r(&now, &local);
    char text[32];
    strftime(text, sizeof text, "%Y-%m-%dT%H:%M:%S%z", &local);
    doc["time"] = text;

    m_model.describeSettings(doc["settings"].to<JsonObject>(), m_display.room());
    m_timer.describe(doc["timer"].to<JsonObject>());
    doc["boxesMapped"] = m_model.boxesMapped();
    doc["saved"] = m_model.saved();

    const Display::Status status = m_display.status();
    JsonObject light = doc["light"].to<JsonObject>();
    light["sensor"] = status.sensor;
    light["brightness"] = rounded(status.level * 255, 10);
    light["room"] = m_display.roomName();
    light["amps"] = rounded(status.digitAmps, 100);
    light["limited"] = status.limited;

    JsonObject drawing = doc["drawing"].to<JsonObject>();
    drawing["images"] = status.images;
    drawing["averageMs"] = rounded(status.averageMs, 10);
    drawing["worstMs"] = rounded(status.worstMs, 10);

    JsonObject wifi = doc["wifi"].to<JsonObject>();
    wifi["ip"] = WiFi.localIP().toString();
    wifi["mac"] = WiFi.macAddress();
    wifi["rssi"] = WiFi.RSSI();

    JsonObject memory = doc["memory"].to<JsonObject>();
    memory["free"] = ESP.getFreeHeap();
    memory["lowest"] = ESP.getMinFreeHeap();
    memory["largestBlock"] = ESP.getMaxAllocHeap();
    JsonObject stacks = memory["freeStack"].to<JsonObject>();  // the least there has ever been
    stacks["display"] = status.freeStack;
    stacks["http"] = uxTaskGetStackHighWaterMark(nullptr);
    stacks["loop"] = uxTaskGetStackHighWaterMark(xTaskGetHandle("loopTask"));

    bootguard::describe(doc["boot"].to<JsonObject>());
    return http::sendJson(request, doc);
}

esp_err_t Api::patchSettings(httpd_req_t* request) {
    JsonDocument body;
    if (!m_access.granted(request) || !http::readJson(request, body)) return ESP_OK;
    if (const char* error = m_model.patchSettings(body.as<JsonVariantConst>(), m_display.room())) {
        return http::sendError(request, HTTPD_400, error);
    }
    JsonDocument doc;
    m_model.describeSettings(doc.to<JsonObject>(), m_display.room());
    return http::sendJson(request, doc);
}

esp_err_t Api::putScene(httpd_req_t* request) {
    JsonDocument body;
    if (!m_access.granted(request) || !http::readJson(request, body)) return ESP_OK;
    return answer(request, m_model.saveScene(sceneId(request).c_str(), body.as<JsonVariantConst>()));
}

esp_err_t Api::deleteScene(httpd_req_t* request) {
    if (!m_access.granted(request)) return ESP_OK;
    return answer(request, m_model.removeScene(sceneId(request).c_str()));
}

esp_err_t Api::putCalibration(httpd_req_t* request) {
    JsonDocument body;
    if (!m_access.granted(request) || !http::readJson(request, body)) return ESP_OK;
    if (body["order"].isUnbound()) return http::sendError(request, HTTPD_400, "order is missing");
    const char* error = m_model.setBoxOrder(body["order"]);
    if (!error) m_solo = -1;
    return answer(request, error);
}

esp_err_t Api::lightBox(httpd_req_t* request) {
    JsonDocument body;
    if (!m_access.granted(request) || !http::readJson(request, body)) return ESP_OK;
    const int led = body["led"] | -2;
    if (led < -1 || led >= geometry::kBoxes) return http::sendError(request, HTTPD_400, "led: 0 to 13, or -1 to stop");
    m_solo = led;
    m_soloAt = millis();
    return http::sendOk(request);
}
