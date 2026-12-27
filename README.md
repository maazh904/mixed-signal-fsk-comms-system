
# Mixed-Signal FSK Communication System

**Status:** In Development | November 2026 – Present

## Project Overview

This project focuses on developing an ESP32-based mixed-signal communication system capable of transmitting and receiving binary information using Frequency Shift Keying (FSK).

The transmitter uses an ESP32 microcontroller to configure an AD9833 Direct Digital Synthesis (DDS) waveform generator through SPI, enabling programmable analog carrier frequencies for binary data transmission.

**The physical FSK transmitter has been successfully demonstrated.** Oscilloscope measurements showed sine-wave generation at approximately 2 kHz and 4 kHz, along with frequency switching during binary transmission.

**The initial MCP6022 analog receiver and ADC signal-conditioning stages have also been assembled and tested.** Bench measurements demonstrated a nominal 1.65 V reference, approximately 4× amplification, filtered 2 kHz / 4 kHz carriers, and preserved FSK transitions through the final ADC-conditioning network. Live ESP32 ADC acquisition and two-frequency Goertzel detection have now been demonstrated. In repeated steady-carrier testing, 100/100 captures at 2 kHz and 100/100 at 4 kHz were classified correctly. Continuous message recovery remains future work.

The receiver uses MCP6022-based analog conditioning, GPIO34 ADC sampling, and two-bin Goertzel detection to classify known 2 kHz and 4 kHz carriers. Frame synchronization and recovery of complete binary messages are not yet implemented.

The system is being characterized using the Digilent Analog Discovery 3, with future testing focused on frequency accuracy, signal integrity, receiver performance, and bit-error rate (BER).

## System Architecture

The system consists of five major subsystems:

1. **FSK Transmitter:** ESP32-controlled AD9833 DDS module generating programmable analog carrier frequencies. Initial hardware demonstration completed.
2. **Analog Receiver:** MCP6022-based signal conditioning, amplification, DC biasing, and RC low-pass filtering. Initial analog hardware validation completed; GPIO34 live ADC acquisition demonstrated, with final fault protection still open.
3. **Embedded DSP:** ESP32 ADC sampling and Goertzel-based detection implemented and tested on known steady carriers. Message synchronization and live bitstream recovery pending.
4. **User Interface:** OLED display, rotary encoder, and push buttons for configuration and system monitoring. Planned.
5. **Hardware Validation:** Digilent Analog Discovery 3 for waveform acquisition, frequency measurements, and debugging. Initial transmitter, analog receiver, and live ADC acquisition measurements completed.

## Hardware Components

| Component | Function |
|---|---|
| ESP32 DevKit (ESP32-D0WD-V3) | Embedded control, SPI communication, and digital signal processing |
| AD9833 | Direct Digital Synthesis and programmable analog waveform generation |
| MCP6022 | Dual op-amp used for a buffered voltage reference and analog receiver amplification |
| Resistors and ceramic capacitors | AC coupling, reference bias, low-pass filtering, and ADC signal conditioning |
| MCP4131 | Planned programmable signal attenuation |
| OLED Display | Planned system interface and status display |
| Rotary Encoder | Planned parameter adjustment |
| Analog Discovery 3 | Oscilloscope measurements, waveform characterization, and debugging |

## Development Roadmap

- [x] Milestone 0: Design initial ESP32–AD9833 transmitter schematic in KiCad
- [x] Milestone 1: Develop ESP32 binary FSK transmitter firmware and complete initial software validation
- [x] Milestone 2: Assemble transmitter hardware and demonstrate AD9833 waveform generation and FSK switching
- [x] Milestone 3: Design and validate initial analog receiver and ADC signal-conditioning hardware (bench scope validation complete; fault protection remains open)
- [x] Milestone 4: Demonstrate live ESP32 ADC acquisition of both 2 kHz and 4 kHz carriers (initial software-timed capture; jitter/protection refinements pending)
- [x] Milestone 5: Implement and validate Goertzel detection for known steady 2 kHz and 4 kHz carriers (200/200 correct decisions; framing and transition tests pending)
- [ ] Milestone 6: Implement message framing, synchronization, and data recovery
- [ ] Milestone 7: Integrate programmable attenuation and user interface
- [ ] Milestone 8: Design, fabricate, and validate a custom PCB

