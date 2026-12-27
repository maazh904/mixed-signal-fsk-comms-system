#include <Arduino.h>
#include <SPI.h>
#include <math.h>

// Milestone 7: negative-control test on constant 2 kHz and 4 kHz carriers.
// Same ESP32 schedules the AD9833 and samples its conditioned output.
// 100 ADC captures per carrier, no preamble or payload transmitted.

#define AD9833_FSYNC 5
#define AD9833_SCLK 18
#define AD9833_SDATA 23

const uint32_t MCLK = 25000000UL;
const float FREQ_0 = 2000.0f;
const float FREQ_1 = 4000.0f;
SPISettings ad9833SPI(1000000, MSBFIRST, SPI_MODE2);

const char FRAME[] = "101010101101001110110010";
const char PAYLOAD[] = "10110010";
const int FRAME_BITS = 24;
const int HEADER_BITS = 16;
const int PAYLOAD_BITS = 8;
const int NUM_TRIALS = 100;
const uint32_t BIT_DURATION_US = 400; // 2500 bits/s

const int ADC_PIN = 34;
const int SAMPLE_RATE = 20000;
const uint32_t SAMPLE_INTERVAL_US = 50;
const int SAMPLES_PER_BIT = 8;
const int TOTAL_SAMPLES = 6000;
const int WINDOW_SAMPLES = 8; // Entire symbol
const int WINDOW_OFFSET = 0;
const int MAX_SEARCH_START = 1000;
const int SEARCH_STEP = 1;
const float SYNC_THRESHOLD = 0.60f;
uint16_t adcBuffer[TOTAL_SAMPLES];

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

float goertzelPower(const uint16_t data[], int N,
                    float frequency, float sampleRate) {
  float omega = 2.0f * PI * frequency / sampleRate;
  float coeff = 2.0f * cosf(omega);
  float mean = 0.0f;
  for (int i = 0; i < N; i++) mean += data[i];
  mean /= N;
  float s1 = 0.0f, s2 = 0.0f;
  for (int i = 0; i < N; i++) {
    float y = data[i] - mean;
    float s0 = y + coeff * s1 - s2;
    s2 = s1;
    s1 = s0;
  }
  return s1 * s1 + s2 * s2 - coeff * s1 * s2;
}

float getBitConfidence(int startSample) {
  float p2k = goertzelPower(&adcBuffer[startSample], WINDOW_SAMPLES,
                            FREQ_0, SAMPLE_RATE);
  float p4k = goertzelPower(&adcBuffer[startSample], WINDOW_SAMPLES,
                            FREQ_1, SAMPLE_RATE);
  return (p4k - p2k) / (p4k + p2k + 1.0f);
}


void captureADC() {
  uint32_t start = micros();
  for (int i = 0; i < TOTAL_SAMPLES; ++i) {
    uint32_t target = (uint32_t)i * SAMPLE_INTERVAL_US;
    while ((uint32_t)(micros() - start) < target) {}
    adcBuffer[i] = analogRead(ADC_PIN);
  }
}

int findFrameStart(float &bestScore) {
  bestScore = -1000.0f;
  int bestStart = -1;
  for (int candidate = 0; candidate <= MAX_SEARCH_START;
       candidate += SEARCH_STEP) {
    float score = 0.0f;
    for (int bit = 0; bit < HEADER_BITS; ++bit) {
      int idx = candidate + bit * SAMPLES_PER_BIT + WINDOW_OFFSET;
      if (idx + WINDOW_SAMPLES > TOTAL_SAMPLES) {
        score = -1000.0f;
        break;
      }
      float confidence = getBitConfidence(idx);
      score += (FRAME[bit] == '1') ? confidence : -confidence;
    }
    score /= HEADER_BITS;
    if (score > bestScore) {
      bestScore = score;
      bestStart = candidate;
    }
  }
  return (bestScore < SYNC_THRESHOLD) ? -1 : bestStart;
}

void testNoFrame(bool idleBit) {
  const int TRIALS = 100;
  int falseDetections = 0;
  float highestScore = -1000.0f;
  float lowestScore = 1000.0f;
  float scoreSum = 0.0f;

  Serial.println();
  Serial.println("==============================");
  Serial.print("NO-FRAME CONTROL: CONSTANT ");
  Serial.println(idleBit ? "4 kHz" : "2 kHz");
  Serial.println("==============================");

  selectFSKFrequency(idleBit);
  delay(20);

  for (int trial = 1; trial <= TRIALS; ++trial) {
    captureADC();
    float score;
    int start = findFrameStart(score);
    if (score > highestScore) highestScore = score;
    if (score < lowestScore) lowestScore = score;
    scoreSum += score;
    if (start >= 0) {
      ++falseDetections;
      Serial.print("Trial "); Serial.print(trial);
      Serial.print(" | FALSE DETECTION, score: ");
      Serial.println(score, 4);
    }
    if (trial % 10 == 0) {
      Serial.print("Completed "); Serial.print(trial);
      Serial.print("/"); Serial.println(TRIALS);
    }
  }

  Serial.println("=== NO-FRAME RESULTS ===");
  Serial.print("Carrier frequency: ");
  Serial.print(idleBit ? 4000 : 2000); Serial.println(" Hz");
  Serial.print("Trials: "); Serial.println(TRIALS);
  Serial.print("False detections: "); Serial.println(falseDetections);
  Serial.print("False detection rate: ");
  Serial.print(100.0f * falseDetections / TRIALS, 2); Serial.println("%");
  Serial.print("Highest sync score: "); Serial.println(highestScore, 4);
  Serial.print("Lowest sync score: "); Serial.println(lowestScore, 4);
  Serial.print("Average sync score: "); Serial.println(scoreSum / TRIALS, 4);
  Serial.print("Synchronization threshold: "); Serial.println(SYNC_THRESHOLD, 2);
  Serial.println(falseDetections == 0 ? "RESULT: PASS" : "RESULT: FALSE DETECTIONS OBSERVED");
}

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

  Serial.println("MILESTONE 7 - NO-FRAME CONTROL TEST");
  Serial.println("2500-bps decoder settings, constant carriers");
  testNoFrame(false);
  testNoFrame(true);
  selectFSKFrequency(false);
  Serial.println("ALL NO-FRAME TESTS COMPLETE");
}

void loop() {
  // Run tests once after reset.
}
