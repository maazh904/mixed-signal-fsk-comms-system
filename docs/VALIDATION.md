# Milestone 2 validation checklist

## Completed (offline)

- [x] Reviewed AD9833 register bit locations, FSELECT and B28 operation against Analog Devices Rev. G datasheet.
- [x] Wrote firmware prototype using explicit two-byte, MSB-first SPI transmissions with FSYNC low across both bytes.
- [x] Wrote native C++ assertions for expected 2 kHz and 4 kHz tuning words.
- [x] Verified register encoding (`0x53E3,0x4001` and `0xA7C6,0x8002`), reset/sine/FSELECT commands in a compiled host-side test.

## Not yet completed

- [ ] Compile `.ino` with Arduino ESP32 board core for the specific purchased ESP32 board.
- [ ] Check the actual ESP32 pinout against KiCad and module markings.
- [ ] Confirm AD9833 module MCLK (assumed 25 MHz) and safe logic/power levels.
- [ ] Inspect FSYNC, SCLK and SDATA with Analog Discovery 3 (16 bits per transaction, SPI mode 2, MSB first).
- [ ] Confirm FREQ0 ≈2 kHz and FREQ1 ≈4 kHz at the analog VOUT using Analog Discovery 3.
- [ ] Measure symbol duration, gap, startup behaviour and switching transients.
- [ ] Add receiver framing/synchronization and BER testing later; not part of present milestone.

## Expected startup SPI words (hex)

```
2100  # B28 | RESET
53E3  # FREQ0 lower 14 bits
4001  # FREQ0 upper 14 bits
A7C6  # FREQ1 lower 14 bits
8002  # FREQ1 upper 14 bits
C000  # PHASE0 = 0
2000  # Enable sine output, select FREQ0
```

For repeating test data `10110010`, the expected frequency-select commands are:

```
2800 2000 2800 2800 2000 2000 2800 2000
```

## Limitations

- Assumes a 25 MHz MCLK and intended Arduino-ESP32 pin mapping.
- Host-side testing checks register-word calculations, **not** Arduino compilation or real electrical timing.
- `micros()`-based scheduling is a preliminary improvement over accumulating `delayMicroseconds()` overhead; it is not guaranteed jitter-free.
- Demo repeats a fixed bit string and uses a 1-second gap; no receiver synchronization, packet framing, checksum, or measured bit-error rate is provided.

## Measurement record (fill only after physical testing)

| Measurement | Expected | Observed | Pass? |
| --- | --- | --- | --- |
| FREQ0 analog frequency | ~2 kHz | Not measured | Pending |
| FREQ1 analog frequency | ~4 kHz | Not measured | Pending |
| Bit duration | ~10 ms | Not measured | Pending |
| FSYNC word length | 16 clock cycles | Not measured | Pending |
| SPI mode | Mode 2 | Not measured | Pending |