---

## Development Progress

### Milestone 0 — Initial Transmitter Schematic

**Status: Completed — Schematic Design**

Designed an initial ESP32-controlled FSK transmitter schematic using KiCad.

**Completed:**

- Created custom schematic symbols for a 30-pin ESP32 DevKit and seven-pin AD9833 DDS module.
- Defined SPI connections for SDATA, SCLK, and FSYNC.
- Added 3.3 V power distribution, common ground connections, and a 100 nF decoupling capacitor.
- Added an analog output connector for waveform measurements.
- Ran KiCad Electrical Rules Checker (ERC), reporting zero violations with four test categories disabled.
- Uploaded the KiCad project files and custom symbol library to GitHub.

**Engineering Considerations:**

The schematic defines the digital interface between the ESP32 and AD9833, enabling frequency configuration through serial commands.

The decoupling capacitor is intended to reduce local supply disturbances, while the analog output connector provides access for waveform characterization.

**Validation Status:**

The transmitter architecture has been functionally demonstrated on a breadboard. However, the KiCad schematic has not yet been fully verified against the physical assembly.

PCB footprints, physical header numbering, and the complete system schematic require further verification before fabrication.

### Milestone 1 — ESP32 Binary FSK Transmitter Firmware

**Status: Completed — Initial Firmware Implementation and Software Validation**

Developed and successfully uploaded ESP32 firmware to configure an AD9833 DDS module for binary Frequency Shift Keying.

The transmitter selects between two programmable carrier frequencies corresponding to binary symbols.

#### 1. SPI Communication

Implemented AD9833 register communication using the ESP32 SPI interface.

The implementation includes:

- 16-bit serial command transmission.
- FSYNC-controlled communication.
- SPI Mode 2 configuration.
- Frequency-register programming through 14-bit register segments.
- Control-register updates for active frequency selection.

#### 2. Direct Digital Synthesis

Implemented DDS frequency tuning calculations using the AD9833's 28-bit phase accumulator.

The ideal output-frequency relationship is:

$$
f_{\text{out}} = \frac{M f_{\text{MCLK}}}{2^{28}}
$$

Where:

- $f_{\text{out}}$: Desired output frequency
- $M$: 28-bit frequency tuning word
- $f_{\text{MCLK}}$: AD9833 master-clock frequency

The tuning word is calculated using:

$$
M = \mathrm{round}\left(\frac{f_{\text{out}} \cdot 2^{28}}{f_{\text{MCLK}}}\right)
$$

Assuming a 25 MHz master clock, the initial transmitter uses the following configuration:

| Parameter | Value |
|---|---|
| Binary 0 Carrier | 2,000 Hz |
| Binary 1 Carrier | 4,000 Hz |
| Master Clock (Assumed) | 25 MHz |
| Nominal Bit Rate | 100 bits/s |
| Nominal Bit Duration | 10 ms |
| Test Sequence | `10110010` |
| Inter-message Delay | 1,000 ms |

The calculated tuning words are:

| Carrier | 28-bit Tuning Word | Ideal Output Frequency |
|---|---:|---:|
| 2 kHz | 21,475 | 2,000.0152 Hz |
| 4 kHz | 42,950 | 4,000.0305 Hz |

The actual output frequencies depend on the module's master-clock accuracy and hardware characteristics.

#### 3. Binary FSK Implementation

Implemented a transmitter routine that selects between the AD9833's two programmable frequency registers.

- FREQ0 represents binary 0.
- FREQ1 represents binary 1.
- The FSELECT control bit determines the active frequency register.
- The transmitter repeats the predefined binary sequence `10110010`.

The frequency registers are configured during initialization, reducing SPI communication requirements during binary transmission.

