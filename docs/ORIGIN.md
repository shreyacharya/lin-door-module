# Origin of the copied board code

The board, build and CI skeleton was copied from
[limp-home-ecu](https://github.com/shreyacharya/limp-home-ecu), branch
`feature/review-fixes`, commit `552db4e`. The copy is independent: fixes made later in
limp-home-ecu are ported here by hand and listed in the table at the bottom.

| File | Changed how |
|---|---|
| `CMakeLists.txt` | project name; portable include dirs `common`, `lin_stack`, `app` |
| `CMakePresets.json`, `cmake/*` | unchanged |
| `firmware/CMakeLists.txt` | `lin_portable` library; no FDCAN/flash sources; `LIN_ROLE` option, one image per role |
| `tests/CMakeLists.txt` | helper kept, LIN tests only |
| `.github/workflows/ci.yml` | builds both roles; no HIL job |
| `bsp/board.h` | LEDs named by colour; CAN section removed |
| `bsp/src/bsp_clock.c` | FDCAN kernel-clock selection removed (clock tree unchanged) |
| `bsp/src/bsp.c`, `bsp/include/bsp.h` | LED names; output-PWM stub removed |
| `bsp/src/bsp_system.c` | unchanged (reset reason, IWDG, DWT) |
| `bsp/config/stm32h7xx_hal_conf.h` | FDCAN module disabled |
| `bsp/config/FreeRTOSConfig.h`, linker script, `stm32h7xx_it.c`, `syscalls.c`, timebase | unchanged |
| `app/rtos/main.c` | boot line names the role |
| `app/rtos/tasks.c` | rewritten: LIN tasks only |
| `app/rtos/rtos_hooks.c`, `common/include/byte_order.h` | unchanged |

## Fixes ported from limp-home-ecu

| Date | limp-home-ecu commit | What |
|---|---|---|
| — | — | none yet |
