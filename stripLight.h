#ifndef LIGHT_H
#define LIGHT_H

#include <stdint.h>
#include <Adafruit_NeoPixel.h>

struct Light {
    uint32_t color;
    bool enabled;
};

class StripLight
{
    public:
        StripLight(uint16_t count, uint16_t pin);
        ~StripLight();
        void update() { m_light->show(); }
        void clear() { m_light->clear(); }
        void show() { m_light->show(); }
        void setBrightness(uint8_t value) { m_light->setBrightness(value); }; // 0 to 255
        uint8_t getBrightness() { return m_light->getBrightness(); };
        void set(uint16_t index, uint32_t color) { m_light->setPixelColor(index, color);  }

    protected:
        Adafruit_NeoPixel* m_light;
        static const uint8_t NB_LEDS_PER_SEGMENT;
        static const uint8_t NB_LEDS_PER_NUMBER;

    private:
        uint16_t m_count;
        uint16_t m_pin;
};

#endif