The initial firmware uses software delays for symbol timing. More precise scheduling will be considered during later development.

#### 4. Firmware Validation

Successfully compiled and uploaded the firmware using Arduino IDE and the ESP32 Arduino core.

**Detected Microcontroller:** ESP32-D0WD-V3, Revision 3.1

**Upload Interface:** USB-to-UART, COM3

**Compilation Results:**

| Metric | Result |
|---|---|
| Program Storage | 276,880 bytes (21%) |
| Global Memory | 22,220 bytes (6%) |
| Available Local Memory | 305,460 bytes |
| Firmware Compilation | Passed |
| Firmware Upload | Passed |
| Flash Verification | Passed |
| Serial Monitor Startup | Passed |

After flashing, the ESP32 successfully booted and produced the following serial output at 115200 baud:

```text
AD9833 FSK TX initialized (hardware validation pending)
Repeating bits: 10110010, nominal 100 bit/s
```

These results confirm successful firmware compilation, programming, flash verification, and execution of the initialization code.

Offline C++ tests were also used to verify frequency tuning calculations, register-word construction, and control-register commands.

The firmware was subsequently used to control the physical AD9833 module during Milestone 2.

---

### Milestone 2 — Transmitter Hardware Integration and Validation

**Status: Completed — Initial Hardware Demonstration**

**Test Date:** November 29, 2026

Successfully assembled and tested the ESP32-controlled AD9833 FSK transmitter using a breadboard and the Digilent Analog Discovery 3.

#### 1. Hardware Assembly

- Soldered header pins onto the AD9833 DDS module.
- Connected the AD9833 to the ESP32 through SPI.
- Powered the AD9833 using the ESP32's 3.3 V supply.
- Connected the AD9833 analog output to the Analog Discovery 3 oscilloscope.
- Performed an initial low-voltage, resistor-limited screening check for an obvious VCC-to-ground short.

The preliminary short-circuit screening was not a substitute for a comprehensive continuity test.

#### 2. Carrier Frequency Validation

Observed analog sine-wave generation at approximately 2 kHz and 4 kHz.

The output frequencies were estimated by measuring the periods of consecutive waveform cycles using the WaveForms oscilloscope time scale.

| Parameter | Expected | Observed |
|---|---:|---:|
| Binary 0 Carrier | 2,000 Hz | Approximately 2,000 Hz |
| Binary 1 Carrier | 4,000 Hz | Approximately 4,000 Hz |
| Binary 0 Period | 0.500 ms | Approximately 0.50 ms |
| Binary 1 Period | 0.250 ms | Approximately 0.25 ms |

These measurements are approximate and do not establish high-precision frequency accuracy.

**Binary 0 — 2 kHz Carrier**

![AD9833 2 kHz Waveform](results/fsk_2khz_waveform.png)

*Figure 1. Measured AD9833 sine wave corresponding to binary 0, with an estimated period of 0.50 ms.*

**Binary 1 — 4 kHz Carrier**

![AD9833 4 kHz Waveform](results/fsk_4khz_waveform.png)

*Figure 2. Measured AD9833 sine wave corresponding to binary 1, with an estimated period of 0.25 ms.*

#### 3. Binary FSK Transmission

Observed the AD9833 switching between the two programmed carrier frequencies during transmission of the binary sequence:

`10110010`

Oscilloscope captures showed distinct high-frequency and low-frequency regions corresponding to the programmed binary symbols.

![FSK Frequency Switching](results/fsk_frequency_switching.png)

*Figure 3. Analog Discovery 3 capture showing frequency transitions during binary FSK transmission.*

The observed waveform provides evidence of successful embedded control of analog carrier-frequency selection.

#### 4. Inter-message Behavior

During testing, the 4 kHz carrier appeared for significantly shorter periods than the 2 kHz carrier.

This behavior is consistent with the firmware's transmission sequence and inter-message delay.

Each binary symbol is assigned a nominal duration of 10 ms, producing a nominal 80 ms transmission for the eight-bit sequence.

