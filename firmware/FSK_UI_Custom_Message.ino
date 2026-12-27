#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <math.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ==================================================
// HARDWARE CONNECTIONS (unchanged from working tests)
// ==================================================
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

// ==================================================
// OLED AND BUTTONS
// ==================================================
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

const uint8_t buttonPins[4] = {BTN_UP, BTN_DOWN, BTN_SELECT, BTN_BACK};
bool lastReading[4] = {HIGH, HIGH, HIGH, HIGH};
bool stableState[4] = {HIGH, HIGH, HIGH, HIGH};
unsigned long lastChange[4] = {0, 0, 0, 0};
const unsigned long DEBOUNCE_MS = 30;

enum Screen { MENU, STATUS_PAGE, RATE_PAGE, EDIT_PAGE, RESULTS_PAGE, BUSY_PAGE };
Screen currentScreen = MENU;
const char* menuItems[] = {"System Status", "Bit Rate", "Edit Message", "Send Message", "RX Results"};
const int MENU_COUNT = 5;
int selectedItem = 0;

const int bitRates[] = {100, 250, 500, 1000, 1250, 2000, 2500};
const int NUM_RATES = sizeof(bitRates) / sizeof(bitRates[0]);
int rateIndex = 6;  // Initially 2500 bps

// ==================================================
// FSK TRANSMITTER AND FRAME
// ==================================================
const uint32_t MCLK = 25000000UL;
const float FREQ_0 = 2000.0f;
const float FREQ_1 = 4000.0f;
SPISettings ad9833SPI(1000000, MSBFIRST, SPI_MODE2);

const char HEADER[] = "1010101011010011";  // Unchanged preamble + sync word
const int FRAME_BITS = 24;
const int HEADER_BITS = 16;
const int PAYLOAD_BITS = 8;

// Saved user-selected payload and temporary editor buffer.
// Both are 8 bits plus a null terminator.
char payload[PAYLOAD_BITS + 1] = "10110010";
char editPayload[PAYLOAD_BITS + 1] = "10110010";
char frame[FRAME_BITS + 1] = "101010101101001110110010";
int editCursor = 0;

void buildFrame() {
  for (int i = 0; i < HEADER_BITS; i++) frame[i] = HEADER[i];
  for (int i = 0; i < PAYLOAD_BITS; i++) frame[HEADER_BITS + i] = payload[i];
  frame[FRAME_BITS] = '\0';
}

void startEditing() {
  for (int i = 0; i <= PAYLOAD_BITS; i++) editPayload[i] = payload[i];
  editCursor = 0;
  currentScreen = EDIT_PAGE;
}

void saveEditedPayload() {
  for (int i = 0; i <= PAYLOAD_BITS; i++) payload[i] = editPayload[i];
  buildFrame();
  // Highlight Send Message so the next SELECT transmits the new bits.
  selectedItem = 3;
  currentScreen = MENU;
  Serial.print("Saved TX payload: ");
  Serial.println(payload);
}

// ==================================================
// RECEIVER / SYNCHRONIZATION SETTINGS
// ==================================================
const int SAMPLE_RATE = 20000;
const uint32_t SAMPLE_INTERVAL_US = 50;
const int TOTAL_SAMPLES = 6000;
const uint32_t TX_DELAY_US = 30000;  // Start 30 ms into ADC capture
const int MAX_SEARCH_START = 1100;
const float SYNC_THRESHOLD = 0.60f;

uint16_t adcBuffer[TOTAL_SAMPLES];
float coeff2k = 0.0f;
float coeff4k = 0.0f;

struct ReceiverResult {
  bool attempted;
  bool synchronized;
  int bitRate;
  int bitErrors;
  int frameStart;
  float syncScore;
  float actualSampleRate;
  uint32_t lateSamples;
  char received[PAYLOAD_BITS + 1];
  char transmitted[PAYLOAD_BITS + 1];
};
ReceiverResult lastResult = {};
int completedTests = 0;

// ==================================================
// AD9833 FUNCTIONS
// ==================================================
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

