#pragma once

#include <cstdint>

// Seven-segment shapes. Bit n is the n-th segment along the LED strip, which runs
// through each digit in the order b a f g c d e:
//
//      --a--
//     f     b
//      --g--
//     e     c
//      --d--
namespace glyphs {

enum Segment : uint8_t {
    B = 1 << 0,
    A = 1 << 1,
    F = 1 << 2,
    G = 1 << 3,
    C = 1 << 4,
    D = 1 << 5,
    E = 1 << 6,
};

constexpr uint8_t kBlank = 0;
constexpr uint8_t kDash = G;
constexpr uint8_t kC = A | D | E | F, kO = C | D | E | G, kN = C | E | G;  // "Conn"
constexpr uint8_t kU = B | C | D | E | F, kP = A | B | E | F | G;           // "UP"

constexpr uint8_t kDigits[10] = {
    A | B | C | D | E | F,      // 0
    B | C,                      // 1
    A | B | D | E | G,          // 2
    A | B | C | D | G,          // 3
    B | C | F | G,              // 4
    A | C | D | F | G,          // 5
    A | C | D | E | F | G,      // 6
    A | B | C,                  // 7
    A | B | C | D | E | F | G,  // 8
    A | B | C | D | F | G,      // 9
};

constexpr uint8_t digit(uint8_t value) { return value < 10 ? kDigits[value] : kBlank; }

}  // namespace glyphs
