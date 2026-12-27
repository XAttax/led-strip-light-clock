#pragma once

#include <cstdint>

// Where every light is. The clock is a grid of 7 x 2 square boxes: x runs from 0 (left) to 7
// (right), y from 0 (top) to 2 (bottom). The segments of the digits are the edges of the boxes.
namespace geometry {

constexpr int kColumns = 7;
constexpr int kRows = 2;
constexpr int kBoxes = kColumns * kRows;  // cells are numbered row by row, from the top left
constexpr int kColonColumn = 3;           // between the hours and the minutes

constexpr int kDigits = 4;  // digit 0 is the rightmost one: minute units
constexpr int kSegments = 7;
constexpr int kLedsPerSegment = 9;
constexpr int kDigitLeds = kDigits * kSegments * kLedsPerSegment;

struct Point {
    float x = 0, y = 0;
};

// The strip runs through each digit in one stroke: up b, left a, down f, right g, down c, left d, up e.
// Read from the arrows printed on the strips (docs/images/02.jpg).
constexpr Point digitLed(int index) {
    const int digit = index / (kSegments * kLedsPerSegment);
    const int segment = index / kLedsPerSegment % kSegments;
    const float along = (index % kLedsPerSegment + 0.5f) / kLedsPerSegment;
    const float left = 2.0f * (kDigits - 1 - digit);
    switch (segment) {
        case 0: return {left + 1, 1 - along};
        case 1: return {left + 1 - along, 0};
        case 2: return {left, along};
        case 3: return {left + along, 1};
        case 4: return {left + 1, 1 + along};
        case 5: return {left + 1 - along, 2};
        default: return {left, 2 - along};
    }
}

constexpr Point box(int cell) { return {cell % kColumns + 0.5f, cell / kColumns + 0.5f}; }

}  // namespace geometry
