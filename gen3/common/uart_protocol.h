#ifndef OPENBREW_UART_PROTOCOL_H
#define OPENBREW_UART_PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
  OPENBREW_UART_TELEMETRY_FRAME_SIZE = 19,
  OPENBREW_UART_TEMP_VALID = 1u << 0,
  OPENBREW_UART_PRESSURE_VALID = 1u << 1,
  OPENBREW_UART_BREW_ACTIVE = 1u << 2,
  OPENBREW_UART_STEAM_ACTIVE = 1u << 3,
  OPENBREW_UART_FAULT_ACTIVE = 1u << 4,
};

typedef struct {
  uint16_t sequence;
  uint32_t uptime_ms;
  int16_t temperature_centi_c;
  uint16_t pressure_mbar;
  uint16_t status;
} OpenBrewUartTelemetry;

typedef struct {
  uint8_t encoded[OPENBREW_UART_TELEMETRY_FRAME_SIZE - 1];
  size_t length;
  bool discard_until_delimiter;
} OpenBrewUartReceiver;

/* Returns the frame size including the delimiter, or zero if output is too small. */
size_t openbrew_uart_encode_telemetry(const OpenBrewUartTelemetry *telemetry,
                                    uint8_t *output, size_t output_capacity);

/* Start with a zero-initialized receiver. Telemetry changes only on a valid frame. */
bool openbrew_uart_receive_byte(OpenBrewUartReceiver *receiver, uint8_t byte,
                               OpenBrewUartTelemetry *telemetry);

#ifdef __cplusplus
}
#endif

#endif
