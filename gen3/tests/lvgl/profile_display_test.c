#include "profile_sim.h"
#include "view_fixture.h"
#include "wire_fixture.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { WIDTH = 800, HEIGHT = 480, LONDINIUM = 1, ADAPTIVE = 2, STOP_RETRY_MS = 150 };
static lv_color32_t framebuffer[WIDTH * HEIGHT];

typedef struct {
  ProfileSim sim;
  unsigned stop_calls;
} TestMachine;

typedef struct {
  TestMachine machine;
  OpenBrewControllerLink controller;
  OpenBrewDisplayLink display;
  Wire to_machine;
  Wire to_screen;
  lv_obj_t *screen;
  lv_indev_t *pointer;
  uint32_t transport_ms;
  uint32_t recipe_ms;
} Fixture;

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels) {
  (void)area;
  (void)pixels;
  lv_display_flush_ready(display);
}

static void sample(void *context, OpenBrewLinkState *state) {
  TestMachine *machine = context;
  profile_sim_sample(&machine->sim, state);
}

static OpenBrewLinkResult apply(void *context, OpenBrewLinkOperation operation,
                               uint16_t value, uint32_t shot_id) {
  TestMachine *machine = context;
  if (operation == OPENBREW_LINK_STOP) ++machine->stop_calls;
  return profile_sim_apply(&machine->sim, operation, value, shot_id);
}

static OpenBrewLinkMessage decode(const Wire *wire) {
  OpenBrewLinkReceiver receiver = {0};
  OpenBrewLinkMessage message = {0};
  assert(wire->length > 0);
  for (size_t i = 0; i < wire->length; ++i) {
    const bool complete = openbrew_link_receive(&receiver, wire->frame[i], &message);
    assert(complete == (i + 1 == wire->length));
  }
  return message;
}

static void receive_state(Fixture *fixture) {
  assert(fixture->to_screen.length > 0);
  to_display(&fixture->to_screen, &fixture->display, fixture->transport_ms);
  lv_refr_now(lv_obj_get_display(fixture->screen));
}

static void send_periodic_state(Fixture *fixture) {
  fixture->transport_ms += OPENBREW_LINK_STATE_PERIOD_MS;
  openbrew_controller_link_tick(&fixture->controller, fixture->transport_ms);
  receive_state(fixture);
}

static void tap_center(Fixture *fixture, lv_obj_t *object) {
  assert(object);
  lv_area_t bounds;
  lv_obj_update_layout(fixture->screen);
  lv_obj_get_coords(object, &bounds);
  tap(fixture->pointer, (bounds.x1 + bounds.x2) / 2, (bounds.y1 + bounds.y2) / 2);
}

static void assert_settings(Fixture *fixture, lv_obj_t *dropdown, uint16_t profile,
                            const char *temperature, const char *weight) {
  assert(fixture->display.snapshot.profile_index == profile);
  assert(lv_dropdown_get_selected(dropdown) == profile);
  assert(find_visible_label(fixture->screen, temperature));
  assert(find_visible_label(fixture->screen, weight));
}

