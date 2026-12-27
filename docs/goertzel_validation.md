# Milestone 5 — Goertzel FSK Detector Validation

**Test date:** December 27, 2026  
**System:** ESP32 DevKit / AD9833 / MCP6022 analog front end / ADC1 GPIO34  
**Status:** Initial known-carrier detector verification completed

## Objective

Confirm that a two-bin Goertzel algorithm applied to the physically conditioned FSK waveform can identify 2 kHz (binary 0) and 4 kHz (binary 1) carriers, then measure repeated classification performance under controlled steady-carrier conditions.

## Method

- The same ESP32 controls the AD9833 transmitter and samples `ADC_IN` through GPIO34.
- Carrier settings: 2,000 Hz and 4,000 Hz. Test uses one *steady* carrier at a time.
- ADC: 12-bit, 11 dB attenuation; 200 samples per capture; target interval 50 µs (20 kS/s).
- Sample capture is software-scheduled with `micros()`; reported sample rate is based on first/last sample timestamps, not individual interval jitter.
- A 20 ms delay follows each programmed carrier selection to allow analog settling.
- The mean of the 200 ADC readings is removed before Goertzel processing.
- Separate real-coefficient Goertzel recurrences calculate unnormalized spectral powers near 2 kHz and 4 kHz.
- The larger power determines the detected bit. No rejection/confidence threshold was used in this test.
- 100 captures were performed at 2 kHz followed by 100 at 4 kHz, without decoding any transmitted message.

## Single-capture checks

| Input | Measured average rate (samples/s) | 2 kHz power | 4 kHz power | Detected bit |
|---|---:|---:|---:|---:|
| 2 kHz | 20,006 | 3,780,362,240.00 | 2,012,423.25 | 0 |
| 4 kHz | 20,004 | 1,488,453.37 | 2,750,622,720.00 | 1 |

Both detected bits matched the known carrier selections.

## Repeated trial results

| Metric | 2 kHz — bit 0 | 4 kHz — bit 1 |
|---|---:|---:|
| Captures | 100 | 100 |
| Correct decisions | 100 | 100 |
| Incorrect decisions | 0 | 0 |
| Observed accuracy | 100% | 100% |
| Minimum expected/other power ratio | 7,454.21 | 44,352.29 |
| Average expected/other power ratio | 139,705.02 | 2,345,053.75 |
| Reported sample-rate range (samples/s) | 20,000–20,006 | 20,000–20,006 |

**Combined:** 200 correct / 200 captures (100% observed accuracy).

For relative power comparison, `10*log10(expected_power/other_power)` converts the minimum recorded ratios to approximately **38.72 dB** and **46.47 dB** respectively. Spectral powers are algorithmic quantities derived from ADC counts squared; they are **not watts or calibrated analog input power**.

## Interpretation and limitations

- The initial demodulator successfully distinguished both known steady carriers in these trials.
- Results were obtained with direct shared-system transmitter control and a fixed 20 ms settling interval; they do not test continuous 100-bit/s transitions or unknown symbol boundaries.
- The 200/200 result is the observed sample proportion, not proof of zero error probability in future operation.
- Sample rates are **reported block averages**; interrupt jitter and ADC conversion-time variability were not independently characterized.
- When the off-frequency Goertzel power approaches zero, the expected/other ratio becomes very large; ratios alone should not be interpreted as calibrated SNR.
- The test does not measure BER, message recovery, synchronization, noise tolerance, or comprehensive power-up/fault protection.

## Follow-up

Milestone 6 will introduce symbol synchronization, buffering of consecutive samples during transmission, a preamble/framing strategy, and verification of full `10110010` recovery. Future reliability tests should include thresholding, variable signal levels, timing variations, and deliberate interference.

## Files

- `firmware/goertzel_reliability_test.ino` — complete test sketch.
- `results/goertzel_trials_summary.csv` — summary statistics transcribed from Serial Monitor.
- `README.md` — project-wide overview and progress.
