# Milestone 6 — Frame synchronization and payload recovery

**Test date:** December 27, 2026  
**Hardware:** ESP32, AD9833 FSK transmitter, MCP6022 analog receiver, ESP32 GPIO34 ADC  
**Status:** Shared-clock prototype validation completed

## Goal

Recover the full eight-bit payload `10110010` while the transmitter is switching between 2 kHz (bit `0`) and 4 kHz (bit `1`) at a nominal 100 bit/s. Unlike earlier carrier tests, the decoder must find the start of the frame in a captured waveform instead of receiving an exact frame-start index.

## Frame format

| Field | Bits | Length |
|---|---|---:|
| Preamble | `10101010` | 8 |
| Sync word | `11010011` | 8 |
| Payload | `10110010` | 8 |
| **Complete frame** | `101010101101001110110010` | **24** |

At 10 ms/bit the full frame occupies 240 ms.

## How the test works

- One ESP32 controls the AD9833 and captures the conditioned receiver waveform. The TX and RX therefore share a microcontroller and clock.
- ESP32 ADC capture targets **20,000 samples/s** using software scheduling (`micros()`). Each 300 ms recording holds 6,000 samples.
- The transmission starts at a varying offset inside the recording. The test schedules offsets between roughly 20 and 40 ms using a deterministic delay sequence.
- For each proposed frame start, the receiver evaluates 100-sample Goertzel windows positioned in the middle of each 10 ms bit. The search advances in 10-sample steps and compares the first 16 bits with the known header.
- The normalized Goertzel difference `(P4k - P2k)/(P4k + P2k + 1)` is near `+1` for a strong 4 kHz component and near `-1` for a strong 2 kHz component. It is a discrimination score, **not a probability**.
- The best header score is accepted if it is at least 0.65; the eight payload windows are then classified by the sign of the same score.
- Each synchronized frame is compared to `10110010`; unsuccessful synchronization counts as a frame error.

### Initial message-recovery check

With symbol timing explicitly coordinated by the transmitter firmware, the receiver recovered `10110010` correctly (**8/8 bits**), with no reported capture timing overruns. This established working consecutive-symbol reception before trying header-based frame search.

### First header-based synchronization check

The decoder recovered `10110010` (**8/8 bits**) after locating a header match at sample **590** (nominal TX onset near sample 600). The reported synchronization score was **1.0000** and the capture reported **16 late samples** (>50 µs past scheduled time). This was one experimental capture, not a reliability claim.

## Repeated synchronization test — measured results

100 complete 24-bit frames were transmitted with different start delays. The results below were transcribed from the ESP32 Serial Monitor:

| Metric | Measured result |
|---|---:|
| Frames tested | 100 |
| Frames synchronized | 100 |
| Correct payload frames | 100 |
| Frame errors | 0 |
| Observed frame success rate | 100.00% |
| Observed frame error rate | 0.00% |
| Payload bits decoded | 800 |
| Payload bit errors | 0 |
| Observed BER among synchronized frames | 0.000000 (0/800) |
| Minimum synchronization score | 0.9998 |
| Average synchronization score (rounded) | 1.0000 |
| Detected frame-start range | Samples 370–840 |
| Total late ADC samples | 15 |
| Most late ADC samples in one recording | 15 |
| Reported average sample-rate range | 20,000.0–20,000.3 samples/s |

The observed result was **100/100 correct frames and 800/800 correct payload bits** in this particular controlled test. This does not imply a true BER of zero under all operating conditions; 800 bits is a small sample for measuring very low error rates.

## Interpretation and limitations

1. **Frame alignment is data-driven, but not independent-clock synchronization.** The decoder searches the signal for a known header without receiving the transmitter's exact start timestamp. However, the same ESP32 schedules both the transmitter and receiver, and the decoder assumes the nominal 10 ms symbol duration. A second clock, drift, and asynchronous data arrival have not been tested.
2. **Start estimates are not precision timing measurements.** The search takes 10-sample steps, and the 100-sample windows can classify correctly over a range of nearby start indices. The detected 370–840 sample range should not be interpreted as precise alignment error without recording paired programmed and detected starts for each frame.
3. **Reported ADC sample rate is a block average.** The 15 late samples indicate some scheduling delay; exact per-sample jitter was not characterized.
4. **This is a clean direct-wired bench test.** No controlled noise injection, attenuation sweep, frequency-offset tolerance, or separate-device test has been completed.
5. **The test payload is fixed.** Only `10110010` was used in the repeated frame trial; variable payloads, false-positive rejection with unrelated signals, and long-running reception are future work.
6. **The firmware reports a conditional BER** for synchronized frames. The frame error rate separately includes failed synchronization; if future tests have synchronization failures, the BER denominator will not include their missing payload bits.

## Files

- [`../firmware/frame_sync_reliability_test.ino`](../firmware/frame_sync_reliability_test.ino) — full repeatable Arduino test sketch.
- [`../results/frame_sync_reliability_summary.csv`](../results/frame_sync_reliability_summary.csv) — measured results summary.
- [`../README.md`](../README.md) — project overview and milestone history.

## Next experiments

Characterize performance under attenuation or interference, test different bit rates, log detected versus programmed frame positions, and eventually separate the transmitter and receiver onto independent controllers or timing domains.