static void select_adaptive(Fixture *fixture) {
  lv_obj_t *dropdown = find_widget(fixture->screen, &lv_dropdown_class);
  assert(dropdown && lv_dropdown_get_option_index(dropdown, "Adaptive") == ADAPTIVE);
  assert_settings(fixture, dropdown, LONDINIUM, "92.0 °C", "40.0 g");

  tap_center(fixture, dropdown);
  assert(lv_dropdown_is_open(dropdown));
  lv_obj_t *list = lv_dropdown_get_list(dropdown);
  lv_obj_t *label = lv_obj_get_child_by_type(list, 0, &lv_label_class);
  assert(label);
  const char *options = lv_label_get_text(label);
  const char *adaptive = strstr(options, "Adaptive");
  assert(adaptive);
  lv_point_t option;
  lv_area_t bounds;
  lv_obj_update_layout(fixture->screen);
  lv_label_get_letter_pos(label, (uint32_t)(adaptive - options), &option);
  lv_obj_get_coords(label, &bounds);
  const lv_font_t *font = lv_obj_get_style_text_font(label, LV_PART_MAIN);
  tap(fixture->pointer, bounds.x1 + option.x + 3,
      bounds.y1 + option.y + lv_font_get_line_height(font) / 2);

  OpenBrewLinkMessage request = decode(&fixture->to_machine);
  assert(request.type == OPENBREW_LINK_REQUEST);
  assert(request.data.request.operation == OPENBREW_LINK_SELECT_PROFILE);
  assert(request.data.request.value == ADAPTIVE);
  assert(fixture->display.snapshot.settings_pending);
  assert_settings(fixture, dropdown, LONDINIUM, "92.0 °C", "40.0 g");

  to_controller(&fixture->to_machine, &fixture->controller);
  assert(fixture->machine.sim.state.profile_index == ADAPTIVE);
  openbrew_controller_link_tick(&fixture->controller, ++fixture->transport_ms);
  assert_settings(fixture, dropdown, LONDINIUM, "92.0 °C", "40.0 g");
  receive_state(fixture);
  assert(!fixture->display.snapshot.settings_pending);
  assert_settings(fixture, dropdown, ADAPTIVE, "95.0 °C", "36.0 g");
}

static int32_t reference_point(Fixture *fixture, const char *trace, uint32_t second) {
  lv_obj_t *label = find_visible_label(fixture->screen, trace);
  assert(label);
  /* Each trace row is a label, live readout, and chart. */
  lv_obj_t *chart = lv_obj_get_sibling(label, 2);
  assert(chart && lv_obj_check_type(chart, &lv_chart_class));
  assert(second < lv_chart_get_point_count(chart));
  lv_chart_series_t *live = lv_chart_get_series_next(chart, NULL);
  assert(live);
  lv_chart_series_t *reference = lv_chart_get_series_next(chart, live);
  assert(reference);
  return lv_chart_get_series_y_array(chart, reference)[second];
}

static void check_adaptive_references(Fixture *fixture) {
  assert(profile_sim_start(&fixture->machine.sim));
  fixture->recipe_ms = 250;
  profile_sim_step(&fixture->machine.sim, fixture->recipe_ms,
                   (ProfileSimInput){.pressure_mbar = 2900});
  send_periodic_state(fixture);
  assert(find_visible_label(fixture->screen, "Adaptive  /  0 s"));
  assert(!fixture->display.snapshot.expected_pressure_valid);
  assert(!fixture->display.snapshot.expected_weight_valid);
  assert(reference_point(fixture, "Brew pressure", 0) == LV_CHART_POINT_NONE);
  assert(reference_point(fixture, "Weight", 0) == LV_CHART_POINT_NONE);

  fixture->recipe_ms = 1250;
  profile_sim_step(&fixture->machine.sim, fixture->recipe_ms,
                   (ProfileSimInput){.pressure_mbar = 3001});
  send_periodic_state(fixture);
  assert(find_visible_label(fixture->screen, "Adaptive  /  1 s"));
  assert(fixture->display.snapshot.expected_pressure_valid);
  assert(fixture->display.snapshot.expected_pressure_mbar == 3000);
  assert(!fixture->display.snapshot.expected_weight_valid);
  assert(reference_point(fixture, "Brew pressure", 0) == LV_CHART_POINT_NONE);
  assert(reference_point(fixture, "Brew pressure", 1) == 3000);
  assert(reference_point(fixture, "Weight", 0) == LV_CHART_POINT_NONE);
  assert(reference_point(fixture, "Weight", 1) == LV_CHART_POINT_NONE);
}