// ==================================================
// GOERTZEL: SAME MATH AS PREVIOUS VALIDATED TESTS
// ==================================================
float goertzelPower(const uint16_t* data, int N, float coeff) {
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

float getBitConfidence(int startSample, int windowSamples) {
  float p2k = goertzelPower(&adcBuffer[startSample], windowSamples, coeff2k);
  float p4k = goertzelPower(&adcBuffer[startSample], windowSamples, coeff4k);
  return (p4k - p2k) / (p4k + p2k + 1.0f);
}

// ==================================================
// TRANSMIT WHILE CAPTURING ADC (NO OLED UPDATES HERE)
// ==================================================
void captureFrame(int samplesPerBit) {
  uint32_t bitDurationUs = samplesPerBit * SAMPLE_INTERVAL_US;
  selectFSKFrequency(false);
  delay(10);

  uint32_t captureStart = micros();
  uint32_t firstTime = 0;
  uint32_t lastTime = 0;
  uint32_t lateSamples = 0;
  int previousBit = -1;
  bool txFinished = false;

  for (int i = 0; i < TOTAL_SAMPLES; i++) {
    uint32_t target = (uint32_t)i * SAMPLE_INTERVAL_US;
    while ((uint32_t)(micros() - captureStart) < target) {
      // Keep sample timing as stable as possible.
    }

    uint32_t elapsed = micros() - captureStart;
    if (elapsed >= TX_DELAY_US &&
        elapsed < TX_DELAY_US + FRAME_BITS * bitDurationUs) {
      int bitIndex = (elapsed - TX_DELAY_US) / bitDurationUs;
      if (bitIndex != previousBit) {
        selectFSKFrequency(frame[bitIndex] == '1');
        previousBit = bitIndex;
      }
    } else if (elapsed >= TX_DELAY_US + FRAME_BITS * bitDurationUs &&
               !txFinished) {
      selectFSKFrequency(false);
      txFinished = true;
    }

    uint32_t sampleTime = micros();
    if (i == 0) firstTime = sampleTime;
    if (i == TOTAL_SAMPLES - 1) lastTime = sampleTime;
    if ((uint32_t)(sampleTime - captureStart) > target + SAMPLE_INTERVAL_US) {
      lateSamples++;
    }
    adcBuffer[i] = analogRead(ADC_PIN);
  }

  selectFSKFrequency(false);
  lastResult.lateSamples = lateSamples;
  uint32_t duration = lastTime - firstTime;
  lastResult.actualSampleRate = (duration > 0)
    ? (TOTAL_SAMPLES - 1) * 1000000.0f / duration : 0.0f;
}

// ==================================================
// SEARCH FOR PREAMBLE + SYNC WORD
// ==================================================
int findFrameStart(int samplesPerBit, int windowSamples,
                   int windowOffset, float &bestScore) {
  bestScore = -1000.0f;
  int bestStart = -1;

  for (int candidate = 0; candidate <= MAX_SEARCH_START; candidate++) {
    float score = 0.0f;
    bool valid = true;
    for (int bit = 0; bit < HEADER_BITS; bit++) {
      int index = candidate + bit * samplesPerBit + windowOffset;
      if (index < 0 || index + windowSamples > TOTAL_SAMPLES) {
        valid = false;
        break;
      }
      float confidence = getBitConfidence(index, windowSamples);
      score += (HEADER[bit] == '1') ? confidence : -confidence;
    }
    if (!valid) continue;
    score /= HEADER_BITS;
    if (score > bestScore) {
      bestScore = score;
      bestStart = candidate;
    }
    if ((candidate & 31) == 0) yield();  // Avoid watchdog during longer searches
  }

  return (bestScore >= SYNC_THRESHOLD) ? bestStart : -1;
}

// ==================================================
// OLED SCREENS
// ==================================================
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
    // Display four rows at a time; the five-item menu scrolls.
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
    display.println("Carrier: 2 / 4 kHz");
    display.setCursor(0, 27);
    display.print("Bit rate: "); display.println(bitRates[rateIndex]);
    display.setCursor(0, 39);
    display.print("TX tests: "); display.println(completedTests);
    display.setCursor(0, 51);
    if (!lastResult.attempted) display.println("Last RX: not tested");
    else if (!lastResult.synchronized) display.println("Last RX: sync fail");
    else display.println(lastResult.bitErrors == 0 ? "Last RX: PASS" : "Last RX: errors");
  } else if (currentScreen == RATE_PAGE) {
    display.setCursor(0, 16);
    display.println("BIT RATE SETTING");
    display.setTextSize(2);
    display.setCursor(0, 29);
    display.print(bitRates[rateIndex]);
    display.setTextSize(1);
    display.println(" bps");
    display.setCursor(0, 55);
    display.println("UP/DOWN to change");
  } else if (currentScreen == EDIT_PAGE) {
    display.setCursor(0, 15);
    display.print("EDIT BIT ");
    display.print(editCursor + 1);
    display.println(" / 8");

    // Highlight the bit being edited.
    display.setTextSize(2);
    for (int i = 0; i < PAYLOAD_BITS; i++) {
      int x = i * 15;
      if (i == editCursor) {
        display.fillRect(x, 29, 13, 17, SSD1306_WHITE);
        display.setTextColor(SSD1306_BLACK);
      } else {
        display.setTextColor(SSD1306_WHITE);
      }
      display.setCursor(x + 1, 30);
      display.print(editPayload[i]);
    }
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(0, 48);
    display.println(editCursor == 7 ? "K1=1 K2=0 K3=SAVE" : "K1=1 K2=0 K3=NEXT");
    display.setCursor(0, 56);
    display.println("K4=PREV / CANCEL");
  } else if (currentScreen == BUSY_PAGE) {
    display.setCursor(0, 19);
    display.println("Transmitting...");
    display.setCursor(0, 33);
    display.println("Capturing ADC...");
    display.setCursor(0, 49);
    display.println("Decoding frame...");
  } else if (currentScreen == RESULTS_PAGE) {
    if (!lastResult.attempted) {
      display.setCursor(0, 20);
      display.println("No test run yet.");
      display.setCursor(0, 40);
      display.println("Select Send Message");
    } else if (!lastResult.synchronized) {
      display.setCursor(0, 17);
      display.println("FRAME NOT FOUND");
      display.setCursor(0, 31);
      display.print("Best score: "); display.println(lastResult.syncScore, 3);
      display.setCursor(0, 46);
      display.println("K4: Back to menu");
    } else {
      display.setCursor(0, 15);
      display.print("TX: "); display.println(lastResult.transmitted);
      display.setCursor(0, 26);
      display.print("RX: "); display.println(lastResult.received);
      display.setCursor(0, 37);
      display.print("Bits: ");
      display.print(PAYLOAD_BITS - lastResult.bitErrors);
      display.print("/"); display.print(PAYLOAD_BITS);
      display.println(lastResult.bitErrors == 0 ? " PASS" : " ERR");
      display.setCursor(0, 49);
      display.print("Sync: "); display.println(lastResult.syncScore, 3);
    }
  }
  display.display();
}

