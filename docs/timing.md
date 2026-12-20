# Timing evidence

Measured with a USB logic analyzer on the LIN wire (through a divider, or on the
transceiver's RXD pin) and PulseView's LIN decoder. Bit time at 19 200 bit/s = 52.08 µs.
Frame nominal = (34 + 10 · (N + 1)) bits; frame max = 1.4 × nominal (ISO 17987).

| Item | Spec / design | Measured | Verdict |
|---|---|---|---|
| Bit time | 52.08 µs (19 200 bit/s, commander clock ±0.5 %) | _pending bench run_ | |
| Break (dominant) | ≥ 13 bits = 677 µs; this firmware sends 13 bits | _pending_ | |
| Break delimiter | ≥ 1 bit = 52 µs | _pending_ | |
| Header (break + delimiter + SYNC + PID) | nominal 34 bits = 1771 µs, max 2479 µs | _pending_ | |
| Header-to-response gap | ≥ 0; inside the frame max | _pending_ | |
| Frame 0x10 SWITCH_STATUS, 4 bytes | nominal 4375 µs, max 6125 µs | _pending_ | |
| Frame 0x11 LIGHT_CMD, 2 bytes | nominal 3333 µs, max 4667 µs | _pending_ | |
| Slot period | 10.000 ms (schedule, 20 ms cycle) | _pending_ | |
| Slot jitter, 100 cycles | design target < 0.5 ms (1 ms tick) | _pending_ | |
| Wake-up pulse (responder SW3) | 250 µs – 5 ms dominant; this firmware sends 1 ms | _pending_ | |
| Commander resume after wake-up | first header 100 – 150 ms after the pulse | _pending_ | |
| Button press to LIGHT_CMD | ≤ 30 ms (stage 4 requirement) | _pending_ | |

How each item is read off the capture:

- **Bit time:** width of one bit in the SYNC byte (0x55 alternates every bit); divide the
  width of its 8 data bits by 8.
- **Break, delimiter:** first falling edge to rising edge, then rising edge to the SYNC start bit.
- **Frame length:** break falling edge to the end of the checksum stop bit.
- **Slot jitter:** spread of break-to-break intervals over 100 cycles (PulseView: export the
  decoder annotations, then max − min of the intervals).
- **Wake-up / resume:** pulse falling to rising edge; pulse rising edge to the next break.
