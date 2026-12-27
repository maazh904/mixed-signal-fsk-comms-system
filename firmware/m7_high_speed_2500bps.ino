#include <Arduino.h>
#include <SPI.h>
#include <math.h>

// Milestone 7: 2500-bps shared-clock FSK frame reliability test.
// Same ESP32 schedules the AD9833 and samples its conditioned output.
// 100 frames, varied TX onset, 24 bits/frame, 8 payload bits/frame.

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

int syncedFrames = 0;
int correctFrames = 0;
int frameErrors = 0;
int bitErrors = 0;
int decodedBits = 0;
uint32_t totalLateSamples = 0;
uint32_t maxLateSamples = 0;
float minSyncScore = 2.0f;
float sumSyncScore = 0.0f;
float minSampleRate = INFINITY;
float maxSampleRate = 0.0f;
int minDetectedStart = TOTAL_SAMPLES;
int maxDetectedStart = 0;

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

void captureFrame(uint32_t txDelayUs) {
  selectFSKFrequency(false);
  uint32_t captureStart = micros();
  int previousBit = -1;
  bool txFinished = false;
  uint32_t firstTime = 0, lastTime = 0;
  uint32_t lateSamples = 0;

  for (int i = 0; i < TOTAL_SAMPLES; i++) {
    uint32_t target = (uint32_t)i * SAMPLE_INTERVAL_US;
    while ((uint32_t)(micros() - captureStart) < target) {}
    uint32_t elapsed = micros() - captureStart;

    if (elapsed >= txDelayUs &&
        elapsed < txDelayUs + FRAME_BITS * BIT_DURATION_US) {
      int bitIndex = (elapsed - txDelayUs) / BIT_DURATION_US;
      if (bitIndex != previousBit) {
        selectFSKFrequency(FRAME[bitIndex] == '1');
        previousBit = bitIndex;
      }
    } else if (elapsed >= txDelayUs + FRAME_BITS * BIT_DURATION_US &&
               !txFinished) {
      selectFSKFrequency(false);
      txFinished = true;
    }

    uint32_t sampleTime = micros();
    if (i == 0) firstTime = sampleTime;
    if (i == TOTAL_SAMPLES - 1) lastTime = sampleTime;
    if ((uint32_t)(sampleTime - captureStart) >
        target + SAMPLE_INTERVAL_US) lateSamples++;
    adcBuffer[i] = analogRead(ADC_PIN);
  }

  selectFSKFrequency(false);
  float actualRate = (TOTAL_SAMPLES - 1) * 1000000.0f /
                     (lastTime - firstTime);
  if (actualRate < minSampleRate) minSampleRate = actualRate;
  if (actualRate > maxSampleRate) maxSampleRate = actualRate;
  totalLateSamples += lateSamples;
  if (lateSamples > maxLateSamples) maxLateSamples = lateSamples;
}