// ==================================================
// RUN ONE REAL TRANSMISSION AND SHOW DECODED RESULTS
// ==================================================
void runMessageTest() {
  lastResult.attempted = true;
  lastResult.synchronized = false;
  lastResult.bitErrors = PAYLOAD_BITS;
  lastResult.frameStart = -1;
  lastResult.syncScore = -1000.0f;
  lastResult.bitRate = bitRates[rateIndex];
  for (int i = 0; i < PAYLOAD_BITS; i++) lastResult.received[i] = '-';
  lastResult.received[PAYLOAD_BITS] = '\0';
  completedTests++;

  // Snapshot the selected message for this run. The decoder never
  // uses it to identify bits; it is only used to check RX afterward.
  for (int i = 0; i <= PAYLOAD_BITS; i++) {
    lastResult.transmitted[i] = payload[i];
  }
  buildFrame();

  currentScreen = BUSY_PAGE;
  drawScreen();

  int samplesPerBit = SAMPLE_RATE / lastResult.bitRate;
  // Keep the tested half-bit windows at lower rates;
  // use full-bit windows for 2000 and 2500 bps.
  int windowSamples = (lastResult.bitRate >= 2000)
    ? samplesPerBit : samplesPerBit / 2;
  int windowOffset = (lastResult.bitRate >= 2000)
    ? 0 : samplesPerBit / 4;

  captureFrame(samplesPerBit);

  float bestScore;
  int frameStart = findFrameStart(samplesPerBit, windowSamples,
                                  windowOffset, bestScore);
  lastResult.syncScore = bestScore;
  lastResult.frameStart = frameStart;
  lastResult.synchronized = (frameStart >= 0);

  if (frameStart >= 0) {
    lastResult.bitErrors = 0;
    for (int bit = 0; bit < PAYLOAD_BITS; bit++) {
      int index = frameStart + (HEADER_BITS + bit) * samplesPerBit
                  + windowOffset;
      if (index + windowSamples > TOTAL_SAMPLES) {
        lastResult.synchronized = false;
        lastResult.bitErrors = PAYLOAD_BITS;
        break;
      }
      float confidence = getBitConfidence(index, windowSamples);
      char detected = (confidence > 0.0f) ? '1' : '0';
      lastResult.received[bit] = detected;
      if (detected != lastResult.transmitted[bit]) lastResult.bitErrors++;
    }
  }

  Serial.println();
  Serial.println("=== FSK UI MESSAGE TEST ===");
  Serial.print("Bit rate: "); Serial.println(lastResult.bitRate);
  Serial.print("TX payload: "); Serial.println(lastResult.transmitted);
  Serial.print("Sync score: "); Serial.println(lastResult.syncScore, 4);
  Serial.print("Detected start: "); Serial.println(lastResult.frameStart);
  Serial.print("Sampling rate: "); Serial.println(lastResult.actualSampleRate, 1);
  Serial.print("Late ADC samples: "); Serial.println(lastResult.lateSamples);
  if (lastResult.synchronized) {
    Serial.print("RX payload: "); Serial.println(lastResult.received);
    Serial.print("Correct bits: ");
    Serial.print(PAYLOAD_BITS - lastResult.bitErrors);
    Serial.print("/"); Serial.println(PAYLOAD_BITS);
  } else {
    Serial.println("FRAME SYNCHRONIZATION FAILED");
  }

  currentScreen = RESULTS_PAGE;
  drawScreen();
}

