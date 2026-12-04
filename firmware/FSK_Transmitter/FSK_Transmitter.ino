
#include <Arduino.h>
#include <SPI.h>

// ========================================
// AD9833 FSK TRANSMITTER
// ========================================

#define AD9833_FSYNC 5
#define AD9833_SCLK  18
#define AD9833_SDATA 23

const uint32_t MCLK = 25000000UL;

const float FREQ_0 = 2000.0f;
const float FREQ_1 = 4000.0f;

const unsigned int BIT_DURATION_MS = 10;
const unsigned int MESSAGE_DELAY_MS = 1000;

const char* MESSAGE = "10110010";

SPISettings ad9833SPI(1000000, MSBFIRST, SPI_MODE2);

// ========================================
// ESP32 ADC RECEIVER TEST
// ========================================

const int ADC_PIN = 34;



void readReceiverADC() {
  static unsigned long lastRead = 0;
  static bool captured = false;
  if (captured) return;
  captured = true;

  if (millis() - lastRead < 500) return;
  lastRead = millis();

  const int N = 200;
  const uint32_t SAMPLE_INTERVAL_US = 50;

  uint16_t samples[N];
  uint32_t timestamps[N];

  uint32_t start = micros();

  // Capture without printing during sampling
  for (int i = 0; i < N; i++) {
    while ((uint32_t)(micros() - start) <
           (uint32_t)i * SAMPLE_INTERVAL_US) {
      // Wait for next scheduled sample
    }

    timestamps[i] = micros();
    samples[i] = analogRead(ADC_PIN);
  }

  uint32_t duration =
      timestamps[N - 1] - timestamps[0];

  float actualRate =
      (N - 1) * 1000000.0f / duration;

  Serial.println();
  Serial.println("=== ADC WAVEFORM CAPTURE ===");

  Serial.print("Measured sample rate: ");
  Serial.print(actualRate, 1);
  Serial.println(" samples/sec");

  Serial.println("First 40 samples:");

  for (int i = 0; i < 40; i++) {
    Serial.println(samples[i]);
  }
}


// ========================================
// AD9833 COMMUNICATION
// ========================================

void writeAD9833(uint16_t data) {
  SPI.beginTransaction(ad9833SPI);

  digitalWrite(AD9833_FSYNC, LOW);
  SPI.transfer16(data);
  digitalWrite(AD9833_FSYNC, HIGH);

  SPI.endTransaction();
}

uint32_t calculateTuningWord(float frequency) {
  return (uint32_t)round(
    ((double)frequency * 268435456.0) / MCLK
  );
}

void setFrequencyRegister(uint8_t reg, float frequency) {
  uint32_t word = calculateTuningWord(frequency);

  uint16_t prefix = (reg == 0) ? 0x4000 : 0x8000;

  uint16_t lowWord = prefix | (word & 0x3FFF);
  uint16_t highWord = prefix | ((word >> 14) & 0x3FFF);

  writeAD9833(lowWord);
  writeAD9833(highWord);
}

void initializeAD9833() {
  // Reset and enable B28 (28-bit frequency writes)
  writeAD9833(0x2100);

  setFrequencyRegister(0, FREQ_0);
  setFrequencyRegister(1, FREQ_1);

  // Configure phase registers to 0
  writeAD9833(0xC000);
  writeAD9833(0xE000);

  // Exit reset, enable sine output, select FREQ0
  writeAD9833(0x2000);
}

void selectFSKFrequency(bool bit) {
  // FSELECT = bit 11
  // Select FREQ1 for binary 1, FREQ0 for binary 0
  writeAD9833(bit ? 0x2800 : 0x2000);
}

// ========================================
// SETUP
// ========================================

void setup() {
  Serial.begin(115200);

  pinMode(AD9833_FSYNC, OUTPUT);
  digitalWrite(AD9833_FSYNC, HIGH);

  SPI.begin(
    AD9833_SCLK,
    -1,
    AD9833_SDATA,
    AD9833_FSYNC
  );

  initializeAD9833();

  // ADC configuration
  pinMode(ADC_PIN, INPUT);
  analogReadResolution(12);
  analogSetPinAttenuation(ADC_PIN, ADC_11db);

  Serial.println();
  Serial.println("AD9833 FSK TX initialized");
  Serial.println("Repeating bits: 10110010, nominal 100 bit/s");
  Serial.println("ESP32 ADC voltage measurement initialized");
}

// ========================================
// MAIN LOOP
// ========================================

void loop() {
  // Transmit the binary message
  for (int i = 0; MESSAGE[i] != '\0'; i++) {
    bool bit = (MESSAGE[i] == '1');

    selectFSKFrequency(bit);

    delay(BIT_DURATION_MS);
  }

  // Return to 2kHz during the idle period
  selectFSKFrequency(false);

  // Measure the ADC throughout the idle period
  unsigned long start = millis();

  while (millis() - start < MESSAGE_DELAY_MS) {
    readReceiverADC();
    delay(10);
  }
}
