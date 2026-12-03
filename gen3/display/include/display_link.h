#ifndef OPENBREW_DISPLAY_LINK_H
#define OPENBREW_DISPLAY_LINK_H

#include "machine_link.h"
#include "openbrew_display.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  OpenBrewLinkReceiver receiver;
  OpenBrewDisplay *view;
  OpenBrewLinkWrite write;
  void *transport;
  OpenBrewLinkState state;
  OpenBrewDisplaySnapshot snapshot;
  OpenBrewLinkMessage pending;
  uint32_t now_ms;
  uint32_t last_state_ms;
  uint32_t request_ms;
  uint32_t last_send_ms;
  uint16_t state_sequence;
  uint16_t next_id;
  bool have_state;
  bool waiting;
  bool sent_request;
} OpenBrewDisplayLink;

void openbrew_display_link_init(OpenBrewDisplayLink *link, OpenBrewLinkWrite write, void *transport);
void openbrew_display_link_attach(OpenBrewDisplayLink *link, OpenBrewDisplay *view);
void openbrew_display_link_action(void *context, OpenBrewDisplayAction action, uint16_t value);
void openbrew_display_link_receive(OpenBrewDisplayLink *link, uint8_t byte, uint32_t now_ms);
void openbrew_display_link_tick(OpenBrewDisplayLink *link, uint32_t now_ms);

#ifdef __cplusplus
}
#endif

#endif
