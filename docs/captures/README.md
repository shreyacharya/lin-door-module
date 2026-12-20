# Logic analyzer captures

Open the `.sr` files with [PulseView](https://sigrok.org/wiki/PulseView). Decoder settings
for every capture: **UART** on the LIN channel, 19 200 baud, 8N1, idle high, then the
**LIN** decoder stacked on it, LIN version 2 (enhanced checksum; 0x3C / 0x3D use the
classic checksum automatically).

| File | Stage | What it shows |
|---|---|---|
| `01-echo.sr` | 1 | one board alone: break + SYNC + PID read back by its own receiver (echo) |
| `02-cycle.sr` | 2–3 | one full 20 ms schedule cycle: 0x10 from the responder, 0x11 from the commander |
| `04-button.sr` | 4 | responder SW3 edge to the next LIGHT_CMD with the light on |
| `05-checksum.sr` | 5 | a SWITCH_STATUS with a corrupted checksum and the next one flagging response_error |
| `05-no-response.sr` | 5 | responder unplugged: headers for 0x10 without a response |
| `06-sleep-wake.sr` | 6 | go-to-sleep frame, silent bus, the 1 ms wake-up pulse, schedule resuming |
| `07-serial.sr` | 7 | multi-frame serial number read: FF + 3 CF on SLAVE_RESP |
| `08-jitter.sr` | 8 | 100 schedule cycles for the slot jitter figure in [../timing.md](../timing.md) |

_No captures yet: they are added after the bench runs._
