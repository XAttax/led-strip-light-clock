#include "Network.h"

#include <Arduino.h>
#include <BuildConfig.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <UrlForm.h>
#include <WiFi.h>
#ifdef EMULATED
#include <Emulator.h>
#endif

namespace {

constexpr const char* kHostname = "horloge";
constexpr const char* kSetupNetwork = "Horloge-Setup";
constexpr const char* kStore = "wifi";
constexpr uint32_t kRetryMs = 20'000;
constexpr uint32_t kSetupRetryMs = 60'000;  // each attempt briefly disturbs the setup network
constexpr uint32_t kSetupAfterMs = 90'000;
constexpr uint32_t kPortalIdleMs = 3 * 60'000;

const IPAddress kSetupAddress(192, 168, 4, 1);

std::string escapeHtml(const String& text) {
    std::string out;
    for (const char c : text) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default: out += c;
        }
    }
    return out;
}

const char kPageHead[] = R"(<!doctype html><html lang="fr"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Horloge</title>
<style>:root{color-scheme:dark}body{font:17px/1.5 system-ui,sans-serif;max-width:26rem;margin:0 auto;padding:2rem 1.25rem;background:#14110f;color:#f3ece6}
h1{font-size:1.5rem;margin:0 0 .5rem}label{display:block;margin:1.25rem 0 .35rem}input,button{box-sizing:border-box;width:100%;font:inherit;padding:.8rem;border-radius:.75rem}
input{border:1px solid #5b5049;background:#211c19;color:inherit}button{margin-top:1.75rem;border:0;background:#2196f3;color:#04121f;font-weight:600}</style>)";

}  // namespace

void Network::begin() {
    Preferences store;
    store.begin(kStore, true);
    m_useSaved = store.isKey("ssid");
    store.end();

#ifdef EMULATED
    emulator::startNetwork();
#else
    WiFi.persistent(false);
    WiFi.setHostname(kHostname);
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);  // mains powered: favour short response times
#endif

    m_lastOnline = millis();
    connect();
}

void Network::serve(http::Server& server) {
    server.on(HTTP_GET, "/", [this](httpd_req_t* r) { return sendSetupPage(r); });
    server.on(HTTP_POST, "/wifi", [this](httpd_req_t* r) { return saveCredentials(r); });
    server.onNotFound([this](httpd_req_t* r) {
        if (!m_setup) return http::sendError(r, HTTPD_404, "not found");
        httpd_resp_set_status(r, "302 Found");  // phones probe random addresses to detect a captive portal
        httpd_resp_set_hdr(r, "Location", "http://192.168.4.1/");
        return httpd_resp_send(r, nullptr, 0);
    });
}

bool Network::online() const {
#ifdef EMULATED
    return emulator::online();
#else
    return WiFi.status() == WL_CONNECTED;
#endif
}

// A phone that stays connected without doing anything must not keep the clock off the Wi-Fi.
bool Network::setupInUse() const {
    return m_setup && m_phones > 0 && millis() - m_lastPortalActivity < kPortalIdleMs;
}

void Network::connect() {
    m_lastAttempt = millis();
#ifndef EMULATED
    if (!m_useSaved) {
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
        return;
    }
    Preferences store;
    store.begin(kStore, true);
    const String ssid = store.getString("ssid"), password = store.getString("password");
    store.end();
    WiFi.begin(ssid.c_str(), password.c_str());
#endif
}

