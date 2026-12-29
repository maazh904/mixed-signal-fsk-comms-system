#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <math.h>
#include <string.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ============================================================
// UART ACK UPDATE: original OLED editor and analog FSK transmitter retained.
// GPIO16 receives a one-wire UART acknowledgment from ESP32 #2.
// The original TX waveform scheduling is unchanged; local RX decoding is bypassed.
// ============================================================
#define AD9833_FSYNC 5
#define AD9833_SCLK  18
#define AD9833_SDATA 23
#define ADC_PIN     34
#define OLED_SDA    21
#define OLED_SCL    22
#define BTN_UP      32
#define BTN_DOWN    33
#define BTN_SELECT  25
#define BTN_BACK    26
#define UART_ACK_RX 16  // Connect ESP32 #2 GPIO17 (TX) here

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

const uint8_t buttonPins[4] = {BTN_UP, BTN_DOWN, BTN_SELECT, BTN_BACK};
bool lastReading[4] = {HIGH, HIGH, HIGH, HIGH};
bool stableState[4] = {HIGH, HIGH, HIGH, HIGH};
unsigned long lastChange[4] = {0, 0, 0, 0};
const unsigned long DEBOUNCE_MS = 30;

enum Screen {
  MENU, STATUS_PAGE, RATE_PAGE, EDIT_BITS_PAGE,
  EDIT_TEXT_PAGE, RESULTS_PAGE, BUSY_PAGE
};
Screen currentScreen = MENU;
const char* menuItems[] = {
  "System Status", "Bit Rate", "Edit Binary",
  "Edit Text", "Send Message", "ACK Results"
};
const int MENU_COUNT = 6;
int selectedItem = 0;

const int bitRates[] = {100, 250, 500, 1000, 1250, 2000, 2500};
const int NUM_RATES = sizeof(bitRates) / sizeof(bitRates[0]);
int rateIndex = 0; // 100 bits/s for the independent receiver

// ============================================================
// FSK FRAME FORMAT
// 16-bit fixed header | 8-bit TYPE | 8-bit LENGTH |
// 1-8 data bytes | 8-bit CRC-8
// Type 'B': one binary byte (displayed as eight bits)
// Type 'T': one to eight ASCII bytes, uppercase / digits / space
// Length is in bytes, transmitted MSB first.
// ============================================================
const uint32_t MCLK = 25000000UL;
const float FREQ_0 = 2000.0f;
const float FREQ_1 = 4000.0f;
SPISettings ad9833SPI(1000000, MSBFIRST, SPI_MODE2);

const char HEADER[] = "1010101011010011";
const int HEADER_BITS = 16;
const int MAX_TEXT_CHARS = 8;
const int MAX_DATA_BYTES = 8;
const int MAX_FRAME_BITS = HEADER_BITS + 8 + 8 + 8 * MAX_DATA_BYTES + 8;
char frameBits[MAX_FRAME_BITS + 1];
int frameBitCount = 0;

char binaryMessage[9] = "10110010";
char editBinary[9] = "10110010";
char textMessage[MAX_TEXT_CHARS + 1] = "HELLO";
char editText[MAX_TEXT_CHARS + 1] = "HELLO   ";
int editCursor = 0;
char activeType = 'T'; // Set automatically after saving either editor.
const char ALPHABET[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

uint8_t txData[MAX_DATA_BYTES];
uint8_t txLength = 0;
uint8_t txType = 'T';
uint8_t txCrc = 0;

uint8_t crc8Add(uint8_t crc, uint8_t data) {
  // CRC-8: polynomial 0x07, init 0x00, no reflection or final XOR.
  crc ^= data;
  for (int i = 0; i < 8; i++) {
    crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07)
                       : (uint8_t)(crc << 1);
  }
  return crc;
}

void appendByte(uint8_t value) {
  for (int b = 7; b >= 0; b--) {
    if (frameBitCount < MAX_FRAME_BITS)
      frameBits[frameBitCount++] = (value & (1U << b)) ? '1' : '0';
  }
}

