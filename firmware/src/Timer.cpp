#include "Timer.h"

#include <Arduino.h>

namespace {

constexpr const char* kPath = "/api/v1/timer";
constexpr const char* kStates[] = {"idle", "running", "paused", "done"};

bool readSeconds(JsonVariantConst in, uint32_t& out) {
    if (!in.is<uint32_t>()) return false;
    out = in.as<uint32_t>();
    return out >= 1 && out <= Countdown::kMostSeconds;
}

}  // namespace

void Timer::begin(http::Server& server) {
    server.on(HTTP_POST, kPath, [this](httpd_req_t* r) { return start(r); });
    server.on(HTTP_PATCH, kPath, [this](httpd_req_t* r) { return change(r); });
    server.on(HTTP_DELETE, kPath, [this](httpd_req_t* r) { return stop(r); });
}

void Timer::loop() {
    std::lock_guard<std::mutex> lock(m_lock);
    if (m_countdown.update(millis())) m_revision++;
}

Countdown::View Timer::view(uint32_t now) const {
    std::lock_guard<std::mutex> lock(m_lock);
    return m_countdown.view(now);
}

void Timer::describe(JsonObject out) const {
    const Countdown::View now = view(millis());
    out["state"] = kStates[static_cast<int>(now.state)];
    out["duration"] = now.durationMs / 1000;
    out["left"] = now.leftMs / 1000.0;
}

esp_err_t Timer::answer(httpd_req_t* request) {
    JsonDocument doc;
    describe(doc.to<JsonObject>());
    return http::sendJson(request, doc);
}

esp_err_t Timer::start(httpd_req_t* request) {
    JsonDocument body;
    if (!m_access.granted(request) || !http::readJson(request, body)) return ESP_OK;
    uint32_t seconds = 0;
    if (!readSeconds(body["seconds"], seconds)) return http::sendError(request, HTTPD_400, "seconds: 1 to 86399");
    {
        std::lock_guard<std::mutex> lock(m_lock);
        m_countdown.start(seconds, millis());
        m_revision++;
    }
    return answer(request);
}

esp_err_t Timer::change(httpd_req_t* request) {
    JsonDocument body;
    if (!m_access.granted(request) || !http::readJson(request, body)) return ESP_OK;
    const JsonVariantConst paused = body["paused"], add = body["add"];
    uint32_t seconds = 0;
    if (paused.is<bool>() == add.is<uint32_t>()) {
        return http::sendError(request, HTTPD_400, "either paused: true or false, or add: a number of seconds");
    }
    if (add.is<uint32_t>() && !readSeconds(add, seconds)) return http::sendError(request, HTTPD_400, "add: 1 to 86399");
    bool possible;
    {
        std::lock_guard<std::mutex> lock(m_lock);
        const uint32_t now = millis();
        const Countdown::State state = m_countdown.view(now).state;
        if (seconds) possible = m_countdown.add(seconds, now);
        else if (paused.as<bool>()) possible = state == Countdown::State::Paused || m_countdown.pause(now);
        else possible = state == Countdown::State::Running || m_countdown.resume(now);
        if (possible) m_revision++;
    }
    return possible ? answer(request) : http::sendError(request, "409 Conflict", "there is no countdown");
}

esp_err_t Timer::stop(httpd_req_t* request) {
    if (!m_access.granted(request)) return ESP_OK;
    {
        std::lock_guard<std::mutex> lock(m_lock);
        m_countdown.stop();
        m_revision++;
    }
    return answer(request);
}