// ==================================================
// BUTTON ACTIONS + DEBOUNCING
// ==================================================
void handleButton(int button) {
  if (currentScreen == MENU) {
    if (button == 0) selectedItem = (selectedItem + MENU_COUNT - 1) % MENU_COUNT;
    else if (button == 1) selectedItem = (selectedItem + 1) % MENU_COUNT;
    else if (button == 2) {
      if (selectedItem == 0) currentScreen = STATUS_PAGE;
      else if (selectedItem == 1) currentScreen = RATE_PAGE;
      else if (selectedItem == 2) startEditing();
      else if (selectedItem == 3) {
        runMessageTest();
        return;
      } else if (selectedItem == 4) currentScreen = RESULTS_PAGE;
    }
  } else if (currentScreen == EDIT_PAGE) {
    if (button == 0) editPayload[editCursor] = '1';
    else if (button == 1) editPayload[editCursor] = '0';
    else if (button == 2) {
      if (editCursor < PAYLOAD_BITS - 1) editCursor++;
      else saveEditedPayload();
    } else if (button == 3) {
      if (editCursor > 0) editCursor--;
      else currentScreen = MENU;  // Cancel without saving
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

// ==================================================
// SETUP / LOOP
// ==================================================
void setup() {
  Serial.begin(115200);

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
  buildFrame();

  pinMode(ADC_PIN, INPUT);
  analogReadResolution(12);
  analogSetPinAttenuation(ADC_PIN, ADC_11db);
  coeff2k = 2.0f * cosf(2.0f * PI * FREQ_0 / SAMPLE_RATE);
  coeff4k = 2.0f * cosf(2.0f * PI * FREQ_1 / SAMPLE_RATE);

  currentScreen = MENU;
  drawScreen();
  Serial.println("FSK modem + physical OLED UI ready");
  Serial.println("K1 Up/1 | K2 Down/0 | K3 Select/Next | K4 Back");
}

void loop() {
  checkButtons();
  delay(1);
}
