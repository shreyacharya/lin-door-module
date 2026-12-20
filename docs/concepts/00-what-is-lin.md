# 00 — What is LIN?

**LIN** (Local Interconnect Network) is a cheap, slow, single-wire bus for the simple
parts of a car: window switches, mirror motors, seat buttons, rain/light sensors,
ambient lighting, wiper motors, HVAC flaps. It was created around 1999 by a group of
carmakers with Motorola, published as LIN 2.x by the LIN Consortium and is now
standardised as **ISO 17987**. It is old but far from obsolete: a modern car has
10–30 LIN clusters, each hanging off one ECU that is itself on CAN.

## LIN next to CAN

| | LIN | CAN / CAN FD |
|---|---|---|
| Wires | 1 (plus ground and 12 V supply) | 2 (differential pair) |
| Speed | up to 20 kbit/s (19.2 k typical) | 125 k–1 M, FD data phase up to 8 M |
| Who talks when | one **commander** decides, by a fixed schedule | anyone, arbitration by ID |
| Nodes | 1 commander + up to 15 responders | dozens |
| Hardware | a UART + a ~0.30 € transceiver, no crystal needed on responders | CAN controller + transceiver |
| Payload | 1–8 bytes | 0–8 (FD: 64) bytes |
| Error handling | detect and report only | automatic retransmission, error confinement |

LIN is cheaper because it needs no CAN controller: every MCU has a UART. The price is
speed and the fact that nothing happens unless the commander asks.

## How a frame works

The commander sends a **header**, and exactly one node (the commander itself or a
responder) answers with the **response**:

```
 commander:  | BREAK (≥13 dominant bits) | SYNC 0x55 | PID |
 publisher:                                             | data 1..8 | checksum |
```

- **BREAK** — a long dominant pulse no normal byte can contain: "a frame starts now".
- **SYNC** — `0x55` (alternating bits) so a responder without a crystal can measure the bit time.
- **PID** — the 6-bit frame ID plus 2 parity bits. Every node knows from the ID whether it
  must answer (publish), listen (subscribe) or ignore it.
- **Checksum** — an inverted 8-bit sum with carry; "enhanced" also covers the PID.

The commander repeats a **schedule table** of headers (here every 10 ms), so every
signal on the bus has a known worst-case age. Frames 0x3C/0x3D carry diagnostics,
and a special 0x3C frame tells the whole cluster to go to sleep.

## In this project

Board 1 is the **door controller** (commander), board 2 a **window switch with an
ambient light** (responder). Both use the on-board TLIN1029 transceiver on USART2 and
are wired J10 to J10 with a 12 V bench supply. The later notes follow the build stages:
physical layer, frame anatomy, schedule, signals, errors, sleep/wake, diagnostics.
