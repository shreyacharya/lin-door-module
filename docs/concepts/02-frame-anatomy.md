# 02 — Anatomy of a frame

One frame of this project, SWITCH_STATUS (ID 0x10), as it appears on the wire at
19 200 bit/s (one bit = 52.08 µs):

```
 commander sends the header                      responder sends the response
 ┌───────────────┬──────┬───────┬─────────┐┌──────┬──────┬──────┬──────┬──────────┐
 │ BREAK ≥13 bits│ del. │ SYNC  │ PID     ││ D0   │ D1   │ D2   │ D3   │ checksum │
 │ dominant      │ ≥1   │ 0x55  │ 0x50    ││      │      │      │      │          │
 └───────────────┴──────┴───────┴─────────┘└──────┴──────┴──────┴──────┴──────────┘
   ≈ 0.7 ms        52µs   10 bits  10 bits    10 bits each (start + 8 data + stop)
```

## The protected identifier

The 6-bit ID (0..63) is sent with two parity bits:

```
 P0 = ID0 ⊕ ID1 ⊕ ID2 ⊕ ID4          (bit 6)
 P1 = ¬(ID1 ⊕ ID3 ⊕ ID4 ⊕ ID5)       (bit 7)
```

| ID | PID | Frame |
|---|---|---|
| 0x10 | 0x50 | SWITCH_STATUS |
| 0x11 | 0x11 | LIGHT_CMD |
| 0x3C | 0x3C | MASTER_REQ |
| 0x3D | 0x7D | SLAVE_RESP |

A node that sees a PID with wrong parity ignores the frame: answering a corrupted
header could put two publishers on the bus at once. (`lin_pid.c`, `test_lin_pid.c`)

## The checksum

An 8-bit sum where a carry out of bit 7 is added back in (subtract 0xFF when the sum
exceeds 0xFF), then inverted:

- **classic**: data bytes only (LIN 1.x, and the diagnostic frames 0x3C/0x3D in LIN 2.x);
- **enhanced**: PID + data bytes (every other frame in LIN 2.x), so a response cannot be
  mistaken for the answer to another ID.

Example: data `4A 55 93 E5` → classic `0xE6`, enhanced with PID 0x50 → `0x96`.

## Who sends what

Every node knows the frame table (here `app/src/lin_cluster.c`). For each ID it either
**publishes** (sends the response), **subscribes** (reads it) or ignores it. The
commander's own header comes back to it through the transceiver echo, so the same frame
engine (`lin_node.c`) runs on both boards: when the table says "publish" it answers,
whoever sent the header.

_A logic-analyzer capture of a real frame (`docs/captures/02-cycle.sr`) is added after the bench run._
