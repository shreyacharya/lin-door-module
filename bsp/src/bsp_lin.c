/**
 * @file bsp_lin.c
 * @brief USART2 LIN mode: LBD interrupt for breaks, RXNE for bytes, TXE for sending.
 *
 * The break character: on a break the USART receives 0x00 with a framing error and,
 * one or two bit times later, flags the break (LBDF). A 0x00 + FE byte is therefore held
 * back until the next event: a following break drops it, anything else delivers it.
 */
#include "board.h"
#include "bsp_internal.h"
#include "bsp_lin.h"
#include "bsp_time.h"
#include "stm32h7xx_hal.h"

#define LIN_IRQ_PRIORITY 6u    /* below configMAX_SYSCALL_INTERRUPT_PRIORITY (5): may use FreeRTOS */
#define TX_QUEUE_SIZE    16u   /* header (2) + response (9), with room to spare */
#define WAKEUP_PULSE_US  1000u

static UART_HandleTypeDef lin_uart;
static bsp_lin_event_hook_t event_hook;

static volatile uint8_t tx_queue[TX_QUEUE_SIZE];
static volatile uint8_t tx_head;   /* next byte to send */
static volatile uint8_t tx_tail;   /* next free slot */

static bool            held_valid;   /* a 0x00 + FE byte that may be a break character */
static bsp_lin_event_t held_event;

static void pins_init(uint32_t mode)
{
    GPIO_InitTypeDef pins = {0};
    pins.Pin = BOARD_LIN_TX_PIN;
    pins.Mode = mode;
    pins.Pull = GPIO_NOPULL;
    pins.Speed = GPIO_SPEED_FREQ_LOW;
    pins.Alternate = BOARD_LIN_AF;
    HAL_GPIO_Init(BOARD_LIN_TX_PORT, &pins);
}

void bsp_lin_init(uint32_t bitrate, bsp_lin_event_hook_t hook)
{
    event_hook = hook;
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_USART2_CLK_ENABLE();   /* kernel clock: PCLK1 (reset default) */

    pins_init(GPIO_MODE_AF_PP);
    GPIO_InitTypeDef rx = {0};
    rx.Pin = BOARD_LIN_RX_PIN;
    rx.Mode = GPIO_MODE_AF_PP;
    rx.Pull = GPIO_PULLUP;
    rx.Speed = GPIO_SPEED_FREQ_LOW;
    rx.Alternate = BOARD_LIN_AF;
    HAL_GPIO_Init(BOARD_LIN_RX_PORT, &rx);

    lin_uart.Instance = BOARD_LIN_USART;
    lin_uart.Init.BaudRate = bitrate;
    lin_uart.Init.WordLength = UART_WORDLENGTH_8B;
    lin_uart.Init.StopBits = UART_STOPBITS_1;
    lin_uart.Init.Parity = UART_PARITY_NONE;
    lin_uart.Init.Mode = UART_MODE_TX_RX;
    lin_uart.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    lin_uart.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_LIN_Init(&lin_uart, UART_LINBREAKDETECTLENGTH_11B) != HAL_OK) {
        bsp_fatal();
    }
    SET_BIT(BOARD_LIN_USART->CR2, USART_CR2_LBDIE);
    SET_BIT(BOARD_LIN_USART->CR1, USART_CR1_RXNEIE_RXFNEIE);
    HAL_NVIC_SetPriority(BOARD_LIN_IRQn, LIN_IRQ_PRIORITY, 0u);
    HAL_NVIC_EnableIRQ(BOARD_LIN_IRQn);
}

static void deliver(const bsp_lin_event_t *ev)
{
    if (event_hook != NULL) {
        event_hook(ev);
    }
}

static void flush_held(void)
{
    if (held_valid) {
        held_valid = false;
        deliver(&held_event);
    }
}

