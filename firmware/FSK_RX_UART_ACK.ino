#include <Arduino.h>
#include <math.h>
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

// =============================================================
// TWO-ESP32 FSK MODEM: TEXT + CRC-8 + UART ACK RETURN
// =============================================================
// ESP32 #1 (TX): keep FSK_UI_Text_Messages.ino unchanged.
//                Set OLED Bit Rate = 100 bps; Send Message.
// ESP32 #2 (RX): load THIS sketch. Serial Monitor = 115200.
// Wiring: conditioned MCP6022 output -> GPIO34; common GND.
//         Receiver gets its power from its OWN USB cable.
//         Receiver GPIO17 (UART TX) -> transmitter GPIO16 (UART RX).
//
// Packet format (MSB first):
//   10101010 11010011 | TYPE (8) | LENGTH (8) |
//   1..8 DATA BYTES | CRC-8 (8)
// CRC-8: polynomial 0x07, initial 0x00, unreflected, xorout 0.
// Frequencies: 2 kHz = 0, 4 kHz = 1.
// =============================================================

const int ADC_PIN = 34;
const int UART_ACK_TX = 17;
const int BIT_RATE = 100;
const uint32_t SAMPLE_RATE_HZ = 20000UL;
const uint32_t SAMPLE_PERIOD_US = 1000000UL / SAMPLE_RATE_HZ;
const uint32_t SAMPLES_PER_BIT = SAMPLE_RATE_HZ / BIT_RATE; // 200
const int WINDOW_SAMPLES = SAMPLES_PER_BIT / 2;           // 100
const int WINDOW_OFFSET = SAMPLES_PER_BIT / 4;            // 50
const char HEADER[] = "1010101011010011";
const int HEADER_BITS = 16;
const int MAX_DATA_BYTES = 8;
const int FIXED_BITS = HEADER_BITS + 8 + 8 + 8; // + type, length, CRC
const int MAX_FRAME_BITS = FIXED_BITS + 8 * MAX_DATA_BYTES; // 104

const uint32_t COARSE_STEP = 50;
const uint32_t FINE_STEP = 5;
const float MIN_HEADER_SCORE = 0.72f;

// Holds 1.64 seconds at 20 kSamples/s (longest 100-bps packet is 1.04 s).
// A power-of-two capacity makes modulo indexing efficient.
const uint32_t RING_SIZE = 32768UL;
const uint32_t RING_MASK = RING_SIZE - 1;
uint16_t adcRing[RING_SIZE];
volatile uint32_t sampleCount = 0;
volatile uint32_t lateSamples = 0;
volatile uint32_t samplingPauses = 0;
float coefficient2k = 0.0f;
float coefficient4k = 0.0f;

uint32_t nextCandidate = 0;
uint32_t headersFound = 0;
uint32_t packetsPassed = 0;
uint32_t packetsFailedCRC = 0;
uint32_t invalidFormats = 0;
uint32_t ringOverruns = 0;
uint32_t lastStatusMs = 0;

bool pendingHeader = false;
uint32_t pendingStart = 0;
float pendingScore = 0.0f;

// Continuous ADC sampling on core 0. The search/decoding and serial output
// run on the main Arduino loop core, separately from ADC sampling.
void adcSamplingTask(void* parameter) {
  (void)parameter;
  uint32_t index = 0;
  uint32_t nextSampleUs = micros();
  uint32_t lastIdleFeedMs = millis();
  for (;;) {
    while ((int32_t)(micros() - nextSampleUs) < 0) { }
    uint32_t actualUs = micros();
    if ((int32_t)(actualUs - nextSampleUs) > 15) lateSamples++;

    if ((int32_t)(actualUs - nextSampleUs) >
        3 * (int32_t)SAMPLE_PERIOD_US) {
      nextSampleUs = actualUs;
    }

    adcRing[index & RING_MASK] = (uint16_t)analogRead(ADC_PIN);
    ++index;
    // Publish AFTER writing the sample, so decoding never uses an unwritten
    // sample as if it were valid.
    __atomic_store_n(&sampleCount, index, __ATOMIC_RELEASE);
    nextSampleUs += SAMPLE_PERIOD_US;

    // Feed FreeRTOS's idle task to avoid a watchdog reset. This creates an
    // occasional small sampling gap; if a packet fails CRC, try sending again.
    if ((uint32_t)(millis() - lastIdleFeedMs) >= 1800UL) {
      vTaskDelay(1);
      nextSampleUs = micros();
      lastIdleFeedMs = millis();
      samplingPauses++;
    }
  }
}

