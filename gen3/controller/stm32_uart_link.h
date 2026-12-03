#ifndef OPENBREW_STM32_UART_LINK_H
#define OPENBREW_STM32_UART_LINK_H

#include "controller_link.h"
#include "stm32u5xx_hal.h"

enum { OPENBREW_STM32_UART_RX_SIZE = 128 };

typedef struct {
  OpenBrewControllerLink controller;
  UART_HandleTypeDef *uart;
  uint8_t incoming;
  uint8_t ring[OPENBREW_STM32_UART_RX_SIZE];
  volatile uint16_t head;
  volatile uint16_t tail;
  volatile bool dropped;
  volatile bool arm_needed;
  volatile bool tx_busy;
  uint8_t tx[OPENBREW_LINK_MAX_FRAME];
} OpenBrewStm32Uart;

/* The board owns UART configuration and IRQ routing. Reserve this UART for OpenBrew. */
bool openbrew_stm32_uart_start(OpenBrewStm32Uart *link, UART_HandleTypeDef *uart, uint32_t boot_id,
                              OpenBrewControllerSample sample, OpenBrewControllerApply apply, void *machine);
void openbrew_stm32_uart_poll(OpenBrewStm32Uart *link, uint32_t now_ms);

/* Forward the matching HAL callbacks for this UART. */
void openbrew_stm32_uart_rx_complete(OpenBrewStm32Uart *link, const UART_HandleTypeDef *uart);
void openbrew_stm32_uart_tx_complete(OpenBrewStm32Uart *link, const UART_HandleTypeDef *uart);
void openbrew_stm32_uart_error(OpenBrewStm32Uart *link, const UART_HandleTypeDef *uart);

#endif
