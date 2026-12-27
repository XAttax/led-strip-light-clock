#include "Http.h"

#include <Arduino.h>

namespace {

http::Handler notFound;

esp_err_t dispatch(httpd_req_t* request) {
    return (*static_cast<http::Handler*>(request->user_ctx))(request);
}

esp_err_t dispatchNotFound(httpd_req_t* request, httpd_err_code_t) { return notFound(request); }

}  // namespace

namespace http {

void Server::begin() {
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = 8192;
    config.core_id = 0;  // the main loop, which draws, runs on core 1
    config.max_uri_handlers = 24;
    config.max_open_sockets = kMaxClients;
    config.uri_match_fn = httpd_uri_match_wildcard;
    config.send_wait_timeout = 2;  // seconds. A phone that left the Wi-Fi delays the others that long
    config.lru_purge_enable = true;  // a new client replaces the oldest silent one
    ESP_ERROR_CHECK(httpd_start(&m_server, &config));
}

void Server::add(httpd_uri_t route, Handler handler) {
    route.handler = dispatch;
    route.user_ctx = new Handler(std::move(handler));  // lives as long as the server: forever
    ESP_ERROR_CHECK(httpd_register_uri_handler(m_server, &route));
}

void Server::on(httpd_method_t method, const char* path, Handler handler) {
    httpd_uri_t route = {};
    route.uri = path;
    route.method = method;
    add(route, std::move(handler));
}

void Server::onWebSocket(const char* path, Handler handler) {
    httpd_uri_t route = {};
    route.uri = path;
    route.method = HTTP_GET;
    route.is_websocket = true;
    add(route, std::move(handler));
}

void Server::onNotFound(Handler handler) {
    notFound = std::move(handler);
    httpd_register_err_handler(m_server, HTTPD_404_NOT_FOUND, dispatchNotFound);
}

esp_err_t sendJson(httpd_req_t* request, const JsonDocument& doc, const char* status) {
    std::string body;
    serializeJson(doc, body);
    httpd_resp_set_status(request, status);
    httpd_resp_set_type(request, "application/json");
    return httpd_resp_send(request, body.data(), body.size());
}

esp_err_t sendError(httpd_req_t* request, const char* status, const char* message) {
    JsonDocument doc;
    doc["error"] = message;
    return sendJson(request, doc, status);
}

esp_err_t sendOk(httpd_req_t* request) {
    JsonDocument doc;
    doc["ok"] = true;
    return sendJson(request, doc);
}

std::string header(httpd_req_t* request, const char* name) {
    std::string value(httpd_req_get_hdr_value_len(request, name) + 1, '\0');
    if (httpd_req_get_hdr_value_str(request, name, &value[0], value.size()) != ESP_OK) return "";
    value.pop_back();
    return value;
}

int readChunk(httpd_req_t* request, char* buffer, size_t size) {
    for (int attempt = 0; attempt < 3; attempt++) {
        const int read = httpd_req_recv(request, buffer, size);
        if (read != HTTPD_SOCK_ERR_TIMEOUT) return read;
    }
    return HTTPD_SOCK_ERR_TIMEOUT;
}

bool readBody(httpd_req_t* request, std::string& out, size_t maxSize) {
    if (request->content_len > maxSize) return false;
    out.resize(request->content_len);
    size_t done = 0;
    while (done < out.size()) {
        const int read = readChunk(request, &out[done], out.size() - done);
        if (read <= 0) return false;
        done += read;
    }
    return true;
}

bool readJson(httpd_req_t* request, JsonDocument& out) {
    std::string body;
    if (!readBody(request, body, 4096)) {
        sendError(request, "413 Payload Too Large", "4096 bytes at most");
        return false;
    }
    if (deserializeJson(out, body)) {
        sendError(request, HTTPD_400, "invalid JSON");
        return false;
    }
    return true;
}

}  // namespace http
