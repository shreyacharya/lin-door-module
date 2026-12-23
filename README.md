# lin-door-module

Learning the **LIN bus** (ISO 17987 / LIN 2.2A) stage by stage on two custom boards (STM32H753IIT6)
(STM32H753IIT6): board 1 is a **door controller** (LIN commander), board 2 a **window
switch with an ambient light** (LIN responder). The protocol code is plain C11 and is
unit-tested on the PC; a thin board layer drives USART2 in LIN mode; FreeRTOS runs it.

New to LIN? Start with [docs/concepts/00-what-is-lin.md](docs/concepts/00-what-is-lin.md).

## Hardware

| Item | Detail |
|---|---|
| Boards | 2 × custom board (STM32H753IIT6), each with its on-board STLINK-V3 (SWD + log on its COM port, UART8 115200 8N1) |
| LIN transceiver | U16 TLIN1029-Q1 on USART2 (PD5 TX, PD6 RX); EN tied high (always on) |
| Connector | J10: LIN, GND, +12 V (check the pin order with a meter before power-up) |
| Supply | 12 V bench supply, current limit about 100 mA, into J10 of both boards |
| Pull-up | 1 kΩ (+ optional series diode) from +12 V to LIN at the commander |
| Tools | USB logic analyzer with PulseView (LIN decoder) |

```
 12 V bench supply
   +12 V ──┬──────────────────────────────┬───
 Board 1 J10 (commander)       Board 2 J10 (responder)
   GND  ───┴──────────────────────────────┴───
   LIN  ──────────────────────────────────────
   1 kΩ (+ diode) from +12 V to LIN at board 1
```

## Build

```bash
git clone --recursive git@github.com:shreyacharya/lin-door-module.git
cmake --preset host && cmake --build --preset host && ctest --preset host     # unit tests
cmake --preset fw && cmake --build --preset fw                                # commander
cmake -S . -B build/fw-rsp --preset fw -DLIN_ROLE=RESPONDER && cmake --build build/fw-rsp   # responder
```

Flash `build/fw/firmware/lin-door-module-commander.elf` to board 1 and
`build/fw-rsp/firmware/lin-door-module-responder.elf` to board 2 (STM32CubeProgrammer or
`openocd -f board/stm32h7x3i_eval.cfg`), then open both COM ports at 115200.

## Stages

| Stage | Topic | Concept note | Code |
|---|---|---|---|
| 0 | what LIN is, where it is used | [00](docs/concepts/00-what-is-lin.md) | skeleton, PID parity |
| 1 | physical layer, transceiver, echo | [01](docs/concepts/01-physical-layer.md) | `bsp/src/bsp_lin.c` |
| 2 | frame anatomy, checksums | [02](docs/concepts/02-frame-anatomy.md) | `lin_stack/src/lin_node.c`, `lin_checksum.c` |
| 3 | schedule table | [03](docs/concepts/03-schedule.md) | `lin_stack/src/lin_schedule.c` |
| 4 | signals and the door demo | [04](docs/concepts/04-signals.md) | `app/src/door_ctrl.c`, `switch_node.c` |
| 5 | errors and fault injection | [05](docs/concepts/05-errors.md) | `lin_node.c`, `app/rtos/lin_task.c` |
| 6 | sleep and wake-up | [06](docs/concepts/06-sleep-wake.md) | `lin_stack/src/lin_power.c` |
| 7 | diagnostics (0x3C / 0x3D) | [07](docs/concepts/07-diagnostics.md) | `lin_stack/src/lin_tp.c`, `app/src/lin_diag.c`, `diag_client.c` |
| 8 | timing evidence | [timing](docs/timing.md), [captures](docs/captures/README.md) | |

## What you see on the boards

| Action | Commander (board 1) | Responder (board 2) |
|---|---|---|
| Power up | `boot: … role=commander`, purple heartbeat; `diag:` lines 1 s after boot and every 30 s | `boot: … role=responder` |
| Press responder SW3 | `door: switch pressed=1 count=<n> …` | purple LED on while held (within 30 ms); each new press toggles green |
| Hold responder SW3 2 s | `err 0x10 checksum x…` (then `no-response` on the next hold, then back to none) | `switch: fault=bad-checksum` → `no-response` → `none` |
| Commander SW3 | `power: sleep`, bus silent | `power: sleep`, LEDs off |
| Responder SW3 while asleep | `power: awake` 100–150 ms later | 1 ms wake-up pulse, `power: awake` |
| Unplug the LIN wire | `door: … lost=1` after 3 missed frames, green LED blinks at 2 Hz | `power: sleep` after 4 s idle |

## Known limitations

- **The transceiver cannot sleep:** TLIN1029 EN is pulled high through R95 (10 kΩ), so "sleep"
  stops the schedule and the LEDs but the node still draws its normal current.
- **One responder:** the cluster has a single responder (NAD 0x02); the code supports more,
  but they are not tested.
- **No LDF:** the frame table is hand-written in `app/src/lin_cluster.c` rather than generated
  from a LIN description file.
- **Fault injection is a learning aid:** it is enabled in every build and triggered by SW3.

Board code was copied from [limp-home-ecu](https://github.com/shreyacharya/limp-home-ecu);
see [docs/ORIGIN.md](docs/ORIGIN.md).
