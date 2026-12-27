#include "Live.h"

#include <Arduino.h>

#include <string>

namespace {

constexpr size_t kMaxMessage = 2048;
constexpr uint16_t kUnpaired = 4401;

httpd_ws_frame_t goodbye(uint8_t (&reason)[2]) {
    reason[0] = kUnpaired >> 8;
    reason[1] = kUnpaired & 0xff;
    httpd_ws_frame_t close = {};
    close.type = HTTPD_WS_TYPE_CLOSE;
    close.payload = reason;
    close.len = sizeof reason;
    return close;
}

}  // namespace

void Live::begin(http::Server& server) {
    m_server = server.handle();
    server.onWebSocket("/api/v1/live", [this](httpd_req_t* r) { return handle(r); });
}

esp_err_t Live::handle(httpd_req_t* request) {
    if (request->method == HTTP_GET) {  // the connection has just been opened
        if (http::header(request, "Upgrade").empty()) {
            return http::sendError(request, "426 Upgrade Required", "a WebSocket is expected here");
        }
        const std::string phone = m_access.phoneOf(request);
        if (phone.empty()) {
            uint8_t reason[2];
            httpd_ws_frame_t close = goodbye(reason);
            httpd_ws_send_frame(request, &close);
            return ESP_FAIL;  // closes the connection
        }
        request->sess_ctx = new std::string(phone);
        request->free_ctx = [](void* context) { delete static_cast<std::string*>(context); };
        m_sentRevision = 0;
        m_clients++;
        return ESP_OK;
    }

    httpd_ws_frame_t frame = {};
    if (httpd_ws_recv_frame(request, &frame, 0) != ESP_OK || frame.len > kMaxMessage) return ESP_FAIL;
    std::string text(frame.len, '\0');
    if (frame.len) {
        frame.payload = reinterpret_cast<uint8_t*>(&text[0]);
        if (httpd_ws_recv_frame(request, &frame, frame.len) != ESP_OK) return ESP_FAIL;
    }
    if (frame.type != HTTPD_WS_TYPE_TEXT) return ESP_OK;
    if (!request->sess_ctx || !m_access.knows(*static_cast<std::string*>(request->sess_ctx))) return ESP_FAIL;

    JsonDocument patch;
    const char* error = deserializeJson(patch, text) ? "invalid JSON" : m_model.patchSettings(patch.as<JsonVariantConst>(), m_display.room());
    if (!error) return ESP_OK;
    JsonDocument answer;
    answer["error"] = error;
    std::string body;
    serializeJson(answer, body);
    httpd_ws_frame_t out = {};
    out.type = HTTPD_WS_TYPE_TEXT;
    out.payload = reinterpret_cast<uint8_t*>(&body[0]);
    out.len = body.size();
    return httpd_ws_send_frame(request, &out);
}

void Live::loop() {
    m_display.setLiveWanted(m_clients > 0);
    if (m_clients == 0) return;
    if (m_display.liveCount() == m_sentImage && revision() == m_sentRevision &&
        m_access.departures() == m_checkedDepartures) return;
    // One message in flight at a time: a slow phone gets fewer images instead of a growing delay.
    if (m_queued && millis() - m_queuedAt < 10'000) return;
    m_queued = true;
    m_queuedAt = millis();
    if (httpd_queue_work(m_server, [](void* self) { static_cast<Live*>(self)->broadcast(); }, this) != ESP_OK) m_queued = false;
}

void Live::broadcast() {
    if (const uint32_t departures = m_access.departures(); departures != m_checkedDepartures) {
        m_checkedDepartures = departures;
        expelForgottenPhones();
    }
    if (const uint32_t now = revision(); now != m_sentRevision) {
        m_sentRevision = now;
        JsonDocument doc;
        m_model.describeSettings(doc["settings"].to<JsonObject>(), m_display.room());
        doc["room"] = m_display.roomName();
        doc["boxesMapped"] = m_model.boxesMapped();
        m_timer.describe(doc["timer"].to<JsonObject>());
        std::string body;
        serializeJson(doc, body);
        sendToAll(HTTPD_WS_TYPE_TEXT, body.data(), body.size());
    }
    if (const uint32_t image = m_display.liveCount(); image != m_sentImage) {
        m_sentImage = image;
        m_display.copyLive(m_image);
        sendToAll(HTTPD_WS_TYPE_BINARY, m_image.data(), m_image.size());
    }
    m_queued = false;
}

void Live::expelForgottenPhones() {
    int sockets[http::kMaxClients];
    size_t count = http::kMaxClients;
    if (httpd_get_client_list(m_server, &count, sockets) != ESP_OK) return;
    for (size_t i = 0; i < count; i++) {
        if (httpd_ws_get_fd_info(m_server, sockets[i]) != HTTPD_WS_CLIENT_WEBSOCKET) continue;
        const auto* phone = static_cast<std::string*>(httpd_sess_get_ctx(m_server, sockets[i]));
        if (phone && m_access.knows(*phone)) continue;
        uint8_t reason[2];
        httpd_ws_frame_t close = goodbye(reason);
        httpd_ws_send_frame_async(m_server, sockets[i], &close);
        httpd_sess_trigger_close(m_server, sockets[i]);
    }
}

void Live::sendToAll(httpd_ws_type_t type, const void* data, size_t size) {
    int sockets[http::kMaxClients];
    size_t count = http::kMaxClients;
    int alive = 0;
    if (httpd_get_client_list(m_server, &count, sockets) != ESP_OK) return;
    for (size_t i = 0; i < count; i++) {
        if (httpd_ws_get_fd_info(m_server, sockets[i]) != HTTPD_WS_CLIENT_WEBSOCKET) continue;
        httpd_ws_frame_t frame = {};
        frame.type = type;
        frame.payload = static_cast<uint8_t*>(const_cast<void*>(data));
        frame.len = size;
        if (httpd_ws_send_frame_async(m_server, sockets[i], &frame) == ESP_OK) alive++;
        else httpd_sess_trigger_close(m_server, sockets[i]);
    }
    m_clients = alive;
}
