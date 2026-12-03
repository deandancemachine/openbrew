#include "uart_protocol.h"

enum {
  PROTOCOL_VERSION = 1,
  TELEMETRY_MESSAGE = 1,
  HEADER_SIZE = 5,
  TELEMETRY_PAYLOAD_SIZE = 10,
  CRC_OFFSET = HEADER_SIZE + TELEMETRY_PAYLOAD_SIZE,
  RAW_SIZE = CRC_OFFSET + 2,
  ENCODED_SIZE = OPENBREW_UART_TELEMETRY_FRAME_SIZE - 1,
};

static void write_u16(uint8_t *bytes, uint16_t value) {
  bytes[0] = (uint8_t)value;
  bytes[1] = (uint8_t)(value >> 8);
}

static uint16_t read_u16(const uint8_t *bytes) {
  return (uint16_t)((uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8));
}

static uint16_t crc16(const uint8_t *bytes, size_t length) {
  uint16_t crc = UINT16_C(0xffff);

  for (size_t i = 0; i < length; ++i) {
    crc = (uint16_t)(crc ^ ((uint32_t)bytes[i] << 8));
    for (unsigned bit = 0; bit < 8; ++bit) {
      const uint32_t shifted = (uint32_t)crc << 1;
      crc = (uint16_t)((crc & UINT16_C(0x8000)) != 0
                        ? shifted ^ UINT16_C(0x1021)
                        : shifted);
    }
  }
  return crc;
}

static void encode_cobs(const uint8_t raw[RAW_SIZE], uint8_t *encoded) {
  size_t code_index = 0;
  size_t next_index = 1;
  uint8_t code = 1;

  /* RAW_SIZE is below 254, so a run ends only at zero or end of input. */
  for (size_t i = 0; i < RAW_SIZE; ++i) {
    if (raw[i] == 0) {
      encoded[code_index] = code;
      code_index = next_index++;
      code = 1;
    } else {
      encoded[next_index++] = raw[i];
      ++code;
    }
  }
  encoded[code_index] = code;
}

static bool decode_cobs(const uint8_t encoded[ENCODED_SIZE], uint8_t raw[RAW_SIZE]) {
  size_t input_index = 0;
  size_t output_index = 0;

  while (input_index < ENCODED_SIZE) {
    const size_t code = encoded[input_index++];
    const size_t count = code - 1;
    if (code == 0 || count > ENCODED_SIZE - input_index
                      || count > RAW_SIZE - output_index) {
      return false;
    }
    for (size_t i = 0; i < count; ++i) {
      raw[output_index++] = encoded[input_index++];
    }
    if (input_index < ENCODED_SIZE) {
      if (output_index == RAW_SIZE) {
        return false;
      }
      raw[output_index++] = 0;
    }
  }
  return output_index == RAW_SIZE;
}

size_t openbrew_uart_encode_telemetry(const OpenBrewUartTelemetry *telemetry,
                                    uint8_t *output, size_t output_capacity) {
  if (output_capacity < OPENBREW_UART_TELEMETRY_FRAME_SIZE) {
    return 0;
  }

  uint8_t raw[RAW_SIZE] = {PROTOCOL_VERSION, TELEMETRY_MESSAGE, TELEMETRY_PAYLOAD_SIZE};
  write_u16(raw + 3, telemetry->sequence);
  write_u16(raw + 5, (uint16_t)telemetry->uptime_ms);
  write_u16(raw + 7, (uint16_t)(telemetry->uptime_ms >> 16));
  write_u16(raw + 9, (uint16_t)telemetry->temperature_centi_c);
  write_u16(raw + 11, telemetry->pressure_mbar);
  write_u16(raw + 13, telemetry->status);
  write_u16(raw + CRC_OFFSET, crc16(raw, CRC_OFFSET));

  encode_cobs(raw, output);
  output[ENCODED_SIZE] = 0;
  return OPENBREW_UART_TELEMETRY_FRAME_SIZE;
}

bool openbrew_uart_receive_byte(OpenBrewUartReceiver *receiver, uint8_t byte,
                               OpenBrewUartTelemetry *telemetry) {
  if (byte != 0) {
    if (receiver->length < ENCODED_SIZE && !receiver->discard_until_delimiter) {
      receiver->encoded[receiver->length++] = byte;
    } else {
      receiver->discard_until_delimiter = true;
    }
    return false;
  }

  const bool complete = !receiver->discard_until_delimiter && receiver->length == ENCODED_SIZE;
  receiver->length = 0;
  receiver->discard_until_delimiter = false;
  uint8_t raw[RAW_SIZE];
  if (!complete || !decode_cobs(receiver->encoded, raw)
      || raw[0] != PROTOCOL_VERSION || raw[1] != TELEMETRY_MESSAGE
      || raw[2] != TELEMETRY_PAYLOAD_SIZE
      || read_u16(raw + CRC_OFFSET) != crc16(raw, CRC_OFFSET)) {
    return false;
  }

  const int32_t temperature = read_u16(raw + 9);
  *telemetry = (OpenBrewUartTelemetry){
    .sequence = read_u16(raw + 3),
    .uptime_ms = (uint32_t)read_u16(raw + 5) | ((uint32_t)read_u16(raw + 7) << 16),
    .temperature_centi_c = (int16_t)(temperature > INT16_MAX ? temperature - 65536 : temperature),
    .pressure_mbar = read_u16(raw + 11),
    .status = read_u16(raw + 13),
  };
  return true;
}
