# 07 — Diagnostics over LIN

A workshop tester plugs into the car's OBD port, which reaches the CAN network. It cannot
reach a LIN switch directly: the LIN commander (here, the door controller) acts as the
gateway and forwards diagnostic requests onto LIN. This stage builds both ends of that
LIN hop: a **server** in the window switch and a **client** in the door controller.

## Two reserved frames

| Frame | ID | Publisher | Checksum | Use |
|---|---|---|---|---|
| MASTER_REQ | 0x3C | commander | classic | carries a request, 8 bytes |
| SLAVE_RESP | 0x3D | responder | classic | carries the answer, 8 bytes |

The commander only runs these frames while it has diagnostics to do, through a
separate schedule. Outside diagnostics the bus runs its normal schedule (stage 3).
The commander decides **when** a responder may answer: it schedules SLAVE_RESP headers,
and the addressed responder fills them. A responder with nothing to say stays silent, so
those headers end with "no response". That is expected here, not an error.

## Addressing: the NAD

Every frame's first byte is the **NAD** (node address for diagnostics): 0x02 for the
window switch, 0x7F for "all nodes". A responder ignores requests with another NAD, so
many responders can share the same two frame IDs.

## Transport layer: PCI, SF, FF, CF

Byte 2 is the **PCI** (protocol control information). It says how the message is split:

| Type | PCI | Carries |
|---|---|---|
| Single frame (SF) | `0L` | the whole message, L ≤ 6 bytes |
| First frame (FF) | `1H LL` | length (12 bits), first 5 bytes |
| Consecutive frame (CF) | `2N` | next 6 bytes, N = sequence number 1, 2 … 15, 0 … |

Unused bytes are filled with 0xFF. Example: reading the 16-byte serial number gives a
19-byte answer, sent as one FF and three CFs:

```
02 10 13 62 F1 8C 4C 44        FF: length 0x013 = 19, "62 F1 8C L D"
02 21 4D 2D 30 30 30 30        CF 1: "M-0000"
02 22 2D 30 30 30 30 2D        CF 2: "-0000-"
02 23 30 31 FF FF FF FF        CF 3: "01", padding
```

Compared with CAN's ISO-TP (limp-home-ecu, concept note on ISO-TP): the idea is the same,
but LIN needs **no flow control frame**. On CAN the receiver tells the sender how fast to
go; on LIN the commander already controls the pace by choosing when to send headers.

## Two kinds of service

- **Node configuration (LIN's own):** `0xB2` ReadByIdentifier with identifier 0 returns
  the product identity (supplier ID, function ID, variant). It is how a commander checks
  which part is fitted. A request for another supplier or function gets **no answer at
  all**, so the right one of several identical-looking nodes answers.
- **UDS (ISO 14229, the same as on CAN):** `0x22` ReadDataByIdentifier, here with
  - `F195` software version (`0.1.0`)
  - `F18C` serial number (`LDM-0000-0000-01`)
  - `0100` error counters: no response, checksum, bit, framing (u16 each)

An unsupported request gets a **negative response** `7F <service> <code>`: 0x11 service
not supported, 0x12 sub-function not supported, 0x13 wrong length, 0x31 request out of range.

## What the boards do

The door controller reads all four items 1 s after boot and then every 30 s, and logs
them:

```
diag: product supplier=0x7FFF function=0x0001 variant=1
diag: sw=0.1.0
diag: serial=LDM-0000-0000-01
diag: errors nores=0 cks=0 bit=0 fe=0
```

For each item it sends the request in MASTER_REQ slots, then runs SLAVE_RESP slots until
the answer is complete. If no complete answer arrives within 1000 ms, it logs
`diag: <item>: no answer within 1000 ms` and moves on. The door demo pauses for those few
hundred milliseconds and then carries on.
