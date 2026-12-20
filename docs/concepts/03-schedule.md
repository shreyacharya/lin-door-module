# 03 — The schedule table

LIN has no arbitration: nothing is sent unless the commander sends a header. The
commander walks a **schedule table**, a fixed list of headers with a time slot each:

| Slot | Frame | Slot length |
|---|---|---|
| 0 | SWITCH_STATUS (0x10) | 10 ms |
| 1 | LIGHT_CMD (0x11) | 10 ms |

The table repeats every 20 ms. That gives LIN its main property: **determinism**.
The age of every signal is bounded (here: the switch state the commander knows is at
most 20 ms old plus one frame), and the bus load is known at design time.

## How long must a slot be?

A frame with N data bytes is nominally `34 + 10 × (N + 1)` bit times long, and may take
up to 1.4 times that (slow responders, gaps between bytes):

| Data bytes | Nominal | Maximum at 19.2 kbit/s |
|---|---|---|
| 2 | 64 bits = 3.33 ms | 4.67 ms |
| 4 | 84 bits = 4.38 ms | 6.13 ms |
| 8 | 124 bits = 6.46 ms | 9.04 ms |

So a 10 ms slot fits even an 8-byte diagnostic frame. The frame engine uses the same
maximum as its timeout: a subscribed response not complete by then is reported as
**no response** or **incomplete** (`lin_timing.c`, `lin_node.c`).

## In the firmware

`lin_schedule.c` returns the ID whose header is due. If the commander's task is late
(for example after a long interrupt), it sends one header and restarts the timing from
"now" instead of firing a burst of overdue headers that would collide with responses.

The Lin task runs every millisecond and never writes to the log: a 40-character log
line takes about 3.5 ms on the 115 200 baud console, longer than the slack a responder
has to start its answer. A low-priority Monitor task prints a summary once per second.
