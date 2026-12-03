#ifndef OPENBREW_CONTROLLER_LINK_H
#define OPENBREW_CONTROLLER_LINK_H

#include "machine_link.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Called from the controller task, with the current machine state and targets. */
typedef void (*OpenBrewControllerSample)(void *machine, OpenBrewLinkState *state);
typedef OpenBrewLinkResult (*OpenBrewControllerApply)(void *machine, OpenBrewLinkOperation operation,
                                                     uint16_t value, uint32_t shot_id);

typedef struct {
  OpenBrewLinkReceiver receiver;
  OpenBrewLinkWrite write;
  void *transport;
  OpenBrewControllerSample sample;
  OpenBrewControllerApply apply;
  void *machine;
  uint32_t boot_id;
  uint32_t last_send_ms;
  uint16_t sequence;
  uint16_t next_request_id;
  OpenBrewLinkResult last_result;
  bool sent_state;
  bool report_result;
} OpenBrewControllerLink;

void openbrew_controller_link_init(OpenBrewControllerLink *link, uint32_t boot_id,
                                  OpenBrewLinkWrite write, void *transport,
                                  OpenBrewControllerSample sample, OpenBrewControllerApply apply,
                                  void *machine);
void openbrew_controller_link_receive(OpenBrewControllerLink *link, uint8_t byte);
void openbrew_controller_link_tick(OpenBrewControllerLink *link, uint32_t now_ms);

#ifdef __cplusplus
}
#endif

#endif
