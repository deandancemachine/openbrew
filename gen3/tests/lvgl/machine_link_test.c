#include "controller_link.h"
#include "display_link.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
  uint8_t frame[OPENBREW_LINK_MAX_FRAME];
  size_t length;
} Wire;

typedef struct {
  OpenBrewLinkState state;
  unsigned calls;
} Machine;

static bool copy_frame(void *context, const uint8_t *frame, size_t length) {
  Wire *wire = context;
  if (wire->length || length > sizeof(wire->frame)) return false;
  memcpy(wire->frame, frame, length);
  wire->length = length;
  return true;
}

static void sample(void *context, OpenBrewLinkState *state) {
  *state = ((Machine *)context)->state;
}

static OpenBrewLinkResult apply(void *context, OpenBrewLinkOperation operation,
                               uint16_t value, uint32_t shot_id) {
  Machine *machine = context;
  assert(shot_id == machine->state.shot_id);
  ++machine->calls;
  switch (operation) {
    case OPENBREW_LINK_SET_TEMPERATURE:
      if (value < 8000 || value > 10500) return OPENBREW_LINK_REJECTED;
      machine->state.target_temperature_centi_c = value;
      return OPENBREW_LINK_APPLIED;
    case OPENBREW_LINK_SET_WEIGHT:
      machine->state.target_weight_deci_g = value;
      return OPENBREW_LINK_APPLIED;
    case OPENBREW_LINK_SELECT_PROFILE:
      assert(value < OPENBREW_PROFILE_COUNT);
      machine->state.profile_index = (uint8_t)value;
      machine->state.target_temperature_centi_c = openbrew_display_profiles[value].temperature_centi_c;
      machine->state.target_weight_deci_g = openbrew_display_profiles[value].weight_deci_g;
      return OPENBREW_LINK_APPLIED;
    case OPENBREW_LINK_STOP:
      machine->state.flags |= OPENBREW_LINK_STOPPING;
      return OPENBREW_LINK_APPLIED;
  }
  return OPENBREW_LINK_REJECTED;
}

static void to_controller(Wire *wire, OpenBrewControllerLink *controller) {
  for (size_t i = 0; i < wire->length; ++i) openbrew_controller_link_receive(controller, wire->frame[i]);
  wire->length = 0;
}

static void to_display(Wire *wire, OpenBrewDisplayLink *display, uint32_t now) {
  for (size_t i = 0; i < wire->length; ++i) openbrew_display_link_receive(display, wire->frame[i], now);
  wire->length = 0;
}

static void tick(OpenBrewControllerLink *controller, Wire *to_screen,
                 OpenBrewDisplayLink *display, Wire *to_machine, uint32_t now) {
  to_controller(to_machine, controller);
  openbrew_controller_link_tick(controller, now);
  to_display(to_screen, display, now);
  openbrew_display_link_tick(display, now);
}

