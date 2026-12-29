# Mixed-Signal FSK Communication System

**Status:** Working two-ESP32 wired modem with receiver acknowledgment (Milestone 11, December 2026).

A mixed-signal communication system that encodes text or binary data as **2 kHz (`0`) / 4 kHz (`1`) FSK sine waves**. One ESP32 controls an **AD9833 DDS** over SPI; an **MCP6022** analog front end conditions the signal for a second ESP32, which samples at a nominal **20 kS/s**, detects the frequencies with **Goertzel**, synchronizes packets, and validates **CRC-8**. A separate **one-wire UART return path** lets the receiver confirm successful reception on the transmitter's OLED.

The main message travels over a **wired analog FSK connection**, not radio. UART carries acknowledgment only; it does not carry the transmitted message.

## Demonstrations

- [Two independent ESP32s exchanging FSK messages — Milestone 10 video](https://drive.google.com/file/d/12_x4cocOeon3KuOtr3296hyONS4Nrmg8/view?usp=sharing)
- [Earlier OLED-controlled single-ESP32 prototype — Milestone 8 video](https://drive.google.com/file/d/14RHniHIrdz0zpAQRYTf1GC5UqrreQ_kE/view?usp=drive_link)

*These videos predate the Milestone 11 UART acknowledgment upgrade.*

## System architecture

```text
ESP32 #1: OLED + buttons + message encoding
                    | SPI
                    v
             AD9833 (2 / 4 kHz)
                    | wired analog FSK
                    v
       MCP6022 amplifier / bias / filtering
                    | conditioned analog waveform
                    v
      ESP32 #2 GPIO34 ADC (~20 kS/s)
                    |
          Goertzel + frame sync
                    |
             ASCII / binary + CRC-8
                    |
          CRC PASS -> UART ACK
                    | GPIO17 -> GPIO16
                    v
         ESP32 #1 OLED: RX CONFIRMED
```

Packets contain a **16-bit preamble/sync header** (`1010101011010011`), **8-bit type**, **8-bit length**, **1–8 payload bytes**, and **CRC-8** over type, length, and payload (polynomial `0x07`, initial value `0x00`). The independent receiver currently targets **100 bps**.

## Verified results

| Milestone | Observed result |
|---|---|
| **11 — UART acknowledgment** | Receiver reports CRC-valid FSK packets to ESP32 #1 over UART; OLED confirms reception. Tested with text and binary messages, plus the disconnected-ACK-wire timeout case. |
| **10 — Independent FSK receiver** | Received `HELLO` (CRC `0x5B`), `FDKKM` (`0x6C`), and binary `10110010` (`0x52`) at **100 bps**, with separate ESP32 clocks. |
| **7 — Earlier shared-controller test** | **100/100 frames**, **800/800 payload bits** recovered at **2,500 bps**, with **200/200 constant-carrier negative controls** rejected. This was **not** a two-ESP32 test. |

These are functional and controlled-test results, **not a statistically meaningful BER measurement** for the two-board link.

## Wiring

| Signal | ESP32 #1 (OLED/TX) | ESP32 #2 (FSK RX) |
|---|---|---|
| AD9833 FSYNC / SCLK / MOSI | GPIO5 / GPIO18 / GPIO23 | — |
| OLED SDA / SCL | GPIO21 / GPIO22 | — |
| Buttons K1 / K2 / K3 / K4 | GPIO32 / 33 / 25 / 26 | — |
| Conditioned analog FSK | AD9833 output through MCP6022 stage | **GPIO34 (ADC)** |
| UART acknowledgment | **GPIO16 (RX2)** | **GPIO17 (TX2)** |
| Ground | **Common GND** | **Common GND** |

Both ESP32s are powered separately over USB. **Do not tie their 3.3 V or 5 V rails together.** Check GPIO16/17 availability on your specific ESP32 board.

## Current firmware

- **ESP32 #1 — OLED + FSK transmitter + UART ACK:** [`firmware/FSK_TX_UART_ACK.ino`](firmware/FSK_TX_UART_ACK.ino)
- **ESP32 #2 — independent Goertzel receiver + UART ACK:** [`firmware/FSK_RX_UART_ACK.ino`](firmware/FSK_RX_UART_ACK.ino)

Upload the sketches to their respective ESP32s, keep the existing analog circuit connected, then set the OLED to **100 bps** (the transmitter defaults to 2,500 bps). Serial diagnostics use **115200 baud**. The receiver sends an ACK only for a CRC-valid packet; the transmitter matches its type, length, and CRC and shows `RX CONFIRMED!`, or `NO ACK RECEIVED` after a timeout.

The previous firmware remains available as [`FSK_UI_Text_Messages.ino`](firmware/FSK_UI_Text_Messages.ino) and [`FSK_RX_Text_CRC_Test.ino`](firmware/FSK_RX_Text_CRC_Test.ino).

## Progress and next steps

- [x] **M0–4:** KiCad design, DDS transmitter, MCP6022 analog front end, ESP32 ADC capture
- [x] **M5–7:** Goertzel detection, frame synchronization, controlled bit-rate testing
- [x] **M8–9:** OLED controls, editable ASCII/binary messages, CRC-8
- [x] **M10:** Independent second ESP32 receiver at 100 bps
- [x] **M11:** UART ACK to transmitter OLED; success and timeout cases validated
- [ ] **M12:** Automated **BER/PER** testing with known patterns and packet IDs
- [ ] Additional work: higher independent-link bit rates, improved ADC timing, noise/attenuation tests, PCB

## Detailed notes

- [Full development history through Milestone 10](PROJECT_HISTORY.md) — measurements, validation trials, and waveform figures
- [Milestone 11 UART ACK wiring, test notes, and limitations](docs/milestone11_uart_ack.md)
- [Independent receiver test notes](docs/milestone10_independent_esp32_link.md)
- [Hardware restoration notes](docs/hardware_storage_and_restore.md)

The breadboard prototype is functional, but it has not undergone exhaustive analog input protection, clock-drift, noise-tolerance, or long-run reliability qualification.
