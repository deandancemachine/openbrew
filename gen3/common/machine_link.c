#include "machine_link.h"
#include "uart_frame.h"

enum { VERSION = 2, HEADER_LEN = 5, STATE_LEN = 37, REQUEST_LEN = 11 };

static void write_u32(uint8_t *bytes, uint32_t value) {
  openbrew_write_u16(bytes, (uint16_t)value);
  openbrew_write_u16(bytes + 2, (uint16_t)(value >> 16));
}

static uint32_t read_u32(const uint8_t *bytes) {
  return (uint32_t)openbrew_read_u16(bytes) | ((uint32_t)openbrew_read_u16(bytes + 2) << 16);
}

size_t openbrew_link_encode(const OpenBrewLinkMessage *message, uint8_t *wire, size_t capacity) {
  uint8_t body[HEADER_LEN + STATE_LEN] = {VERSION, (uint8_t)message->type};
  uint8_t *payload = body + HEADER_LEN;
  openbrew_write_u16(body + 3, message->sequence);
  if (message->type == OPENBREW_LINK_STATE) {
    const OpenBrewLinkState *state = &message->data.state;
    body[2] = STATE_LEN;
    write_u32(payload, state->boot_id);
    write_u32(payload + 4, state->shot_id);
    write_u32(payload + 8, state->elapsed_ms);
    openbrew_write_u16(payload + 12, state->flags);
    openbrew_write_u16(payload + 14, (uint16_t)state->temperature_centi_c);
    openbrew_write_u16(payload + 16, state->target_temperature_centi_c);
    openbrew_write_u16(payload + 18, state->target_weight_deci_g);
    openbrew_write_u16(payload + 20, state->weight_deci_g);
    openbrew_write_u16(payload + 22, (uint16_t)state->scale_weight_deci_g);
    openbrew_write_u16(payload + 24, state->pressure_mbar);
    openbrew_write_u16(payload + 26, (uint16_t)state->expected_temperature_centi_c);
    openbrew_write_u16(payload + 28, state->expected_weight_deci_g);
    openbrew_write_u16(payload + 30, state->expected_pressure_mbar);
    payload[32] = state->profile_index;
    payload[33] = state->water_percent;
    openbrew_write_u16(payload + 34, state->next_request_id);
    payload[36] = (uint8_t)state->last_result;
  } else if (message->type == OPENBREW_LINK_REQUEST) {
    const OpenBrewLinkRequest *request = &message->data.request;
    body[2] = REQUEST_LEN;
    write_u32(payload, request->boot_id);
    write_u32(payload + 4, request->shot_id);
    payload[8] = (uint8_t)request->operation;
    openbrew_write_u16(payload + 9, request->value);
  } else {
    return 0;
  }
  return openbrew_frame_encode(body, HEADER_LEN + body[2], wire, capacity);
}

bool openbrew_link_receive(OpenBrewLinkReceiver *receiver, uint8_t byte, OpenBrewLinkMessage *message) {
  uint8_t body[OPENBREW_FRAME_BODY_MAX];
  const size_t length = openbrew_frame_receive(receiver->encoded, sizeof(receiver->encoded),
                                               &receiver->length, &receiver->discarding, byte, body);
  if (length < HEADER_LEN || body[0] != VERSION || length != (size_t)(HEADER_LEN + body[2])) return false;
  const uint8_t *payload = body + HEADER_LEN;
  if (body[1] == OPENBREW_LINK_STATE && body[2] == STATE_LEN && payload[36] <= OPENBREW_LINK_BUSY) {
    *message = (OpenBrewLinkMessage){
      .type = OPENBREW_LINK_STATE,
      .sequence = openbrew_read_u16(body + 3),
      .data.state = {
        .boot_id = read_u32(payload),
        .shot_id = read_u32(payload + 4),
        .elapsed_ms = read_u32(payload + 8),
        .flags = openbrew_read_u16(payload + 12),
        .temperature_centi_c = openbrew_read_i16(payload + 14),
        .target_temperature_centi_c = openbrew_read_u16(payload + 16),
        .target_weight_deci_g = openbrew_read_u16(payload + 18),
        .weight_deci_g = openbrew_read_u16(payload + 20),
        .scale_weight_deci_g = openbrew_read_i16(payload + 22),
        .pressure_mbar = openbrew_read_u16(payload + 24),
        .expected_temperature_centi_c = openbrew_read_i16(payload + 26),
        .expected_weight_deci_g = openbrew_read_u16(payload + 28),
        .expected_pressure_mbar = openbrew_read_u16(payload + 30),
        .profile_index = payload[32],
        .water_percent = payload[33],
        .next_request_id = openbrew_read_u16(payload + 34),
        .last_result = (OpenBrewLinkResult)payload[36],
      },
    };
  } else if (body[1] == OPENBREW_LINK_REQUEST && body[2] == REQUEST_LEN) {
    *message = (OpenBrewLinkMessage){
      .type = OPENBREW_LINK_REQUEST,
      .sequence = openbrew_read_u16(body + 3),
      .data.request = {
        .boot_id = read_u32(payload),
        .shot_id = read_u32(payload + 4),
        .operation = (OpenBrewLinkOperation)payload[8],
        .value = openbrew_read_u16(payload + 9),
      },
    };
  } else {
    return false;
  }
  return true;
}