int findFrameStart(float &bestScore) {
  bestScore = -1000.0f;
  int bestStart = -1;
  for (int candidate = 0; candidate <= MAX_SEARCH_START;
       candidate += SEARCH_STEP) {
    float score = 0.0f;
    for (int bit = 0; bit < HEADER_BITS; bit++) {
      int sampleIndex = candidate + bit * SAMPLES_PER_BIT + WINDOW_OFFSET;
      float confidence = getBitConfidence(sampleIndex);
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

void decodeFrame(int trial, uint32_t txDelayUs) {
  float syncScore = 0.0f;
  int frameStart = findFrameStart(syncScore);
  if (syncScore < minSyncScore) minSyncScore = syncScore;
  sumSyncScore += syncScore;
  if (frameStart < 0) {
    frameErrors++;
    Serial.print("Trial "); Serial.print(trial);
    Serial.println(": SYNCHRONIZATION FAILED");
    return;
  }

  syncedFrames++;
  if (frameStart < minDetectedStart) minDetectedStart = frameStart;
  if (frameStart > maxDetectedStart) maxDetectedStart = frameStart;
  char received[PAYLOAD_BITS + 1];
  int errorsThisFrame = 0;
  for (int bit = 0; bit < PAYLOAD_BITS; bit++) {
    int sampleIndex = frameStart +
                      (HEADER_BITS + bit) * SAMPLES_PER_BIT + WINDOW_OFFSET;
    float confidence = getBitConfidence(sampleIndex);
    received[bit] = (confidence > 0.0f) ? '1' : '0';
    if (received[bit] != PAYLOAD[bit]) {
      bitErrors++;
      errorsThisFrame++;
    }
    decodedBits++;
  }
  received[PAYLOAD_BITS] = '\0';

  if (errorsThisFrame == 0) {
    correctFrames++;
  } else {
    frameErrors++;
    Serial.print("Trial "); Serial.print(trial);
    Serial.print(" | Expected: "); Serial.print(PAYLOAD);
    Serial.print(" | Received: "); Serial.print(received);
    Serial.print(" | Sync score: "); Serial.print(syncScore, 4);
    Serial.print(" | Start sample: "); Serial.print(frameStart);
    Serial.print(" | Nominal TX start: ");
    Serial.println(txDelayUs / SAMPLE_INTERVAL_US);
  }
}

void printResults() {
  Serial.println();
  Serial.println("==============================");
  Serial.println("FINAL RELIABILITY RESULTS");
  Serial.println("==============================");
  Serial.print("Frames tested: "); Serial.println(NUM_TRIALS);
  Serial.print("Synchronized frames: "); Serial.println(syncedFrames);
  Serial.print("Correct frames: "); Serial.println(correctFrames);
  Serial.print("Frame errors: "); Serial.println(frameErrors);
  Serial.print("Frame success rate: ");
  Serial.print(100.0f * correctFrames / NUM_TRIALS, 2);
  Serial.println("%");
  Serial.print("Frame error rate: ");
  Serial.print(100.0f * frameErrors / NUM_TRIALS, 2);
  Serial.println("%");
  Serial.print("Payload bits decoded: "); Serial.println(decodedBits);
  Serial.print("Payload bit errors: "); Serial.println(bitErrors);
  if (decodedBits > 0) {
    Serial.print("BER (synchronized frames): ");
    Serial.println((float)bitErrors / decodedBits, 6);
  } else {
    Serial.println("BER: N/A");
  }
  Serial.print("Minimum sync score: ");
  Serial.println(minSyncScore, 4);
  Serial.print("Average sync score: ");
  Serial.println(sumSyncScore / NUM_TRIALS, 4);
  if (syncedFrames > 0) {
    Serial.print("Detected start range: ");
    Serial.print(minDetectedStart);
    Serial.print(" - ");
    Serial.println(maxDetectedStart);
  }
  Serial.print("Total late samples: ");
  Serial.println(totalLateSamples);
  Serial.print("Max late samples in one frame: ");
  Serial.println(maxLateSamples);
  Serial.print("Average sample rate range: ");
  Serial.print(minSampleRate, 1);
  Serial.print(" - ");
  Serial.println(maxSampleRate, 1);
  Serial.println();
  Serial.println("TEST COMPLETE");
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

  Serial.println();
  Serial.println("MILESTONE 7 - 2500 BPS RELIABILITY TEST");
  Serial.println("100 frames at 2500 bps, variable TX timing");
  Serial.println();
  for (int trial = 1; trial <= NUM_TRIALS; trial++) {
    uint32_t txDelayUs = 20000UL + ((trial * 137UL) % 201UL) * 100UL;
    captureFrame(txDelayUs);
    decodeFrame(trial, txDelayUs);
    if (trial % 10 == 0) {
      Serial.print("Completed "); Serial.print(trial);
      Serial.print("/"); Serial.print(NUM_TRIALS);
      Serial.print(" | Correct frames: "); Serial.print(correctFrames);
      Serial.print(" | Frame errors: "); Serial.println(frameErrors);
    }
    delay(5);
  }
  printResults();
  selectFSKFrequency(false);
}

void loop() {
  // Test runs once per reset.
}
