
# AD9833 FSK Transmitter — Hardware Validation

**Project:** Mixed-Signal FSK Communication System  
**Test Date:** November 29, 2026  
**Status:** Initial Hardware Validation Successful  
**Test Equipment:** Digilent Analog Discovery 3, WaveForms 3.25.1

## 1. Objective

Validate the initial ESP32-controlled AD9833 transmitter by measuring its analog output and confirming binary Frequency Shift Keying (FSK) operation.

The primary objectives were to:

- Verify sine-wave generation at approximately 2 kHz and 4 kHz.
- Confirm frequency selection through ESP32-controlled SPI communication.
- Observe transitions between the two carrier frequencies.
- Compare measured waveform periods against theoretical values.
- Identify limitations and future characterization requirements.

## 2. Hardware Configuration

The transmitter consists of an ESP32 development board communicating with an AD9833 Direct Digital Synthesis (DDS) module through SPI.

### Pin Connections

| ESP32 Connection | AD9833 Connection | Function |
|---|---|---|
| 3V3 | VCC | Module power |
| GND | DGND | Digital ground |
| GND | AGND | Analog ground |
| GPIO 23 | SDATA | SPI data |
| GPIO 18 | SCLK | SPI clock |
| GPIO 5 | FSYNC | Serial frame synchronization |

The AD9833 analog output was connected to Channel 1 of the Analog Discovery 3 oscilloscope, with the negative measurement input connected to analog ground.

The ESP32 was powered through USB, while the AD9833 received its supply voltage from the ESP32's 3.3 V output.

## 3. Transmitter Configuration

The ESP32 firmware configures two AD9833 frequency registers, assigning separate carrier frequencies to binary symbols.

| Parameter | Configuration |
|---|---|
| Binary 0 | 2,000 Hz |
| Binary 1 | 4,000 Hz |
| Assumed AD9833 Master Clock | 25 MHz |
| Nominal Bit Rate | 100 bits/s |
| Nominal Bit Duration | 10 ms |
| Repeating Binary Sequence | `10110010` |
| Inter-message Delay | 1,000 ms |

The AD9833 uses a 28-bit phase accumulator. Its ideal output frequency is given by:

$$
f_{\text{out}} = \frac{M f_{\text{MCLK}}}{2^{28}}
$$

where:

- $f_{\text{out}}$ is the output frequency.
- $M$ is the frequency tuning word.
- $f_{\text{MCLK}}$ is the master-clock frequency.

The tuning word is calculated using:

$$
M = \operatorname{round}\left(\frac{f_{\text{out}}2^{28}}{f_{\text{MCLK}}}\right)
$$

For a 25 MHz master clock, the calculated tuning words are:

| Target Frequency | Tuning Word | Predicted Output |
|---|---:|---:|
| 2,000 Hz | 21,475 | 2,000.0152 Hz |
| 4,000 Hz | 42,950 | 4,000.0305 Hz |

These theoretical frequencies assume an exact 25 MHz master clock.

## 4. Test Procedure

1. Assembled the transmitter using a breadboard, ESP32 development board, and soldered AD9833 module.
2. Connected the ESP32 and AD9833 according to the defined SPI pin assignments.
3. Uploaded the transmitter firmware using Arduino IDE.
4. Confirmed successful firmware startup through the Serial Monitor.
5. Connected the AD9833 analog output to the Analog Discovery 3 oscilloscope.
6. Observed the two distinct sine-wave frequencies.
7. Estimated carrier periods using the WaveForms horizontal time scale.
8. Increased the oscilloscope capture window to observe frequency transitions during binary transmission.

An initial low-voltage, resistor-limited check was performed before powering the module, with no obvious VCC-to-ground short indicated. This was a preliminary screening test rather than a comprehensive electrical continuity inspection.

## 5. Experimental Results

### 5.1 Binary 0 — 2 kHz Carrier

The lower-frequency waveform exhibited an estimated period of approximately:

$$
T_0 \approx 0.50\,\text{ms}
$$

The corresponding frequency is:

$$
f_0 = \frac{1}{T_0}
$$

$$
f_0 = \frac{1}{0.00050}
$$

$$
\boxed{f_0 \approx 2000\,\text{Hz}}
$$

The observed result is consistent with the programmed 2 kHz frequency register.

![Approximately 2 kHz AD9833 sine wave](../results/fsk_2khz_waveform.png)

*Figure 1. AD9833 output waveform corresponding to binary 0. Frequency estimated manually from consecutive waveform peaks.*

### 5.2 Binary 1 — 4 kHz Carrier

The higher-frequency waveform exhibited an estimated period of:

$$
T_1 \approx 0.25\,\text{ms}
$$