After the message, the ESP32 waits approximately one second before transmitting again.

Because the final bit is `0`, the AD9833 remains configured for the 2 kHz carrier during the inter-message delay.

As a result, the 2 kHz waveform dominates the output over repeated transmissions.

Future firmware development will introduce message framing and synchronization to distinguish transmitted data from idle periods.

#### 5. Validation Results

| Test | Result |
|---|---|
| ESP32 Firmware Execution | Passed |
| AD9833 Analog Output | Passed |
| SPI-Controlled Frequency Selection | Demonstrated |
| 2 kHz Carrier Generation | Approximately Verified |
| 4 kHz Carrier Generation | Approximately Verified |
| Binary FSK Switching | Observed |
| Exact Symbol Timing | Not Yet Characterized |
| High-Precision Frequency Accuracy | Not Yet Characterized |
| Receiver Data Recovery | Pending |

**Conclusion:**

The initial transmitter hardware demonstration was successful.

The AD9833 generated analog sine waves with periods consistent with the programmed 2 kHz and 4 kHz frequencies, and carrier transitions were observed during binary FSK transmission.

These results demonstrate the initial integration of ESP32 SPI control, DDS waveform generation, and analog FSK modulation.

Precise timing, frequency-error measurements, signal quality, and receiver performance remain future validation tasks.

**Detailed test documentation:** [AD9833 Transmitter Hardware Validation](docs/hardware_validation.md)

---

### Milestone 3 — MCP6022 Analog Receiver Design and Initial Testing

**Status: Completed — Initial Analog Hardware Validation**  
**Test Date:** December 4, 2026

Designed the analog receiver in KiCad and assembled its initial signal-conditioning stages on a breadboard. Measurements with the Digilent Analog Discovery 3 indicate that the circuit can shift, amplify, and filter the transmitter's 2 kHz and 4 kHz carriers while preserving their frequency transitions.

#### 1. Receiver Architecture

The implemented analog signal path is:

`AD9833 OUT → AC coupling and 1.65 V bias → MCP6022 amplifier → RC low-pass filter → test point`

The breadboard implementation was extended with a VREF-referenced ADC amplitude divider, a 1 kΩ series resistor, and a 1 nF shunt capacitor. **GPIO34 remained physically disconnected during the analog FSK measurements described here.** The latest breadboard additions must be incorporated into and checked against the KiCad schematic. Fault protection and full power-sequencing safety validation remain open.

The circuit uses the two op-amps in the MCP6022 for separate functions:

- **U3A:** Buffer the nominal 1.65 V reference from a pair of 10 kΩ resistors.
- **U3B:** Non-inverting AC amplification around the buffered reference.

The amplifier's nominal voltage gain is:

$$
A_v = 1 + \frac{R_f}{R_g} = 1 + \frac{30\,\text{k}\Omega}{10\,\text{k}\Omega} = 4
$$

A 100 nF coupling capacitor and a 100 kΩ bias resistor establish a high-pass cutoff of approximately 15.9 Hz, well below the two FSK carriers. A 2.2 kΩ resistor and 10 nF capacitor form a first-order low-pass filter with a nominal cutoff near 7.23 kHz.

#### 2. Voltage Reference Validation

The 3.3 V supply is divided using two 10 kΩ resistors and buffered by U3A.

| Measurement | Theoretical | Observed |
|---|---:|---:|
| Buffered reference voltage | 1.6500 V | 1.6513 V |

The measured reference was 1.3 mV above the nominal midpoint, a difference of approximately 0.079%. This comparison uses an ideal 3.3 V supply assumption; supply voltage and resistor tolerance were not independently characterized.

#### 3. Transmitter Input and Amplifier Measurements

A direct AD9833 output capture provided the following input measurements:

| AD9833 Output Measurement | Value |
|---|---:|
| Peak-to-peak voltage | 0.61504 V |
| Maximum voltage | 0.66138 V |
| Minimum voltage | 0.046345 V |
| Average voltage | 0.35337 V |

