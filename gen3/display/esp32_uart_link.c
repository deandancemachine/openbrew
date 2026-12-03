#include "esp32_uart_link.h"
#include <string.h>

static bool queue_frame(void *context, const uint8_t *frame, size_t length) {
  OpenBrewEsp32Uart *link = context;
  if (link->tx_length != link->tx_sent || length > sizeof(link->tx)) return false;
  memcpy(link->tx, frame, length);
  link->tx_length = length;
  link->tx_sent = 0;
  return true;
}

bool openbrew_esp32_uart_init(OpenBrewEsp32Uart *link, uart_port_t port) {
  uint32_t baud;
  uart_word_length_t bits;
  uart_parity_t parity;
  uart_stop_bits_t stop;
  uart_hw_flowcontrol_t flow;
  if (!uart_is_driver_installed(port) || uart_get_baudrate(port, &baud) != ESP_OK
      || uart_get_word_length(port, &bits) != ESP_OK || uart_get_parity(port, &parity) != ESP_OK
      || uart_get_stop_bits(port, &stop) != ESP_OK || uart_get_hw_flow_ctrl(port, &flow) != ESP_OK
      || baud < 114000u || baud > 116400u || bits != UART_DATA_8_BITS
      || parity != UART_PARITY_DISABLE || stop != UART_STOP_BITS_1 || flow != UART_HW_FLOWCTRL_DISABLE) {
    return false;
  }
  *link = (OpenBrewEsp32Uart){.port = port};
  openbrew_display_link_init(&link->display, queue_frame, link);
  return true;
}

void openbrew_esp32_uart_poll(OpenBrewEsp32Uart *link, uint32_t now_ms) {
  uint8_t incoming[128];
  const int read = uart_read_bytes(link->port, incoming, sizeof(incoming), 0);
  for (int i = 0; i < read; ++i) openbrew_display_link_receive(&link->display, incoming[i], now_ms);
  openbrew_display_link_tick(&link->display, now_ms);
  if (link->tx_sent < link->tx_length) {
    const int sent = uart_tx_chars(link->port, (const char *)link->tx + link->tx_sent,
                                   (uint32_t)(link->tx_length - link->tx_sent));
    if (sent > 0) link->tx_sent += (size_t)sent;
  }
}
