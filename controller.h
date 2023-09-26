#ifndef CONTROLLER_H
#define CONTROLLER_H

#include "config.h"
#include "clockLight.h"
#include "downLight.h"
#include "PhotoResistor.h"
#include "memory.h"
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <time.h>
#include <ArduinoOTA.h>

class Controller
{
public:
	Controller(ClockLight* clockLight, DownLight* downLight, PhotoResistor* photoResistor);
	~Controller();
    void update();

private:
    WebServer* m_server;

    ClockLight* m_clockLight;
    DownLight* m_downLight;
    PhotoResistor* m_photoResistor;
    unsigned long m_uptime; // Seconds

    void changeBrightness();

    String getResponse(DynamicJsonDocument respObj);
    String getResponse(int status);
    void getClock();
    void putClock();
};

#endif
