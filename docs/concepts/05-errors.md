# 05 — Errors and fault injection

CAN repeats a broken frame automatically. **LIN does not**: a node only detects an error,
counts it and reports it. The next slot of the schedule simply asks again. That is good
enough because the schedule repeats every 20 ms anyway.

## Who detects what

| Error | Detected by | How | What happens here |
|---|---|---|---|
| **No response** | subscriber (here: commander for 0x10) | nothing after the PID within the frame max | counted; 3 in a row → responder *lost* |
| **Incomplete** | subscriber | some bytes, but not all, within the frame max | counted |
| **Checksum** | subscriber | checksum byte does not match | frame dropped, counted |
| **Bit error** | publisher | echo of its own byte differs | stops sending the frame, counted |
| **Framing** | anyone | stop bit is dominant | frame dropped, counted |
| **Sync / parity** | anyone | header broken | frame ignored, nobody answers |

The **response_error** bit (SWITCH_STATUS byte 2, bit 0) is how a responder tells the
commander "I had a problem": LIN 2.x requires every responder to publish one such
status bit. It is set on an error and cleared after it has been sent once.

## Fault injection

Holding the responder's SW3 for 2 seconds steps through three modes (logged as
`switch: fault=…`):

1. **bad-checksum**: SWITCH_STATUS goes out with its checksum inverted. The commander logs
   `err 0x10 checksum x50` every second (one frame every 20 ms), and the responder keeps
   working normally (its own echo check passes: it sent exactly what it meant to).
2. **no-response**: the responder stays silent for 0x10. The commander logs
   `err 0x10 no-response x50`, marks the responder lost and blinks its green LED.
3. **none**: back to normal.

Shorting the LIN wire to ground for a moment produces bit errors at whichever node is
publishing, framing errors on the receivers, and recovery within one cycle after release.

Every 10 s the monitor prints a summary:

```
lin: rx=1000 tx=500 nores=0 inc=0 cks=50 bit=0 fe=0 sync=0 par=0
```

_Bench logs and captures (`docs/captures/05-*.sr`) are added after the run._
