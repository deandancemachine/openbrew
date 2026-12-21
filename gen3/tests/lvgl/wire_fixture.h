#ifndef OPENBREW_TEST_WIRE_FIXTURE_H
#define OPENBREW_TEST_WIRE_FIXTURE_H

#include "controller_link.h"
#include "display_link.h"
#include <string.h>

typedef struct {
  uint8_t frame[OPENBREW_LINK_MAX_FRAME];
  size_t length;
} Wire;

static bool copy_frame(void *context, const uint8_t *frame, size_t length) {
  Wire *wire = context;
  if (wire->length || length > sizeof(wire->frame)) return false;
  memcpy(wire->frame, frame, length);
  wire->length = length;
  return true;
}

static void to_controller(Wire *wire, OpenBrewControllerLink *controller) {
  for (size_t i = 0; i < wire->length; ++i) openbrew_controller_link_receive(controller, wire->frame[i]);
  wire->length = 0;
}

static void to_display(Wire *wire, OpenBrewDisplayLink *display, uint32_t now) {
  for (size_t i = 0; i < wire->length; ++i) openbrew_display_link_receive(display, wire->frame[i], now);
  wire->length = 0;
}

#endif
