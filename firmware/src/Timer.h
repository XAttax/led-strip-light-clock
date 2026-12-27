#pragma once

#include <Countdown.h>

#include <atomic>
#include <mutex>

#include "Access.h"

// The countdown started from a phone, shown in place of the time. It lives in memory only: a power cut
// ends it, but the phone still rings on time.
class Timer {
public:
    explicit Timer(Access& access) : m_access(access) {}
    void begin(http::Server& server);
    void loop();

    Countdown::View view(uint32_t now) const;
    uint32_t revision() const { return m_revision; }  // changes when the countdown does more than elapse
    void describe(JsonObject out) const;

private:
    esp_err_t start(httpd_req_t* request);
    esp_err_t change(httpd_req_t* request);
    esp_err_t stop(httpd_req_t* request);
    esp_err_t answer(httpd_req_t* request);

    Access& m_access;
    mutable std::mutex m_lock;
    Countdown m_countdown;
    std::atomic<uint32_t> m_revision{0};
};
