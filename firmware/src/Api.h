#pragma once

#include <atomic>

#include "Access.h"
#include "Display.h"
#include "Model.h"
#include "Timer.h"

// The HTTP API used by the app and the scripts: see docs/protocol.md.
class Api {
public:
    Api(Model& model, Display& display, Access& access, const Timer& timer)
        : m_model(model), m_display(display), m_access(access), m_timer(timer) {}
    void begin(http::Server& server);

    // The box LED that the calibration wants to see alone, or -1.
    int soloBox(uint32_t now) const { return now - m_soloAt < kSoloMs ? m_solo.load() : -1; }

private:
    static constexpr uint32_t kSoloMs = 120'000;

    esp_err_t sendState(httpd_req_t* request);
    esp_err_t patchSettings(httpd_req_t* request);
    esp_err_t putScene(httpd_req_t* request);
    esp_err_t deleteScene(httpd_req_t* request);
    esp_err_t putCalibration(httpd_req_t* request);
    esp_err_t lightBox(httpd_req_t* request);

    Model& m_model;
    Display& m_display;
    Access& m_access;
    const Timer& m_timer;
    std::atomic<int> m_solo{-1};
    std::atomic<uint32_t> m_soloAt{0};
};
