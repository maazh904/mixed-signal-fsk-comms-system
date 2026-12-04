# Milestone 4 — ESP32 ADC Sampling Validation

**Date:** December 4, 2026  
**Hardware:** ESP32-D0WD-V3 DevKit, AD9833 DDS, MCP6022 analog conditioning, ADC1 GPIO34  
**Status:** Initial live ADC acquisition demonstrated. Goertzel decoding not yet implemented.

## Signal path

`AD9833 OUT → MCP6022 AC coupling / amplification → 2.2 kΩ + 10 nF low-pass → 10 kΩ / 10 kΩ VREF-referenced amplitude divider → 1 kΩ series → ADC_IN / GPIO34`, with `1 nF` shunt to GND at ADC_IN. All chips use the common 3.3 V supply and ground. The known FSK transmitter encodes binary 0 as 2 kHz and binary 1 as 4 kHz at nominal 100 bps. Final fault protection and power-sequencing validation remain open.

## Test A: Basic ADC range

The firmware sampled 200 successive 12-bit ADC readings during the default 2 kHz idle carrier. Twelve reported batches had min ~1,230, max ~2,540, mean ~1,886 and range ~1,310 counts. One batch had a minimum of 1,197. No ADC rail saturation was reported. This shows successful live input acquisition but does not establish precise voltage accuracy.

## Test B: Timed 2 kHz sample capture

Target interval: **50 microseconds**, target rate **20,000 samples/s**, sample buffer **200**. Recorded average rate: **20,002.0 samples/s**. The posted samples repeat about every ten samples; inferred carrier ~2,000.2 Hz. Captured subset: [`../results/adc_2khz_samples.csv`](../results/adc_2khz_samples.csv), **39 samples** (only the 39 values supplied in the Serial Monitor excerpt).

## Test C: Timed 4 kHz sample capture

The firmware idle selector was **temporarily** changed to `selectFSKFrequency(true)` to capture the 4 kHz carrier without altering bit transmission logic. Recorded average rate: **20,002.0 samples/s**. The posted values repeat about every five samples; inferred carrier ~4,000.4 Hz. Captured subset: [`../results/adc_4khz_samples.csv`](../results/adc_4khz_samples.csv), **14 samples** (only the values supplied in the Serial Monitor excerpt).

The original idle behavior is `selectFSKFrequency(false)` and should be restored for further FSK experiments; restoration has not been independently verified.

## Capture method and limits

The test function scheduled `analogRead(34)` calls against a `micros()` target and printed after buffering; its sampling-rate calculation used elapsed time between the first and last capture timestamps. This is a **software-timed** method. The average rate agrees with 20 kS/s, but the time intervals of individual readings and acquisition jitter were not characterized. These short repeating patterns establish that both signals are digitized, not that a demodulator has recovered bits. Source files in the repo should reflect the actual flashed firmware; this update provides the capture-function snippet separately, not an unverified full firmware revision.

## Next engineering work

1. Verify the original idle-frequency setting was restored.
2. Measure individual sample timing or implement hardware-timed acquisition.
3. Design and validate ADC input protection and startup behavior.
4. Implement Goertzel energy calculation at 2 kHz and 4 kHz; test known-carrier classification.
5. Advance to timed binary message recovery and bit-error-rate characterization.
