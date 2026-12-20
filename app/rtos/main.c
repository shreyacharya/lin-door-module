/**
 * @file main.c
 * @brief Firmware entry: board init, boot log, tasks.
 */
#include "bsp.h"
#include "bsp_system.h"
#include "stm32h7xx_hal.h"
#include "tasks.h"

#define FIRMWARE_NAME    "lin-door-module"
#define FIRMWARE_VERSION "0.1.0"

#if LIN_ROLE_COMMANDER
#define ROLE_NAME "commander"
#else
#define ROLE_NAME "responder"
#endif

int main(void)
{
    bsp_init();
    static const char *const reason_names[] = { "POR", "IWDG", "SW", "other" };
    bsp_log("reset: %s", reason_names[bsp_reset_reason()]);
    bsp_log("boot: %s %s role=%s SYSCLK=%lu", FIRMWARE_NAME, FIRMWARE_VERSION, ROLE_NAME,
            (unsigned long)HAL_RCC_GetSysClockFreq());
    tasks_start();
    for (;;) {
    }
}