float goertzelPower(uint32_t firstSample, int count, float coefficient) {
  float average = 0.0f;
  for (int i = 0; i < count; ++i)
    average += (float)adcRing[(firstSample + (uint32_t)i) & RING_MASK];
  average /= (float)count;

  float s1 = 0.0f;
  float s2 = 0.0f;
  for (int i = 0; i < count; ++i) {
    float x = (float)adcRing[(firstSample + (uint32_t)i) & RING_MASK]
              - average;
    float s0 = x + coefficient * s1 - s2;
    s2 = s1;
    s1 = s0;
  }
  return s1 * s1 + s2 * s2 - coefficient * s1 * s2;
}

// Near -1 means 2 kHz (bit 0); near +1 means 4 kHz (bit 1).
float bitConfidence(uint32_t sampleStart) {
  float p2 = goertzelPower(sampleStart, WINDOW_SAMPLES, coefficient2k);
  float p4 = goertzelPower(sampleStart, WINDOW_SAMPLES, coefficient4k);
  return (p4 - p2) / (p4 + p2 + 1.0f);
}

float scoreHeader(uint32_t start) {
  float score = 0.0f;
  for (int bit = 0; bit < HEADER_BITS; ++bit) {
    uint32_t pos = start + (uint32_t)bit * SAMPLES_PER_BIT
                   + WINDOW_OFFSET;
    float evidence = bitConfidence(pos);
    score += (HEADER[bit] == '1') ? evidence : -evidence;
  }
  return score / HEADER_BITS;
}

bool exactHeaderMatch(uint32_t start) {
  for (int bit = 0; bit < HEADER_BITS; ++bit) {
    uint32_t pos = start + (uint32_t)bit * SAMPLES_PER_BIT
                   + WINDOW_OFFSET;
    bool receivedOne = bitConfidence(pos) > 0.0f;
    if (receivedOne != (HEADER[bit] == '1')) return false;
  }
  return true;
}

// Payload bytes are sent MSB-first, with the header as bit positions 0..15.
uint8_t decodeByte(uint32_t frameStart, int firstBit) {
  uint8_t value = 0;
  for (int bit = 0; bit < 8; ++bit) {
    uint32_t pos = frameStart + (uint32_t)(firstBit + bit) *
                   SAMPLES_PER_BIT + WINDOW_OFFSET;
    value = (uint8_t)((value << 1) |
             (bitConfidence(pos) > 0.0f ? 1U : 0U));
  }
  return value;
}

uint8_t crc8Add(uint8_t crc, uint8_t data) {
  crc ^= data;
  for (int bit = 0; bit < 8; ++bit) {
    crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07)
                       : (uint8_t)(crc << 1);
  }
  return crc;
}

// Only emit printable ASCII on the serial monitor. Nonprintable bytes show '?'
// so a corrupted message cannot introduce terminal control characters.
void printPayload(char type, const uint8_t data[MAX_DATA_BYTES], int count) {
  if (type == 'B') {
    for (int bit = 7; bit >= 0; --bit)
      Serial.print((data[0] >> bit) & 1U);
    Serial.println();
  } else {
    for (int i = 0; i < count; ++i) {
      char ch = (char)data[i];
      Serial.print((ch >= 32 && ch <= 126) ? ch : '?');
    }
    Serial.println();
  }
}

