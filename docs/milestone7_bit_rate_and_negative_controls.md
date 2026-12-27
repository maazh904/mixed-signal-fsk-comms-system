# Milestone 7 — Bit-rate limits, Goertzel windows, and false-frame checks

**Date:** December 27, 2026  
**Hardware:** ESP32 + AD9833 + MCP6022 conditioned receiver + ESP32 GPIO34 ADC  
**Carriers:** 2 kHz (0), 4 kHz (1)  
**ADC target:** 20,000 samples/s (50 µs sample spacing)  
**Frame:** preamble `10101010`, sync word `11010011`, payload `10110010`

## Purpose

Investigate performance above the original 100-bit/s link, then separate bit classification failures from synchronization failures. After adjusting the detector, test whether the lower frame acceptance threshold would mistakenly accept unframed constant-frequency signals.

These are **shared-clock bench tests**, not independent-device communications. The ESP32 schedules the DDS frequency changes while recording its own ADC. Each 24-bit frame has the same 8-bit payload. The ADC nominal sampling rate comes from the overall capture duration, not a full sample-jitter measurement.

## Initial bit-rate sweeps

| Bit rate (bps) | Frames correct | Bits wrong / bits decoded | Lowest sync score | Configuration |
|---:|---:|---:|---:|---|
| 100 | 20/20 | 0/160 | 0.9999 | Half-bit Goertzel, 10-sample search |
| 125 | 20/20 | 0/160 | 1.0000 | Half-bit Goertzel, 10-sample search |
| 200 | 20/20 | 0/160 | 1.0000 | Half-bit Goertzel, 10-sample search |
| 250 | 20/20 | 0/160 | 1.0000 | Half-bit Goertzel, 10-sample search |
| 400 | 20/20 | 0/160 | 0.9414 | Half-bit Goertzel, 10-sample search |
| 500 | 20/20 | 0/160 | 1.0000 | Half-bit Goertzel, 10-sample search |
| 800 | 20/20 | 0/160 | 0.9274 | Half-bit Goertzel, 10-sample search |
| 1000 | 20/20 | 0/160 | 0.9821 | Half-bit Goertzel, 10-sample search |
| 1250 | 19/20 | 0/152 | 0.6388 | Half-bit Goertzel, 10-sample search |
| 2000 | 0/20 | N/A | 0.0639 | All frames failed synchronization |
| 2500 | 0/20 | N/A | 0.0777 | All frames failed synchronization |

**Interpretation:** A synchronization failure does not give a decoded payload. BER for the 2000- and 2500-bps initial tests is **N/A**, not zero.

## Isolating the limitations

1. **Search resolution:** Changing `SEARCH_STEP` from 10 samples (500 µs) to 1 sample (50 µs) improved the 1250-bps test from 19/20 to 20/20 correct frames. The minimum score rose to 0.7669. The higher rates still failed in this version.
2. **Known-timing diagnostic, half-symbol window:** To remove synchronization from the equation, the decoder used the scheduled nominal TX start. At 2000 bps, **13/20 frames** were correct and **28/160 decoded bits** were wrong (17.5% BER). At 2500 bps, **0/20 frames** were correct and **80/160 bits** were wrong (50% BER). Failed payloads frequently appeared as `11111111`.
3. **Known timing, full-symbol window:** Changing `windowSamples = samplesPerBit` and `windowOffset = 0` produced **20/20 correct frames** at both 2000 and 2500 bps in the reported test. Short analysis windows were a major contributor to the preceding classification errors.
4. **Restore header search:** With one-sample search steps, full-symbol windows, and `SYNC_THRESHOLD = 0.65`, frame recovery was **20/20 at 2000 bps** and **19/20 at 2500 bps**. The lowest 2500-bps sync score was 0.6483, just below the threshold.
5. **Adjust threshold to 0.60:** This produced **20/20 at both rates**, with minimum 2500-bps score 0.6495 in that short test. A lower threshold warranted negative-control validation rather than being presumed safe.

### Final 2500-bps reliability run

| Metric | Measured result |
|---|---:|
| Tested frames | 100 |
| Synchronized frames | 100 |
| Correct payload frames | 100 |
| Decoded payload bits | 800 |
| Payload bit errors | 0 |
| Observed BER (decoded bits) | 0/800 = 0.000000 |
| Minimum sync score | 0.6473 |
| Sync threshold | 0.60 |
| Bit duration | 400 µs |
| Samples/bit and Goertzel window | 8 / 8 |
| Search step | 1 ADC sample (50 µs nominal) |
| Total late samples (>50 µs past target) | 16 |
| Maximum late samples in one frame | 16 |
| Average sample rate range | 20,000.1–20,000.4 samples/s |

The 100 frames contained 800 payload bits. **0/800** is an observed BER under test conditions, not a general bound on the true error probability; all payloads were the same pattern.

### No-frame negative controls

Each input was held at one steady carrier with no frame or preamble transmitted. The decoder searched for the same 16-bit header using the final 2500-bps settings.

| Result | Constant 2 kHz | Constant 4 kHz |
|---|---:|---:|
| Captures | 100 | 100 |
| False frame detections | 0 | 0 |
| Observed false-detection rate | 0.00% | 0.00% |
| Highest header score | 0.0458 | 0.1519 |
| Lowest header score | -0.0194 | 0.1398 |
| Average header score | -0.0036 | 0.1464 |
| Acceptance threshold | 0.60 | 0.60 |

The tests establish rejection of **two constant-carrier inputs**, not general immunity to random noise, unrelated FSK traffic, or adversarial framing patterns.

## Engineering notes

- A 2 kHz period is 500 µs. At 2500 bps, one bit is only 400 µs, and the receiver has 8 ADC samples per bit. A full-symbol Goertzel window worked better than four central samples, but the receiver remains phase/timing sensitive.
- The score `(P4k - P2k)/(P4k + P2k + 1)` compares the two Goertzel powers. It is not a calibrated probability.
- In the known-timing diagnostics, the firmware's `Synchronized frames` label counted accepted frames even though the frame search was bypassed; those tests should **not** be presented as synchronized reception.
- Average capture rate close to 20 kS/s does not rule out instantaneous ADC timing jitter. The late-sample metric is only one timing diagnostic.
- The reconstructed firmware copies in this package match the final test parameters and algorithms discussed, but have not themselves been re-flashed or separately hardware-validated.
- Future tests: random payloads, input amplitude sweeps, injected interference/noise, false-frame rates for unrelated patterned signals, and independent TX/RX clocks.

## Files

- `firmware/m7_high_speed_2500bps/m7_high_speed_2500bps.ino`: 100-frame shared-clock 2500-bps run, sync enabled.
- `firmware/m7_no_frame_controls/m7_no_frame_controls.ino`: 100 captures each at constant 2 and 4 kHz.
- `results/milestone7_test_summary.csv`: high-level measured outcomes (not individual raw trial data).