Therefore:

$$
f_1 = \frac{1}{T_1}
$$

$$
f_1 = \frac{1}{0.00025}
$$

$$
\boxed{f_1 \approx 4000\,\text{Hz}}
$$

The measured waveform is consistent with the programmed 4 kHz carrier.

![Approximately 4 kHz AD9833 sine wave](../results/fsk_4khz_waveform.png)

*Figure 2. AD9833 output waveform corresponding to binary 1. Frequency estimated manually from consecutive waveform peaks.*

### 5.3 FSK Frequency Switching

The oscilloscope capture showed changes in oscillation density, consistent with the transmitter switching between the programmed carrier frequencies.

Regions with closely spaced cycles corresponded to the higher-frequency carrier, while regions with wider cycle spacing corresponded to the lower-frequency carrier.

![FSK frequency switching](../results/fsk_frequency_switching.png)

*Figure 3. Oscilloscope capture showing frequency transitions during binary FSK transmission.*

The observed switching provides strong evidence that the ESP32 can configure and control the AD9833 through SPI.

### 5.4 Summary of Measurements

| Measurement | Theoretical / Programmed | Experimental Observation |
|---|---|---|
| Binary 0 frequency | 2,000 Hz | Approximately 2,000 Hz |
| Binary 1 frequency | 4,000 Hz | Approximately 4,000 Hz |
| Binary 0 period | 0.500 ms | Approximately 0.50 ms |
| Binary 1 period | 0.250 ms | Approximately 0.25 ms |
| Frequency switching | Required | Observed |
| Symbol duration | Nominally 10 ms | Not precisely characterized |

The estimated frequencies were obtained from oscilloscope screenshots rather than automated frequency measurements. Their precision is insufficient for a meaningful quantitative frequency-error analysis.

## 6. Engineering Observations

### 6.1 Carrier Frequency Selection

The AD9833 successfully generated two visually distinguishable sine-wave frequencies consistent with the programmed DDS register values.

The observed waveforms support correct transmitter initialization, frequency-register programming, and active-frequency selection.

### 6.2 Unequal Time Spent at Each Frequency

During testing, the 4 kHz waveform appeared for significantly shorter periods than the 2 kHz waveform.

This behavior is consistent with the firmware's repeating transmission sequence and inter-message delay.

The programmed sequence is:

`10110010`

Each bit occupies approximately 10 ms, producing a nominal message duration of 80 ms.

After the message, the firmware waits 1,000 ms before repeating.

Because the final transmitted bit is `0`, the AD9833 remains configured for the 2 kHz carrier throughout the inter-message delay.

Therefore, the lower-frequency carrier dominates the observed output over repeated transmissions.

The idle-period carrier is not intended to represent additional transmitted data. Future receiver development will require explicit message framing and synchronization.

### 6.3 Oscilloscope Triggering

The waveform initially appeared to move horizontally across the oscilloscope display.

After adjusting the trigger settings, the waveform became more stable, allowing the two carrier frequencies to be observed.

The remaining variation was consistent with the intentional frequency changes during FSK transmission.

### 6.4 Initial Soldering and Integration

The AD9833 header pins were soldered manually before breadboard integration.

The module subsequently produced the expected analog waveforms, demonstrating successful functional integration for the tested configuration.

Individual solder joints were not independently characterized using a multimeter.

## 7. Validation Status and Limitations

### Successfully Demonstrated

- ESP32 firmware execution and AD9833 initialization.
- Analog sine-wave generation.
- Approximately 2 kHz and 4 kHz carrier frequencies.
- Software-controlled frequency switching.
- Initial physical FSK transmission.
- Oscilloscope-based observation of the analog output.

### Remaining Validation

- High-precision frequency measurements.
- Frequency-error calculations using measured data.
- Exact symbol-duration and switching-latency measurements.
- Signal amplitude, offset, and distortion characterization.
- Phase behavior during carrier transitions.
- Long-duration transmitter stability testing.
- Receiver integration and successful data recovery.
- Bit-error-rate measurements.

## 8. Conclusion

The initial ESP32–AD9833 FSK transmitter hardware demonstration was successful.

Oscilloscope measurements showed sine-wave outputs with periods consistent with the programmed 2 kHz and 4 kHz carrier frequencies. Frequency transitions were also observed during transmission of the predefined binary sequence.

These results support the successful integration of embedded SPI control, DDS waveform generation, and binary FSK modulation.

The transmitter is now ready for further characterization and eventual integration with the analog receiver.

**Milestone Result: Initial transmitter hardware validation completed successfully.**

Precise signal characterization and complete communication-system validation remain future development tasks.
