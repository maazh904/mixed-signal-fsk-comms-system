#pragma once

#include <stdint.h>
#include <math.h>

// Protocol logic only. This header deliberately has no Arduino dependencies
// so the tuning-word and register-word calculations can be tested on a PC.
namespace AD9833 {
constexpr uint16_t B28 = 0x2000;
constexpr uint16_t FSELECT = 0x0800;
constexpr uint16_t RESET = 0x0100;
constexpr uint16_t FREQ0_ADDRESS = 0x4000;
constexpr uint16_t FREQ1_ADDRESS = 0x8000;
constexpr uint32_t ACCUMULATOR_SIZE = 268435456UL;  // 2^28
constexpr uint32_t MAX_TUNING_WORD = ACCUMULATOR_SIZE - 1;

inline uint32_t tuningWord(double frequencyHz, double mclkHz) {
    if (!isfinite(frequencyHz) || !isfinite(mclkHz) ||
        mclkHz <= 0.0 || frequencyHz < 0.0 || frequencyHz > mclkHz / 2.0) {
        return 0; // Caller validates requested parameters separately.
    }
    return static_cast<uint32_t>(round(frequencyHz * ACCUMULATOR_SIZE / mclkHz));
}

inline uint16_t lowerWord(uint32_t word, uint8_t reg) {
    return (reg == 0 ? FREQ0_ADDRESS : FREQ1_ADDRESS) |
           static_cast<uint16_t>(word & 0x3FFF);
}

inline uint16_t upperWord(uint32_t word, uint8_t reg) {
    return (reg == 0 ? FREQ0_ADDRESS : FREQ1_ADDRESS) |
           static_cast<uint16_t>((word >> 14) & 0x3FFF);
}

inline uint16_t selectWord(uint8_t reg) {
    return B28 | (reg == 1 ? FSELECT : 0);
}

inline double actualFrequency(uint32_t word, double mclkHz) {
    return static_cast<double>(word) * mclkHz / ACCUMULATOR_SIZE;
}
}