int main(void) {
  Wire to_screen = {0}, to_machine = {0};
  Machine machine = {.state = {
    .shot_id = 7,
    .flags = OPENBREW_LINK_TEMP_VALID | OPENBREW_LINK_PRESSURE_VALID | OPENBREW_LINK_WATER_VALID,
    .temperature_centi_c = 9295,
    .target_temperature_centi_c = 9300,
    .target_weight_deci_g = 360,
    .water_percent = 72,
  }};
  OpenBrewControllerLink controller;
  OpenBrewDisplayLink display;
  openbrew_controller_link_init(&controller, 42, copy_frame, &to_screen, sample, apply, &machine);
  openbrew_display_link_init(&display, copy_frame, &to_machine);
  openbrew_display_link_action(&display, OPENBREW_SET_TARGET_WEIGHT, 370);
  assert(to_machine.length == 0);
  tick(&controller, &to_screen, &display, &to_machine, 0);
  assert(display.snapshot.connected && display.snapshot.water_percent == 72);
  assert(display.snapshot.temperature_centi_c == 9295);
  assert(!display.snapshot.expected_pressure_valid);

  openbrew_display_link_action(&display, OPENBREW_SET_BREW_TEMPERATURE, 9400);
  assert(display.snapshot.settings_pending && display.snapshot.target_temperature_centi_c == 9300);
  to_controller(&to_machine, &controller);
  openbrew_controller_link_tick(&controller, 1);
  assert(machine.calls == 1 && to_screen.length != 0);
  to_screen.length = 0; /* Drop the first reply. */
  openbrew_display_link_tick(&display, 150);
  assert(to_machine.length != 0);
  tick(&controller, &to_screen, &display, &to_machine, 151);
  assert(machine.calls == 1 && !display.snapshot.settings_pending);
  assert(display.snapshot.target_temperature_centi_c == 9400);

  openbrew_display_link_action(&display, OPENBREW_SET_BREW_TEMPERATURE, 65000);
  tick(&controller, &to_screen, &display, &to_machine, 152);
  assert(display.snapshot.notice == OPENBREW_DISPLAY_NOTICE_REJECTED);
  assert(display.snapshot.target_temperature_centi_c == 9400);

  openbrew_display_link_action(&display, OPENBREW_SET_TARGET_WEIGHT, 380);
  tick(&controller, &to_screen, &display, &to_machine, 153);
  assert(display.snapshot.target_weight_deci_g == 380);
  openbrew_display_link_action(&display, OPENBREW_SELECT_PROFILE, 1);
  tick(&controller, &to_screen, &display, &to_machine, 154);
  assert(display.snapshot.profile_index == 1 && display.snapshot.target_weight_deci_g == 400);
  assert(display.snapshot.target_temperature_centi_c == 9200);

  machine.state.shot_id = 8;
  machine.state.elapsed_ms = 4400;
  machine.state.flags |= OPENBREW_LINK_BREWING | OPENBREW_LINK_EXPECTED_TEMP
                         | OPENBREW_LINK_EXPECTED_WEIGHT | OPENBREW_LINK_EXPECTED_PRESSURE;
  machine.state.expected_temperature_centi_c = 9220;
  machine.state.expected_weight_deci_g = 200;
  machine.state.expected_pressure_mbar = 9000;
  tick(&controller, &to_screen, &display, &to_machine, 260);
  assert(display.snapshot.brewing && display.snapshot.elapsed_ms == 4400);
  assert(display.snapshot.expected_temperature_valid && display.snapshot.expected_temperature_centi_c == 9220);
  assert(display.snapshot.expected_weight_valid && display.snapshot.expected_weight_deci_g == 200);
  assert(display.snapshot.expected_pressure_valid && display.snapshot.expected_pressure_mbar == 9000);

  const unsigned before_stop = machine.calls;
  OpenBrewLinkMessage stale = {
    .type = OPENBREW_LINK_REQUEST,
    .sequence = display.next_id,
    .data.request = {42, 7, OPENBREW_LINK_STOP, 0},
  };
  to_machine.length = openbrew_link_encode(&stale, to_machine.frame, sizeof(to_machine.frame));
  tick(&controller, &to_screen, &display, &to_machine, 261);
  assert(machine.calls == before_stop);

  OpenBrewLinkMessage in_shot = {
    .type = OPENBREW_LINK_REQUEST,
    .sequence = display.next_id,
    .data.request = {42, 8, OPENBREW_LINK_SET_WEIGHT, 0},
  };
  to_machine.length = openbrew_link_encode(&in_shot, to_machine.frame, sizeof(to_machine.frame));
  tick(&controller, &to_screen, &display, &to_machine, 262);
  assert(controller.last_result == OPENBREW_LINK_BUSY && machine.calls == before_stop);

  openbrew_display_link_action(&display, OPENBREW_STOP_BREW, 0);
  assert(display.snapshot.stop_pending);
  tick(&controller, &to_screen, &display, &to_machine, 263);
  assert(machine.calls == before_stop + 1 && !display.waiting && display.snapshot.brewing);
  assert(display.snapshot.stop_pending);
  openbrew_display_link_action(&display, OPENBREW_STOP_BREW, 0);
  assert(to_machine.length == 0);
  machine.state.flags &= (uint16_t)~(OPENBREW_LINK_BREWING | OPENBREW_LINK_STOPPING);
  tick(&controller, &to_screen, &display, &to_machine, 363);
  assert(!display.snapshot.brewing && !display.snapshot.stop_pending);

  openbrew_display_link_tick(&display, 863);
  assert(!display.snapshot.connected);
  openbrew_display_link_action(&display, OPENBREW_SET_TARGET_WEIGHT, 410);
  assert(to_machine.length == 0);
  openbrew_controller_link_init(&controller, 43, copy_frame, &to_screen, sample, apply, &machine);
  tick(&controller, &to_screen, &display, &to_machine, 864);
  openbrew_display_link_action(&display, OPENBREW_SET_TARGET_WEIGHT, 410);
  tick(&controller, &to_screen, &display, &to_machine, 865);
  assert(display.snapshot.connected && display.snapshot.target_weight_deci_g == 410);
  puts("OpenBrew machine link commands, retry, references, and stop passed");
}
