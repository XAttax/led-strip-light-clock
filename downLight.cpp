#include "downLight.h"

DownLight::DownLight() : StripLight() {
    FastLED.addLeds<WS2812B, LEDDOWN_PIN, GRB>(m_leds, LEDDOWN_COUNT);
}

DownLight::~DownLight() {

}