The AC-coupling stage removes the input DC component, allowing the receiver signal to be centered near the buffered 1.65 V reference.

With the amplifier connected, the oscilloscope measured:

| MCP6022 Amplifier Output Measurement | Value |
|---|---:|
| Peak-to-peak voltage | 2.5374 V |
| Maximum voltage | 2.9210 V |
| Minimum voltage | 0.38364 V |
| Average voltage | 1.6542 V |

Comparing the separately captured input and output amplitudes gives a **preliminary** gain estimate:

$$
A_{v,\text{estimated}} = \frac{2.5374}{0.61504} \approx 4.13
$$

This is approximately 3.1% above the nominal gain of 4. The measurements were not simultaneous, so source variation, capture selection, and component tolerances may affect the ratio. A paired input/output measurement is needed for precise amplifier-gain characterization.

#### 4. Low-Pass Filter Measurements

The receiver includes a first-order RC low-pass filter:

$$
f_c = \frac{1}{2\pi RC} = \frac{1}{2\pi(2200)(10\times10^{-9})} \approx 7.23\,\text{kHz}
$$

The filtered output was measured separately during captures showing the two carrier frequencies:

| Measurement | Approximately 2 kHz | Approximately 4 kHz |
|---|---:|---:|
| Peak-to-peak voltage | 2.3534 V | 2.1573 V |
| Average voltage | 1.6703 V | 1.6731 V |
| Maximum voltage | 2.8454 V | 2.7510 V |
| Minimum voltage | 0.49197 V | 0.59376 V |

The higher-frequency output exhibited a smaller amplitude, consistent with a low-pass response. These measurements do not independently establish the exact filter gain at each carrier; that requires contemporaneous measurements before and after the filter.

#### 5. FSK Transition Validation

A wider oscilloscope capture of the filtered receiver output showed a transition from widely spaced oscillations to more closely spaced oscillations, consistent with switching between approximately 2 kHz and 4 kHz. This demonstrates that the analog conditioning stages preserve visible frequency-shift information.

![Analog Receiver FSK Frequency Switching](results/receiver_fsk_frequency_switching.png)

*Figure 4. Digilent Analog Discovery 3 capture of the MCP6022 receiver output after the RC low-pass filter, showing an FSK carrier-frequency transition.*

For this transition capture, WaveForms reported:

| Measurement | Value |
|---|---:|
| Average | 1.6767 V |
| Maximum | 2.8482 V |
| Minimum | 0.50224 V |
| Peak-to-peak | 2.3459 V |

Because the capture contains more than one carrier frequency, these statistics describe the overall acquisition rather than either carrier in isolation.

#### 6. ADC Signal Conditioning and Validation

To improve the analog input range for the original ESP32 ADC, the breadboard receiver was extended beyond the initial low-pass filter:

`FILTER_OUT → 10 kΩ → ADC_BIASED → 1 kΩ → ADC_IN → [future GPIO34]`

A second 10 kΩ resistor connects `ADC_BIASED` to the buffered `VREF` (~1.65 V), rather than ground. A 1 nF capacitor connects `ADC_IN` to ground. This arrangement approximately halves the AC swing while retaining the DC midpoint; the 1 kΩ / 1 nF stage adds a nominal 159 kHz single-pole cutoff when considered in isolation. The preceding circuit's source impedance and loading affect the overall response.

Measurements taken on December 4, 2026:

| Location / Test | Average | Maximum | Minimum | Peak-to-peak |
|---|---:|---:|---:|---:|
| `FILTER_OUT` before ADC divider | 1.6739 V | 2.8496 V | 0.49505 V | 2.3545 V |
| `ADC_IN` with 1 kΩ series resistor, before divider | 1.6489 V | 2.8234 V | 0.47259 V | 2.3508 V |
| `ADC_BIASED` after adding 10 kΩ / 10 kΩ divider | 1.6874 V | 2.2319 V | 1.1164 V | 1.1155 V |
| `ADC_IN` after adding 1 nF capacitor | 1.6520 V | 2.1805 V | 1.1239 V | 1.0565 V |
| `ADC_IN` during final FSK transition capture | 1.6501 V | 2.1889 V | 1.1220 V | 1.0668 V |

