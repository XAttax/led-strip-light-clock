#pragma once

#include <cstdint>

// How the clock is wired.
namespace board {

constexpr uint8_t kDigitsPin = 26;
constexpr uint8_t kBoxesPin = 27;
constexpr uint8_t kSensorPin = 34;

constexpr uint8_t kLedsPerSegment = 9;
constexpr uint8_t kSegmentsPerDigit = 7;
constexpr uint8_t kDigits = 4;  // digit 0 is the rightmost one
constexpr uint16_t kDigitLeds = kDigits * kSegmentsPerDigit * kLedsPerSegment;
constexpr uint8_t kBoxLeds = 14;

}  // namespace board