void buildFrame() {
  txType = (uint8_t)activeType;
  if (activeType == 'B') {
    uint8_t value = 0;
    for (int i = 0; i < 8; i++) {
      value = (uint8_t)((value << 1) | (binaryMessage[i] == '1'));
    }
    txLength = 1;
    txData[0] = value;
  } else {
    txLength = (uint8_t)strlen(textMessage);
    if (txLength == 0) txLength = 1;
    if (txLength > MAX_TEXT_CHARS) txLength = MAX_TEXT_CHARS;
    for (int i = 0; i < txLength; i++) txData[i] = (uint8_t)textMessage[i];
  }

  txCrc = crc8Add(0, txType);
  txCrc = crc8Add(txCrc, txLength);
  for (int i = 0; i < txLength; i++) txCrc = crc8Add(txCrc, txData[i]);

  frameBitCount = 0;
  for (int i = 0; i < HEADER_BITS; i++) frameBits[frameBitCount++] = HEADER[i];
  appendByte(txType);
  appendByte(txLength);
  for (int i = 0; i < txLength; i++) appendByte(txData[i]);
  appendByte(txCrc);
  frameBits[frameBitCount] = '\0';
}

void startBinaryEditor() {
  memcpy(editBinary, binaryMessage, sizeof(binaryMessage));
  editCursor = 0;
  currentScreen = EDIT_BITS_PAGE;
}

void startTextEditor() {
  for (int i = 0; i < MAX_TEXT_CHARS; i++) {
    editText[i] = (i < (int)strlen(textMessage)) ? textMessage[i] : ' ';
  }
  editText[MAX_TEXT_CHARS] = '\0';
  editCursor = 0;
  currentScreen = EDIT_TEXT_PAGE;
}

void saveBinary() {
  memcpy(binaryMessage, editBinary, sizeof(binaryMessage));
  activeType = 'B';
  buildFrame();
  selectedItem = 4;  // Send Message
  currentScreen = MENU;
  Serial.print("Saved binary: "); Serial.println(binaryMessage);
}

void saveText() {
  memcpy(textMessage, editText, sizeof(textMessage));
  int length = MAX_TEXT_CHARS;
  while (length > 0 && textMessage[length - 1] == ' ') length--;
  if (length == 0) {
    textMessage[0] = ' ';
    length = 1;
  }
  textMessage[length] = '\0';
  activeType = 'T';
  buildFrame();
  selectedItem = 4;
  currentScreen = MENU;
  Serial.print("Saved text: "); Serial.println(textMessage);
}

void changeTextCharacter(int direction) {
  int count = (int)strlen(ALPHABET);
  int found = 0;
  for (int i = 0; i < count; i++) {
    if (ALPHABET[i] == editText[editCursor]) { found = i; break; }
  }
  int next = (found + direction + count) % count;
  editText[editCursor] = ALPHABET[next];
}

// ============================================================
// ADC / GOERTZEL SETTINGS
// 23000 samples accommodates even the longest 8-character
// message at 100 bps, plus pre-roll and post-roll.
// ============================================================
const int SAMPLE_RATE = 20000;
const uint32_t SAMPLE_INTERVAL_US = 50;
const int MAX_CAPTURE_SAMPLES = 23000;
const int POST_ROLL_SAMPLES = 600; // 30 ms after final symbol
const uint32_t TX_DELAY_US = 30000;
const int MAX_SEARCH_START = 1100;
const float SYNC_THRESHOLD = 0.60f;
uint16_t adcBuffer[MAX_CAPTURE_SAMPLES];
int captureCount = 0;
float coeff2k = 0.0f, coeff4k = 0.0f;

