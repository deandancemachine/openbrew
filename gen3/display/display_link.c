#include "display_link.h"

enum { RETRY_MS = 150, REQUEST_TIMEOUT_MS = 650 };

static void render(OpenBrewDisplayLink *link) {
  const OpenBrewLinkState *state = &link->state;
  OpenBrewDisplaySnapshot *snapshot = &link->snapshot;
  snapshot->brewing = (state->flags & OPENBREW_LINK_BREWING) != 0;
  const bool local_stop = link->waiting && link->pending.data.request.operation == OPENBREW_LINK_STOP;
  snapshot->stop_pending = local_stop || (state->flags & OPENBREW_LINK_STOPPING) != 0;
  snapshot->settings_pending = link->waiting && !local_stop;
  snapshot->temperature_valid = (state->flags & OPENBREW_LINK_TEMP_VALID) != 0;
  snapshot->pressure_valid = (state->flags & OPENBREW_LINK_PRESSURE_VALID) != 0;
  snapshot->predicted_weight_valid = (state->flags & OPENBREW_LINK_WEIGHT_VALID) != 0;
  snapshot->scale_weight_valid = (state->flags & OPENBREW_LINK_SCALE_VALID) != 0;
  snapshot->water_level_valid = (state->flags & OPENBREW_LINK_WATER_VALID) != 0;
  snapshot->expected_temperature_valid = (state->flags & OPENBREW_LINK_EXPECTED_TEMP) != 0;
  snapshot->expected_weight_valid = (state->flags & OPENBREW_LINK_EXPECTED_WEIGHT) != 0;
  snapshot->expected_pressure_valid = (state->flags & OPENBREW_LINK_EXPECTED_PRESSURE) != 0;
  snapshot->profile_index = state->profile_index;
  snapshot->water_percent = state->water_percent;
  snapshot->temperature_centi_c = state->temperature_centi_c;
  snapshot->target_temperature_centi_c = state->target_temperature_centi_c;
  snapshot->target_weight_deci_g = state->target_weight_deci_g;
  snapshot->predicted_weight_deci_g = state->weight_deci_g;
  snapshot->scale_weight_deci_g = state->scale_weight_deci_g;
  snapshot->pressure_mbar = state->pressure_mbar;
  snapshot->expected_temperature_centi_c = state->expected_temperature_centi_c;
  snapshot->expected_weight_deci_g = state->expected_weight_deci_g;
  snapshot->expected_pressure_mbar = state->expected_pressure_mbar;
  snapshot->elapsed_ms = state->elapsed_ms;
  snapshot->boot_id = state->boot_id;
  snapshot->shot_id = state->shot_id;
  if (link->view) openbrew_display_update(link->view, snapshot);
}

void openbrew_display_link_init(OpenBrewDisplayLink *link, OpenBrewLinkWrite write, void *transport) {
  *link = (OpenBrewDisplayLink){.write = write, .transport = transport};
}

void openbrew_display_link_attach(OpenBrewDisplayLink *link, OpenBrewDisplay *view) {
  link->view = view;
  render(link);
}

static bool sequence_after(uint16_t value, uint16_t base) {
  const uint16_t distance = (uint16_t)(value - base);
  return distance > 0 && distance < UINT16_C(0x8000);
}

void openbrew_display_link_receive(OpenBrewDisplayLink *link, uint8_t byte, uint32_t now_ms) {
  link->now_ms = now_ms;
  OpenBrewLinkMessage message;
  if (!openbrew_link_receive(&link->receiver, byte, &message) || message.type != OPENBREW_LINK_STATE) return;
  const OpenBrewLinkState *state = &message.data.state;
  const bool new_boot = !link->have_state || state->boot_id != link->state.boot_id;
  if (!new_boot && link->snapshot.connected && !sequence_after(message.sequence, link->state_sequence)) return;
  if (new_boot || state->shot_id != link->state.shot_id) {
    link->waiting = false;
    link->snapshot.notice = OPENBREW_DISPLAY_NOTICE_NONE;
  } else if (link->waiting && state->next_request_id == (uint16_t)(link->pending.sequence + 1u)) {
    link->waiting = false;
    if (state->last_result == OPENBREW_LINK_REJECTED) link->snapshot.notice = OPENBREW_DISPLAY_NOTICE_REJECTED;
    else if (state->last_result == OPENBREW_LINK_BUSY) link->snapshot.notice = OPENBREW_DISPLAY_NOTICE_BUSY;
  }
  if (new_boot || sequence_after(state->next_request_id, link->next_id)) {
    link->next_id = state->next_request_id;
  }
  link->state = *state;
  link->state_sequence = message.sequence;
  link->last_state_ms = now_ms;
  link->have_state = true;
  link->snapshot.connected = true;
  render(link);
}

void openbrew_display_link_action(void *context, OpenBrewDisplayAction action, uint16_t value) {
  OpenBrewDisplayLink *link = context;
  OpenBrewLinkOperation operation;
  switch (action) {
    case OPENBREW_SET_BREW_TEMPERATURE: operation = OPENBREW_LINK_SET_TEMPERATURE; break;
    case OPENBREW_SET_TARGET_WEIGHT: operation = OPENBREW_LINK_SET_WEIGHT; break;
    case OPENBREW_SELECT_PROFILE: operation = OPENBREW_LINK_SELECT_PROFILE; break;
    case OPENBREW_STOP_BREW: operation = OPENBREW_LINK_STOP; break;
    default: return;
  }
  if (!link->snapshot.connected || link->waiting || !link->write) return;
  if (operation == OPENBREW_LINK_STOP ? !link->snapshot.brewing || link->snapshot.stop_pending
                                    : link->snapshot.brewing) return;
  link->pending = (OpenBrewLinkMessage){
    .type = OPENBREW_LINK_REQUEST,
    .sequence = link->next_id++,
    .data.request = {link->state.boot_id, link->state.shot_id, operation, value},
  };
  link->request_ms = link->now_ms;
  link->sent_request = false;
  link->waiting = true;
  link->snapshot.notice = OPENBREW_DISPLAY_NOTICE_NONE;
  render(link);
  openbrew_display_link_tick(link, link->now_ms);
}

void openbrew_display_link_tick(OpenBrewDisplayLink *link, uint32_t now_ms) {
  link->now_ms = now_ms;
  if (link->snapshot.connected && now_ms - link->last_state_ms >= OPENBREW_LINK_STALE_MS) {
    link->snapshot.connected = false;
    link->snapshot.notice = OPENBREW_DISPLAY_NOTICE_NONE;
    link->waiting = false;
    render(link);
  }
  if (!link->waiting) return;
  if (now_ms - link->request_ms >= REQUEST_TIMEOUT_MS) {
    link->waiting = false;
    link->snapshot.notice = OPENBREW_DISPLAY_NOTICE_TIMEOUT;
    render(link);
    return;
  }
  if (link->sent_request && now_ms - link->last_send_ms < RETRY_MS) return;
  uint8_t frame[OPENBREW_LINK_MAX_FRAME];
  const size_t size = openbrew_link_encode(&link->pending, frame, sizeof(frame));
  if (size && link->write(link->transport, frame, size)) {
    link->sent_request = true;
    link->last_send_ms = now_ms;
  }
}
