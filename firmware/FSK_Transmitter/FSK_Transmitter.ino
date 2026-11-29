// Mixed-Signal FSK Communication System — Milestone 2
// ESP32 Arduino framework + AD9833 DDS transmitter
// STATUS: Software prototype, pending board compilation and hardware validation.

#include <Arduino.h>
#include <SPI.h>
#include "ad9833_protocol.h"

// PROVISIONAL wiring: verify against KiCad schematic and ESP32 variant.
constexpr int PIN_FSYNC = 5;
constexpr int PIN_SCLK  = 18;
constexpr int PIN_MOSI  = 23;

// Confirm the oscillator frequency printed on your AD9833 module.
constexpr double MCLK_HZ = 25000000.0;
constexpr double FREQ_ZERO_HZ = 2000.0;
constexpr double FREQ_ONE_HZ  = 4000.0;
constexpr uint32_t BIT_DURATION_US = 10000; // nominal 100 bit/s
constexpr char MESSAGE[] = "10110010";

// CPOL=1, CPHA=0: clock idles high, data sampled on falling edge.
SPISettings ad9833Spi(1000000, MSBFIRST, SPI_MODE2);

void sendAD9833(uint16_t command) {
  SPI.beginTransaction(ad9833Spi);
  digitalWrite(PIN_FSYNC, LOW);
  // Explicit most-significant byte first. FSYNC stays low for both bytes.
  SPI.transfer(static_cast<uint8_t>(command >> 8));
  SPI.transfer(static_cast<uint8_t>(command & 0xFF));
  digitalWrite(PIN_FSYNC, HIGH);
  SPI.endTransaction();
}

void programFrequency(uint8_t reg, double frequencyHz) {
  const uint32_t word = AD9833::tuningWord(frequencyHz, MCLK_HZ);
  sendAD9833(AD9833::lowerWord(word, reg));
  sendAD9833(AD9833::upperWord(word, reg));
}

void initializeAD9833() {
  sendAD9833(AD9833::B28 | AD9833::RESET);  // 0x2100
  programFrequency(0, FREQ_ZERO_HZ);
  programFrequency(1, FREQ_ONE_HZ);
  sendAD9833(0xC000);  // PHASE0 = 0
  sendAD9833(AD9833::selectWord(0)); // 0x2000: sine, FREQ0, reset off
}

void sendMessage(const char* bits) {
  // Schedule symbol boundaries relative to one start time rather than
  // adding a full 10ms delay after every SPI transfer.
  uint32_t nextBoundary = micros();
  for (size_t i = 0; bits[i] != '\0'; ++i) {
    if (bits[i] != '0' && bits[i] != '1') continue;
    sendAD9833(AD9833::selectWord(bits[i] == '1' ? 1 : 0));
    nextBoundary += BIT_DURATION_US;
    // Signed difference is safe here because each wait is far below 2^31 us.
    while (static_cast<int32_t>(micros() - nextBoundary) < 0) {
      delayMicroseconds(20);
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_FSYNC, OUTPUT);
  digitalWrite(PIN_FSYNC, HIGH);
  SPI.begin(PIN_SCLK, -1, PIN_MOSI, PIN_FSYNC);
  initializeAD9833();
  Serial.println("AD9833 FSK TX initialized (hardware validation pending)");
  Serial.println("Repeating bits: 10110010, nominal 100 bit/s");
}

void loop() {
  sendMessage(MESSAGE);
  delay(1000); // Demo-only inter-message gap, not receiver framing
}