static void tx_push(uint8_t byte)
{
    uint8_t next = (uint8_t)((tx_tail + 1u) % TX_QUEUE_SIZE);
    if (next == tx_head) {
        return;   /* full: cannot happen with one frame at a time */
    }
    tx_queue[tx_tail] = byte;
    tx_tail = next;
}

static void tx_start(void)
{
    SET_BIT(BOARD_LIN_USART->CR1, USART_CR1_TXEIE_TXFNFIE);
}

void bsp_lin_send_header(uint8_t pid)
{
    HAL_NVIC_DisableIRQ(BOARD_LIN_IRQn);
    BOARD_LIN_USART->RQR = USART_RQR_SBKRQ;   /* break goes out before the next data byte */
    tx_push(0x55u);
    tx_push(pid);
    tx_start();
    HAL_NVIC_EnableIRQ(BOARD_LIN_IRQn);
}

void bsp_lin_send(const uint8_t *bytes, uint8_t len)
{
    HAL_NVIC_DisableIRQ(BOARD_LIN_IRQn);
    for (uint8_t i = 0u; i < len; i++) {
        tx_push(bytes[i]);
    }
    tx_start();
    HAL_NVIC_EnableIRQ(BOARD_LIN_IRQn);
}

void bsp_lin_abort_tx(void)
{
    HAL_NVIC_DisableIRQ(BOARD_LIN_IRQn);
    CLEAR_BIT(BOARD_LIN_USART->CR1, USART_CR1_TXEIE_TXFNFIE);
    tx_head = tx_tail;
    HAL_NVIC_EnableIRQ(BOARD_LIN_IRQn);
}

void bsp_lin_send_wakeup(void)
{
    HAL_GPIO_WritePin(BOARD_LIN_TX_PORT, BOARD_LIN_TX_PIN, GPIO_PIN_RESET);   /* TXD low = dominant */
    pins_init(GPIO_MODE_OUTPUT_PP);
    uint32_t start = bsp_micros();
    while ((uint32_t)(bsp_micros() - start) < WAKEUP_PULSE_US) {
    }
    pins_init(GPIO_MODE_AF_PP);
}

void USART2_IRQHandler(void)
{
    USART_TypeDef *usart = BOARD_LIN_USART;
    uint32_t isr = usart->ISR;
    uint32_t now = bsp_micros();

    if ((isr & USART_ISR_RXNE_RXFNE) != 0u) {
        bool framing_error = (isr & USART_ISR_FE) != 0u;
        uint8_t byte = (uint8_t)usart->RDR;
        usart->ICR = USART_ICR_FECF | USART_ICR_ORECF | USART_ICR_NECF;
        flush_held();
        bsp_lin_event_t ev = { BSP_LIN_EV_BYTE, byte, framing_error, now };
        if (framing_error && byte == 0x00u) {
            held_event = ev;      /* maybe the break character: decide on the next event */
            held_valid = true;
        } else {
            deliver(&ev);
        }
    } else if ((isr & (USART_ISR_ORE | USART_ISR_FE | USART_ISR_NE)) != 0u) {
        usart->ICR = USART_ICR_FECF | USART_ICR_ORECF | USART_ICR_NECF;
    }

    if ((isr & USART_ISR_LBDF) != 0u) {
        usart->ICR = USART_ICR_LBDCF;
        held_valid = false;       /* that 0x00 was the break itself */
        bsp_lin_event_t ev = { BSP_LIN_EV_BREAK, 0u, false, now };
        deliver(&ev);
    }

    if ((usart->CR1 & USART_CR1_TXEIE_TXFNFIE) != 0u && (isr & USART_ISR_TXE_TXFNF) != 0u) {
        if (tx_head != tx_tail) {
            usart->TDR = tx_queue[tx_head];
            tx_head = (uint8_t)((tx_head + 1u) % TX_QUEUE_SIZE);
        } else {
            CLEAR_BIT(usart->CR1, USART_CR1_TXEIE_TXFNFIE);
        }
    }
}
