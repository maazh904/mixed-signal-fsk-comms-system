# Mixed-Signal FSK Communication System

**Status:** Working two-ESP32 wired communication prototype · November 2026–present

I'm building a mixed-signal communication system that turns digital messages into analog frequency-shift keyed (FSK) waveforms and reconstructs them with a separate receiver. An ESP32 controls an AD9833 DDS over SPI to transmit 2 kHz (`0`) and 4 kHz (`1`) sine-wave carriers. A breadboard MCP6022 analog front end conditions the signal before a second ESP32 samples it and uses Goertzel-based frequency detection, frame synchronization, ASCII decoding, and CRC-8 checking.

The latest milestone is a **working wired link between two independently running ESP32s**. The first has an OLED and buttons for selecting text or binary messages. The second receives only the conditioned analog waveform on GPIO34, then reports decoded packets through its USB Serial Monitor. At **100 bit/s**, I observed successful reception of `HELLO` and a second user-edited five-character text payload, both with matching CRC-8 checksums. I also demonstrated binary packet reception. This is initial functional validation, **not** a measured BER or long-run reliability claim.

Earlier, the **single-ESP32 shared-clock loopback** passed a controlled **100/100-frame, 800/800-payload-bit** test at 2,500 bit/s, and **200 constant-carrier negative controls** produced no false frame detections. Those measurements apply to that earlier test setup, **not** the newer independent-device link. The independent link has so far been verified at 100 bit/s.

## Hardware demonstration