static void stop_with_lost_reply(Fixture *fixture) {
  lv_obj_t *label = find_visible_label(fixture->screen, "Stop brew");
  assert(label);
  tap_center(fixture, lv_obj_get_parent(label));
  assert(find_visible_label(fixture->screen, "Stop requested"));
  const Wire first = fixture->to_machine;
  const OpenBrewLinkMessage stop = decode(&first);
  assert(stop.type == OPENBREW_LINK_REQUEST && stop.data.request.operation == OPENBREW_LINK_STOP);
  assert(stop.data.request.shot_id == fixture->machine.sim.state.shot_id);
  const uint32_t first_send_ms = fixture->transport_ms;

  to_controller(&fixture->to_machine, &fixture->controller);
  openbrew_controller_link_tick(&fixture->controller, ++fixture->transport_ms);
  assert(fixture->machine.stop_calls == 1 && fixture->machine.sim.status == SIM_STOPPING);
  const OpenBrewLinkMessage dropped = decode(&fixture->to_screen);
  assert(dropped.type == OPENBREW_LINK_STATE && dropped.data.state.last_result == OPENBREW_LINK_APPLIED);
  fixture->to_screen.length = 0;

  fixture->transport_ms = first_send_ms + STOP_RETRY_MS - 1;
  openbrew_display_link_tick(&fixture->display, fixture->transport_ms);
  assert(fixture->to_machine.length == 0 && fixture->display.waiting);
  assert(find_visible_label(fixture->screen, "Stop requested"));
  openbrew_display_link_tick(&fixture->display, ++fixture->transport_ms);
  const OpenBrewLinkMessage retry = decode(&fixture->to_machine);
  assert(retry.type == OPENBREW_LINK_REQUEST && retry.sequence == stop.sequence);
  assert(fixture->to_machine.length == first.length);
  assert(memcmp(fixture->to_machine.frame, first.frame, first.length) == 0);
  to_controller(&fixture->to_machine, &fixture->controller);
  assert(fixture->machine.stop_calls == 1);

  openbrew_controller_link_tick(&fixture->controller, fixture->transport_ms);
  receive_state(fixture);
  assert(!fixture->display.waiting && fixture->display.snapshot.stop_pending);
  assert(fixture->display.snapshot.brewing);
  assert(find_visible_label(fixture->screen, "Stop requested"));

  /* Transport retries have left recipe time at the last sampled second. */
  assert(fixture->machine.sim.state.elapsed_ms == fixture->recipe_ms);
  fixture->recipe_ms += 1000;
  profile_sim_step(&fixture->machine.sim, fixture->recipe_ms, (ProfileSimInput){0});
  assert(fixture->machine.sim.status == SIM_STOPPED);
  assert(find_visible_label(fixture->screen, "Stop requested"));
  send_periodic_state(fixture);
  assert(!fixture->display.snapshot.brewing && !fixture->display.snapshot.stop_pending);
  assert(fixture->machine.stop_calls == 1);
  assert(!find_visible_label(fixture->screen, "Stop requested"));
  assert(find_visible_label(fixture->screen, "Shot ended"));
  assert(find_visible_label(fixture->screen, "Done"));
}

int main(void) {
  lv_init();
  lv_display_t *panel = lv_display_create(WIDTH, HEIGHT);
  assert(panel);
  lv_display_set_color_format(panel, LV_COLOR_FORMAT_XRGB8888);
  lv_display_set_buffers(panel, framebuffer, NULL, sizeof(framebuffer), LV_DISPLAY_RENDER_MODE_FULL);
  lv_display_set_flush_cb(panel, flush);

  Fixture fixture = {.screen = lv_screen_active(), .pointer = create_pointer(), .transport_ms = 1000};
  profile_sim_init(&fixture.machine.sim);
  assert(profile_sim_apply(&fixture.machine.sim, OPENBREW_LINK_SELECT_PROFILE, LONDINIUM, 0)
         == OPENBREW_LINK_APPLIED);
  openbrew_controller_link_init(&fixture.controller, 42, copy_frame, &fixture.to_screen,
                                sample, apply, &fixture.machine);
  openbrew_display_link_init(&fixture.display, copy_frame, &fixture.to_machine);
  OpenBrewDisplay *view = openbrew_display_create(fixture.screen, openbrew_display_link_action, &fixture.display);
  assert(view);
  openbrew_display_link_attach(&fixture.display, view);
  openbrew_controller_link_tick(&fixture.controller, fixture.transport_ms);
  receive_state(&fixture);

  select_adaptive(&fixture);
  check_adaptive_references(&fixture);
  stop_with_lost_reply(&fixture);

  lv_indev_delete(fixture.pointer);
  lv_display_delete(panel);
  puts("OpenBrew LVGL profile, chart references, and Stop retry passed");
}
