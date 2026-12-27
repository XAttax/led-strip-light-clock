// Colours computed by the firmware itself, for PainterTest.kt. To refresh them after a change in Painter.cpp or
// Scene.cpp, from the root of the repository:
//   g++ -std=gnu++17 -Ifirmware/lib/ClockCore/src app/src/test/reference/painter_reference.cpp
//       firmware/lib/ClockCore/src/{Painter,Scene,Color}.cpp -o /tmp/reference && /tmp/reference > app/src/test/resources/painter.txt
#include <Painter.h>

#include <cstdio>

int main() {
    using namespace geometry;
    for (const Scene& scene : scenes::builtIn()) {
        for (float seconds : {0.f, 7.3f, 1234.5f}) {
            Painter digits, boxes;
            digits.setLayer(scene.digits);
            boxes.setLayer(scene.boxes);
            digits.advance(seconds);
            boxes.advance(seconds);
            for (int led = 0; led < kDigitLeds; led += 17) {
                const int digit = kDigits - 1 - led / (kDigitLeds / kDigits);
                const Rgb c = digits.at(digitLed(led), digit, kDigits, led);
                printf("%s %.1f digits %d %.5f %.5f %.5f\n", scene.id, seconds, led, c.r, c.g, c.b);
            }
            for (int cell = 0; cell < kBoxes; cell += 3) {
                const Rgb c = boxes.at(box(cell), cell, kBoxes, kDigitLeds + cell);
                printf("%s %.1f boxes %d %.5f %.5f %.5f\n", scene.id, seconds, cell, c.r, c.g, c.b);
            }
        }
    }
}
