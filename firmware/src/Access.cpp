#include "Access.h"

#include <Arduino.h>
#include <Preferences.h>

#include "FlashGuard.h"
#include "Hash.h"

namespace {

constexpr const char* kStore = "access";
constexpr size_t kMaxPhones = 8;
constexpr size_t kHashSize = 64;

std::string key(size_t index) { return "phone" + std::to_string(index); }

std::string tokenOf(httpd_req_t* request) {
    const std::string value = http::header(request, "Authorization");
    return value.rfind("Bearer ", 0) == 0 ? value.substr(7) : "";
}

}  // namespace

void Access::begin(http::Server& server) {
    Preferences store;
    store.begin(kStore, true);
    for (size_t i = 0; i < kMaxPhones && store.isKey(key(i).c_str()); i++) {
        const std::string entry = store.getString(key(i).c_str()).c_str();
        if (entry.size() >= kHashSize) m_phones.push_back({entry.substr(0, kHashSize), entry.substr(kHashSize)});
    }
    store.end();

    server.on(HTTP_POST, "/api/v1/pair", [this](httpd_req_t* r) { return start(r); });
    server.on(HTTP_POST, "/api/v1/pair/confirm", [this](httpd_req_t* r) { return confirm(r); });
    server.on(HTTP_DELETE, "/api/v1/pair", [this](httpd_req_t* r) { return forget(r); });
}

void Access::save(const std::vector<Phone>& phones) {
    // Never called with m_lock held: the display needs it, and an update may hold the flash for long.
    FlashGuard guard;
    Preferences store;
    store.begin(kStore, false);
    for (size_t i = 0; i < kMaxPhones; i++) {
        if (i < phones.size()) store.putString(key(i).c_str(), (phones[i].tokenHash + phones[i].name).c_str());
        else if (store.isKey(key(i).c_str())) store.remove(key(i).c_str());
    }
    store.end();
}

bool Access::knows(const std::string& phone) {
    std::lock_guard<std::mutex> lock(m_lock);
    for (const Phone& known : m_phones) {
        if (hash::sameText(known.tokenHash, phone)) return true;
    }
    return false;
}

std::string Access::phoneOf(httpd_req_t* request) {
    const std::string token = tokenOf(request);
    if (token.empty()) return "";
    const std::string digest = hash::sha256(token);
    return knows(digest) ? digest : "";
}

bool Access::granted(httpd_req_t* request) {
    if (knows(request)) return true;
    http::sendError(request, "401 Unauthorized", "this phone is not paired");
    return false;
}

bool Access::pairing(uint32_t now, int& code, float& timeLeft) {
    std::lock_guard<std::mutex> lock(m_lock);
    if (!m_pairing.active(now)) return false;
    code = m_pairing.code();
    timeLeft = m_pairing.timeLeft(now);
    return true;
}

esp_err_t Access::start(httpd_req_t* request) {
    uint32_t left;
    {
        std::lock_guard<std::mutex> lock(m_lock);
        const uint32_t now = millis();
        if (!m_pairing.open(esp_random(), now)) {
            return http::sendError(request, "429 Too Many Requests", "too many wrong codes: wait a minute");
        }
        left = lroundf(m_pairing.timeLeft(now) * Pairing::kLifeMs / 1000);
#ifdef EMULATED
        Serial.printf("[emulator] pairing code %04d\n", m_pairing.code());  // nobody can see its display
#endif
    }
    JsonDocument doc;
    doc["expiresIn"] = left;
    return http::sendJson(request, doc);
}

esp_err_t Access::confirm(httpd_req_t* request) {
    JsonDocument body;
    if (!http::readJson(request, body)) return ESP_OK;
    const std::string code = body["code"] | "";
    std::string name = body["name"] | "";
    if (code.size() != 4 || code.find_first_not_of("0123456789") != std::string::npos) {
        return http::sendError(request, HTTPD_400, "code: 4 digits are expected");
    }
    if (name.size() > 40) name.resize(40);

    const std::string token = hash::randomHex(16);
    std::vector<Phone> phones;
    {
        std::lock_guard<std::mutex> lock(m_lock);
        switch (m_pairing.submit(atoi(code.c_str()), millis())) {
            case Pairing::Result::Wrong: return http::sendError(request, "403 Forbidden", "wrong code");
            case Pairing::Result::Closed: return http::sendError(request, "410 Gone", "ask for a new code");
            case Pairing::Result::Accepted: break;
        }
        if (m_phones.size() >= kMaxPhones) {
            m_phones.erase(m_phones.begin());
            m_departures++;
        }
        m_phones.push_back({hash::sha256(token), name});
        phones = m_phones;
    }
    save(phones);
    JsonDocument doc;
    doc["token"] = token;
    return http::sendJson(request, doc);
}

esp_err_t Access::forget(httpd_req_t* request) {
    if (!granted(request)) return ESP_OK;
    const std::string digest = hash::sha256(tokenOf(request));
    std::vector<Phone> phones;
    {
        std::lock_guard<std::mutex> lock(m_lock);
        for (auto it = m_phones.begin(); it != m_phones.end(); ++it) {
            if (it->tokenHash == digest) {
                m_phones.erase(it);
                m_departures++;
                break;
            }
        }
        phones = m_phones;
    }
    save(phones);
    return http::sendOk(request);
}
