#include "stm32_uart_link.h"
#include <string.h>

static bool write_frame(void *context, const uint8_t *frame, size_t length) {
  OpenBrewStm32Uart *link = context;
  if (link->tx_busy || length > sizeof(link->tx)) return false;
  memcpy(link->tx, frame, length);
  link->tx_busy = true;
  if (HAL_UART_Transmit_IT(link->uart, link->tx, (uint16_t)length) == HAL_OK) return true;
  link->tx_busy = false;
  return false;
}

static void arm_rx(OpenBrewStm32Uart *link) {
  link->arm_needed = HAL_UART_Receive_IT(link->uart, &link->incoming, 1) != HAL_OK;
}

bool openbrew_stm32_uart_start(OpenBrewStm32Uart *link, UART_HandleTypeDef *uart, uint32_t boot_id,
                              OpenBrewControllerSample sample, OpenBrewControllerApply apply, void *machine) {
  if (!uart || !sample || boot_id == 0 || uart->Init.BaudRate != 115200
      || uart->Init.WordLength != UART_WORDLENGTH_8B || uart->Init.StopBits != UART_STOPBITS_1
      || uart->Init.Parity != UART_PARITY_NONE || uart->Init.HwFlowCtl != UART_HWCONTROL_NONE
      || uart->Init.Mode != UART_MODE_TX_RX) return false;
  *link = (OpenBrewStm32Uart){.uart = uart};
  openbrew_controller_link_init(&link->controller, boot_id, write_frame, link, sample, apply, machine);
  arm_rx(link);
  return !link->arm_needed;
}

void openbrew_stm32_uart_rx_complete(OpenBrewStm32Uart *link, const UART_HandleTypeDef *uart) {
  if (uart != link->uart) return;
  const uint16_t next = (uint16_t)((link->head + 1u) % OPENBREW_STM32_UART_RX_SIZE);
  if (next == link->tail) {
    link->dropped = true;
  } else {
    link->ring[link->head] = link->incoming;
    __DMB();
    link->head = next;
  }
  arm_rx(link);
}

void openbrew_stm32_uart_tx_complete(OpenBrewStm32Uart *link, const UART_HandleTypeDef *uart) {
  if (uart == link->uart) link->tx_busy = false;
}

void openbrew_stm32_uart_error(OpenBrewStm32Uart *link, const UART_HandleTypeDef *uart) {
  if (uart != link->uart) return;
  link->dropped = true;
  link->arm_needed = true;
}

void openbrew_stm32_uart_poll(OpenBrewStm32Uart *link, uint32_t now_ms) {
  for (unsigned i = 0; i < OPENBREW_STM32_UART_RX_SIZE; ++i) {
    const uint32_t irq_state = __get_PRIMASK();
    __disable_irq();
    if (link->dropped) {
      link->tail = link->head;
      link->dropped = false;
      link->controller.receiver.discarding = true;
    }
    if (link->arm_needed) arm_rx(link);
    const bool available = link->tail != link->head;
    uint8_t byte = 0;
    if (available) {
      byte = link->ring[link->tail];
      link->tail = (uint16_t)((link->tail + 1u) % OPENBREW_STM32_UART_RX_SIZE);
    }
    __set_PRIMASK(irq_state);
    if (!available) break;
    openbrew_controller_link_receive(&link->controller, byte);
  }
  openbrew_controller_link_tick(&link->controller, now_ms);
}
