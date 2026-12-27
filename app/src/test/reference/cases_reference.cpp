// What the firmware itself makes of the display cases, for CaseEffectsTest.kt. To refresh it after a change in
// CaseEffects.cpp, from the root of the repository:
//   g++ -std=gnu++17 -Ifirmware/lib/ClockCore/src app/src/test/reference/cases_reference.cpp
//       firmware/lib/ClockCore/src/{CaseEffects,Color}.cpp -o /tmp/reference && /tmp/reference > app/src/test/resources/cases.txt
#include <CaseEffects.h>

#include <cstdio>

int main() {
    const Rgb color = toLinear(rgb8(0xff9a3c));
    for (int e = 0; e < static_cast<int>(CaseEffect::Count); e++) {
        const CaseEffect effect = static_cast<CaseEffect>(e);
        for (uint32_t ms = 0; ms < 60'000; ms += 1237) {
            const int cell = ms / 1237 % geometry::kBoxes;
            const Rgb c = cases::at(effect, color, cell, ms);
            printf("effect %s %d %u %.5f %.5f %.5f\n", caseEffectName(effect), cell, ms, c.r, c.g, c.b);
        }
    }
    for (int count = 0; count <= geometry::kBoxes; count++) {
        cases::Cells on{};
        for (int i = 0; i < count; i++) on[i] = true;
        printf("spotlit %d", count);
        for (uint32_t turn = 0; turn < 16; turn++) printf(" %d", cases::spotlit(on, 5000, turn * 5000 + 123));
        printf("\n");
    }
    for (uint32_t ms = 0; ms < cases::kWaveMs; ms += 190) {
        for (int cell = 0; cell < geometry::kBoxes; cell += 3) {
            const cases::Wave wave = cases::wave(cell, ms);
            printf("wave %d %u %.5f %.5f %.5f\n", cell, ms, wave.hold, wave.light, wave.crest);
        }
    }
}
