#ifndef OPENBREW_ESP32_UART_LINK_H
#define OPENBREW_ESP32_UART_LINK_H

#include "display_link.h"
#include "driver/uart.h"

typedef struct {
  OpenBrewDisplayLink display;
  uart_port_t port;
  uint8_t tx[OPENBREW_LINK_MAX_FRAME];
  size_t tx_length;
  size_t tx_sent;
} OpenBrewEsp32Uart;

/* The display application configures the board pins and installs the driver with no TX buffer. */
bool openbrew_esp32_uart_init(OpenBrewEsp32Uart *link, uart_port_t port);
void openbrew_esp32_uart_poll(OpenBrewEsp32Uart *link, uint32_t now_ms);

#endif
