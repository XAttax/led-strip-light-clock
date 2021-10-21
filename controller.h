#ifndef CONTROLLER_H
#define CONTROLLER_H

#include "config.h"
#include "clockLight.h"
//#include "downLight.h"
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <time.h>
#include <ArduinoOTA.h>

class Controller
{
public:
	Controller(ClockLight* clockLight/*, DownLight* downlight*/);
	~Controller();
    void update();

private:
    WebServer* m_server;

    ClockLight* m_clockLight;
    //DownLight* m_downlight;
    unsigned long m_uptime; // Seconds

    String getResponse(int status, const String& content);
    String getResponse(int status);
    void getClock();
    void putClock();
};

#endif