The divider reduced the measured peak-to-peak swing by approximately 53% between separate captures. Since the source switches between two carrier frequencies and measurements were not paired simultaneously, this is a *descriptive comparison*, not a calibrated stage-gain or attenuation measurement.

![ADC-Conditioned Receiver FSK Switching](results/receiver_adc_conditioned_fsk.png)

*Figure 5. ADC_IN oscilloscope capture showing a transition from approximately 4 kHz to 2 kHz after the full analog signal-conditioning chain. GPIO34 was not connected during the capture.*

A preliminary startup observation did not reveal excursions above 3 V, but the startup edge was not captured reliably. Therefore, this does **not** establish the absence of short-duration transients or complete ADC fault protection. The resistor/capacitor network provides scaling, filtering, and some current limiting, not guaranteed overvoltage protection.

#### 7. DC ADC Test and Measurement-Setup Investigation

Before connecting live FSK to the ESP32 ADC, GPIO34 was temporarily connected through a 1 kΩ resistor to the MCP6022's buffered reference output (pin 1) as a known DC test signal. The ESP32 reported approximately 1.678–1.695 V using `analogReadMilliVolts()`, showing that basic GPIO34 ADC acquisition and serial reporting function. **This was a DC test only, not sampled FSK data or Milestone 4 completion.**

Follow-up AD3 measurements identified a channel-dependent offset: even with both positive and negative scope inputs tied to the same ground point, one capture reported ~36.84 mV for C1 and ~29.17 mV for C2. A reliable independent calibration reference was not available, so no calibration correction was applied. This limits the precision of absolute DC comparisons and preliminary gain estimates. The measured FSK frequency transitions and general amplitude behavior remain useful qualitative evidence.

#### 8. Validation Status and Remaining Work

**Successfully demonstrated:**

- Buffered nominal 1.65 V reference on the physical MCP6022 circuit.
- AC-coupled, biased amplification of the AD9833 analog signal.
- An initial amplifier-gain estimate close to the designed gain of 4.
- Filtered output at both 2 kHz and 4 kHz carrier frequencies.
- Frequency transitions preserved at the receiver's filtered output and final `ADC_IN` test point.
- VREF-referenced amplitude reduction and 1 nF ADC input conditioning measured on the breadboard.
- A separate DC reference test confirmed basic ESP32 GPIO34 voltage reporting.

**Not yet completed:**

- Final ADC fault protection and conclusive startup/transient safety evaluation.
- Precision verification of ADC sampling jitter and robust, hardware-timed acquisition (initial live acquisition is demonstrated).
- KiCad schematic update to reflect the final 10 kΩ / 10 kΩ divider and 1 nF ADC input capacitor.
- Paired frequency-response and gain measurements, plus formal distortion testing.
- Goertzel-based frequency detection and decoded binary-data verification.
- Receiver bit-error-rate evaluation.

**Milestone 3 is complete in scope as an initial physical analog receiver and ADC-conditioning demonstration.** This completion does not certify fault protection, precision characterization, or live ADC interfacing; those are tracked as follow-up interface work in Milestone 4.

---

### Milestone 4 — Live ESP32 ADC Acquisition of Known FSK Carriers

**Status: Completed — Initial Acquisition Demonstration (December 4, 2026)**

Connected the ADC-conditioned analog receiver output to the classic ESP32's ADC1 input, GPIO34. The existing 1 kΩ series resistor and 1 nF shunt capacitor were retained. The transmitter continued generating the original FSK test sequence, `10110010`, at nominal 100 bits/s.

#### 1. Initial live ADC range test

Captured batches of 200 `analogRead()` conversions while the transmitter was idling at its default 2 kHz carrier. Across 12 reported captures, typical 12-bit readings were:

