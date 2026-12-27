#include <Arduino.h>
#include <LocalTime.h>
#include <esp_task_wdt.h>
#ifdef EMULATED
#include <Emulator.h>
#endif

#include "Access.h"
#include "Api.h"
#include "BootGuard.h"
#include "Display.h"
#include "FirmwareUpdate.h"
#include "Http.h"
#include "Live.h"
#include "Model.h"
#include "Network.h"
#include "Timer.h"

namespace {

#ifdef EMULATED
constexpr uint32_t kWatchdogSeconds = 8;
#else
constexpr uint32_t kWatchdogSeconds = 15;
#endif

http::Server server;
Network network;
FirmwareUpdate firmwareUpdate;
Model model;
Access phones;
Timer timer{phones};
Display display{model};
Api api{model, display, phones, timer};
Live live{model, display, phones, timer};

Notice currentNotice(uint32_t now) {
    Notice notice;
    if (const int percent = firmwareUpdate.progress(); percent >= 0) {
        notice.kind = Notice::Update;
        notice.value = percent;
    } else if (phones.pairing(now, notice.value, notice.progress)) {
        notice.kind = Notice::Code;
    } else if (const int led = api.soloBox(now); led >= 0) {
        notice.kind = Notice::Calibration;
        notice.value = led;
    }
    return notice;
}

void overlay(Moment& moment) {
    moment.notice = currentNotice(moment.ms);
    moment.timer = timer.view(moment.ms);
}

}  // namespace

void setup() {
    Serial.begin(115200);
    esp_task_wdt_init(kWatchdogSeconds, true);
    enableLoopWDT();

    model.begin(bootguard::recentCrashes() >= 2);
    display.begin(overlay);
    network.begin();
    server.begin();
    phones.begin(server);
    api.begin(server);
    timer.begin(server);
    live.begin(server);
    network.serve(server);
    firmwareUpdate.begin(server);
#ifdef EMULATED
    server.on(HTTP_PUT, "/api/v1/emulated/sensor", [](httpd_req_t* request) {
        JsonDocument body;
        if (!http::readJson(request, body)) return ESP_OK;
        emulator::setSensor(body["reading"]);
        return http::sendOk(request);
    });
#endif
    configTzTime(kTimezone, "pool.ntp.org", "time.google.com");
}

void loop() {
#ifdef EMULATED
    emulator::misbehave(bootguard::recentCrashes() >= 2);
#endif
    network.loop();
    firmwareUpdate.loop();
    display.setSetupMode(network.setupMode());
    model.loop();
    timer.loop();
    live.loop();
    // A firmware that shows nothing is not healthy, even if everything else works.
    if (display.drawing()) bootguard::loop(network.online(), network.setupInUse());
    delay(2);
}
