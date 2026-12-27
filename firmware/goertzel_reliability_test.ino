#include <Arduino.h>
#include <SPI.h>
#include <math.h>

// ========================================
// AD9833 TRANSMITTER
// ========================================
#define AD9833_FSYNC 5
#define AD9833_SCLK 18
#define AD9833_SDATA 23

const uint32_t MCLK = 25000000UL;
const float FREQ_0 = 2000.0f;
const float FREQ_1 = 4000.0f;
const unsigned int BIT_DURATION_MS = 10;
const unsigned int MESSAGE_DELAY_MS = 1000;
const char* MESSAGE = "10110010";

SPISettings ad9833SPI(1000000, MSBFIRST, SPI_MODE2);

// ========================================
// ADC SETTINGS
// ========================================
const int ADC_PIN = 34;
const int NUM_SAMPLES = 200;
const uint32_t SAMPLE_INTERVAL_US = 50;
const int NUM_TRIALS = 100;
uint16_t samples[NUM_SAMPLES];

// ========================================
// AD9833 FUNCTIONS
// ========================================
void writeAD9833(uint16_t data) {
  SPI.beginTransaction(ad9833SPI);
  digitalWrite(AD9833_FSYNC, LOW);
  SPI.transfer16(data);
  digitalWrite(AD9833_FSYNC, HIGH);
  SPI.endTransaction();
}

uint32_t calculateTuningWord(float frequency) {
  return (uint32_t)round(((double)frequency * 268435456.0) / MCLK);
}

void setFrequencyRegister(uint8_t reg, float frequency) {
  uint32_t word = calculateTuningWord(frequency);
  uint16_t prefix = (reg == 0) ? 0x4000 : 0x8000;
  writeAD9833(prefix | (word & 0x3FFF));
  writeAD9833(prefix | ((word >> 14) & 0x3FFF));
}

void initializeAD9833() {
  writeAD9833(0x2100);
  setFrequencyRegister(0, FREQ_0);
  setFrequencyRegister(1, FREQ_1);
  writeAD9833(0xC000);
  writeAD9833(0xE000);
  writeAD9833(0x2000);
}

void selectFSKFrequency(bool bit) {
  writeAD9833(bit ? 0x2800 : 0x2000);
}

// ========================================
// GOERTZEL ALGORITHM
// ========================================
float goertzelPower(const uint16_t data[], int N,
                    float frequency, float sampleRate) {
  float omega = 2.0f * PI * frequency / sampleRate;
  float coeff = 2.0f * cosf(omega);
  float mean = 0.0f;
  for (int i = 0; i < N; i++) mean += data[i];
  mean /= N;

  float s1 = 0.0f;
  float s2 = 0.0f;
  for (int i = 0; i < N; i++) {
    float y = data[i] - mean;
    float s0 = y + coeff * s1 - s2;
    s2 = s1;
    s1 = s0;
  }
  return s1 * s1 + s2 * s2 - coeff * s1 * s2;
}

// ========================================
// ADC CAPTURE
// ========================================
float captureADC() {
  uint32_t start = micros();
  uint32_t firstSampleTime = 0;
  uint32_t lastSampleTime = 0;

  for (int i = 0; i < NUM_SAMPLES; i++) {
    while ((uint32_t)(micros() - start) <
           (uint32_t)i * SAMPLE_INTERVAL_US) {
      // Wait for scheduled sample time
    }
    uint32_t timestamp = micros();
    if (i == 0) firstSampleTime = timestamp;
    if (i == NUM_SAMPLES - 1) lastSampleTime = timestamp;
    samples[i] = analogRead(ADC_PIN);
  }
  uint32_t duration = lastSampleTime - firstSampleTime;
  if (duration == 0) return 0.0f;
  return (NUM_SAMPLES - 1) * 1000000.0f / duration;
}

// ========================================
// REPEATED DETECTION TEST
// ========================================
void runDetectionTest(bool expectedBit) {
  selectFSKFrequency(expectedBit);
  delay(20); // Let analog receiver settle

  int correct = 0;
  int incorrect = 0;
  float minRatio = INFINITY;
  float sumRatio = 0.0f;
  float minSampleRate = INFINITY;
  float maxSampleRate = 0.0f;

  Serial.println();
  Serial.println("==============================");
  Serial.print("TESTING ");
  Serial.print(expectedBit ? "4 kHz" : "2 kHz");
  Serial.print(" | Expected bit: ");
  Serial.println(expectedBit ? 1 : 0);
  Serial.println("==============================");

  for (int trial = 0; trial < NUM_TRIALS; trial++) {
    float sampleRate = captureADC();
    if (sampleRate <= 0.0f) {
      incorrect++;
      continue;
    }

    if (sampleRate < minSampleRate) minSampleRate = sampleRate;
    if (sampleRate > maxSampleRate) maxSampleRate = sampleRate;

    float power2k = goertzelPower(samples, NUM_SAMPLES, FREQ_0, sampleRate);
    float power4k = goertzelPower(samples, NUM_SAMPLES, FREQ_1, sampleRate);
    bool detectedBit = (power4k > power2k);

    if (detectedBit == expectedBit) correct++;
    else incorrect++;

    float expectedPower = expectedBit ? power4k : power2k;
    float otherPower = expectedBit ? power2k : power4k;
    float ratio = expectedPower / max(otherPower, 0.000001f);
    if (ratio < minRatio) minRatio = ratio;
    sumRatio += ratio;

    if ((trial + 1) % 10 == 0) {
      Serial.print("Completed ");
      Serial.print(trial + 1);
      Serial.print("/");
      Serial.println(NUM_TRIALS);
    }
  }

  float accuracy = 100.0f * correct / NUM_TRIALS;
  Serial.println();
  Serial.println("=== TEST RESULTS ===");
  Serial.print("Expected bit: "); Serial.println(expectedBit ? 1 : 0);
  Serial.print("Correct detections: "); Serial.println(correct);
  Serial.print("Incorrect detections: "); Serial.println(incorrect);
  Serial.print("Accuracy: "); Serial.print(accuracy, 2); Serial.println("%");
  Serial.print("Minimum power ratio: "); Serial.println(minRatio, 2);
  Serial.print("Average power ratio: "); Serial.println(sumRatio / NUM_TRIALS, 2);
  Serial.print("Sample rate range: ");
  Serial.print(minSampleRate, 1);
  Serial.print(" - ");
  Serial.println(maxSampleRate, 1);
}

// ========================================
// SETUP
// ========================================
void setup() {
  Serial.begin(115200);
  pinMode(AD9833_FSYNC, OUTPUT);
  digitalWrite(AD9833_FSYNC, HIGH);
  SPI.begin(AD9833_SCLK, -1, AD9833_SDATA, AD9833_FSYNC);
  initializeAD9833();

  pinMode(ADC_PIN, INPUT);
  analogReadResolution(12);
  analogSetPinAttenuation(ADC_PIN, ADC_11db);

  delay(1000);
  Serial.println();
  Serial.println("FSK GOERTZEL RELIABILITY TEST");
  Serial.println("100 trials per frequency");
  runDetectionTest(false);
  runDetectionTest(true);
  selectFSKFrequency(false);
  Serial.println();
  Serial.println("ALL TESTS FINISHED");
}

// ========================================
// MAIN LOOP
// ========================================
void loop() {
  for (int i = 0; MESSAGE[i] != '\0'; i++) {
    selectFSKFrequency(MESSAGE[i] == '1');
    delay(BIT_DURATION_MS);
  }
  selectFSKFrequency(false);
  delay(MESSAGE_DELAY_MS);
}
