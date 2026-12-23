# 06 — Sleep and wake-up

A parked car must draw almost nothing from its battery for weeks, yet a door handle or a
window switch must still wake the car. LIN builds this in.

## Going to sleep

- **Go-to-sleep command:** the commander sends MASTER_REQ (0x3C) with data
  `00 FF FF FF FF FF FF FF` and stops its schedule. Every responder that receives it goes
  to sleep.
- **Bus idle:** a responder that sees no bus activity for **4 s** goes to sleep on its own
  (the commander may have lost power without saying goodbye).

Here, "sleep" means: LEDs off, no schedule, the UART still listening. In a real ECU the
transceiver would also be switched to sleep mode, cutting the node's current to a few µA.
**This board cannot do that:** the TLIN1029's EN pin is pulled high (R95), so the
transceiver always stays awake. The protocol behaviour is the same, which is what this
stage is about.

## Waking up

Any node can wake the cluster with a **wake-up pulse**: the bus held dominant for
250 µs–5 ms (here 1 ms: `bsp_lin_send_wakeup` drives the TX pin low as a GPIO).

```
 responder: SW3 ──> pulse ──150 ms──> pulse ──150 ms──> pulse ──1.5 s pause──> pulse …
 commander:         sees it ──100 ms──> first header ──> schedule runs again
```

- The **commander** restarts its schedule 100 ms after a wake-up, whether it sent the
  pulse itself (its SW3) or saw one from a responder.
- A **responder** that sent a pulse and sees no header within 150 ms pulses again, at most
  3 times, then waits 1.5 s and starts over: a cluster whose commander is missing cannot
  keep the bus busy forever.
- Every node reads its own pulse back through the echo. `lin_power` ignores activity in
  the first 10 ms after its own pulse, so it does not mistake its echo for the answer.

## On the boards

| Action | Expected |
|---|---|
| commander SW3 (awake) | both log `power: sleep`, bus silent, LEDs off |
| responder SW3 (asleep) | 1 ms pulse; commander resumes within 100–150 ms; both log `power: awake` |
| commander SW3 (asleep) | commander pulses and resumes after 100 ms |
| commander unplugged, responder SW3 | 3 pulses 150 ms apart, 1.5 s pause, 3 more |
| commander powered off while awake | responder logs `power: sleep` after 4 s |

The timing logic is host-tested in `tests/test_lin_power.c`.

_Bench logs and captures are added after the run._
