#include "controller_link.h"

void openbrew_controller_link_init(OpenBrewControllerLink *link, uint32_t boot_id,
                                  OpenBrewLinkWrite write, void *transport,
                                  OpenBrewControllerSample sample, OpenBrewControllerApply apply,
                                  void *machine) {
  *link = (OpenBrewControllerLink){
    .boot_id = boot_id, .write = write, .transport = transport,
    .sample = sample, .apply = apply, .machine = machine, .next_request_id = 1,
  };
}

static OpenBrewLinkResult apply_request(OpenBrewControllerLink *link, const OpenBrewLinkRequest *request,
                                       uint16_t flags) {
  if (request->operation == OPENBREW_LINK_STOP) {
    if (request->value != 0 || !(flags & OPENBREW_LINK_BREWING)) return OPENBREW_LINK_REJECTED;
    if (flags & OPENBREW_LINK_STOPPING) return OPENBREW_LINK_APPLIED;
  } else {
    if (request->operation < OPENBREW_LINK_SET_TEMPERATURE ||
        request->operation > OPENBREW_LINK_SELECT_PROFILE) return OPENBREW_LINK_REJECTED;
    if (flags & (OPENBREW_LINK_BREWING | OPENBREW_LINK_STOPPING | OPENBREW_LINK_FAULT)) {
      return OPENBREW_LINK_BUSY;
    }
    if (request->operation == OPENBREW_LINK_SELECT_PROFILE && request->value >= OPENBREW_LINK_PROFILE_COUNT) {
      return OPENBREW_LINK_REJECTED;
    }
  }
  if (!link->apply) return OPENBREW_LINK_REJECTED;
  OpenBrewLinkResult result = link->apply(link->machine, request->operation, request->value, request->shot_id);
  return result == OPENBREW_LINK_APPLIED || result == OPENBREW_LINK_BUSY ? result : OPENBREW_LINK_REJECTED;
}

void openbrew_controller_link_receive(OpenBrewControllerLink *link, uint8_t byte) {
  OpenBrewLinkMessage message;
  if (!openbrew_link_receive(&link->receiver, byte, &message) || message.type != OPENBREW_LINK_REQUEST
      || !link->sent_state || !link->sample) return;
  const OpenBrewLinkRequest *request = &message.data.request;
  if (request->boot_id != link->boot_id) return;

  OpenBrewLinkState current = {0};
  link->sample(link->machine, &current);
  if (request->shot_id != current.shot_id) return;
  /* Permit forward skips after a display timeout. Repeated/old IDs replay only the state. */
  const uint16_t distance = (uint16_t)(message.sequence - link->next_request_id);
  if (distance >= UINT16_C(0x8000)) {
    if (message.sequence == (uint16_t)(link->next_request_id - 1u)) link->report_result = true;
    return;
  }

  link->last_result = apply_request(link, request, current.flags);
  link->next_request_id = (uint16_t)(message.sequence + 1u);
  link->report_result = true;
}

void openbrew_controller_link_tick(OpenBrewControllerLink *link, uint32_t now_ms) {
  if (!link->sample || !link->write) return;
  if (link->sent_state && !link->report_result &&
      now_ms - link->last_send_ms < OPENBREW_LINK_STATE_PERIOD_MS) return;

  OpenBrewLinkMessage message = {.type = OPENBREW_LINK_STATE, .sequence = link->sequence};
  link->sample(link->machine, &message.data.state);
  message.data.state.boot_id = link->boot_id;
  message.data.state.next_request_id = link->next_request_id;
  message.data.state.last_result = link->last_result;
  uint8_t frame[OPENBREW_LINK_MAX_FRAME];
  const size_t size = openbrew_link_encode(&message, frame, sizeof(frame));
  if (size != 0 && link->write(link->transport, frame, size)) {
    ++link->sequence;
    link->sent_state = true;
    link->last_send_ms = now_ms;
    link->report_result = false;
  }
}
