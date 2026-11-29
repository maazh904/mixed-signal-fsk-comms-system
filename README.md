# Mixed-Signal FSK Communication System

**Status:** In Development | November 2026 – Present

## Project Overview

This project focuses on developing an ESP32-based mixed-signal communication system capable of transmitting and receiving binary information using Frequency Shift Keying (FSK).

The transmitter uses an ESP32 microcontroller to configure an AD9833 Direct Digital Synthesis (DDS) waveform generator through SPI, enabling programmable analog carrier frequencies for binary data transmission.

The receiver will incorporate MCP6022-based analog signal conditioning, ESP32 ADC sampling, and digital signal processing using the Goertzel algorithm to detect transmitted frequencies and recover binary information.

The system will be characterized using the Digilent Analog Discovery 3, with future testing focused on frequency accuracy, signal integrity, receiver performance, and bit-error rate (BER).

## System Architecture

The system consists of five major subsystems:

1. **FSK Transmitter:** ESP32-controlled AD9833 DDS module generating programmable analog carrier frequencies.
2. **Analog Receiver:** MCP6022-based signal conditioning, amplification, biasing, and filtering.
3. **Embedded DSP:** ESP32 ADC sampling and Goertzel-based frequency detection for binary demodulation.
4. **User Interface:** OLED display, rotary encoder, and push buttons for configuration and system monitoring.
5. **Hardware Validation:** Digilent Analog Discovery 3 for waveform acquisition, frequency measurements, and debugging.

## Hardware Components

| Component | Function |
|---|---|
| ESP32 LOLIN32 Lite / ESP32 DevKit | Embedded control, SPI communication, and digital signal processing |
| AD9833 | Direct Digital Synthesis and programmable analog waveform generation |
| MCP6022 | Analog receiver conditioning and amplification |
| MCP4131 | Programmable signal attenuation |
| OLED Display | System interface and status display |
| Rotary Encoder | Parameter adjustment |
| Analog Discovery 3 | Oscilloscope measurements, waveform characterization, and debugging |

## Development Roadmap

- [x] Milestone 0: Design initial ESP32–AD9833 transmitter schematic in KiCad
- [x] Milestone 1: Develop ESP32 binary FSK transmitter firmware and complete initial software validation
- [ ] Milestone 2: Assemble transmitter hardware and validate AD9833 waveform generation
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

The schematic has passed the configured ERC checks but has not yet been physically validated. PCB footprints and physical header numbering require verification before fabrication.

### Milestone 1 — ESP32 Binary FSK Transmitter Firmware

**Status: Completed — Initial Firmware Implementation and Software Validation**

Developed and successfully uploaded ESP32 firmware to configure an AD9833 DDS module for binary Frequency Shift Keying.

The transmitter is programmed to select between two carrier frequencies corresponding to binary symbols.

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

\[
f_{\text{out}} = \frac{M f_{\text{MCLK}}}{2^{28}}
\]

Where:

- \(f_{\text{out}}\): Desired output frequency
- \(M\): 28-bit frequency tuning word
- \(f_{\text{MCLK}}\): AD9833 master clock frequency

The tuning word is calculated using:

\[
M = \operatorname{round}\left(\frac{f_{\text{out}}2^{28}}{f_{\text{MCLK}}}\right)
\]

Assuming a 25 MHz master clock, the initial transmitter uses the following configuration:

| Parameter | Value |
|---|---|
| Binary 0 Carrier | 2,000 Hz |
| Binary 1 Carrier | 4,000 Hz |
| Master Clock (Assumed) | 25 MHz |
| Nominal Bit Rate | 100 bits/s |
| Nominal Bit Duration | 10 ms |
| Test Sequence | `10110010` |

The calculated tuning words are:

| Carrier | 28-bit Tuning Word | Ideal Output Frequency |
|---|---:|---:|
| 2 kHz | 21,475 | 2,000.0152 Hz |
| 4 kHz | 42,950 | 4,000.0305 Hz |

The actual output frequencies will depend on the module's master-clock accuracy and hardware characteristics.

#### 3. Binary FSK Implementation

Implemented a transmitter routine that selects between the AD9833's two programmable frequency registers.

- FREQ0 represents binary 0.
- FREQ1 represents binary 1.
- The FSELECT control bit determines the active frequency register.
- The transmitter repeats a predefined binary sequence.

Frequency registers are configured during initialization, reducing the amount of SPI communication required when changing the transmitted symbol.

The initial firmware uses software delays for symbol timing. More precise scheduling may be implemented during subsequent communication-system development.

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

Offline C++ tests were also used to verify the frequency tuning calculations, register-word construction, and control-register commands.

**Validation Limitation:**

The AD9833 has not yet been connected and tested. Therefore, successful SPI communication with the physical DDS module, waveform generation, frequency accuracy, and symbol timing remain unverified.

---

## Next Milestone — Hardware Integration and Waveform Characterization

The next development stage will focus on assembling and validating the physical transmitter.

**Planned Tasks:**

1. Connect the ESP32 and AD9833 DDS module according to the verified schematic and pin assignments.
2. Confirm the power supply and SPI interface connections.
3. Generate 2 kHz and 4 kHz sine waves using the AD9833.
4. Measure waveform frequency, amplitude, and quality using the Digilent Analog Discovery 3.
5. Capture frequency transitions during binary FSK transmission.
6. Compare measured output frequencies against DDS theoretical predictions.
7. Evaluate symbol timing and investigate phase behavior during carrier-frequency switching.

## Planned System Validation

The complete communication system will be evaluated through:

- DDS output-frequency accuracy and waveform measurements.
- Binary FSK carrier switching and timing.
- Analog receiver gain, bandwidth, and filtering.
- ESP32 ADC sampling and signal acquisition.
- Goertzel frequency-detection accuracy.
- Successful binary-data recovery.
- Bit-error-rate measurements.
- Receiver performance under different attenuation and signal conditions.

## Development Notes

Project source files, KiCad schematics, firmware, calculations, tests, and experimental measurements will be uploaded as development milestones are completed.

The repository distinguishes between software verification and physical hardware validation. Experimental results will only be reported after measurements are performed.

Future development will focus on the analog receiver, embedded signal processing, communication synchronization, and custom PCB implementation.