| Metric | Observed |
|---|---:|
| Minimum | ~1,230 counts (one observed 1,197) |
| Maximum | ~2,540 counts |
| Average | ~1,886 counts |
| Peak-to-peak range | ~1,310 counts |

The readings varied through a substantial range without reaching 0 or 4095, supporting successful live ADC acquisition. Raw counts were not treated as precisely calibrated volts.

#### 2. Software-timed waveform capture

Used `micros()` to schedule a 200-sample block at a **target interval of 50 µs**, corresponding to 20,000 samples/s. Printing occurred after sampling. The firmware reported an **average sample rate of 20,002.0 samples/s** for both captured carrier cases. That is a +0.01% difference from the target average rate, **not** a per-sample jitter measurement.

During the default 2 kHz idle period, the ADC values visibly repeated about every **10 samples**. Representative peaks from the posted sequence occurred at indices 2, 12, 22, and 32 (2522, 2518, 2533, and 2525 counts). At the reported sample rate, 10 samples per cycle implies approximately **2,000.2 Hz**.

For the 4 kHz experiment, the idle-frequency selection was temporarily changed from `selectFSKFrequency(false)` to `selectFSKFrequency(true)`, leaving the rest of the FSK transmit logic unchanged. The ADC pattern then repeated about every **5 samples**: sample indices 0, 5, and 10 measured 2431, 2436, and 2437 counts. Five samples per cycle implies approximately **4,000.4 Hz**.

| Test | Nominal carrier | Reported average sampling rate | Observed repeat period | Estimated carrier from sample spacing |
|---|---:|---:|---:|---:|
| Default idle | 2 kHz | 20,002.0 samples/s | ~10 samples | ~2,000.2 Hz |
| Temporary idle override | 4 kHz | 20,002.0 samples/s | ~5 samples | ~4,000.4 Hz |

These estimates are derived from short periodic sample sequences and an average sampling-rate report; they do not constitute calibrated carrier-frequency or jitter measurements. Only the printed portions of each capture were recorded in `results/adc_2khz_samples.csv` and `results/adc_4khz_samples.csv`.

**Important:** The user was instructed to restore the original idle-frequency command, `selectFSKFrequency(false)`, after the 4 kHz test; the final reflashed firmware state was not separately verified. The ESP32 has not yet decoded bits or detected real-time transitions automatically.

#### 3. Outcome and limitations

- **Demonstrated:** Live ADC connection, wide-range 12-bit sample acquisition, software-scheduled capture near 20 kS/s, and visibly distinct digitized 2 kHz and 4 kHz waveforms.
- **Not demonstrated:** Per-sample interval jitter, calibrated frequency accuracy, real-time bit decisions, frame synchronization, Goertzel demodulation, BER, comprehensive transient/fault protection, or final PCB-ready ADC interface design.
- **Next:** Implement a two-bin Goertzel detector, initially on known carriers; then detect frequency changes during message transmission using symbol-aligned sampling. Refine ADC timing and input protection as part of the ongoing hardware work.

**Detailed results:** [Milestone 4 ADC Acquisition Validation](docs/adc_sampling_validation.md)

---

### Milestone 5 — Two-Frequency Goertzel Detection

**Status: Completed — Initial Steady-Carrier Detection Validation (December 27, 2026)**

Implemented two Goertzel detectors in ESP32 firmware, using 200-sample ADC blocks collected on GPIO34 at a target sampling rate of 20 kS/s. Each capture is DC-centered using its sample mean. The detector compares power at 2 kHz and 4 kHz and classifies the larger-power carrier as binary 0 or 1, respectively.

The Goertzel recurrence and unnormalized power are:

$$
s[n] = y[n] + 2\cos(\omega_k)s[n-1] - s[n-2], \qquad \omega_k=\frac{2\pi f_k}{f_s}
$$

$$
P_k = s[N-1]^2 + s[N-2]^2 - 2\cos(\omega_k)s[N-1]s[N-2].
$$

The reported power is an algorithmic frequency-bin metric in squared ADC-count units, not calibrated electrical power in watts.