// Decode in two stages: first TYPE/LENGTH, then wait only for the number of
// payload bytes specified in LENGTH. This avoids holding stale ring samples
// while waiting for a maximum-length packet that wasn't actually transmitted.
void processPendingPacket() {
  if (!pendingHeader) return;
  uint32_t available = __atomic_load_n(&sampleCount, __ATOMIC_ACQUIRE);
  const uint32_t metadataBits = HEADER_BITS + 16; // header + TYPE + LENGTH
  const uint32_t metadataEnd = pendingStart + metadataBits * SAMPLES_PER_BIT;
  if (available < metadataEnd) return;

  // If a scheduling issue made us fall more than one ring behind, the
  // preserved samples are no longer trustworthy. Discard this packet.
  if (available >= pendingStart && available - pendingStart >= RING_SIZE) {
    pendingHeader = false;
    nextCandidate = available - (RING_SIZE - HEADER_BITS*SAMPLES_PER_BIT);
    ++ringOverruns;
    Serial.println("Packet dropped: ADC history overwritten");
    return;
  }

  const uint8_t type = decodeByte(pendingStart, HEADER_BITS);
  const uint8_t count = decodeByte(pendingStart, HEADER_BITS + 8);
  const bool validTypeLength =
    (type == 'T' && count >= 1 && count <= MAX_DATA_BYTES) ||
    (type == 'B' && count == 1);

  if (!validTypeLength) {
    ++invalidFormats;
    Serial.println();
    Serial.print("Header detected, but TYPE/LENGTH invalid (type=0x");
    Serial.print(type, HEX);
    Serial.print(", length="); Serial.print(count);
    Serial.println("). No message accepted.");
    pendingHeader = false;
    // Don't repeat the same header, but do look for a later one.
    uint32_t resume = pendingStart + metadataBits * SAMPLES_PER_BIT;
    if (nextCandidate < resume) nextCandidate = resume;
    return;
  }

  const uint32_t frameBits = FIXED_BITS + (uint32_t)count * 8UL;
  const uint32_t frameEnd = pendingStart + frameBits * SAMPLES_PER_BIT;
  if (available < frameEnd) return;

  // Refresh sample count: it continues changing on core 0 during decoding.
  available = __atomic_load_n(&sampleCount, __ATOMIC_ACQUIRE);
  if (available >= pendingStart && available - pendingStart >= RING_SIZE) {
    ++ringOverruns;
    pendingHeader = false;
    nextCandidate = available - (RING_SIZE - HEADER_BITS*SAMPLES_PER_BIT);
    Serial.println("Packet dropped: ADC history overwritten");
    return;
  }

  uint8_t data[MAX_DATA_BYTES] = {0};
  uint8_t crc = crc8Add(crc8Add(0, type), count);
  for (int byte = 0; byte < count; ++byte) {
    data[byte] = decodeByte(pendingStart, HEADER_BITS + 16 + 8*byte);
    crc = crc8Add(crc, data[byte]);
  }
  uint8_t receivedCrc = decodeByte(pendingStart,
                                   HEADER_BITS + 16 + 8*count);
  bool crcOK = receivedCrc == crc;
  if (crcOK) {
    ++packetsPassed;
    // Confirm only packets whose analog FSK payload passed CRC.
    // The TX checks TYPE, LENGTH, and CRC against its latest message.
    Serial2.printf("ACK,%c,%u,%02X\n", (char)type,
                   (unsigned)count, (unsigned)crc);
  } else {
    ++packetsFailedCRC;
  }

  Serial.println();
  Serial.println("=========== FSK RX ===========");
  Serial.print("Header #"); Serial.println(headersFound);
  Serial.print("Header score: "); Serial.println(pendingScore, 3);
  Serial.print("Start sample: "); Serial.println(pendingStart);
  Serial.print("Bit rate: "); Serial.print(BIT_RATE); Serial.println(" bps");
  Serial.print("Packet type: "); Serial.println(type == 'T' ? "TEXT" : "BINARY");
  Serial.print("Payload length: "); Serial.print(count); Serial.println(" byte(s)");
  Serial.print("Received: "); printPayload((char)type, data, count);
  Serial.print("CRC received: 0x"); Serial.println(receivedCrc, HEX);
  Serial.print("CRC calculated: 0x"); Serial.println(crc, HEX);
  Serial.println(crcOK ? "CRC: PASS" : "CRC: FAIL (message rejected)");
  Serial.print("Totals: "); Serial.print(packetsPassed); Serial.print(" passed, ");
  Serial.print(packetsFailedCRC); Serial.println(" CRC failures");
  Serial.println("==============================");

  pendingHeader = false;
  // Skip the entire decoded frame so its data cannot be counted as a new
  // frame. This cursor may be AHEAD of the ADC producer temporarily; the
  // header scanner handles that case explicitly (no unsigned wraparound).
  uint32_t resume = pendingStart + frameBits * SAMPLES_PER_BIT;
  if (nextCandidate < resume) nextCandidate = resume;
}

