#include "uart_frame.h"
#include <string.h>

void openbrew_write_u16(uint8_t *bytes, uint16_t value) {
  bytes[0] = (uint8_t)value;
  bytes[1] = (uint8_t)(value >> 8);
}

uint16_t openbrew_read_u16(const uint8_t *bytes) {
  return (uint16_t)((uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8));
}

int16_t openbrew_read_i16(const uint8_t *bytes) {
  const int32_t value = openbrew_read_u16(bytes);
  return (int16_t)(value > INT16_MAX ? value - INT32_C(65536) : value);
}

static uint16_t crc16(const uint8_t *bytes, size_t length) {
  uint16_t crc = UINT16_C(0xffff);
  for (size_t i = 0; i < length; ++i) {
    crc = (uint16_t)(crc ^ ((uint32_t)bytes[i] << 8));
    for (unsigned bit = 0; bit < 8; ++bit) {
      const uint32_t shifted = (uint32_t)crc << 1;
      crc = (uint16_t)((crc & UINT16_C(0x8000)) != 0
                        ? shifted ^ UINT16_C(0x1021) : shifted);
    }
  }
  return crc;
}

size_t openbrew_frame_encode(const uint8_t *body, size_t length, uint8_t *wire, size_t capacity) {
  if (length == 0 || length > OPENBREW_FRAME_BODY_MAX || capacity < length + 4) return 0;
  uint8_t raw[OPENBREW_FRAME_BODY_MAX + 2];
  memcpy(raw, body, length);
  openbrew_write_u16(raw + length, crc16(raw, length));

  size_t code_index = 0;
  size_t next = 1;
  uint8_t code = 1;
  for (size_t i = 0; i < length + 2; ++i) {
    if (raw[i] == 0) {
      wire[code_index] = code;
      code_index = next++;
      code = 1;
    } else {
      wire[next++] = raw[i];
      ++code;
    }
  }
  wire[code_index] = code;
  wire[next++] = 0;
  return next;
}

size_t openbrew_frame_receive(uint8_t *encoded, size_t capacity, size_t *length, bool *discarding,
                              uint8_t byte, uint8_t body[OPENBREW_FRAME_BODY_MAX]) {
  if (byte != 0) {
    if (*length < capacity && !*discarding) encoded[(*length)++] = byte;
    else *discarding = true;
    return 0;
  }

  const size_t size = *discarding ? 0 : *length;
  *discarding = false;
  *length = 0;
  if (size < 4 || size > OPENBREW_FRAME_BODY_MAX + 3) return 0;
  uint8_t raw[OPENBREW_FRAME_BODY_MAX + 2];
  size_t in = 0;
  size_t out = 0;
  while (in < size) {
    const size_t code = encoded[in++];
    if (code == 0 || code - 1 > size - in || code - 1 > sizeof(raw) - out) return 0;
    memcpy(raw + out, encoded + in, code - 1);
    in += code - 1;
    out += code - 1;
    if (in < size) {
      if (out == sizeof(raw)) return 0;
      raw[out++] = 0;
    }
  }
  if (out < 3 || openbrew_read_u16(raw + out - 2) != crc16(raw, out - 2)) return 0;
  memcpy(body, raw, out - 2);
  return out - 2;
}
