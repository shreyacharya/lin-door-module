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

| Stage | Topic | Notes |
|---|---|---|
| 0–1 | skeleton, bring-up, physical layer | [00](docs/concepts/00-what-is-lin.md) |
| 2–3 | frames, checksums, schedule table | |
| 4 | signals and the door demo | |
| 5 | errors and fault injection | |
| 6 | sleep and wake-up | |
| 7 | diagnostics (0x3C / 0x3D) | |
| 8 | timing evidence | |

Board code was copied from [limp-home-ecu](https://github.com/shreyacharya/limp-home-ecu);
see [docs/ORIGIN.md](docs/ORIGIN.md).
