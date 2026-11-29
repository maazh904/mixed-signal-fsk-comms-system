
# Mixed-Signal FSK Communication System

**Status:** In Development | November 2026 – Present

## Project Overview

This project aims to develop an ESP32-based mixed-signal communication system capable of transmitting and receiving binary information using Frequency Shift Keying (FSK).

An AD9833 Direct Digital Synthesis (DDS) module will generate analog carrier signals, while a custom MCP6022-based receiver will condition incoming waveforms for sampling by the ESP32's ADC.

Digital signal processing algorithms, including Goertzel-based frequency detection, will be implemented to recover transmitted data.

## System Architecture

The planned system consists of:

1. **FSK Transmitter:** ESP32-controlled AD9833 DDS module generating frequency-modulated signals.
2. **Analog Receiver:** Op-amp-based signal conditioning, amplification, biasing, and filtering.
3. **Embedded DSP:** ESP32 ADC sampling and frequency-domain signal detection.
4. **User Interface:** OLED display, rotary encoder, and push buttons.
5. **Hardware Validation:** Digilent Analog Discovery 3 for waveform measurements and debugging.

## Hardware Components

| Component | Function |
|---|---|
| ESP32 LOLIN32 Lite | Embedded control and digital signal processing |
| AD9833 | Programmable analog waveform generation |
| MCP6022 | Analog signal conditioning and amplification |
| MCP4131 | Programmable signal attenuation |
| OLED Display | System interface and status display |
| Rotary Encoder | Parameter adjustment |
| Analog Discovery 3 | Oscilloscope measurements and debugging |

## Development Roadmap

- [ ] Milestone 1: Verify AD9833 waveform generation
- [ ] Milestone 2: Implement binary FSK transmission
- [ ] Milestone 3: Design and test the analog receiver
- [ ] Milestone 4: Implement ESP32 ADC sampling
- [ ] Milestone 5: Develop Goertzel-based demodulation
- [ ] Milestone 6: Implement message transmission and synchronization
- [ ] Milestone 7: Integrate programmable attenuation and user interface
- [ ] Milestone 8: Design, fabricate, and validate a custom PCB

## Development Progress

### Milestone 0 — Initial Transmitter Schematic

**Status:** Initial transmitter schematic completed; full system design in progress.

Designed an initial ESP32-controlled FSK transmitter schematic in KiCad.

**Completed:**
- Created custom schematic symbols for the 30-pin ESP32 DevKit and seven-pin AD9833 DDS module.
- Defined SPI connections for SDATA, SCLK, and FSYNC.
- Added 3.3 V power distribution, common ground connections, and a 100 nF decoupling capacitor.
- Added an analog output connector for waveform measurement.
- Ran KiCad Electrical Rules Checker (ERC), reporting zero violations with four test categories disabled.

**Next Steps:**
- Assemble the ESP32 and AD9833 transmitter on a breadboard.
- Program the AD9833 to generate 1 kHz and 2 kHz sine waves.
- Validate output frequency and waveform quality using the Digilent Analog Discovery 3.
- Develop the analog receiver and complete the system-level schematic.

**Note:** The initial schematic has not yet been physically validated. PCB footprints and physical header numbering require verification before fabrication.
## Planned Validation

The completed prototype will be evaluated through:

- Carrier-frequency measurements
- Analog receiver gain and filtering tests
- Successful binary-data recovery
- Bit-error-rate (BER) measurements
- Hardware performance under different signal conditions

## Development Notes

Project documentation, schematics, firmware, calculations, and experimental results will be uploaded as milestones are completed.

Each milestone will include relevant design files, implementation details, testing procedures, experimental results, and engineering observations.