struct ReceiverResult {
  bool attempted;
  bool synchronized;
  bool validPacket;
  bool crcOk;
  bool matched;
  int bitRate;
  int frameStart;
  float syncScore;
  float actualSampleRate;
  uint32_t lateSamples;
  char type;
  uint8_t rxLength;
  uint8_t expectedLength;
  uint8_t receivedCrc;
  uint8_t calculatedCrc;
  int dataBitErrors;
  char transmitted[MAX_TEXT_CHARS + 1];
  char received[MAX_TEXT_CHARS + 1];
};
ReceiverResult lastResult = {};
int completedTests = 0;

// The return path is one-way UART from ESP32 #2 to this board.
// An ACK contains the decoded packet's type, length, and CRC to reduce
// the chance of mistaking a reply for an unrelated transmission.
const uint32_t ACK_TIMEOUT_MS = 1800UL;
bool rxConfirmed = false;
bool waitingForAck = false;

bool waitForMatchingAck() {
  char expected[32];
  snprintf(expected, sizeof(expected), "ACK,%c,%u,%02X",
           (char)txType, (unsigned)txLength, (unsigned)txCrc);

  char line[32];
  size_t length = 0;
  uint32_t started = millis();

  while ((uint32_t)(millis() - started) < ACK_TIMEOUT_MS) {
    while (Serial2.available() > 0) {
      char c = (char)Serial2.read();
      if (c == '\r') continue;
      if (c == '\n') {
        line[length] = '\0';
        if (strcmp(line, expected) == 0) return true;
        length = 0;
      } else if (length < sizeof(line) - 1) {
        line[length++] = c;
      } else {
        length = 0; // Discard an overlong or malformed line.
      }
    }
    delay(1);
  }
  return false;
}

// ============================================================
// AD9833 FUNCTIONS: UNCHANGED SPI PIN ASSIGNMENTS
// ============================================================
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

