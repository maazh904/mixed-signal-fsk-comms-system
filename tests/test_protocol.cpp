#include <cassert>
#include <cmath>
#include <cstdio>
#include "../firmware/FSK_Transmitter/ad9833_protocol.h"

int main() {
    constexpr double mclk = 25000000.0;
    const uint32_t m0 = AD9833::tuningWord(2000.0, mclk);
    const uint32_t m1 = AD9833::tuningWord(4000.0, mclk);

    assert(m0 == 21475);                // 0x00053E3
    assert(m1 == 42950);                // 0x000A7C6
    assert(AD9833::lowerWord(m0, 0) == 0x53E3);
    assert(AD9833::upperWord(m0, 0) == 0x4001);
    assert(AD9833::lowerWord(m1, 1) == 0xA7C6);
    assert(AD9833::upperWord(m1, 1) == 0x8002);
    assert((AD9833::B28 | AD9833::RESET) == 0x2100);
    assert(AD9833::selectWord(0) == 0x2000);
    assert(AD9833::selectWord(1) == 0x2800);
    assert(std::fabs(AD9833::actualFrequency(m0, mclk) - 2000.01522898674) < 1e-7);
    assert(std::fabs(AD9833::actualFrequency(m1, mclk) - 4000.03045797348) < 1e-7);

    std::puts("PASS: DDS tuning words, 14-bit register splitting, control bits, frequency math");
    std::puts("EXPECTED SPI COMMAND SEQUENCE (hex):");
    std::puts("2100 53E3 4001 A7C6 8002 C000 2000");
    return 0;
}
