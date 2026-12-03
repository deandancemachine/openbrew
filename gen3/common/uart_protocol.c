#include "uart_protocol.h"
#include "uart_frame.h"

enum { BODY_LEN = 15, PAYLOAD_LEN = 10, TELEMETRY = 1, VERSION = 1 };

size_t openbrew_uart_encode_telemetry(const OpenBrewUartTelemetry *telemetry,
                                    uint8_t *output, size_t output_capacity) {
  uint8_t body[BODY_LEN] = {VERSION, TELEMETRY, PAYLOAD_LEN};
  openbrew_write_u16(body + 3, telemetry->sequence);
  openbrew_write_u16(body + 5, (uint16_t)telemetry->uptime_ms);
  openbrew_write_u16(body + 7, (uint16_t)(telemetry->uptime_ms >> 16));
  openbrew_write_u16(body + 9, (uint16_t)telemetry->temperature_centi_c);
  openbrew_write_u16(body + 11, telemetry->pressure_mbar);
  openbrew_write_u16(body + 13, telemetry->status);
  return openbrew_frame_encode(body, sizeof(body), output, output_capacity);
}

bool openbrew_uart_receive_byte(OpenBrewUartReceiver *receiver, uint8_t byte,
                               OpenBrewUartTelemetry *telemetry) {
  uint8_t body[OPENBREW_FRAME_BODY_MAX];
  if (openbrew_frame_receive(receiver->encoded, sizeof(receiver->encoded), &receiver->length,
                             &receiver->discard_until_delimiter, byte, body) != BODY_LEN
      || body[0] != VERSION || body[1] != TELEMETRY || body[2] != PAYLOAD_LEN) return false;

  *telemetry = (OpenBrewUartTelemetry){
    .sequence = openbrew_read_u16(body + 3),
    .uptime_ms = (uint32_t)openbrew_read_u16(body + 5) | ((uint32_t)openbrew_read_u16(body + 7) << 16),
    .temperature_centi_c = openbrew_read_i16(body + 9),
    .pressure_mbar = openbrew_read_u16(body + 11),
    .status = openbrew_read_u16(body + 13),
  };
  return true;
}
