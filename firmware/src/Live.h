#pragma once

#include <atomic>

#include "Access.h"
#include "Display.h"
#include "Model.h"
#include "Timer.h"

// The WebSocket behind the app: the clock sends its image about 15 times per second and every change
// of its settings; the app sends settings, applied within one image.
class Live {
public:
    Live(Model& model, Display& display, Access& access, const Timer& timer)
        : m_model(model), m_display(display), m_access(access), m_timer(timer) {}
    void begin(http::Server& server);
    void loop();

private:
    esp_err_t handle(httpd_req_t* request);
    void broadcast();  // runs in the server task
    uint32_t revision() const { return m_model.revision() + m_timer.revision() + m_display.lightRevision(); }
    void expelForgottenPhones();
    void sendToAll(httpd_ws_type_t type, const void* data, size_t size);

    Model& m_model;
    Display& m_display;
    Access& m_access;
    const Timer& m_timer;
    httpd_handle_t m_server = nullptr;
    std::atomic<int> m_clients{0};
    std::atomic<bool> m_queued{false};
    std::atomic<uint32_t> m_queuedAt{0};
    uint32_t m_sentImage = 0;
    std::atomic<uint32_t> m_sentRevision{0};  // 0: someone new needs the settings
    std::atomic<uint32_t> m_checkedDepartures{0};
    Display::Live m_image{};
};
