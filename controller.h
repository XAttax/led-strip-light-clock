#ifndef CONTROLLER_H
#define CONTROLLER_H

#include "config.h"
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include "time.h"
#include <ArduinoOTA.h>

class Controller
{
public:
	Controller(/*void (*onClockLightChange)(ClockLightMode, Light[4]), void (*onDownLightChange)(Light[14])*/);
	~Controller();
    void update();

private:
    WebServer* m_server;

    String response(int status, const String& content);
    String response(int status);
    void getClock();
    void putClock();
};

#endif
