#pragma once

#include <ArduinoJson.h>
#include <esp_http_server.h>

#include <functional>
#include <string>

// The ESP-IDF web server. It runs in its own task: a client that vanishes in the middle of a
// request can only delay other requests, never freeze the display or trip the watchdog.
// (Arduino's WebServer blocks the main loop for 10 s per write in that case.)
namespace http {

constexpr size_t kMaxClients = 7;

using Handler = std::function<esp_err_t(httpd_req_t*)>;

class Server {
public:
    void begin();
    void on(httpd_method_t method, const char* path, Handler handler);  // `path` may end with *
    void onWebSocket(const char* path, Handler handler);
    void onNotFound(Handler handler);
    httpd_handle_t handle() const { return m_server; }

private:
    void add(httpd_uri_t route, Handler handler);

    httpd_handle_t m_server = nullptr;
};

esp_err_t sendJson(httpd_req_t* request, const JsonDocument& doc, const char* status = HTTPD_200);
esp_err_t sendOk(httpd_req_t* request);
esp_err_t sendError(httpd_req_t* request, const char* status, const char* message);

std::string header(httpd_req_t* request, const char* name);

// Reads a small body. Returns false when it is too big or when the client went away.
bool readBody(httpd_req_t* request, std::string& out, size_t maxSize);

// Reads a JSON body. Answers and returns false when there is none.
bool readJson(httpd_req_t* request, JsonDocument& out);

// Reads the next bytes of a large body: > 0 bytes read, <= 0 connection lost.
int readChunk(httpd_req_t* request, char* buffer, size_t size);

}  // namespace http
