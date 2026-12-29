# Milestone 11 — UART Receiver Acknowledgment

**Status:** Built and manually verified on December 28, 2026.

## Goal

Make ESP32 #1 display whether **ESP32 #2** successfully decoded a wired analog FSK message. The original FSK transmitter, MCP6022 front end, Goertzel detector, packet format, and CRC-8 remain in use. An additional **one-way UART wire** carries only the acknowledgment, not the text/binary payload.

## Wiring

| From ESP32 #2 (receiver) | To ESP32 #1 (OLED transmitter) |
|---|---|
| **GPIO17 / TX2** | **GPIO16 / RX2** |
| Common ground | Common ground (existing connection) |

The analog signal still enters **ESP32 #2 GPIO34**. Both ESP32s use separate USB power. Do not connect their 3.3 V or 5 V supplies together. Make wiring changes with power disconnected, and verify GPIO16/17 are usable on the chosen modules.

## How it works

1. ESP32 #1 constructs the same text (`T`) or binary (`B`) packet and transmits 2/4 kHz analog FSK via the AD9833.
2. ESP32 #2 searches the header, decodes the payload, and checks CRC-8.
3. **Only after CRC PASS**, ESP32 #2 sends an ASCII UART reply containing the type, byte count, and CRC, e.g. `ACK,T,5,5B` followed by a newline for `HELLO`.
4. ESP32 #1 compares the reply to the last transmitted packet. A match changes the OLED to `RX CONFIRMED!` / `Remote CRC: PASS`; if no matching reply arrives within **1.8 seconds**, the OLED shows `NO ACK RECEIVED`.

Both UART ports use **115200 baud, 8N1**, with a separate USB Serial Monitor on each board. The independent FSK receiver operates at **100 bps**, so the OLED needs to be set to that rate after startup.

## Manual validation

The assembled two-board setup was reported working with text messages and binary messages. The acknowledgment-loss case was also checked by disconnecting the UART return wire with the power off: the transmitter displayed `NO ACK RECEIVED` rather than confirming an unverified packet. These are **functional checks**, not repeated quantitative BER/PER measurements.

## Limitations and next work

- An ACK confirms that the receiver decoded a packet whose CRC matched; CRC-8 is error detection, not an absolute proof of error-free contents.
- Missing ACK does not prove FSK decoding failed: the return wire, UART, or reply could be lost.
- ACK uses type, length, and CRC, **not a unique sequence number**. Repeated identical packets could theoretically be confused with delayed replies. Packet IDs are a sensible addition for BER/PER automation.
- The transmitter still uses the original `captureFrame()` timing loop and performs a legacy local ADC capture, but **does not use that capture for reception confirmation**. This can be removed in a future cleanup after independent validation.
- The two-way exchange is **analog FSK forward + digital UART return**; it is not a bidirectional analog FSK modem.

**Next milestone:** automated known-pattern transmissions, receiver raw-data/packet-ID reports, missing-packet accounting, and Python BER/PER analysis. No BER measurement is claimed yet.
