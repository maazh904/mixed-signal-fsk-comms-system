
# Mixed-Signal FSK Communication System

**Status:** In Development | November 2026 – Present

## Project Overview

This project focuses on developing an ESP32-based mixed-signal communication system capable of transmitting and receiving binary information using Frequency Shift Keying (FSK).

The transmitter uses an ESP32 microcontroller to configure an AD9833 Direct Digital Synthesis (DDS) waveform generator through SPI, enabling programmable analog carrier frequencies for binary data transmission.

**The initial physical FSK transmitter has been successfully demonstrated.** Oscilloscope measurements confirmed sine-wave generation at approximately 2 kHz and 4 kHz, along with frequency switching during binary transmission.

The planned receiver will incorporate MCP6022-based analog signal conditioning, ESP32 ADC sampling, and digital signal processing using the Goertzel algorithm to detect transmitted frequencies and recover binary information.

The system is being characterized using the Digilent Analog Discovery 3, with future testing focused on frequency accuracy, signal integrity, receiver performance, and bit-error rate (BER).

## System Architecture

The system consists of five major subsystems:

1. **FSK Transmitter:** ESP32-controlled AD9833 DDS module generating programmable analog carrier frequencies. Initial hardware demonstration completed.
2. **Analog Receiver:** MCP6022-based signal conditioning, amplification, biasing, and filtering. Planned.
3. **Embedded DSP:** ESP32 ADC sampling and Goertzel-based frequency detection for binary demodulation. Planned.
4. **User Interface:** OLED display, rotary encoder, and push buttons for configuration and system monitoring. Planned.
5. **Hardware Validation:** Digilent Analog Discovery 3 for waveform acquisition, frequency measurements, and debugging. Initial transmitter measurements completed.

## Hardware Components

| Component | Function |
|---|---|
| ESP32 DevKit (ESP32-D0WD-V3) | Embedded control, SPI communication, and digital signal processing |
| AD9833 | Direct Digital Synthesis and programmable analog waveform generation |
| MCP6022 | Planned analog receiver conditioning and amplification |
| MCP4131 | Planned programmable signal attenuation |
| OLED Display | Planned system interface and status display |
| Rotary Encoder | Planned parameter adjustment |
| Analog Discovery 3 | Oscilloscope measurements, waveform characterization, and debugging |

## Development Roadmap

- [x] Milestone 0: Design initial ESP32–AD9833 transmitter schematic in KiCad
- [x] Milestone 1: Develop ESP32 binary FSK transmitter firmware and complete initial software validation
- [x] Milestone 2: Assemble transmitter hardware and demonstrate AD9833 waveform generation and FSK switching
- [ ] Milestone 3: Design and test the analog receiver
- [ ] Milestone 4: Implement ESP32 ADC sampling
- [ ] Milestone 5: Develop Goertzel-based FSK demodulation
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

## Next Milestone — Analog Receiver Design and Testing

The next development stage focuses on designing the analog front end needed to recover transmitted information.

### Planned Tasks

1. Define the receiver input voltage range and signal-conditioning requirements.
2. Design an MCP6022-based analog conditioning circuit.
3. Evaluate amplifier gain, DC biasing, and filtering requirements.
4. Simulate the receiver circuit and verify its expected frequency response.
5. Assemble and test the analog receiver on a breadboard.
6. Measure receiver output using the Analog Discovery 3.
7. Prepare the conditioned signal for ESP32 ADC sampling.

The receiver will eventually be integrated with Goertzel-based digital frequency detection to distinguish the two carrier frequencies.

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

Future development will focus on the analog receiver, embedded signal processing, communication synchronization, and custom PCB implementation.
