#pragma once

#include <Pairing.h>

#include <mutex>
#include <string>
#include <vector>

#include "Http.h"

// Who may change the clock: phones that were paired by typing the code it shows. Each one holds a
// secret token, sent as "Authorization: Bearer <token>". Reading the state needs no token.
class Access {
public:
    void begin(http::Server& server);

    // True when the request carries the token of a paired phone. Otherwise answers 401.
    bool granted(httpd_req_t* request);
    bool knows(httpd_req_t* request);

    // The code to show, while a pairing is going on.
    bool pairing(uint32_t now, int& code, float& timeLeft);

private:
    struct Phone {
        std::string tokenHash, name;
    };

    esp_err_t start(httpd_req_t* request);
    esp_err_t confirm(httpd_req_t* request);
    esp_err_t forget(httpd_req_t* request);
    static void save(const std::vector<Phone>& phones);

    std::mutex m_lock;
    Pairing m_pairing;
    std::vector<Phone> m_phones;  // oldest first
};