void scanForHeader() {
  if (pendingHeader) return;
  uint32_t available = __atomic_load_n(&sampleCount, __ATOMIC_ACQUIRE);
  const uint32_t needed = HEADER_BITS * SAMPLES_PER_BIT;
  if (available < needed) return;

  // Keep cursor within the ring, but never subtract unsigned indexes when
  // cursor intentionally sits AHEAD of the newest sample after a packet.
  if (available > RING_SIZE && available >= nextCandidate &&
      available - nextCandidate > RING_SIZE - needed) {
    uint32_t oldest = available - (RING_SIZE - needed);
    nextCandidate = (oldest / COARSE_STEP) * COARSE_STEP;
    if (nextCandidate < oldest) nextCandidate += COARSE_STEP;
    ++ringOverruns;
  }

  const uint32_t lastCompleteStart = available - needed;
  const int MAX_CANDIDATES_PER_PASS = 16;
  for (int tries = 0;
       tries < MAX_CANDIDATES_PER_PASS && nextCandidate <= lastCompleteStart;
       ++tries) {
    uint32_t coarseStart = nextCandidate;
    nextCandidate += COARSE_STEP;
    float initialScore = scoreHeader(coarseStart);
    if (initialScore < MIN_HEADER_SCORE) continue;

    uint32_t bestStart = coarseStart;
    float bestScore = initialScore;
    uint32_t rangeStart = coarseStart >= COARSE_STEP ?
                          coarseStart - COARSE_STEP : 0;
    uint32_t rangeEnd = coarseStart + COARSE_STEP;
    if (rangeEnd > lastCompleteStart) rangeEnd = lastCompleteStart;
    for (uint32_t c = rangeStart; c <= rangeEnd; c += FINE_STEP) {
      float score = scoreHeader(c);
      if (score > bestScore) { bestScore = score; bestStart = c; }
    }

    if (bestScore < MIN_HEADER_SCORE || !exactHeaderMatch(bestStart)) continue;

    pendingHeader = true;
    pendingStart = bestStart;
    pendingScore = bestScore;
    ++headersFound;
    Serial.println();
    Serial.print("HEADER FOUND #"); Serial.print(headersFound);
    Serial.print(" | score "); Serial.print(bestScore, 3);
    Serial.print(" | sample "); Serial.println(bestStart);
    return;
  }
}

void setup() {
  Serial.begin(115200);
  Serial2.begin(115200, SERIAL_8N1, 16, UART_ACK_TX);
  delay(500);
  pinMode(ADC_PIN, INPUT);
  analogReadResolution(12);
  analogSetPinAttenuation(ADC_PIN, ADC_11db);
  coefficient2k = 2.0f * cosf(2.0f * PI * 2000.0f / SAMPLE_RATE_HZ);
  coefficient4k = 2.0f * cosf(2.0f * PI * 4000.0f / SAMPLE_RATE_HZ);

  Serial.println();
  Serial.println("=== ESP32 #2: Independent ASCII RX + CRC-8 ===");
  Serial.println("TX: keep existing FSK_UI_Text_Messages.ino");
  Serial.println("Set TX OLED bit rate to 100 bps");
  Serial.println("ADC: GPIO34; common GND; RX powered by USB");
  Serial.println("Expected header: 1010101011010011");
  Serial.println("Waiting for messages... UART ACK on GPIO17 after CRC PASS");

  BaseType_t result = xTaskCreatePinnedToCore(
    adcSamplingTask, "FSK_ADC", 4096, nullptr, 2, nullptr, 0
  );
  if (result != pdPASS) {
    Serial.println("ERROR: cannot start ADC sampling task");
    while (true) delay(1000);
  }
  lastStatusMs = millis();
}

void loop() {
  if (pendingHeader) processPendingPacket();
  else scanForHeader();

  if ((uint32_t)(millis() - lastStatusMs) >= 3000UL) {
    uint32_t available = __atomic_load_n(&sampleCount, __ATOMIC_ACQUIRE);
    uint32_t lag = available >= nextCandidate ? available - nextCandidate : 0;
    Serial.print("Listening... headers: "); Serial.print(headersFound);
    Serial.print(" CRC-pass: "); Serial.print(packetsPassed);
    Serial.print(" CRC-fail: "); Serial.print(packetsFailedCRC);
    Serial.print(" lag: "); Serial.print(lag);
    Serial.print(" overruns: "); Serial.print(ringOverruns);
    Serial.print(" pauses: "); Serial.println(samplingPauses);
    lastStatusMs = millis();
  }
  delay(1);
}