void Network::loop() {
    const uint32_t now = millis();
    const uint32_t restartAt = m_restartAt;
    if (restartAt && static_cast<int32_t>(now - restartAt) >= 0) ESP.restart();
    if (m_setup) {
        m_dns.processNextRequest();
        const uint8_t phones = WiFi.softAPgetStationNum();
        if (phones > m_phones) m_lastPortalActivity = now;
        m_phones = phones;
    }

    if (online()) {
        m_lastOnline = now;
        m_lastAttempt = now;  // after a drop, let the Wi-Fi driver reconnect by itself first
        if (m_setup && !setupInUse()) closeSetup();
        if (!m_announced) {
            m_announced = true;
            if (MDNS.begin(kHostname)) {
                MDNS.addService("ledclock", "tcp", 80);  // how the app finds the clock
                MDNS.addServiceTxt("ledclock", "tcp", "version", FIRMWARE_VERSION);
                MDNS.addServiceTxt("ledclock", "tcp", "mac", WiFi.macAddress().c_str());
            }
        }
        return;
    }

    if (!m_setup && now - m_lastOnline > kSetupAfterMs) openSetup();
    if (now - m_lastAttempt > (m_setup ? kSetupRetryMs : kRetryMs) && !setupInUse()) {
        Preferences store;
        store.begin(kStore, true);
        const bool haveSaved = store.isKey("ssid");
        store.end();
        m_useSaved = haveSaved && !m_useSaved;  // alternate between saved and built-in credentials
        WiFi.disconnect();
        connect();
    }
}

void Network::openSetup() {
    WiFi.disconnect();
    const int found = WiFi.scanNetworks();
    {
        std::lock_guard<std::mutex> lock(m_networksLock);
        m_networks.clear();
        for (int i = 0; i < found; i++) m_networks += "<option value=\"" + escapeHtml(WiFi.SSID(i)) + "\">";
    }
    WiFi.scanDelete();

    WiFi.mode(WIFI_AP_STA);
    WiFi.softAPConfig(kSetupAddress, kSetupAddress, IPAddress(255, 255, 255, 0));
    WiFi.softAP(kSetupNetwork, SETUP_PASSWORD);
    m_dns.start(53, "*", kSetupAddress);
    m_phones = 0;
    m_lastAttempt = millis();
    m_setup = true;
}

void Network::closeSetup() {
    m_dns.stop();
    WiFi.softAPdisconnect(true);
    m_setup = false;
}

esp_err_t Network::sendSetupPage(httpd_req_t* request) {
    if (!m_setup) {
        httpd_resp_set_type(request, "text/plain; charset=utf-8");
        return httpd_resp_sendstr(request, "Horloge " FIRMWARE_VERSION);
    }
    m_lastPortalActivity = millis();
    std::string page = kPageHead;
    page += R"(<h1>Connecter l'horloge</h1><p>Choisis ton réseau WiFi (2,4 GHz) et saisis son mot de passe.</p>
<form method="post" action="/wifi"><label for="s">Réseau</label><input id="s" name="ssid" list="n" maxlength="32" required autocapitalize="none" autocorrect="off">
<datalist id="n">)";
    {
        std::lock_guard<std::mutex> lock(m_networksLock);
        page += m_networks;
    }
    page += R"(</datalist><label for="p">Mot de passe</label><input id="p" name="password" type="password" maxlength="63"><button>Connecter</button></form>)";
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    return httpd_resp_send(request, page.data(), page.size());
}

esp_err_t Network::saveCredentials(httpd_req_t* request) {
    std::string body;
    if (!http::readBody(request, body, 1024)) return ESP_FAIL;
    const std::string ssid = urlform::value(body, "ssid"), password = urlform::value(body, "password");
    if (!m_setup || ssid.empty() || ssid.size() > 32 || password.size() > 63) {
        return http::sendError(request, HTTPD_400, "invalid credentials");
    }
    Preferences store;
    store.begin(kStore, false);
    store.putString("ssid", ssid.c_str());
    store.putString("password", password.c_str());
    store.end();
    const std::string page = std::string(kPageHead) +
        "<h1>C'est noté</h1><p>L'horloge redémarre et rejoint ton réseau. Si elle n'y arrive pas, "
        "Horloge-Setup réapparaîtra dans deux minutes.</p>";
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    httpd_resp_send(request, page.data(), page.size());
    m_restartAt = millis() + 1500;
    return ESP_OK;
}
