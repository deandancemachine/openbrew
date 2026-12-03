#ifndef OPENBREW_UART_FRAME_H
#define OPENBREW_UART_FRAME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Largest unencoded frame, excluding the CRC. */
enum { OPENBREW_FRAME_BODY_MAX = 48 };

size_t openbrew_frame_encode(const uint8_t *body, size_t length, uint8_t *wire, size_t capacity);
size_t openbrew_frame_receive(uint8_t *encoded, size_t capacity, size_t *length, bool *discarding,
                              uint8_t byte, uint8_t body[OPENBREW_FRAME_BODY_MAX]);
void openbrew_write_u16(uint8_t *bytes, uint16_t value);
uint16_t openbrew_read_u16(const uint8_t *bytes);
int16_t openbrew_read_i16(const uint8_t *bytes);

#endif
