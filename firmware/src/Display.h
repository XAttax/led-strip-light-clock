#pragma once

#include <Adafruit_NeoPixel.h>
#include <AmbientLight.h>
#include <Board.h>

// Draws the time on the digits and the ambient light in the boxes.
class Display {
public:
    void begin();
    void loop();

    const AmbientLight& ambient() const { return m_ambient; }
    uint8_t brightness() const { return m_shown; }

private:
    void readSensor(int hour);
    void draw(const struct tm* now);
    void drawDigit(uint8_t position, uint8_t segments, uint32_t color);

    Adafruit_NeoPixel m_digits{board::kDigitLeds, board::kDigitsPin, NEO_GRB + NEO_KHZ800};
    Adafruit_NeoPixel m_boxes{board::kBoxLeds, board::kBoxesPin, NEO_GRB + NEO_KHZ800};
    AmbientLight m_ambient;
    float m_brightness = 30;
    uint8_t m_shown = 0;
    int m_lastMinute = -2;
    uint32_t m_lastSample = 0;
    uint32_t m_lastFrame = 0;
    uint32_t m_lastDraw = 0;
};
