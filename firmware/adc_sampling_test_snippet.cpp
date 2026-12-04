// Milestone 4 experiment: software-timed ADC capture snippet.
// Insert into the existing ESP32/AD9833 transmitter sketch.
// Requires: const int ADC_PIN = 34; and ADC setup in setup().
// Not a standalone firmware sketch; preserve existing SPI/FSK functions.

void readReceiverADC() {
  static unsigned long lastRead = 0;
  if (millis() - lastRead < 500) return;
  lastRead = millis();

  const int N = 200;
  const uint32_t SAMPLE_INTERVAL_US = 50;
  uint16_t samples[N];
  uint32_t timestamps[N];
  uint32_t start = micros();

  for (int i = 0; i < N; i++) {
    while ((uint32_t)(micros() - start) <
           (uint32_t)i * SAMPLE_INTERVAL_US) {}
    timestamps[i] = micros();
    samples[i] = analogRead(ADC_PIN);
  }
  uint32_t duration = timestamps[N - 1] - timestamps[0];
  float actualRate = (N - 1) * 1000000.0f / duration;

  Serial.println("=== ADC WAVEFORM CAPTURE ===");
  Serial.print("Measured sample rate: ");
  Serial.print(actualRate, 1);
  Serial.println(" samples/sec");
  Serial.println("First 40 samples:");
  for (int i = 0; i < 40; i++) Serial.println(samples[i]);
}

// For the 4 kHz controlled test ONLY, the idle selector directly after
// sending the message was temporarily changed to:
//   selectFSKFrequency(true);
// Normal idle setting to restore afterward:
//   selectFSKFrequency(false);
