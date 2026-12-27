#include "FirmwareUpdate.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <ArduinoOTA.h>
#include <BuildConfig.h>
#include <Update.h>
#include <esp_ota_ops.h>

#include <algorithm>
#include <memory>

#include "BootGuard.h"
#include "FlashGuard.h"
#include "Hash.h"

namespace {

constexpr const char* kPath = "/api/v1/firmware";
constexpr uint32_t kNonceLifeMs = 60'000;
constexpr size_t kChunk = 4096;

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
        ArduinoOTA.onStart([] { FlashGuard::take(); });  // the display holds its last image meanwhile
        ArduinoOTA.onProgress([](unsigned, unsigned) { feedLoopWDT(); });
        ArduinoOTA.onError([](ota_error_t error) {
            if (error != OTA_AUTH_ERROR && error != OTA_BEGIN_ERROR) FlashGuard::release();
        });
        ArduinoOTA.begin();
        m_arduinoOta = true;
    }
    if (m_arduinoOta) ArduinoOTA.handle();
}

esp_err_t FirmwareUpdate::sendChallenge(httpd_req_t* request) {
    m_nonce = hash::randomHex(16);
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
    if (!hash::sameText(hash::hmacSha256(OTA_KEY, message), http::header(request, "X-Signature"))) return "wrong password";
    if (!bootguard::confirmed()) return "the running firmware is not confirmed yet, retry in a minute";
    return nullptr;
}

const char* FirmwareUpdate::install(httpd_req_t* request, const std::string& digest) {
    if (!Update.begin(request->content_len)) return Update.errorString();
    std::unique_ptr<char[]> buffer(new char[kChunk]);
    hash::Sha256 sha;
    size_t remaining = request->content_len;
    while (remaining) {
        const int read = http::readChunk(request, buffer.get(), std::min(remaining, kChunk));
        if (read <= 0) {
            Update.abort();
            return "transfer interrupted";
        }
        sha.add(buffer.get(), read);
        {
            FlashGuard guard;
            if (Update.write(reinterpret_cast<uint8_t*>(buffer.get()), read) != static_cast<size_t>(read)) {
                Update.abort();
                return "could not write to flash";
            }
        }
        remaining -= read;
        m_progress = 100 - static_cast<int>(100ULL * remaining / request->content_len);
    }
    if (!hash::sameText(sha.finish(), digest)) {
        Update.abort();
        return "corrupted transfer";
    }
    FlashGuard guard;
    return Update.end() ? nullptr : Update.errorString();  // validates the image and selects its slot
}

esp_err_t FirmwareUpdate::receive(httpd_req_t* request) {
    const std::string digest = http::header(request, "X-Sha256");
    const char* error = authorize(request, digest);
    if (!error) error = install(request, digest);
    if (error) {
        m_progress = -1;
        return http::sendError(request, HTTPD_400, error);
    }
    http::sendOk(request);
    m_restartAt = millis() + 500;
    return ESP_OK;
}
