# Firmware build for the STM32H753 (Cortex-M7, hard float).

set(EXT ${CMAKE_SOURCE_DIR}/external)
set(HAL_SRC ${EXT}/stm32h7xx_hal_driver/Src)
set(RTOS ${EXT}/FreeRTOS-Kernel)

# ---------- lin_portable: every HAL-free module, strict warnings ----------
file(GLOB LIN_PORTABLE_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_SOURCE_DIR}/lin_stack/src/*.c
    ${CMAKE_SOURCE_DIR}/app/src/*.c
)
add_library(lin_portable STATIC ${LIN_PORTABLE_SOURCES})
target_include_directories(lin_portable PUBLIC ${PORTABLE_INCLUDE_DIRS})
target_compile_options(lin_portable PRIVATE -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion)

# ---------- vendor: ST HAL, CMSIS start-up and FreeRTOS, as shipped ----------
set(VENDOR_INCLUDE_DIRS
    ${CMAKE_SOURCE_DIR}/bsp
    ${CMAKE_SOURCE_DIR}/bsp/config
    ${EXT}/stm32h7xx_hal_driver/Inc
    ${EXT}/cmsis_device_h7/Include
    ${EXT}/cmsis_core/Include
    ${RTOS}/include
    ${RTOS}/portable/GCC/ARM_CM4F
)
set(HAL_MODULES
    hal hal_cortex hal_rcc hal_rcc_ex hal_gpio hal_pwr hal_pwr_ex hal_flash hal_flash_ex
    hal_uart hal_uart_ex hal_dma hal_dma_ex hal_mdma hal_tim hal_tim_ex hal_iwdg hal_exti)
list(TRANSFORM HAL_MODULES PREPEND ${HAL_SRC}/stm32h7xx_)
list(TRANSFORM HAL_MODULES APPEND .c)

add_library(vendor STATIC
    ${HAL_MODULES}
    ${EXT}/cmsis_device_h7/Source/Templates/system_stm32h7xx.c
    ${EXT}/cmsis_device_h7/Source/Templates/gcc/startup_stm32h753xx.s
    ${RTOS}/tasks.c ${RTOS}/queue.c ${RTOS}/list.c ${RTOS}/timers.c
    ${RTOS}/portable/GCC/ARM_CM4F/port.c
)
target_compile_definitions(vendor PUBLIC STM32H753xx USE_HAL_DRIVER)
target_include_directories(vendor PUBLIC ${VENDOR_INCLUDE_DIRS})
target_compile_options(vendor PRIVATE -w)   # third-party code: not ours to fix

# ---------- firmware image: one role per build ----------
set(LIN_ROLE "COMMANDER" CACHE STRING "LIN role of this build: COMMANDER or RESPONDER")
set_property(CACHE LIN_ROLE PROPERTY STRINGS COMMANDER RESPONDER)
if(LIN_ROLE STREQUAL "COMMANDER")
    set(ROLE_IS_COMMANDER 1)
    set(ROLE_SUFFIX commander)
elseif(LIN_ROLE STREQUAL "RESPONDER")
    set(ROLE_IS_COMMANDER 0)
    set(ROLE_SUFFIX responder)
else()
    message(FATAL_ERROR "LIN_ROLE must be COMMANDER or RESPONDER, not '${LIN_ROLE}'")
endif()
set(FW lin-door-module-${ROLE_SUFFIX})

add_executable(${FW}.elf
    ${CMAKE_SOURCE_DIR}/bsp/src/bsp.c
    ${CMAKE_SOURCE_DIR}/bsp/src/bsp_clock.c
    ${CMAKE_SOURCE_DIR}/bsp/src/bsp_lin.c
    ${CMAKE_SOURCE_DIR}/bsp/src/bsp_time.c
    ${CMAKE_SOURCE_DIR}/bsp/src/bsp_system.c
    ${CMAKE_SOURCE_DIR}/bsp/src/stm32h7xx_hal_timebase_tim.c
    ${CMAKE_SOURCE_DIR}/bsp/src/stm32h7xx_it.c
    ${CMAKE_SOURCE_DIR}/bsp/src/syscalls.c
    ${CMAKE_SOURCE_DIR}/app/rtos/main.c
    ${CMAKE_SOURCE_DIR}/app/rtos/tasks.c
    ${CMAKE_SOURCE_DIR}/app/rtos/lin_task.c
    ${CMAKE_SOURCE_DIR}/app/rtos/node_app.c
    ${CMAKE_SOURCE_DIR}/app/rtos/rtos_hooks.c
)
target_include_directories(${FW}.elf PRIVATE
    ${CMAKE_SOURCE_DIR}/bsp/include ${CMAKE_SOURCE_DIR}/bsp/src ${CMAKE_SOURCE_DIR}/app/rtos)
target_compile_options(${FW}.elf PRIVATE -Wall -Wextra -Wshadow)
# ON: Stage 1 experiment, one board: send a frame every 100 ms and log what the UART reads back.
option(LIN_ECHO_DEMO "Run the transceiver echo experiment instead of the LIN node" OFF)
target_compile_definitions(${FW}.elf PRIVATE
    LIN_ROLE_COMMANDER=${ROLE_IS_COMMANDER}
    LIN_ECHO_DEMO=$<BOOL:${LIN_ECHO_DEMO}>)
target_link_libraries(${FW}.elf PRIVATE lin_portable vendor)
target_link_options(${FW}.elf PRIVATE
    -T${CMAKE_SOURCE_DIR}/bsp/stm32h753xi_flash.ld
    -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${FW}.map
    -Wl,--print-memory-usage
    -Wl,--no-warn-rwx-segments)

add_custom_command(TARGET ${FW}.elf POST_BUILD
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${FW}.elf>
    COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:${FW}.elf> ${CMAKE_CURRENT_BINARY_DIR}/${FW}.hex
    VERBATIM)
