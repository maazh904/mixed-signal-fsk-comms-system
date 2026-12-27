# Physical OLED interface and custom-message firmware

**Project:** Mixed-Signal FSK Communication System  
**Demonstrated:** December 27, 2026  
**Firmware:** [`FSK_UI_Custom_Message.ino`](../firmware/FSK_UI_Custom_Message.ino)

## Goal

Make the existing wired-loopback FSK modem controllable through physical buttons and an OLED instead of relying on Serial Monitor for every transmission.

## Hardware and pin map

The prototype uses the existing ESP32, AD9833 DDS generator, MCP6022 signal-conditioning circuit, RC filters and GPIO34 ADC. The new module is a 128×64 I²C OLED with four onboard push-buttons. It is connected off the breadboard with jumper wires, without rebuilding the validated analog front end.

| Signal | ESP32 connection |
|---|---|
| AD9833 FSYNC / SCLK / SDATA | GPIO5 / GPIO18 / GPIO23 |
| Conditioned analog signal | GPIO34 |
| OLED GND / VCC | GND / 3V3 |
| OLED SDA / SCL | GPIO21 / GPIO22 |
| Button K1 | GPIO32 (up or set `1`) |
| Button K2 | GPIO33 (down or set `0`) |
| Button K3 | GPIO25 (select / next / save) |
| Button K4 | GPIO26 (back / previous / cancel) |

GPIO buttons are configured with `INPUT_PULLUP` and a 30 ms software debounce. The OLED firmware assumes the SSD1306 controller, I²C address `0x3C`, and uses Adafruit SSD1306 / Adafruit GFX libraries.

## User workflow

1. Turn on the modem and navigate with K1/K2.
2. Select **Bit Rate** to choose a nominal symbol rate from 100, 250, 500, 1,000, 1,250, 2,000, or 2,500 bits/s.
3. Open **Edit Message**. For each of the eight payload positions, use K1 to set `1` or K2 to set `0`; K3 advances and saves on the last bit. K4 steps backward, or cancels on the first bit.
4. Choose **Send Message**. The firmware combines the selected payload with a fixed 16-bit preamble/sync header and performs one real transmission and receiver capture.
5. The OLED displays **TX**, **RX**, correct-bit count, and header-match score; detailed diagnostics remain available over Serial Monitor at 115200 baud.

## Data path

The transmitted frame is:

```text
Preamble:  10101010
Sync word: 11010011
Payload:   [eight user-selected bits]
```

`0` selects the 2 kHz AD9833 carrier; `1` selects 4 kHz. The conditioned analog signal reaches the ESP32 ADC through the MCP6022 front end and RC networks. The receiver captures 6,000 samples with a target interval of 50 µs (~20 kS/s), searches for the header using a normalized Goertzel power-difference score, then classifies the eight payload symbols from ADC data. The chosen TX payload is only used *after decoding* to count errors.

At 2,000 and 2,500 bits/s the code uses full-symbol Goertzel windows, a one-sample header search step, and a 0.60 synchronization threshold, based on the earlier bit-rate experiments. At lower rates it uses the previously tested half-symbol analysis windows.

OLED updates are performed before the capture or after DSP processing, not during the timed ADC sampling loop. Likewise, buttons are read in the main UI loop rather than during capture.

## What was tested

The actual breadboard demonstration confirmed that the OLED menu appeared, all four buttons worked, the physical editor saved a chosen eight-bit payload, and pressing **Send Message** transmitted and recovered the selected bits as shown on the OLED.

**Not yet measured for this UI build:** repeated arbitrary-payload BER, power-up/ADC fault tolerance, analog interference or attenuation tolerance, and independent TX/RX clock synchronization. The 100/100 frames and 800/800 bits at 2,500 bits/s were measured separately in the earlier controlled Milestone 7 test. This version is still a shared-ESP32, wired-loopback instrument.

## Next improvements

- Try more payload patterns, including `00000000`, `11111111`, and alternating bits, over repeated frames.
- Characterize sensitivity to attenuation and electrical interference.
- Consider a custom PCB and enclosure once the analog and digital wiring is finalized.
