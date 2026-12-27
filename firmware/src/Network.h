#pragma once

#include <DNSServer.h>

#include <atomic>
#include <mutex>
#include <string>

#include "Http.h"

// Joins the Wi-Fi without ever blocking the clock. When it cannot, opens the "Horloge-Setup"
// network with a page to enter new credentials, so that a new router never requires USB access.
class Network {
public:
    void begin();
    void serve(http::Server& server);  // registers the setup page
    void loop();

    bool online() const;
    bool setupMode() const { return m_setup; }
    bool setupInUse() const;

private:
    void connect();
    void openSetup();
    void closeSetup();
    esp_err_t sendSetupPage(httpd_req_t* request);
    esp_err_t saveCredentials(httpd_req_t* request);

    DNSServer m_dns;
    std::atomic<bool> m_setup{false};
    bool m_useSaved = false;
    bool m_announced = false;
    uint32_t m_lastOnline = 0;
    uint32_t m_lastAttempt = 0;
    std::atomic<uint8_t> m_phones{0};  // connected to the setup network
    std::atomic<uint32_t> m_lastPortalActivity{0};
    std::atomic<uint32_t> m_restartAt{0};
    std::mutex m_networksLock;
    std::string m_networks;  // <option> list found by the last scan
};
