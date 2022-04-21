#include "controller.h"

Controller::Controller(ClockLight* clockLight, DownLight* downLight, PhotoResistor* photoResistor) {
    m_clockLight = clockLight;
    m_downLight = downLight;
    m_photoResistor = photoResistor;
    m_server = new WebServer(80);
    m_uptime = 0;

    IPAddress local_IP(IPADDRESS[0], IPADDRESS[1], IPADDRESS[2], IPADDRESS[3]);
    IPAddress gateway(GATEWAY[0], GATEWAY[1], GATEWAY[2], GATEWAY[3]);
    IPAddress subnet(SUBNET[0], SUBNET[1], SUBNET[2], SUBNET[3]);
    IPAddress dns(DNS[0], DNS[1], DNS[2], DNS[3]);

    WiFi.mode(WIFI_STA); // Station

    // Configures static IP address
    if(!WiFi.config(local_IP, gateway, subnet, dns)) {
        Serial.println("STA Failed to configure");
    }

    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    Serial.println("\nConnecting");

    while(WiFi.status() != WL_CONNECTED){
        Serial.print(".");
        delay(100);
    }

    Serial.println("\nConnected to the WiFi network");
    Serial.print("Local ESP32 IP: ");
    Serial.println(WiFi.localIP());

    configTime(GMT_OFFSET, DAYLIGHT_OFFSET, NTP_SERVER);

    m_server->on("/clock", HTTP_GET, [this]() {
        this->getClock();
    });

    m_server->on("/clock", HTTP_PUT, [this]() {
        this->putClock();
    });
    m_server->begin();

    ArduinoOTA.setPasswordHash(UPDATE_OTA_PASSWORD);

    ArduinoOTA.onStart([]() {
        String type;
        if (ArduinoOTA.getCommand() == U_FLASH)
            type = "sketch";
        else // U_SPIFFS
            type = "filesystem";

        Serial.println("Start updating " + type);
    })
    .onEnd([]() {
        Serial.println("\nEnd");
    })
    .onProgress([](unsigned int progress, unsigned int total) {
        Serial.printf("Progress: %u%%\r", (progress / (total / 100)));
    })
    .onError([](ota_error_t error) {
        Serial.printf("Error[%u]: ", error);
        if (error == OTA_AUTH_ERROR) Serial.println("Auth Failed");
        else if (error == OTA_BEGIN_ERROR) Serial.println("Begin Failed");
        else if (error == OTA_CONNECT_ERROR) Serial.println("Connect Failed");
        else if (error == OTA_RECEIVE_ERROR) Serial.println("Receive Failed");
        else if (error == OTA_END_ERROR) Serial.println("End Failed");
    });

    ArduinoOTA.begin();
}

Controller::~Controller() {
    
}

void Controller::update() {
    m_server->handleClient();
    ArduinoOTA.handle();
    changeBrightness();

    m_uptime = millis()/1000;
}

void Controller::changeBrightness() {
    LightNumber* numbers = m_clockLight->getNumbers();
    uint8_t hour = numbers[3].value*10 + numbers[2].value;

    uint16_t photoresistor = m_photoResistor->getValue();
    uint8_t brightness = m_photoResistor->getBrightness();

    bool standby = photoresistor > 3500 && hour >= 0 && hour < 8;

    m_clockLight->setBrightness(standby ? 1 : brightness);
    m_downLight->setBrightness(standby ? 0 : brightness+50);
    m_downLight->display();
}

void Controller::getClock() {
    struct tm timeinfo;
    if(!getLocalTime(&timeinfo)){
        m_server->send(500, "application/json", getResponse(500));
        delay(300);
        return;
    }

    char dateStr[20];
    snprintf(dateStr, 20, "%d-%d-%d %d:%d:%d", (timeinfo.tm_year+1900), (timeinfo.tm_mon+1), timeinfo.tm_mday, timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);

    LightNumber* numbers = m_clockLight->getNumbers();
    char numbersStr[5];
    snprintf(numbersStr, 5, "%d%d%d%d", numbers[3].value, numbers[2].value, numbers[1].value, numbers[0].value);

    DynamicJsonDocument response(512);
    response["status"] = 200;
    response["version"] = VERSION;
    response["time"] = dateStr;
    response["mode"] = m_clockLight->getMode();
    response["value"] = numbersStr;
    response["uptime"] = numbers[3].value*10 + numbers[2].value;
    response["startup"] = Memory::getUInt("STARTUP_COUNT");
    response["photoresistor"] = m_photoResistor->getValue();
    
    JsonObject lightsObj = response.createNestedObject("lights");
    
    JsonObject clocklightObj = lightsObj.createNestedObject("clocklight");
    clocklightObj["brightness"] = m_clockLight->getBrightness();
    JsonArray clocklightColors = clocklightObj.createNestedArray("colors");
    for(uint8_t i = 0; i < 4; i++) {
        clocklightColors.add(numbers[i].color);
    }

    uint32_t* colors = m_downLight->getColors();
    JsonObject downlightObj = lightsObj.createNestedObject("downlight");
    downlightObj["brightness"] = m_downLight->getBrightness();
    JsonArray downlightColors = downlightObj.createNestedArray("colors");
    for(uint8_t i = 0; i < 14; i++) {
        downlightColors.add(colors[i]);
    }

    m_server->send(200, "application/json", getResponse(response));
}

void Controller::putClock() {
    if(m_server->hasArg("plain") == false) {
        m_server->send(404, "application/json", getResponse(404));
        return;
    }
    DynamicJsonDocument jsonDocument(512);
    String body = m_server->arg("plain");
    deserializeJson(jsonDocument, body);
    JsonObject obj = jsonDocument.as<JsonObject>();

    uint8_t mode = obj["mode"].as<uint8_t>();
    uint32_t colorHours = obj["colors"]["hours"][0].as<uint8_t>()
                            | (obj["colors"]["hours"][1].as<uint8_t>() << 8)
                            | (obj["colors"]["hours"][2].as<uint8_t>() << 16);
    uint32_t colorMinutes = obj["colors"]["minutes"][0].as<uint8_t>()
                            | (obj["colors"]["minutes"][1].as<uint8_t>() << 8)
                            | (obj["colors"]["minutes"][2].as<uint8_t>() << 16);

    m_server->send(200, "application/json", getResponse(200));
}

String Controller::getResponse(DynamicJsonDocument respObj) {
    String resp;
    serializeJson(respObj, resp);

    return resp;
}

String Controller::getResponse(int status) {
    DynamicJsonDocument respObj(512);
    respObj["status"] = status;

    String resp;
    serializeJson(respObj, resp);

    return resp;
}
