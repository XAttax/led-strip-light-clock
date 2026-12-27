#include "FirmwareUpdate.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <ArduinoOTA.h>
#include <BuildConfig.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <mbedtls/md.h>

#include <algorithm>
#include <memory>

#include "BootGuard.h"

namespace {

constexpr const char* kPath = "/api/v1/firmware";
constexpr uint32_t kNonceLifeMs = 60'000;
constexpr size_t kChunk = 4096;

std::string toHex(const uint8_t* data, size_t size) {
    std::string out;
    out.reserve(size * 2);
    for (size_t i = 0; i < size; i++) {
        out += "0123456789abcdef"[data[i] >> 4];
        out += "0123456789abcdef"[data[i] & 15];
    }
    return out;
}

bool sameText(const std::string& a, const std::string& b) {  // constant time
    if (a.size() != b.size()) return false;
    uint8_t difference = 0;
    for (size_t i = 0; i < a.size(); i++) difference |= a[i] ^ b[i];
    return difference == 0;
}

class Sha256 {
public:
    Sha256() {
        mbedtls_md_init(&m_context);
        mbedtls_md_setup(&m_context, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 0);
        mbedtls_md_starts(&m_context);
    }
    ~Sha256() { mbedtls_md_free(&m_context); }
    void add(const char* data, size_t size) {
        mbedtls_md_update(&m_context, reinterpret_cast<const uint8_t*>(data), size);
    }
    std::string finish() {
        uint8_t digest[32];
        mbedtls_md_finish(&m_context, digest);
        return toHex(digest, sizeof digest);
    }

private:
    mbedtls_md_context_t m_context;
};

}  // namespace

void FirmwareUpdate::begin(http::Server& server) {
    server.on(HTTP_GET, kPath, [this](httpd_req_t* r) { return sendChallenge(r); });
    server.on(HTTP_POST, kPath, [this](httpd_req_t* r) { return receive(r); });
}

void FirmwareUpdate::loop() {
    const uint32_t restartAt = m_restartAt;
    if (restartAt && static_cast<int32_t>(millis() - restartAt) >= 0) ESP.restart();

    if (!m_arduinoOta && bootguard::confirmed()) {
        ArduinoOTA.setMdnsEnabled(false);  // already announced by Network
        ArduinoOTA.setPasswordHash(OTA_KEY);
        ArduinoOTA.onProgress([](unsigned, unsigned) { feedLoopWDT(); });
        ArduinoOTA.begin();
        m_arduinoOta = true;
    }
    if (m_arduinoOta) ArduinoOTA.handle();
}

esp_err_t FirmwareUpdate::sendChallenge(httpd_req_t* request) {
    uint8_t random[16];
    esp_fill_random(random, sizeof random);
    m_nonce = toHex(random, sizeof random);
    m_nonceAt = millis();

    JsonDocument doc;
    doc["version"] = FIRMWARE_VERSION;
    doc["ready"] = bootguard::confirmed();
    doc["maxSize"] = esp_ota_get_next_update_partition(nullptr)->size;
    doc["nonce"] = m_nonce;
    return http::sendJson(request, doc);
}

const char* FirmwareUpdate::authorize(httpd_req_t* request, const std::string& digest) {
    const std::string nonce = std::move(m_nonce);
    m_nonce.clear();  // single use
    if (nonce.empty() || millis() - m_nonceAt > kNonceLifeMs) return "ask for a new nonce first";
    const std::string message = nonce + "\n" + std::to_string(request->content_len) + "\n" + digest;
    uint8_t mac[32];
    mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), reinterpret_cast<const uint8_t*>(OTA_KEY),
                    strlen(OTA_KEY), reinterpret_cast<const uint8_t*>(message.data()), message.size(), mac);
    if (!sameText(toHex(mac, sizeof mac), http::header(request, "X-Signature"))) return "wrong password";
    if (!bootguard::confirmed()) return "the running firmware is not confirmed yet, retry in a minute";
    return nullptr;
}

const char* FirmwareUpdate::install(httpd_req_t* request, const std::string& digest) {
    if (!Update.begin(request->content_len)) return Update.errorString();
    std::unique_ptr<char[]> buffer(new char[kChunk]);
    Sha256 sha;
    size_t remaining = request->content_len;
    while (remaining) {
        const int read = http::readChunk(request, buffer.get(), std::min(remaining, kChunk));
        if (read <= 0) {
            Update.abort();
            return "transfer interrupted";
        }
        sha.add(buffer.get(), read);
        if (Update.write(reinterpret_cast<uint8_t*>(buffer.get()), read) != static_cast<size_t>(read)) {
            Update.abort();
            return "could not write to flash";
        }
        remaining -= read;
    }
    if (!sameText(sha.finish(), digest)) {
        Update.abort();
        return "corrupted transfer";
    }
    return Update.end() ? nullptr : Update.errorString();  // validates the image and selects its slot
}

esp_err_t FirmwareUpdate::receive(httpd_req_t* request) {
    const std::string digest = http::header(request, "X-Sha256");
    const char* error = authorize(request, digest);
    if (!error) error = install(request, digest);
    if (error) return http::sendError(request, HTTPD_400, error);

    JsonDocument doc;
    doc["ok"] = true;
    http::sendJson(request, doc);
    m_restartAt = millis() + 500;
    return ESP_OK;
}
