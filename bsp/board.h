/**
 * @file board.h
 * @brief Custom board (STM32H753IIT6), pins from its schematic. Change only this file.

 * Copied from limp-home-ecu (see docs/ORIGIN.md); LIN pins are added with the LIN driver.
 */
#ifndef BOARD_H
#define BOARD_H

/* ---- Clock: Y1, 25 MHz crystal on PH0/PH1 ---------------------------------- */
#define BOARD_USE_HSE        1
#define HSE_VALUE            25000000UL

/* ---- Debug log: STLINK-V3MODS virtual COM port = UART8 (115200 8N1) -------- */
#define BOARD_HAS_LOG_UART   1
#define BOARD_LOG_UART       UART8
#define BOARD_LOG_BAUD       115200u
#define BOARD_LOG_AF         GPIO_AF8_UART8
#define BOARD_LOG_TX_PORT    GPIOE
#define BOARD_LOG_TX_PIN     GPIO_PIN_1
#define BOARD_LOG_RX_PORT    GPIOE
#define BOARD_LOG_RX_PIN     GPIO_PIN_0

/* ---- LEDs: active high (330 ohm to GND) ----------------------------------- */
#define BOARD_HAS_LEDS       1
#define BOARD_LED_PURPLE_PORT  GPIOD          /* USER_LED1, purple, D5 */
#define BOARD_LED_PURPLE_PIN   GPIO_PIN_4
#define BOARD_LED_GREEN_PORT  GPIOI          /* USER_LED2, green, D4 */
#define BOARD_LED_GREEN_PIN   GPIO_PIN_4

/* User button SW3: to +3.3 V, R97 10k pull-down, C71 100 nF (debounced, active-high). */
#define BOARD_BUTTON_PORT    GPIOI
#define BOARD_BUTTON_PIN     GPIO_PIN_8

/* ---- LIN: U16 TLIN1029-Q1 on USART2, connector J10 ------------------------
 * EN is pulled up to +3.3 V through R95 (10k): the transceiver is always in normal mode.
 * TXD and RXD pass through 0 ohm R93 / R94.
 * RXD has a 10k pull-up (R96). C72 220 pF on LIN (responder value). VSUP = +12 V from J10.
 * J10 pin order (LIN / GND / +12 V): confirm with a meter before power-up (Task 4 bench step). */
#define BOARD_LIN_USART       USART2
#define BOARD_LIN_IRQn        USART2_IRQn
#define BOARD_LIN_AF          GPIO_AF7_USART2
#define BOARD_LIN_TX_PORT     GPIOD
#define BOARD_LIN_TX_PIN      GPIO_PIN_5
#define BOARD_LIN_RX_PORT     GPIOD
#define BOARD_LIN_RX_PIN      GPIO_PIN_6

#endif /* BOARD_H */