#### 1. Single-capture carrier checks

| Nominal carrier | Measured average rate | 2 kHz power | 4 kHz power | Decision |
|---|---:|---:|---:|---|
| 2 kHz | 20,006 samples/s | 3,780,362,240 | 2,012,423.25 | Binary 0 (correct) |
| 4 kHz | 20,004 samples/s | 1,488,453.37 | 2,750,622,720 | Binary 1 (correct) |

These single captures established that each known carrier generated a much larger response in its matching Goertzel detector.

#### 2. Repeated steady-carrier validation

A dedicated firmware test selected each frequency in turn, allowed 20 ms settling, then acquired **100 separate 200-sample blocks** per carrier. Each block was classified independently. The nominal frequency was selected and known to the firmware for the test; no message synchronization was required.

| Metric | 2 kHz (bit 0) | 4 kHz (bit 1) |
|---|---:|---:|
| Trials | 100 | 100 |
| Correct | 100 | 100 |
| Incorrect | 0 | 0 |
| Observed classification accuracy | **100.00%** | **100.00%** |
| Minimum expected/other power ratio | 7,454.21 | 44,352.29 |
| Average expected/other power ratio | 139,705.02 | 2,345,053.75 |
| Reported average sampling rate range | 20,000–20,006 samples/s | 20,000–20,006 samples/s |

**Combined observed accuracy: 200/200 = 100%**, within these controlled, steady-carrier trials. The minimum reported frequency-separation ratios correspond to approximately **38.72 dB** (2 kHz) and **46.47 dB** (4 kHz), calculated as $10\log_{10}(P_{\mathrm{expected}}/P_{\mathrm{other}})$.

These results are not bit-error-rate (BER) measurements, do not establish 100% reliability under untested conditions, and do not establish timing-jitter performance. Very large average power ratios are sensitive to near-zero power in the nonmatching detector; minimum ratios provide a more conservative observed separation metric.

**Firmware:** [Goertzel reliability test](firmware/goertzel_reliability_test.ino)  
**Detailed results:** [Milestone 5 Goertzel Validation](docs/goertzel_validation.md)  
**Summary data:** [Goertzel trial summary CSV](results/goertzel_trials_summary.csv)

#### 3. Remaining work

- Detect and decode symbols during live 100-bit/s FSK transitions, not only isolated steady carriers.
- Implement symbol timing, synchronization, message framing, and recovery of `10110010` (Milestone 6).
- Quantify performance under attenuation/noise and report true message/bit error rates after synchronization exists.
- Measure per-sample jitter and improve timing robustness; finalize ADC fault protection and power-up checks.

---

## Next Milestone — Message Framing, Synchronization, and Data Recovery

1. Retain 2 kHz as the default idle carrier after testing.
2. Define a preamble or other frame-start detection method.
3. Align sample windows with 10 ms symbol boundaries and handle transitions.
4. Recover and verify the full `10110010` message in live operation.
5. Characterize decoded-message and bit-error performance, and evaluate sampling timing and analog robustness.

## Planned System Validation

The complete communication system will be evaluated through:

- High-precision DDS output-frequency accuracy.
- Carrier switching and symbol-timing measurements.
- Analog receiver gain, bandwidth, and filtering.
- ESP32 ADC sampling and signal acquisition.
- Goertzel frequency-detection accuracy.
- Successful binary-data recovery.
- Bit-error-rate measurements.
- Receiver performance under different attenuation and signal conditions.

## Development Notes

Project source files, KiCad schematics, firmware, calculations, tests, and experimental measurements are uploaded as development milestones are completed.

The repository distinguishes between software verification, initial hardware demonstrations, and high-precision experimental characterization.

All reported physical measurements are based on actual oscilloscope observations, with limitations documented where appropriate.

Initial analog receiver validation, ADC acquisition, and controlled two-frequency Goertzel detection are complete. Future work will focus on message synchronization and decoding, ADC protection and more robust sampling, quantitative receiver testing, and custom PCB implementation.