// ============================================================
// GOERTZEL (DC REMOVAL + NORMALIZED POWER DIFFERENCE)
// ============================================================
float goertzelPower(const uint16_t* data, int N, float coeff) {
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

float getBitConfidence(int index, int windowSamples) {
  float p2k = goertzelPower(&adcBuffer[index], windowSamples, coeff2k);
  float p4k = goertzelPower(&adcBuffer[index], windowSamples, coeff4k);
  return (p4k - p2k) / (p4k + p2k + 1.0f);
}

// ============================================================
// TRANSMIT / CAPTURE. NO OLED UPDATES WHILE SAMPLING.
// ============================================================
void captureFrame(int samplesPerBit) {
  const uint32_t bitDurationUs = (uint32_t)samplesPerBit * SAMPLE_INTERVAL_US;
  const int prefixSamples = (int)(TX_DELAY_US / SAMPLE_INTERVAL_US);
  captureCount = prefixSamples + frameBitCount * samplesPerBit + POST_ROLL_SAMPLES;
  if (captureCount > MAX_CAPTURE_SAMPLES) captureCount = MAX_CAPTURE_SAMPLES;

  selectFSKFrequency(false);
  delay(10);
  uint32_t captureStart = micros();
  uint32_t firstTime = 0, lastTime = 0;
  uint32_t lateSamples = 0;
  int previousBit = -1;
  bool txFinished = false;

  for (int i = 0; i < captureCount; i++) {
    const uint32_t target = (uint32_t)i * SAMPLE_INTERVAL_US;
    while ((uint32_t)(micros() - captureStart) < target) { }

    const uint32_t elapsed = micros() - captureStart;
    if (elapsed >= TX_DELAY_US &&
        elapsed < TX_DELAY_US + (uint32_t)frameBitCount * bitDurationUs) {
      int bitIndex = (int)((elapsed - TX_DELAY_US) / bitDurationUs);
      if (bitIndex != previousBit) {
        selectFSKFrequency(frameBits[bitIndex] == '1');
        previousBit = bitIndex;
      }
    } else if (elapsed >= TX_DELAY_US + (uint32_t)frameBitCount * bitDurationUs &&
               !txFinished) {
      selectFSKFrequency(false);
      txFinished = true;
    }

    uint32_t sampleTime = micros();
    if (i == 0) firstTime = sampleTime;
    if (i == captureCount - 1) lastTime = sampleTime;
    if ((uint32_t)(sampleTime - captureStart) > target + SAMPLE_INTERVAL_US) lateSamples++;
    adcBuffer[i] = analogRead(ADC_PIN);
  }

  selectFSKFrequency(false);
  lastResult.lateSamples = lateSamples;
  uint32_t duration = lastTime - firstTime;
  lastResult.actualSampleRate = (duration > 0)
    ? (captureCount - 1) * 1000000.0f / duration : 0.0f;
}

// ============================================================
// HEADER SEARCH - RECEIVER IS NOT GIVEN TRANSMIT START TIME
// ============================================================
int findFrameStart(int samplesPerBit, int windowSamples,
                   int windowOffset, float& bestScore) {
  bestScore = -1000.0f;
  int bestStart = -1;

  for (int candidate = 0; candidate <= MAX_SEARCH_START; candidate++) {
    float score = 0.0f;
    bool valid = true;
    for (int bit = 0; bit < HEADER_BITS; bit++) {
      int index = candidate + bit * samplesPerBit + windowOffset;
      if (index < 0 || index + windowSamples > captureCount) {
        valid = false;
        break;
      }
      float confidence = getBitConfidence(index, windowSamples);
      score += (HEADER[bit] == '1') ? confidence : -confidence;
    }
    if (!valid) continue;
    score /= HEADER_BITS;
    if (score > bestScore) { bestScore = score; bestStart = candidate; }
    if ((candidate & 31) == 0) yield();
  }
  return (bestScore >= SYNC_THRESHOLD) ? bestStart : -1;
}

// Return false if not enough samples are available for the byte.
bool decodeByte(int firstBit, int frameStart, int samplesPerBit,
                int windowSamples, int windowOffset, uint8_t& out) {
  uint8_t value = 0;
  for (int bit = 0; bit < 8; bit++) {
    int index = frameStart + (firstBit + bit) * samplesPerBit + windowOffset;
    if (index < 0 || index + windowSamples > captureCount) return false;
    float confidence = getBitConfidence(index, windowSamples);
    value = (uint8_t)((value << 1) | (confidence > 0.0f ? 1 : 0));
  }
  out = value;
  return true;
}

void decodeFrame(int samplesPerBit, int windowSamples, int windowOffset) {
  float score = -1000.0f;
  int frameStart = findFrameStart(samplesPerBit, windowSamples, windowOffset, score);
  lastResult.syncScore = score;
  lastResult.frameStart = frameStart;
  lastResult.synchronized = frameStart >= 0;
  if (frameStart < 0) return;

  uint8_t rxType = 0, rxLength = 0;
  if (!decodeByte(HEADER_BITS, frameStart, samplesPerBit, windowSamples, windowOffset, rxType) ||
      !decodeByte(HEADER_BITS + 8, frameStart, samplesPerBit, windowSamples, windowOffset, rxLength)) {
    return;
  }

  if (!((rxType == 'B' && rxLength == 1) ||
        (rxType == 'T' && rxLength >= 1 && rxLength <= MAX_TEXT_CHARS))) {
    return;
  }

  uint8_t rxData[MAX_DATA_BYTES] = {0};
  for (int i = 0; i < rxLength; i++) {
    if (!decodeByte(HEADER_BITS + 16 + 8 * i, frameStart, samplesPerBit,
                    windowSamples, windowOffset, rxData[i])) return;
  }

  uint8_t rxCrc = 0;
  if (!decodeByte(HEADER_BITS + 16 + 8 * rxLength, frameStart, samplesPerBit,
                  windowSamples, windowOffset, rxCrc)) return;

  uint8_t crc = crc8Add(0, rxType);
  crc = crc8Add(crc, rxLength);
  for (int i = 0; i < rxLength; i++) crc = crc8Add(crc, rxData[i]);

  lastResult.type = (char)rxType;
  lastResult.rxLength = rxLength;
  lastResult.receivedCrc = rxCrc;
  lastResult.calculatedCrc = crc;
  lastResult.crcOk = (crc == rxCrc);
  lastResult.validPacket = true; // Format decoded, regardless of CRC result.
  lastResult.dataBitErrors = 0;

  if (rxType == 'B') {
    for (int i = 0; i < 8; i++) {
      char bit = (rxData[0] & (1U << (7 - i))) ? '1' : '0';
      lastResult.received[i] = bit;
      if (bit != binaryMessage[i]) lastResult.dataBitErrors++;
    }
    lastResult.received[8] = '\0';
  } else {
    for (int i = 0; i < rxLength; i++) {
      // Replace non-printable bytes for legible OLED output.
      char c = (char)rxData[i];
      lastResult.received[i] = (c >= 32 && c <= 126) ? c : '?';
      // Comparison is diagnostics only; not used for the decoder.
      uint8_t original = (i < txLength) ? txData[i] : 0;
      for (int b = 0; b < 8; b++) {
        if (((rxData[i] >> b) & 1) != ((original >> b) & 1))
          lastResult.dataBitErrors++;
      }
    }
    lastResult.received[rxLength] = '\0';
    if (rxLength != txLength) lastResult.dataBitErrors = -1;
  }
}

// ============================================================
// OLED DRAWING
// ============================================================
void drawHeader() {
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("FSK MODEM");
  display.drawFastHLine(0, 10, 128, SSD1306_WHITE);
}

void drawScreen() {
  display.clearDisplay();
  drawHeader();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  if (currentScreen == MENU) {
    int firstVisible = (selectedItem < 4) ? 0 : selectedItem - 3;
    for (int row = 0; row < 4; row++) {
      int item = firstVisible + row;
      if (item >= MENU_COUNT) break;
      int y = 15 + 12 * row;
      if (item == selectedItem) {
        display.fillRect(0, y - 1, 128, 11, SSD1306_WHITE);
        display.setTextColor(SSD1306_BLACK);
      } else {
        display.setTextColor(SSD1306_WHITE);
      }
      display.setCursor(4, y);
      display.print(menuItems[item]);
    }
  } else if (currentScreen == STATUS_PAGE) {
    display.setCursor(0, 15);
    display.println("Carrier: 2/4 kHz");
    display.setCursor(0, 27);
    display.print("Rate: "); display.print(bitRates[rateIndex]); display.println(" bps");
    display.setCursor(0, 39);
    display.print("Mode: "); display.println(activeType == 'T' ? "TEXT" : "BINARY");
    display.setCursor(0, 51);
    display.print("Tests: "); display.print(completedTests);
  } else if (currentScreen == RATE_PAGE) {
    display.setCursor(0, 16);
    display.println("BIT RATE SETTING");
    display.setTextSize(2);
    display.setCursor(0, 29);
    display.print(bitRates[rateIndex]);
    display.setTextSize(1);
    display.println(" bps");
    display.setCursor(0, 55);
    display.println("K1/K2 to change");
  } else if (currentScreen == EDIT_BITS_PAGE) {
    display.setCursor(0, 15);
    display.print("EDIT BIT "); display.print(editCursor + 1); display.println("/8");
    display.setTextSize(2);
    for (int i = 0; i < 8; i++) {
      int x = i * 15;
      if (i == editCursor) {
        display.fillRect(x, 29, 13, 17, SSD1306_WHITE);
        display.setTextColor(SSD1306_BLACK);
      } else display.setTextColor(SSD1306_WHITE);
      display.setCursor(x + 1, 30);
      display.print(editBinary[i]);
    }
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(0, 49);
    display.println("K1=1 K2=0 K3=NEXT");
    display.setCursor(0, 57);
    display.println("K4=PREV / CANCEL");
  } else if (currentScreen == EDIT_TEXT_PAGE) {
    display.setCursor(0, 15);
    display.print("EDIT TEXT: "); display.print(editCursor + 1); display.println("/8");
    // Each character fits in 16 pixels at text size 2.
    display.setTextSize(2);
    for (int i = 0; i < MAX_TEXT_CHARS; i++) {
      int x = i * 16;
      if (i == editCursor) {
        display.fillRect(x, 29, 15, 17, SSD1306_WHITE);
        display.setTextColor(SSD1306_BLACK);
      } else display.setTextColor(SSD1306_WHITE);
      display.setCursor(x + 1, 30);
      display.print(editText[i]);
    }
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(0, 50);
    display.println(editCursor == 7 ? "K1/K2 CHAR K3 SAVE" : "K1/K2 CHAR K3 NEXT");
    display.setCursor(0, 58);
    display.println("K4 PREV / CANCEL");
  } else if (currentScreen == BUSY_PAGE) {
    display.setCursor(0, 18);
    display.println(waitingForAck ? "Waiting for RX ACK" : "Transmitting FSK...");
    display.setCursor(0, 33);
    display.println(waitingForAck ? "Checking reply..." : "Analog 2/4 kHz");
    display.setCursor(0, 48);
    display.print("Rate: "); display.print(bitRates[rateIndex]); display.println(" bps");
  } else if (currentScreen == RESULTS_PAGE) {
    if (!lastResult.attempted) {
      display.setCursor(0, 20);
      display.println("No message sent.");
      display.setCursor(0, 36);
      display.println("Choose Send Message");
    } else {
      display.setCursor(0, 16);
      display.print("TX: "); display.println(lastResult.transmitted);
      display.setCursor(0, 29);
      display.println(rxConfirmed ? "RX CONFIRMED!" : "NO ACK RECEIVED");
      display.setCursor(0, 42);
      display.println(rxConfirmed ? "Remote CRC: PASS" : "Reception unknown");
      display.setCursor(0, 55);
      display.print("Rate: "); display.print(lastResult.bitRate); display.println(" bps");
    }
  }
  display.display();
}

// ============================================================
// TRANSMIT AND DECODE A COMPLETE PACKET
// ============================================================
void runMessageTest() {
  memset(&lastResult, 0, sizeof(lastResult));
  lastResult.attempted = true;
  lastResult.bitRate = bitRates[rateIndex];
  lastResult.frameStart = -1;
  lastResult.syncScore = -1000.0f;
  lastResult.type = activeType;
  completedTests++;

  buildFrame();
  if (activeType == 'T') {
    strncpy(lastResult.transmitted, textMessage, MAX_TEXT_CHARS);
    lastResult.transmitted[MAX_TEXT_CHARS] = '\0';
  } else {
    memcpy(lastResult.transmitted, binaryMessage, sizeof(binaryMessage));
  }
  strcpy(lastResult.received, "--------");
  lastResult.expectedLength = txLength;

  currentScreen = BUSY_PAGE;
  drawScreen();

  // Remove any stale ACK bytes BEFORE starting a new transmission.
  while (Serial2.available() > 0) Serial2.read();
  rxConfirmed = false;

  // Keep the original, experimentally tested FSK timing.
  // The local capture is legacy code; we no longer decode it.
  int samplesPerBit = SAMPLE_RATE / lastResult.bitRate;
  captureFrame(samplesPerBit);

  waitingForAck = true;
  drawScreen();
  // The UART buffer retains an ACK that arrives while captureFrame runs.
  rxConfirmed = waitForMatchingAck();
  waitingForAck = false;

  Serial.println();
  Serial.println("=== FSK TX + UART ACK ===");
  Serial.print("Mode: "); Serial.println(activeType == 'T' ? "TEXT" : "BINARY");
  Serial.print("Bit rate: "); Serial.println(lastResult.bitRate);
  Serial.print("Frame bits: "); Serial.println(frameBitCount);
  Serial.print("TX: "); Serial.println(lastResult.transmitted);
  Serial.print("Expected ACK CRC: 0x"); Serial.println(txCrc, HEX);
  Serial.println(rxConfirmed ? "REMOTE RX: CONFIRMED (CRC PASS)" :
                               "REMOTE RX: NO ACK (not confirmed)");
  if (lastResult.bitRate != 100)
    Serial.println("NOTE: independent receiver currently supports 100 bps only.");

  currentScreen = RESULTS_PAGE;
  drawScreen();
}

// ============================================================
// BUTTON HANDLING
// ============================================================
void handleButton(int button) {
  if (currentScreen == MENU) {
    if (button == 0) selectedItem = (selectedItem + MENU_COUNT - 1) % MENU_COUNT;
    else if (button == 1) selectedItem = (selectedItem + 1) % MENU_COUNT;
    else if (button == 2) {
      if (selectedItem == 0) currentScreen = STATUS_PAGE;
      else if (selectedItem == 1) currentScreen = RATE_PAGE;
      else if (selectedItem == 2) startBinaryEditor();
      else if (selectedItem == 3) startTextEditor();
      else if (selectedItem == 4) { runMessageTest(); return; }
      else if (selectedItem == 5) currentScreen = RESULTS_PAGE;
    }
  } else if (currentScreen == EDIT_BITS_PAGE) {
    if (button == 0) editBinary[editCursor] = '1';
    else if (button == 1) editBinary[editCursor] = '0';
    else if (button == 2) {
      if (editCursor < 7) editCursor++;
      else saveBinary();
    } else if (button == 3) {
      if (editCursor > 0) editCursor--;
      else currentScreen = MENU;
    }
  } else if (currentScreen == EDIT_TEXT_PAGE) {
    if (button == 0) changeTextCharacter(1);
    else if (button == 1) changeTextCharacter(-1);
    else if (button == 2) {
      if (editCursor < MAX_TEXT_CHARS - 1) editCursor++;
      else saveText();
    } else if (button == 3) {
      if (editCursor > 0) editCursor--;
      else currentScreen = MENU;
    }
  } else if (currentScreen == RATE_PAGE) {
    if (button == 0) rateIndex = (rateIndex + 1) % NUM_RATES;
    else if (button == 1) rateIndex = (rateIndex + NUM_RATES - 1) % NUM_RATES;
    else if (button == 3) currentScreen = MENU;
  } else if (button == 3) {
    currentScreen = MENU;
  }
  drawScreen();
}

void checkButtons() {
  for (int i = 0; i < 4; i++) {
    bool reading = digitalRead(buttonPins[i]);
    if (reading != lastReading[i]) lastChange[i] = millis();
    if (millis() - lastChange[i] > DEBOUNCE_MS) {
      if (reading != stableState[i]) {
        stableState[i] = reading;
        if (stableState[i] == LOW) handleButton(i);
      }
    }
    lastReading[i] = reading;
  }
}

void setup() {
  Serial.begin(115200);
  Serial2.begin(115200, SERIAL_8N1, UART_ACK_RX, 17);
  for (int i = 0; i < 4; i++) pinMode(buttonPins[i], INPUT_PULLUP);
  Wire.begin(OLED_SDA, OLED_SCL);
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED initialization failed");
    while (true) delay(1000);
  }

  pinMode(AD9833_FSYNC, OUTPUT);
  digitalWrite(AD9833_FSYNC, HIGH);
  SPI.begin(AD9833_SCLK, -1, AD9833_SDATA, AD9833_FSYNC);
  initializeAD9833();

  pinMode(ADC_PIN, INPUT);
  analogReadResolution(12);
  analogSetPinAttenuation(ADC_PIN, ADC_11db);
  coeff2k = 2.0f * cosf(2.0f * PI * FREQ_0 / SAMPLE_RATE);
  coeff4k = 2.0f * cosf(2.0f * PI * FREQ_1 / SAMPLE_RATE);

  buildFrame();
  currentScreen = MENU;
  drawScreen();
  Serial.println("FSK TX with UART ACK ready (GPIO16 RX; select 100 bps)");
  Serial.println("K1 Up/+char, K2 Down/-char, K3 Next/Save, K4 Back");
}

void loop() {
  checkButtons();
  delay(1);
}
