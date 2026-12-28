# Milestone 10 — Getting two ESP32s communicating independently

**Tested:** December 27, 2026  
**Result:** Successfully received text and binary messages at 100 bps using a separate ESP32 as the receiver.

## Why I made this change

Up to this point, I had been using a single ESP32 to control the AD9833 and read the analog receiver. That was useful for getting the FSK modem working, but the same microcontroller knew when transmission started. I wanted to see whether a second ESP32 could pick up a message without being told when to listen or where the bits began.

The idea was to keep the transmitter exactly as it was and move reception onto a second board. The two ESP32s would share the analog signal path and ground, but not a software clock or digital synchronization signal.

## What I changed in the hardware

The wiring ended up being straightforward. I left the OLED, buttons, AD9833 and MCP6022 circuit connected as before. I moved the conditioned analog output wire from GPIO34 on the original ESP32 to GPIO34 on the second ESP32, then connected the second board to the breadboard ground. Each ESP32 is powered through its own USB cable; I did not connect their 3.3 V outputs together.

The first ESP32 still handles text entry and transmission. The second one has no OLED: it samples the analog signal and prints what it receives to the Serial Monitor at 115200 baud. This is still a **wired analog link**, not wireless communication.

For reference, the main connections are:

| Connection | Pins |
|---|---|
| ESP32 #1 → AD9833 | GPIO18 → SCLK, GPIO23 → SDATA, GPIO5 → FSYNC |
| ESP32 #1 → OLED | GPIO21 → SDA, GPIO22 → SCL |
| ESP32 #1 → OLED buttons | GPIO32, 33, 25, 26 → K1, K2, K3, K4 |
| MCP6022 conditioned output → ESP32 #2 | GPIO34 (ADC) |
| ESP32 #2 ground | Existing common breadboard ground |

The receiver ADC input must stay within the ESP32's 0–3.3 V range.

## Firmware

- **ESP32 #1 (transmitter):** [`FSK_UI_Text_Messages.ino`](../firmware/FSK_UI_Text_Messages.ino) — the OLED interface, message editor and AD9833 control. I kept the working firmware for this test.
- **ESP32 #2 (receiver):** [`FSK_RX_Text_CRC_Test.ino`](../firmware/FSK_RX_Text_CRC_Test.ino) — continuous ADC sampling, Goertzel frequency detection, packet synchronization, ASCII decoding and CRC-8 checking.

The packet starts with the known header `10101010 11010011`, followed by a type byte, a length byte, one to eight data bytes and a CRC-8 byte. The receiver searches for the header on its own, then reads the remaining bits and checks the checksum. For these tests, I set the transmitter and receiver to **100 bps**, with the receiver sampling at about **20,000 samples per second**.

## Testing it step by step

I didn't jump straight into decoding text. I checked each part of the link separately:

1. **Analog input:** The new ESP32 measured a stable signal, with minimum ADC readings around 1,105–1,136, maximum readings around 2,480–2,490, and an average close to 1,797. Those readings were similar to what I had seen on the original board, without hitting the ADC's endpoints.
2. **Frequency detection:** With the transmitter idle, the receiver identified all 100 tested windows as 2 kHz. Sending a message produced both 2 kHz and 4 kHz detections, which showed that the new ESP32 could see the FSK switching.
3. **Frame synchronization:** My first test accidentally reported the same header multiple times because of a search-index bug. After fixing it, two presses of Send produced two separate detections of the exact 16-bit header. The synchronization scores were **0.979** and **0.980**, and the reported sample indices were **383,215** and **677,625**.
4. **Text reception:** I sent `HELLO`, and the receiver printed `HELLO` with a matching CRC (`0x5B`). I then changed the text, and the receiver printed `FDKKM` with another matching CRC (`0x6C`). In that run, it reported **2 CRC passes, 0 CRC failures and 0 buffer overruns**.
5. **Binary reception:** I also checked the binary mode. The receiver recovered `10110010`, with a matching CRC (`0x52`).

These were individual bench tests, not a large reliability study. They show that the two-board system can recover complete packets with independent timing at **100 bps**, but they don't establish an overall bit-error rate or prove that every future message will work.

## Things I still want to improve

The transmitter still runs my earlier combined TX/RX firmware. Since its ADC wire is now connected to ESP32 #2, the OLED can show a failed local receive result even when the second ESP32 has decoded the packet successfully. I'll eventually make a TX-only version so the OLED just reports what was sent.

I also occasionally saw garbled characters in the receiver's USB Serial Monitor. The same symptom appeared with a simple counter-only test sketch, and the counter continued without restarting. I haven't confirmed the cause, so I'm keeping it separate from the FSK reception results.

The independent receiver has only been tested at 100 bps so far. My earlier 2,500-bps results were from the **single-ESP32 shared-clock setup** and shouldn't be treated as results for this new configuration. I still want to try higher rates, longer test runs, different payloads and reduced signal levels.

## Next steps

For now, I'm saving the working firmware and documentation before taking the breadboard apart. The next priority is to understand the code in detail, especially how the AD9833 is controlled, how the receiver detects the two frequencies, and how frame synchronization works without a shared clock. After that, I'll return to reliability testing and eventually a PCB design.
