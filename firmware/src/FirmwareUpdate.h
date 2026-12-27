#pragma once

#include <atomic>
#include <string>

#include "Http.h"

// Receives a new firmware over the network, two ways:
//  - HTTP push (scripts/ota_push.py), signed with the OTA password, which never travels;
//  - ArduinoOTA, the historical protocol, kept as a fallback.
// Both stay closed until the running firmware is confirmed, because an update overwrites
// the slot that holds the previous good one.
class FirmwareUpdate {
public:
    void begin(http::Server& server);
    void loop();
    int progress() const { return m_progress; }  // percentage, or -1 when nothing is being received

private:
    esp_err_t sendChallenge(httpd_req_t* request);
    esp_err_t receive(httpd_req_t* request);
    const char* authorize(httpd_req_t* request, const std::string& digest);
    const char* install(httpd_req_t* request, const std::string& digest);

    bool m_arduinoOta = false;
    std::string m_nonce;
    uint32_t m_nonceAt = 0;
    std::atomic<int> m_progress{-1};
    std::atomic<uint32_t> m_restartAt{0};
};
