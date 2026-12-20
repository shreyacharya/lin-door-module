# 04 — Signals: the door demo

A **frame** is the unit on the wire; a **signal** is one value inside it (a bit, a few
bits or a byte). Real LIN clusters are described signal by signal in an LDF file; this
project keeps its small cluster in `app/src/lin_cluster.c` and the two application
modules.

## The two frames of the demo

**SWITCH_STATUS (0x10)**, published by the responder (window switch), 4 bytes:

| Byte | Bits | Signal |
|---|---|---|
| 0 | 0 | `pressed`: SW3 held right now |
| 1 | all | `press_counter`: +1 on every new press (wraps) |
| 2 | 0 | `response_error`: this node saw a LIN error since its last report |
| 2 | 1 | `fault_active`: fault injection is on (stage 5) |
| 3 | all | `rolling_counter`: +1 on every response |

**LIGHT_CMD (0x11)**, published by the commander (door controller), 2 bytes:

| Byte | Bits | Signal |
|---|---|---|
| 0 | all | `mode`: 0 off, 1 on, 2 blink 2 Hz, 3 follow switch |
| 1 | 0 / 1 | purple / green LED |

## Why a press counter?

The commander only samples the switch every 20 ms. A short press between two
samples would be lost if the responder sent only `pressed`. The **counter** turns an
event into a state: whenever the commander sees a different counter, it knows at least
one press happened, even if it never saw `pressed = 1`. The door controller toggles the
responder's green LED on every counter change.

The **rolling counter** plays the same trick for freshness: a value that never changes
would be a responder stuck repeating an old buffer.

## Publisher and subscriber

Each node knows from its frame table whether it publishes or subscribes:

```
        commander (door_ctrl)                responder (switch_node)
 0x10   subscribe  <──────────────────────   publish  (sw_fill_status)
 0x11   publish (door_fill_light_cmd) ────>  subscribe (sw_on_light_cmd)
```

Both applications run inside the Lin task, stepped every 10 ms, so their state is never
shared between tasks. Their logic is plain C and tested on the PC
(`tests/test_switch_node.c`, `tests/test_door_ctrl.c`).

## Losing the responder

Three SWITCH_STATUS slots in a row without a response mark the responder **lost**: the
commander's green LED blinks at 2 Hz and its log says `lost=1`. LIGHT_CMD keeps being
sent, so the light reacts as soon as the responder is back.
