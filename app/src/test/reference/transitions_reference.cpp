// Transitions computed by the firmware itself, for TransitionsTest.kt. To refresh them after a change in Transitions.cpp,
// from the root of the repository:
//   g++ -std=gnu++17 -Ifirmware/lib/ClockCore/src app/src/test/reference/transitions_reference.cpp
//       firmware/lib/ClockCore/src/Transitions.cpp -o /tmp/reference && /tmp/reference > app/src/test/resources/transitions.txt
#include <Glyphs.h>
#include <Transitions.h>

#include <cstdio>
#include <initializer_list>

int main() {
    const char* names[] = {"none", "fade", "wipe", "morph", "roll", "comet", "sparkle", "neon"};
    const int changes[][2] = {{5, 6}, {9, 0}, {1, 2}, {10, 7}, {8, 8}};
    for (int i = 0; i < 8; i++) {
        for (const auto& change : changes) {
            const int before = glyphs::digit(change[0]), after = glyphs::digit(change[1]);
            for (float t : {0.f, 0.13f, 0.31f, 0.5f, 0.72f, 0.94f, 1.f}) {
                for (int led = 0; led < 63; led += 4) {
                    const auto light = transitions::at(static_cast<Transition>(i), before, after, led, t, 42);
                    printf("%s %d %d %d %.2f 42 %.5f %.5f\n", names[i], before, after, led, t, light.amount, light.spark);
                }
            }
        }
    }
}
