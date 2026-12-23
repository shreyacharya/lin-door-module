# 01 — The physical layer

## One wire, two levels

LIN uses a single wire referenced to ground, at battery voltage:

| Level | Bus voltage | Who drives it | UART bit |
|---|---|---|---|
| **Recessive** | ≈ VSUP (12 V) | nobody: the pull-up resistors | 1 |
| **Dominant** | ≈ 0 V | any transceiver pulls the line low | 0 |

Because a node can only *pull low*, a dominant bit always wins. Every transceiver has a
weak (~45 kΩ) pull-up; the **commander adds a strong 1 kΩ pull-up** with a diode, so the
line rises fast enough at 19.2 kbit/s. The diode stops the bus from back-feeding the
supply if the commander loses its 12 V. Our board has none, so the commander's harness
gets one (README, bench wiring).

## The transceiver: TLIN1029-Q1 (U16)

```
 MCU USART2 TX (PD5) ──> TXD ┐               ┌── LIN (J10) ── bus
 MCU USART2 RX (PD6) <── RXD ┘  TLIN1029-Q1  └── VSUP (+12 V from J10)
                         EN ── +3.3 V (R95, 10 kΩ pull-up): always in normal mode
```

- It turns 3.3 V UART levels into the 12 V bus and back.
- **It needs VSUP.** Without 12 V on J10 the bus is dead and RXD stays recessive.
- **RXD shows the bus, not TXD.** Everything this node sends comes straight back as
  received bytes: the **echo**. LIN uses this on purpose: a node compares what it sent
  with what it reads back, and a difference is a **bit error** (someone else drove the
  bus, or there is a short).
- **Dominant timeout:** if TXD stays low for more than ~20 ms the transceiver lets go of
  the bus, so a crashed MCU cannot block it. The break (≈ 0.7 ms) and the wake-up pulse
  (1 ms) are far shorter.
- EN is hard-wired high on this board, so firmware cannot put the transceiver to sleep.

## The break

A UART byte is 10 bits: start (0), 8 data bits, stop (1), so a normal byte has at most
9 dominant bits in a row. The **break** is at least **13** dominant bits, which no byte
can contain, so every node knows "a new frame starts now" whatever it was doing.

On the STM32 the USART's LIN mode does both sides:
- sending: `SBKRQ` sends a 13-bit break before the next byte;
- receiving: the break detector (`LBDL` = 11 bits) raises `LBDF`. The same break also
  arrives as a byte `0x00` with a framing error (no stop bit); `bsp_lin` drops that byte.

## The experiment (Stage 1, one board)

Build with `-DLIN_ECHO_DEMO=ON`, 12 V on J10, no second board. Every 100 ms the board
sends header `55 50` and response `4A 55 93 E5 96`, and logs every event:

```
ev break t=…
ev byte 0x55 fe=0 t=…
ev byte 0x50 fe=0 t=…
ev byte 0x4a fe=0 t=…   … 0x55 0x93 0xe5 0x96
```

Then switch off the 12 V: the bytes disappear. That is the transceiver telling you it
needs VSUP.

Expected on the logic analyzer (PD5 = TX, PD6 = RX): break ≥ 677 µs (13 × 52.08 µs),
bit time 52.1 µs, RX a copy of TX delayed by the transceiver loop (a few µs).

_Bench results and the capture (`docs/captures/01-echo.sr`) are added after the run._