[▶ Watch the original breadboard modem and OLED demonstration (Google Drive)](https://drive.google.com/file/d/14RHniHIrdz0zpAQRYTf1GC5UqrreQ_kE/view?usp=drive_link)

This video shows the earlier **single-ESP32 OLED-controlled loopback** with user-selected binary messages. The two-ESP32 receiver was built and tested afterward; **the video should not be interpreted as showing independent-controller reception**.

The currently tested two-board firmware is [FSK_UI_Text_Messages.ino](firmware/FSK_UI_Text_Messages.ino) on ESP32 #1 and [FSK_RX_Text_CRC_Test.ino](firmware/FSK_RX_Text_CRC_Test.ino) on ESP32 #2. The previous physical-UI firmware, [FSK_UI_Custom_Message.ino](firmware/FSK_UI_Custom_Message.ino), is retained as an earlier milestone.

## How it works

```text
ESP32 #1: OLED + four buttons + ASCII/packet encoder
                        |
                  SPI control
                        v
            AD9833 DDS (2 / 4 kHz FSK)
                        |
               Wired analog signal
                        v
       AC coupling + bias + MCP6022 amplifier
                        |
              Low-pass / ADC scaling
                        v
             ESP32 #2 GPIO34 (ADC)
                        |
         ~20 kS/s samples in ring buffer
                        |
             Goertzel (2 / 4 kHz)
                        |
      Header search + type + length + payload
                        |
               CRC-8 verification
                        v
           ESP32 #2 USB Serial Monitor
```

| Digital bit | Transmitted analog frequency |
|---|---:|
| `0` | 2,000 Hz |
| `1` | 4,000 Hz |

The current packet format is **16-bit header** (`10101010` preamble + `11010011` sync), **8-bit type**, **8-bit payload length**, **1–8 payload bytes**, and **8-bit CRC-8**. Type `T` carries ASCII text (uppercase letters, digits, spaces); type `B` carries one byte displayed as eight binary digits. The CRC is computed over the type, length, and payload—not the header. The receiver derives the bits from measured analog frequency content and finds the header on its own; the boards have no shared trigger or bit clock.

The link is **wired analog**, not radio/wireless. The two ESP32s use separate processor clocks and USB power connections, with a common circuit ground.

## Hardware

| Part | Role |
|---|---|
| ESP32 #1 (transmitter) | OLED/button UI, message packet building, AD9833 frequency selection over SPI |
| ESP32 #2 (receiver) | Independent ADC sampling, Goertzel, header search, packet decoding, CRC-8, serial diagnostics |
| AD9833 DDS module | Generates 2 kHz / 4 kHz analog FSK carriers |
| MCP6022 dual op-amp + passive components | Analog bias, amplification, filtering, ADC-level conditioning |
| 0.96-inch 128×64 I²C OLED with four buttons | Message entry and transmitter controls (ESP32 #1 only) |
| Digilent Analog Discovery 3 | Earlier waveform measurement and hardware debugging |
| MCP4131 | Previously used for programmable filter work; additional link/attenuation studies remain future work |

### Main connections in the current two-board setup

| Connection | Pin / detail |
|---|---|
| ESP32 #1 → AD9833 FSYNC / SCLK / SDATA | GPIO5 / GPIO18 / GPIO23 |
| ESP32 #1 → OLED SDA / SCL | GPIO21 / GPIO22 |
| ESP32 #1 → OLED K1 / K2 / K3 / K4 | GPIO32 / GPIO33 / GPIO25 / GPIO26 |
| Conditioned MCP6022 analog output → ESP32 #2 ADC | GPIO34 **on ESP32 #2**, not ESP32 #1 |
| ESP32 #2 ground | Same common ground as ESP32 #1 and analog circuit |
| ESP32 #2 power | Own USB cable, **no 3.3 V tie between ESP32 boards** |

The analog receiver remains powered from the existing circuit's 3.3 V rail. Both board ground references must be common, and the signal on the receiver ADC pin must remain within the ESP32's safe input range. The breadboard is a prototype; input protection, noise margins, and power behavior have not been exhaustively qualified.

## Progress

- [x] **Milestone 0:** Draw the initial transmitter schematic in KiCad
- [x] **Milestone 1:** Write and upload the AD9833 FSK transmitter firmware
- [x] **Milestone 2:** Build and test the physical transmitter
- [x] **Milestone 3:** Build and characterize the analog receiver and ADC conditioning (initial validation)
- [x] **Milestone 4:** Capture both carriers using the ESP32 ADC (initial validation)
- [x] **Milestone 5:** Implement Goertzel detection and test known carriers
- [x] **Milestone 6:** Demonstrate framing, signal-based frame search, and complete message recovery (shared-clock validation)
- [x] **Milestone 7:** Characterize bit-rate performance, improve frame detection, and run constant-carrier negative controls
- [x] **Milestone 8:** Integrate an OLED/buttons UI and demonstrate user-selected eight-bit messages
- [x] **Milestone 9:** Add user-editable 1–8-character ASCII text packets and CRC-8 (shared-clock demonstration)
- [x] **Milestone 10:** Receive text and binary packets on a **second, independently running ESP32**, with CRC-8 validation at 100 bit/s
- [ ] **Future work:** Test two-board error rates over repeated trials, higher bit rates, and varying payload patterns
- [ ] **Future work:** Evaluate attenuation/noise tolerance and investigate intermittent USB Serial Monitor garbling
- [ ] **Future work:** Cleanly separate TX-only OLED firmware and design a custom PCB

## Milestone 0 — KiCad transmitter design

I started with a KiCad schematic for the ESP32 and AD9833, including SPI signals, a shared 3.3 V supply, decoupling, and an analog output connector. I also created custom symbols for the 30-pin ESP32 board and seven-pin DDS module.

The initial electrical rules check reported **zero violations**, with four test categories disabled. The schematic provided a starting point for the breadboard build, although physical header numbering, footprints, and the final PCB connections still need to be checked before fabrication.

## Milestone 1 — FSK transmitter firmware

The ESP32 programs the AD9833 through SPI (Mode 2). Two 28-bit tuning words set the carrier frequencies, and the firmware switches between the frequency registers to transmit bits.

The DDS frequency relationship is:

$$
f_{\mathrm{out}}=\frac{M f_{\mathrm{MCLK}}}{2^{28}}
$$

For an assumed **25 MHz** DDS clock:

| Carrier | Tuning word | Ideal frequency |
|---|---:|---:|
| 2 kHz | 21,475 | 2,000.0152 Hz |
| 4 kHz | 42,950 | 4,000.0305 Hz |

The transmitter uses a 10 ms bit duration, sends `10110010`, and waits approximately one second between messages. Because the final bit is `0`, the output normally stays at **2 kHz** during the idle period.

The firmware compiled, uploaded, and booted successfully on the ESP32. The initial build used **276,880 bytes (21%)** of program storage and **22,220 bytes (6%)** of global memory. Actual frequency accuracy depends on the AD9833 module's oscillator and hasn't been precisely calibrated.

## Milestone 2 — Building and testing the transmitter

**Initial hardware test: November 29, 2026**

After soldering headers onto the AD9833 module, I wired it to the ESP32 and checked the analog output with the Analog Discovery 3. Both programmed sine waves were visible, with periods close to the expected values.

| Carrier | Expected period | Observed period |
|---|---:|---:|
| 2 kHz | 0.500 ms | ~0.50 ms |
| 4 kHz | 0.250 ms | ~0.25 ms |

**2 kHz carrier**

![Measured AD9833 2 kHz carrier](results/fsk_2khz_waveform.png)

**4 kHz carrier**

![Measured AD9833 4 kHz carrier](results/fsk_4khz_waveform.png)

I also captured the transmitter switching between the two carriers while the test sequence was being sent:

![FSK frequency switching at the transmitter](results/fsk_frequency_switching.png)

These captures confirm the basic DDS output and frequency switching, but the frequencies were estimated from waveform periods—not measured to high precision. Exact symbol timing and signal quality remain useful follow-up tests.

More detail: [Transmitter hardware validation](docs/hardware_validation.md).

## Milestone 3 — Analog receiver and ADC conditioning

**Initial bench validation: December 4, 2026**

The next challenge was getting the AD9833's relatively small, DC-offset waveform into a form the ESP32 ADC could read. I built an analog front end around the two amplifiers inside the MCP6022.

### Biasing and amplification

One op-amp buffers a reference generated by two 10 kΩ resistors. The initial reference measurement was **1.6513 V**, close to the nominal 1.65 V target.

The second op-amp is configured as a non-inverting amplifier with a nominal gain of four:

$$
A_v=1+\frac{R_f}{R_g}=1+\frac{30\,\mathrm{k}\Omega}{10\,\mathrm{k}\Omega}=4
$$

The incoming signal is AC-coupled through **100 nF** and biased through **100 kΩ**, giving a nominal high-pass cutoff near **15.9 Hz**. That allows both FSK carriers through while shifting the signal around the reference voltage.

| Measurement | AD9833 output | Amplifier output |
|---|---:|---:|
| Peak-to-peak | 0.61504 V | 2.5374 V |
| Maximum | 0.66138 V | 2.9210 V |
| Minimum | 0.046345 V | 0.38364 V |
| Average | 0.35337 V | 1.6542 V |

The separate captures give a **preliminary gain estimate of 4.13×**, compared with the designed 4×. Because input and output weren't measured simultaneously, that ratio should be treated as an estimate rather than a calibrated gain measurement.

### Low-pass filter

I added a **2.2 kΩ / 10 nF** RC low-pass filter after the amplifier. Its calculated cutoff is:

$$
f_c=\frac{1}{2\pi RC}\approx7.23\,\mathrm{kHz}
$$

| Filter output | ~2 kHz carrier | ~4 kHz carrier |
|---|---:|---:|
| Peak-to-peak | 2.3534 V | 2.1573 V |
| Average | 1.6703 V | 1.6731 V |

Both carriers passed through the filter. The higher-frequency waveform had a smaller amplitude, as expected. I also captured a frequency transition at the filter output:

![Receiver filter output during FSK switching](results/receiver_fsk_frequency_switching.png)

The signal preserved its frequency changes through the amplifier and filter. Precise filter attenuation still needs simultaneous before-and-after measurements at each carrier.

### Getting the signal into ADC range

The first filtered waveform swung too close to the upper end of the ESP32's preferred ADC measurement range. I added a pair of **10 kΩ resistors** to halve its AC swing while keeping it centered around the buffered reference. A **1 kΩ series resistor** and **1 nF capacitor** formed the final ADC input stage.

| Location | Average | Maximum | Minimum | Peak-to-peak |
|---|---:|---:|---:|---:|
| Before ADC divider (`FILTER_OUT`) | 1.6739 V | 2.8496 V | 0.49505 V | 2.3545 V |
| After divider (`ADC_BIASED`) | 1.6874 V | 2.2319 V | 1.1164 V | 1.1155 V |
| Final ADC input (`ADC_IN`) | 1.6501 V | 2.1889 V | 1.1220 V | 1.0668 V |

The result was an approximately **53% reduction in peak-to-peak swing**, based on separate captures. The final waveform still showed both carrier frequencies and their transition:

![Conditioned FSK waveform at ADC_IN](results/receiver_adc_conditioned_fsk.png)

One debugging complication was an offset between the Analog Discovery 3's two scope channels, visible even with both inputs grounded. I didn't overwrite the instrument's calibration without an independent reference, so absolute DC accuracy and small voltage differences should be interpreted cautiously.

**Open hardware work:** confirm power-on and fault transients, finalize ADC input protection, update the KiCad schematic to include the latest breadboard conditioning stage, and measure gain/filter response more precisely. The 1 kΩ resistor is not, by itself, guaranteed overvoltage protection.

## Milestone 4 — Sampling the waveform with the ESP32

After testing the analog signal on the scope, I connected `ADC_IN` to **GPIO34** and checked the ADC readings directly.

The initial 12-bit captures had a typical minimum near **1,230 counts**, maximum near **2,540 counts**, and average around **1,886 counts**. The values varied with the waveform without saturating at 0 or 4095.

I then collected **200 samples per capture**, targeting a **50 µs interval** or **20,000 samples/s**. Samples were recorded before printing to Serial Monitor, to avoid disrupting the capture with serial output.

| Test | Reported average sample rate | Visible repetition | Estimated carrier |
|---|---:|---:|---:|
| 2 kHz | 20,002 samples/s | ~10 samples/cycle | ~2,000.2 Hz |
| 4 kHz | 20,002 samples/s | ~5 samples/cycle | ~4,000.4 Hz |

The frequency estimates come from repeated sample patterns, not calibrated frequency measurements. The reported rate also reflects the average interval over a capture—it doesn't tell us the jitter of each individual ADC read.

The sampling tests established that the ESP32 could digitize both carrier frequencies well enough to move on to frequency detection.

More detail: [ADC sampling validation](docs/adc_sampling_validation.md).

## Milestone 5 — Goertzel frequency detection

**Initial validation: December 27, 2026**

Once both waveforms could be sampled, I implemented two Goertzel detectors: one looking for **2 kHz** and the other for **4 kHz**. Goertzel is a good fit here because we only need to check two frequencies, not calculate a complete FFT.

Each detector processes a 200-sample block after subtracting the block's mean. The main recurrence is:

$$
s[n]=y[n]+2\cos(\omega_k)s[n-1]-s[n-2]
$$

and the frequency-bin power is calculated from the final two states:

$$
P_k=s[N-1]^2+s[N-2]^2-2\cos(\omega_k)s[N-1]s[N-2]
$$

The receiver reports `0` when the 2 kHz power is larger, and `1` when the 4 kHz power is larger. These values are **algorithmic powers based on ADC counts**, not calibrated electrical power in watts.

### First successful detections

| Input carrier | Sample rate | 2 kHz power | 4 kHz power | Detected bit |
|---|---:|---:|---:|---:|
| 2 kHz | 20,006 samples/s | 3,780,362,240 | 2,012,423.25 | **0** |
| 4 kHz | 20,004 samples/s | 1,488,453.37 | 2,750,622,720 | **1** |

Both inputs were classified correctly, with the matching detector returning much more power than the other one.

### Repeated detection test

To check consistency, I wrote a separate firmware test that automatically selects a carrier, allows **20 ms to settle**, and then captures **100 independent sample blocks**. It repeats the test for the other frequency.

| Result | 2 kHz (bit 0) | 4 kHz (bit 1) |
|---|---:|---:|
| Trials | 100 | 100 |
| Correct decisions | 100 | 100 |
| Incorrect decisions | 0 | 0 |
| Observed accuracy | **100%** | **100%** |
| Minimum matching/nonmatching power ratio | 7,454.21 | 44,352.29 |
| Average power ratio | 139,705.02 | 2,345,053.75 |
| Reported sample-rate range | 20,000–20,006 samples/s | 20,000–20,006 samples/s |

**Overall: 200/200 correct classifications in the controlled steady-carrier test.** The weakest observed matching-to-nonmatching power ratios correspond to about **38.72 dB** for 2 kHz and **46.47 dB** for 4 kHz.

These results show that the detector works well when the frequency is stable and known to the test setup. They **do not** establish 100% accuracy under noise or attenuation, or prove that the modem can recover a complete bitstream. Symbol boundaries and message timing are separate problems. The large average power ratios can also be skewed by very small nonmatching-bin power, so the minimum ratios are more meaningful here.

- [Goertzel reliability test firmware](firmware/goertzel_reliability_test.ino)
- [Full Goertzel validation notes](docs/goertzel_validation.md)
- [Trial summary data](results/goertzel_trials_summary.csv)

## Milestone 6 — Frame synchronization and message recovery

**Initial validation: December 27, 2026**

Detecting a steady 2 kHz or 4 kHz tone was one thing; decoding consecutive bits meant we had to work out where each symbol belonged. I started with a known-timing test, capturing 100 ADC samples from the middle of each 10 ms symbol and running Goertzel on the saved data. That first attempt recovered the transmitted `10110010` message with **8/8 bits correct**.

Next, I added a simple frame format:

| Field | Bit pattern | Length |
|---|---|---:|
| Preamble | `10101010` | 8 bits |
| Sync word | `11010011` | 8 bits |
| Payload | `10110010` | 8 bits |
| **Full frame** | `101010101101001110110010` | **24 bits** |

The ESP32 records 6,000 ADC samples over approximately 300 ms at a target sampling rate of 20 kS/s. The transmitter starts partway through that recording. Rather than passing the start index directly to the decoder, I search candidate positions and compare their 16 header bits to the known preamble and sync word. Each bit is identified using the difference between the two Goertzel powers, normalized to a score near **-1** for 2 kHz or **+1** for 4 kHz. This score describes which frequency dominates; it isn't a statistical probability.

In the first header-search test, the algorithm found a matching frame near sample 590 and recovered the payload correctly (**8/8 bits**). I then ran a more useful reliability test: **100 full frames**, with the programmed transmission start delay varied between roughly 20 and 40 ms.

### Repeated frame test results

| Measurement | Result |
|---|---:|
| Frames transmitted | 100 |
| Frames synchronized | 100 |
| Correct payload frames | **100/100** |
| Frame errors | **0** |
| Payload bits decoded | **800** |
| Payload bit errors | **0** |
| Observed BER among synchronized frames | **0/800 = 0.000000** |
| Minimum header synchronization score | 0.9998 |
| Average header synchronization score | 1.0000 (rounded) |
| Detected frame-start range | Samples 370–840 |
| Total late ADC samples | 15 |
| Maximum late samples in one capture | 15 |
| Reported average sampling-rate range | 20,000.0–20,000.3 samples/s |

I'm happy with this result because it shows the receiver can find the header and decode the payload even when the frame begins at different positions in the recording. However, **these are controlled shared-clock results**. The same ESP32 is still generating the transmit timing and sampling the received waveform, so I haven't tested independent clocks, asynchronous reception, or clock drift. The receiver also assumes a fixed symbol duration, and all 100 frames used the same payload. The 0/800 observed errors don't establish a zero underlying error probability.

The detected start positions are coarse: the search takes 10-sample steps and the five-millisecond analysis windows can work for several nearby offsets. I also saw some late ADC samples, despite the average sample rate staying close to 20 kS/s. Those are useful areas for the next round of testing.

- [Frame synchronization reliability firmware](firmware/frame_sync_reliability_test.ino)
- [Frame synchronization validation notes](docs/frame_synchronization_validation.md)
- [Frame test results CSV](results/frame_sync_reliability_summary.csv)

## Milestone 7 — Bit-rate and synchronization testing

**Bench tests: December 27, 2026**

The receiver worked well at 100 bits/s, but I wanted to know how much faster it could go before it started making mistakes. I kept the 2 kHz and 4 kHz carriers, analog circuitry, and roughly 20 kS/s ADC capture rate the same, then increased the bit rate in stages.

The initial tests were encouraging: I recovered **20/20 frames at every rate from 100 through 1,000 bits/s**, with no observed payload bit errors. At higher rates, though, the first version of the detector began failing. That ended up being a useful debugging exercise.

### Bit-rate sweep

| Rate | Frame recovery | Payload bit errors | Test conditions |
|---|---:|---:|---|
| 100 bps | 20/20 | 0/160 | Initial settings |
| 125 bps | 20/20 | 0/160 | Initial settings |
| 200 bps | 20/20 | 0/160 | Initial settings |
| 250 bps | 20/20 | 0/160 | Initial settings |
| 400 bps | 20/20 | 0/160 | Initial settings |
| 500 bps | 20/20 | 0/160 | Initial settings |
| 800 bps | 20/20 | 0/160 | Initial settings |
| 1,000 bps | 20/20 | 0/160 | Initial settings |
| 1,250 bps | 19/20 | 0/152 | Initial 10-sample sync search step |
| 2,000 bps | 0/20 | N/A | Initial short detection window and sync search |
| 2,500 bps | 0/20 | N/A | Initial short detection window and sync search |

The failures at 2,000 and 2,500 bits/s were **synchronization failures**, so there were no decoded payload bits for those particular tests; BER was not measurable there. I didn't treat that as proof that the analog hardware couldn't go faster.

### Debugging what was going wrong

First, I changed the frame-start search from **10-sample steps** to **1-sample steps** (500 µs to 50 µs at 20 kS/s). That improved the 1,250 bits/s test to **20/20 correct frames**, but the two higher rates still had trouble.

Next, I temporarily bypassed synchronization to separate timing problems from frequency detection. With the original *half-symbol* Goertzel windows, known-timing decoding gave **13/20 correct frames at 2,000 bits/s** (28 errors in 160 payload bits) and **0/20 at 2,500 bits/s** (80 errors in 160 bits). Many of the failing messages were decoded as `11111111` instead of `10110010`.

I then increased the analysis window from **half a symbol to the full symbol**. With known timing, both rates improved to **20/20 correct frames**. Restoring the actual header search gave **20/20 at 2,000 bits/s** and **19/20 at 2,500 bits/s** with the original 0.65 acceptance threshold. The missed 2,500-bit/s frame had a score of 0.6483, just below that cutoff.

I tested a slightly lower threshold of **0.60**, keeping the one-sample search resolution and full-symbol Goertzel windows. Both rates then returned **20/20 correct frames** in the short verification test.

### Final 2,500-bit/s reliability test

I ran **100 framed transmissions** at 2,500 bits/s, varying the programmed TX start delay within each capture. The receiver searched the 16-bit header and decoded the eight-bit payload from its selected frame start.

| Measurement | Observed result |
|---|---:|
| Frames tested and recovered | **100/100** |
| Payload bits decoded correctly | **800/800** |
| Frame errors | **0** |
| Observed payload BER (accepted frames) | **0/800 = 0.000000** |
| Minimum synchronization score | 0.6473 |
| Acceptance threshold | 0.60 |
| ADC samples per bit / Goertzel window | 8 / 8 |
| Total late ADC samples | 16 |
| Reported average ADC sampling-rate range | 20,000.1–20,000.4 samples/s |

That is **25× the original 100-bit/s rate**, with no observed errors in this controlled test. It's the highest rate I've validated so far, **not a measured maximum speed**. The same ESP32 still schedules both TX and RX, the payload is fixed, and the signal travels through a direct wired analog path.

### Testing false frame detections

Since I had lowered the synchronization threshold, I also tested whether the receiver would mistake an unframed constant carrier for a valid message. I captured **100 recordings at constant 2 kHz** and **100 at constant 4 kHz**, applying the same 2,500-bit/s header-search settings.

| Control input | False detections | Highest header score | Average header score |
|---|---:|---:|---:|
| Constant 2 kHz | **0/100** | 0.0458 | -0.0036 |
| Constant 4 kHz | **0/100** | 0.1519 | 0.1464 |

Both stayed well below the **0.60** threshold. These controls show that the detector rejects *steady carriers*, not that it is immune to arbitrary interference, patterned FSK, or noise.

The main takeaway for me was that I could improve the data rate substantially by investigating the DSP and frame-search assumptions before changing the circuit. The intermediate failed runs are included because they explain why I made those changes.

- [Milestone 7 experimental notes](docs/milestone7_bit_rate_and_negative_controls.md)
- [Milestone 7 measured summary](results/milestone7_test_summary.csv)
- [No-frame control measurements](results/milestone7_negative_controls.csv)
- [2,500-bit/s frame-recovery firmware](firmware/m7_high_speed_2500bps.ino)
- [No-frame control firmware](firmware/m7_no_frame_controls.ino)

## Milestone 8 — Physical interface and custom message selection

**Breadboard demonstration: December 27, 2026**

I wanted the modem to be usable without typing commands into Serial Monitor, so I added a **0.96-inch 128×64 OLED module with four onboard push-buttons**. The ESP32 is already connected off-board using jumper wires, so I kept the analog receiver and AD9833 wiring intact and connected the screen and buttons to spare GPIOs.

The interface runs on the same ESP32 that controls the AD9833 and reads the ADC. The display uses I²C, while the buttons are ordinary GPIO inputs with internal pull-ups and software debouncing.

### Wiring

| Module signal | ESP32 GPIO | Role |
|---|---:|---|
| OLED VCC / GND | 3V3 / GND | Supply and common ground |
| SDA / SCL | 21 / 22 | I²C data / clock |
| K1 | 32 | Menu up / set bit to `1` |
| K2 | 33 | Menu down / set bit to `0` |
| K3 | 25 | Select / next bit / save |
| K4 | 26 | Back / previous bit / cancel |

### What the interface can do

The menu includes **System Status**, **Bit Rate**, **Edit Message**, **Send Message**, and **RX Results**. In the editor, I select each of the eight payload bits with the buttons and save the new message. Choosing **Send Message** starts a real FSK transmission and receiver capture, then shows the transmitted bits, received bits, number of correct bits, and synchronization score on the OLED.

The 24-bit frame still uses the same header: preamble `10101010`, sync word `11010011`, followed by whichever eight-bit payload I select. The receiver searches for the header in the captured ADC waveform and uses the relative 2 kHz and 4 kHz Goertzel powers to decode the payload. It does **not** copy the user-selected payload into the RX result.

The firmware shows a busy screen before capture and updates the OLED only after recording and decoding. This avoids I²C display transfers during the time-sensitive 20 kS/s ADC acquisition. The buttons are also polled between captures rather than during the critical timing loop.

### Validation and limits

The OLED menu, all four buttons, selectable bit rate, physical message editor, and transmit/receive workflow have been tested on the assembled breadboard. The custom-message feature successfully recovered a user-chosen payload in the initial demonstration.

The earlier **100/100 frame result at 2,500 bits/s** and **200/200 negative-control rejections** belong to Milestone 7's controlled firmware tests, not a separate 100-trial test of this latest interactive firmware. I haven't yet measured error rates across arbitrary payload patterns or tested independently clocked transmitter/receiver devices. The design is still a wired loopback prototype, not a wireless modem.

- [Integrated physical-UI firmware](firmware/FSK_UI_Custom_Message.ino)
- [Physical UI wiring and behavior](docs/physical_ui_integration.md)

## Milestone 9 — User-editable ASCII text messages

**Demonstrated: December 2026**

I extended the OLED interface from an eight-bit binary editor to **1–8-character text entry**. The firmware converts uppercase text into ASCII bytes and adds a fixed frame header, a type byte (`T` for text or `B` for one binary byte), a payload-length byte, and a CRC-8 checksum (polynomial `0x07`, initial value `0x00`, no reflection, no final XOR). The receiver reconstructs the bytes by measuring the two FSK carriers. The first text test transmitted and recovered `HELLO` using the original shared-clock loopback.

This milestone introduced the packet format later reused by the second ESP32, but the initial successful UI test was **not** an independent-clock experiment.

- [ASCII/text editor transmitter firmware](firmware/FSK_UI_Text_Messages.ino)
- [Text-packet format and implementation notes](docs/milestone9_ascii_text_messages.md)

## Milestone 10 — Independent two-ESP32 wired FSK communication

**Hardware validation: December 27, 2026**

I moved the analog receiver's conditioned ADC signal from the original ESP32 GPIO34 to **GPIO34 of a second ESP32**. The devices share a common ground but have their own USB power and clocks. The first ESP32 retains the OLED/buttons and AD9833 transmitter. The second continually samples the MCP6022-conditioned analog signal and independently searches for the 16-bit packet header before decoding type, length, payload, and CRC-8.

I tested the link incrementally at **100 bit/s** with **20,000 ADC samples/s** on the receiver:

| Test | Observed result |
|---|---|
| Analog path on ESP32 #2 | ADC min roughly 1,105–1,136 counts, max 2,480–2,490, average ~1,797; no 0/4095 clipping observed in supplied readings |
| Frequency detection | Idle carrier identified as 2 kHz; both 2 kHz and 4 kHz classified during a transmission |
| Header detection (after duplicate-reporting bug fix) | Two button presses produced two distinct 16/16 header matches; scores 0.979 and 0.980 |
| ASCII packet #1 | `HELLO`, length 5, header score 1.000, CRC received/calculated `0x5B`/`0x5B`: **PASS** |
| ASCII packet #2 | User-edited text decoded as `FDKKM`, length 5, header score 1.000, CRC `0x6C`/`0x6C`: **PASS** |
| Binary message | `10110010` recovered with matching CRC `0x52` in a later displayed result |
| Packet diagnostics in the two-text-packet log | 2 CRC passes, 0 CRC failures, 0 ring-buffer overruns |

These are **functional demonstrations of a separate transmitter and receiver**, not a formal packet-error-rate or BER measurement. The earlier 2,500-bit/s result was measured with the original shared-clock firmware and should not be applied to this two-ESP32 setup. The receiver currently expects 100 bit/s; other speeds require further implementation and testing.

A previous synchronization-test sketch reported the same header repeatedly due to unsigned cursor arithmetic; that bookkeeping bug was corrected and two separate header events were subsequently verified. An unrelated intermittent garbled-character symptom appeared in the USB Serial Monitor, including with a simple counter-only sketch. The ESP32 counters continued without resetting; the cause has **not** been established, and this issue is tracked separately from the successful CRC results.

**Current display limitation:** ESP32 #1 still runs the legacy combined TX/RX user-interface sketch. Because its GPIO34 ADC wire has been moved to ESP32 #2, the original OLED may report a failed local RX test; that indication does **not** describe the second ESP32's reception. The authoritative receive results are ESP32 #2's Serial Monitor. A dedicated TX-only UI is future cleanup.

- [Detailed Milestone 10 wiring, tests, and limitations](docs/milestone10_independent_esp32_link.md)
- [Manual validation evidence](results/milestone10_manual_validation.csv)
- [ESP32 #1 OLED transmitter firmware](firmware/FSK_UI_Text_Messages.ino)
- [ESP32 #2 independent text/CRC receiver firmware](firmware/FSK_RX_Text_CRC_Test.ino)
- [Power-down and restoration notes](docs/hardware_storage_and_restore.md)

## What's next

The independent two-device wired link is functioning at 100 bit/s. Before designing a PCB, I want to measure repeatability across controlled trials, test higher bit rates with separate clocks, characterize attenuation and interference, and simplify the transmitter OLED so it reports transmission status rather than its disconnected legacy loopback ADC. I also plan a thorough firmware walkthrough and to investigate occasional garbled USB serial output if it persists.

## Notes on the results

This is an iterative breadboard project, and I want the repository to reflect what has actually been tested. Scope observations, approximate frequency estimates, ADC captures, and controlled detection trials are documented separately from work that is still planned. Where a measurement is preliminary or a limitation remains, I've called it out rather than treating the result as final.
