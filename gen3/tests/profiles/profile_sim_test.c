#include "controller_link.h"
#include "openbrew_display.h"
#include "profile_sim.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void expect_phase(ProfileSim *sim, ProfileSimStage stage, ProfileSimMode mode,
                         float target, float limit) {
  ProfileSimReference ref;
  assert(profile_sim_reference(sim, &ref));
  assert(ref.stage == stage && ref.mode == mode);
  assert(fabsf(ref.target - target) < 0.001f && fabsf(ref.limit - limit) < 0.001f);

  OpenBrewLinkState state;
  profile_sim_sample(sim, &state);
  assert(state.flags & OPENBREW_LINK_BREWING);
  assert(state.flags & OPENBREW_LINK_EXPECTED_TEMP);
  assert(state.expected_temperature_centi_c == (int16_t)sim->state.target_temperature_centi_c);
  assert(!(state.flags & OPENBREW_LINK_EXPECTED_WEIGHT));
  if (mode == SIM_PRESSURE) {
    assert(state.flags & OPENBREW_LINK_EXPECTED_PRESSURE);
    assert(state.expected_pressure_mbar == (uint16_t)lroundf(target * 1000));
  } else {
    assert(!(state.flags & OPENBREW_LINK_EXPECTED_PRESSURE));
  }
}

static void complete(ProfileSim *sim, uint16_t weight) {
  profile_sim_step(sim, sim->state.elapsed_ms + 1, (ProfileSimInput){.weight_deci_g = weight});
  assert(sim->status == SIM_COMPLETE);
  OpenBrewLinkState state;
  profile_sim_sample(sim, &state);
  assert(state.flags == 0);
}

static ProfileSim start(uint16_t id) {
  ProfileSim sim;
  profile_sim_init(&sim);
  assert(profile_sim_apply(&sim, OPENBREW_LINK_SELECT_PROFILE, id, 0) == OPENBREW_LINK_APPLIED);
  assert(profile_sim_start(&sim));
  return sim;
}

static void test_classic(void) {
  ProfileSim sim = start(0);
  ProfileSimInput in = {.pressure_mbar = 4000, .weight_deci_g = 40};
  profile_sim_step(&sim, 100, in);
  expect_phase(&sim, SIM_PREINFUSION, SIM_FLOW, 3, 4);
  in.pressure_mbar = 4001;
  profile_sim_step(&sim, 101, in);
  expect_phase(&sim, SIM_SOAK, SIM_RELEASE, 0, 0);
  in.pressure_mbar = 2000;
  profile_sim_step(&sim, 102, in);
  expect_phase(&sim, SIM_SOAK, SIM_RELEASE, 0, 0);
  in.pressure_mbar = 1999;
  profile_sim_step(&sim, 103, in);
  expect_phase(&sim, SIM_RAMP, SIM_PRESSURE, 2, 0);
  profile_sim_step(&sim, 2603, in);
  expect_phase(&sim, SIM_RAMP, SIM_PRESSURE, 5.8f, 0);
  profile_sim_step(&sim, 5103, in);
  expect_phase(&sim, SIM_TRANSITION, SIM_PRESSURE, 7.5f, 3);
  profile_sim_step(&sim, 6103, in);
  expect_phase(&sim, SIM_TRANSITION, SIM_PRESSURE, 7.3f, 3);
  profile_sim_step(&sim, 9103, in);
  expect_phase(&sim, SIM_EXTRACTION, SIM_FLOW, 2.5f, 6);
  profile_sim_step(&sim, 24103, in);
  expect_phase(&sim, SIM_EXTRACTION, SIM_FLOW, 1, 6);
  complete(&sim, 360);
}

static void test_londinium(void) {
  ProfileSim sim = start(1);
  ProfileSimInput in = {.pressure_mbar = 700};
  profile_sim_step(&sim, 9999, in);
  expect_phase(&sim, SIM_PREINFUSION, SIM_FLOW, 9, 4);
  profile_sim_step(&sim, 10000, in);
  expect_phase(&sim, SIM_SOAK, SIM_RELEASE, 0, 0);
  in.pressure_mbar = 699;
  profile_sim_step(&sim, 10001, in);
  expect_phase(&sim, SIM_RAMP, SIM_PRESSURE, 0.7f, 0);
  profile_sim_step(&sim, 11001, in);
  expect_phase(&sim, SIM_HOLD, SIM_PRESSURE, 9, 3);
  profile_sim_step(&sim, 15000, in);
  expect_phase(&sim, SIM_HOLD, SIM_PRESSURE, 9, 3);
  profile_sim_step(&sim, 15001, in);
  expect_phase(&sim, SIM_EXTRACTION, SIM_PRESSURE, 9, 3);
  profile_sim_step(&sim, 25001, in);
  expect_phase(&sim, SIM_EXTRACTION, SIM_PRESSURE, 6, 3);
  profile_sim_step(&sim, 40001, in);
  expect_phase(&sim, SIM_EXTRACTION, SIM_PRESSURE, 3, 3);
  complete(&sim, 400);
}

static void test_adaptive(void) {
  ProfileSim sim = start(2);
  ProfileSimInput in = {.pressure_mbar = 3000, .water_ml = 599};
  profile_sim_step(&sim, 999, in);
  expect_phase(&sim, SIM_PREINFUSION, SIM_FLOW, 7, 3);
  in.water_ml = 600;
  profile_sim_step(&sim, 1000, in);
  expect_phase(&sim, SIM_SOAK, SIM_PRESSURE, 3, 2.5f);
  in.pressure_mbar = 4000;
  profile_sim_step(&sim, 7000, in);
  expect_phase(&sim, SIM_TRANSITION, SIM_PRESSURE, 4, 0);
  profile_sim_step(&sim, 8500, in);
  expect_phase(&sim, SIM_TRANSITION, SIM_PRESSURE, 4.7f, 0);
  in.pump_flow_ml_s = 1;
  profile_sim_step(&sim, 13000, in);
  expect_phase(&sim, SIM_EXTRACTION, SIM_FLOW, 1, 9);
  profile_sim_step(&sim, 43000, in);
  expect_phase(&sim, SIM_EXTRACTION, SIM_FLOW, 2.5f, 9);
  complete(&sim, 360);
}

static void test_filter(void) {
  ProfileSim sim = start(3);
  ProfileSimInput in = {.pressure_mbar = 1000};
  profile_sim_step(&sim, 14999, in);
  expect_phase(&sim, SIM_PREINFUSION, SIM_FLOW, 4, 1);
  profile_sim_step(&sim, 15000, in);
  expect_phase(&sim, SIM_SOAK, SIM_FLOW, 0.2f, 0);
  profile_sim_step(&sim, 104999, in);
  expect_phase(&sim, SIM_SOAK, SIM_FLOW, 0.2f, 0);
  profile_sim_step(&sim, 105000, in);
  expect_phase(&sim, SIM_TRANSITION, SIM_FLOW, 0.2f, 9);
  profile_sim_step(&sim, 110000, in);
  expect_phase(&sim, SIM_TRANSITION, SIM_FLOW, 1.6f, 9);
  profile_sim_step(&sim, 115000, in);
  expect_phase(&sim, SIM_EXTRACTION, SIM_FLOW, 3, 9);
  complete(&sim, 360);

  assert(profile_sim_apply(&sim, OPENBREW_LINK_SET_WEIGHT, 500, sim.state.shot_id) == OPENBREW_LINK_APPLIED);
  assert(profile_sim_start(&sim));
  profile_sim_step(&sim, 15000, in);
  in.weight_deci_g = 450;
  profile_sim_step(&sim, 15001, in);
  expect_phase(&sim, SIM_SOAK, SIM_FLOW, 0.2f, 0);
  ++in.weight_deci_g;
  profile_sim_step(&sim, 15002, in);
  expect_phase(&sim, SIM_TRANSITION, SIM_FLOW, 0.2f, 9);
}

static void test_blooming(void) {
  ProfileSim sim = start(4);
  ProfileSimInput in = {.pressure_mbar = 7000, .water_ml = 649, .pump_flow_ml_s = 0.5f};
  profile_sim_step(&sim, 100, in);
  expect_phase(&sim, SIM_PREINFUSION, SIM_FLOW, 4, 7);
  in.water_ml = 650;
  in.weight_deci_g = 50;
  profile_sim_step(&sim, 101, in);
  expect_phase(&sim, SIM_SOAK, SIM_RELEASE, 0, 0);
  ++in.weight_deci_g;
  profile_sim_step(&sim, 103, in);
  expect_phase(&sim, SIM_RAMP, SIM_FLOW, 0.5f, 0);
  profile_sim_step(&sim, 2603, in);
  expect_phase(&sim, SIM_RAMP, SIM_FLOW, 1.5f, 0);
  profile_sim_step(&sim, 5103, in);
  expect_phase(&sim, SIM_HOLD, SIM_FLOW, 2, 9);
  profile_sim_step(&sim, 6103, in);
  expect_phase(&sim, SIM_EXTRACTION, SIM_FLOW, 2, 6);
  complete(&sim, 360);
}

static void test_predictive_finish(void) {
  ProfileSim sim = start(0);
  ProfileSimInput in = {.weight_deci_g = 358, .scale_load_deci_g = 5,
                        .weight_flow_g_s = 0.4f, .pump_flow_ml_s = 10};
  profile_sim_step(&sim, 999, in);
  assert(sim.status == SIM_BREWING); /* Archived one-second minimum. */
  profile_sim_step(&sim, 1000, in);
  assert(sim.status == SIM_BREWING); /* Strict half-second limit, using scale. */
  in.scale_load_deci_g = 4;
  profile_sim_step(&sim, 1001, in);
  assert(sim.status == SIM_COMPLETE); /* Falls back to the supplied pump flow. */
}

static void test_ids_and_stop(void) {
  static const char *const names[] = {"IUIUIU Classic", "Londinium", "Adaptive", "Filter 2.1", "Blooming espresso"};
  static const uint16_t temperatures[] = {9300, 9200, 9500, 8900, 9300};
  static const uint16_t weights[] = {360, 400, 360, 360, 360};
  assert(OPENBREW_PROFILE_COUNT == sizeof(names) / sizeof(names[0]));
  assert(OPENBREW_LINK_PROFILE_COUNT == sizeof(names) / sizeof(names[0]));
  for (uint16_t id = 0; id < OPENBREW_LINK_PROFILE_COUNT; ++id) {
    ProfileSim sim = start(id);
    assert(strcmp(openbrew_display_profiles[id].name, names[id]) == 0);
    assert(openbrew_display_profiles[id].temperature_centi_c == temperatures[id]);
    assert(openbrew_display_profiles[id].weight_deci_g == weights[id]);
    assert(sim.state.profile_index == id && sim.state.target_temperature_centi_c == temperatures[id]);
    assert(sim.state.target_weight_deci_g == weights[id]);
    assert(profile_sim_apply(&sim, OPENBREW_LINK_STOP, 0, sim.state.shot_id) == OPENBREW_LINK_APPLIED);
    assert(!profile_sim_start(&sim));
    ProfileSimReference ref;
    assert(!profile_sim_reference(&sim, &ref));
    profile_sim_step(&sim, 10000, (ProfileSimInput){.weight_deci_g = weights[id]});
    assert(sim.status == SIM_STOPPED);
    profile_sim_step(&sim, 20000, (ProfileSimInput){0});
    assert(sim.status == SIM_STOPPED);
    assert(profile_sim_start(&sim) && sim.state.shot_id == 2 && sim.phase == 0);
  }
}

static bool capture_state(void *context, const uint8_t *frame, size_t length) {
  OpenBrewLinkReceiver rx = {0};
  OpenBrewLinkMessage message;
  for (size_t i = 0; i < length; ++i) {
    if (!openbrew_link_receive(&rx, frame[i], &message)) continue;
    assert(message.type == OPENBREW_LINK_STATE);
    *(OpenBrewLinkState *)context = message.data.state;
    return true;
  }
  return false;
}

static void send_request(OpenBrewControllerLink *link, uint16_t seq, uint32_t shot_id,
                         OpenBrewLinkOperation op, uint16_t value, uint32_t now_ms) {
  OpenBrewLinkMessage message = {
    .type = OPENBREW_LINK_REQUEST, .sequence = seq,
    .data.request = {link->boot_id, shot_id, op, value},
  };
  uint8_t frame[OPENBREW_LINK_MAX_FRAME];
  size_t length = openbrew_link_encode(&message, frame, sizeof(frame));
  assert(length > 0);
  for (size_t i = 0; i < length; ++i) openbrew_controller_link_receive(link, frame[i]);
  openbrew_controller_link_tick(link, now_ms);
}

static void test_link(void) {
  ProfileSim sim;
  profile_sim_init(&sim);
  OpenBrewControllerLink link;
  OpenBrewLinkState received = {0};
  openbrew_controller_link_init(&link, 42, capture_state, &received, profile_sim_sample, profile_sim_apply, &sim);
  openbrew_controller_link_tick(&link, 0);
  assert(received.boot_id == 42 && received.shot_id == 0);
  send_request(&link, 1, 0, OPENBREW_LINK_SELECT_PROFILE, 5, 1);
  assert(received.last_result == OPENBREW_LINK_REJECTED && received.profile_index == 0);
  send_request(&link, 2, 0, OPENBREW_LINK_SELECT_PROFILE, 2, 2);
  assert(received.last_result == OPENBREW_LINK_APPLIED && received.profile_index == 2);
  assert(received.target_temperature_centi_c == 9500 && received.target_weight_deci_g == 360);
  send_request(&link, 3, 0, OPENBREW_LINK_SET_TEMPERATURE, 9400, 3);
  assert(received.last_result == OPENBREW_LINK_APPLIED && received.target_temperature_centi_c == 9400);
  send_request(&link, 4, 0, OPENBREW_LINK_SET_WEIGHT, 420, 4);
  assert(received.last_result == OPENBREW_LINK_APPLIED && received.target_weight_deci_g == 420);

  assert(profile_sim_start(&sim));
  profile_sim_step(&sim, 100, (ProfileSimInput){.pressure_mbar = 3001});
  openbrew_controller_link_tick(&link, 104);
  assert(received.shot_id == 1 && received.expected_temperature_centi_c == 9400);
  assert(received.flags & OPENBREW_LINK_EXPECTED_PRESSURE);
  assert(received.expected_pressure_mbar == 3000 && !(received.flags & OPENBREW_LINK_EXPECTED_WEIGHT));
  send_request(&link, 5, 1, OPENBREW_LINK_SET_WEIGHT, 430, 105);
  assert(received.last_result == OPENBREW_LINK_BUSY && received.target_weight_deci_g == 420);
  send_request(&link, 6, 0, OPENBREW_LINK_STOP, 0, 106);
  assert(sim.status == SIM_BREWING && !(received.flags & OPENBREW_LINK_STOPPING));
  send_request(&link, 6, 1, OPENBREW_LINK_STOP, 0, 107);
  assert(received.last_result == OPENBREW_LINK_APPLIED && received.flags & OPENBREW_LINK_STOPPING);
  assert(!(received.flags & OPENBREW_LINK_EXPECTED_PRESSURE));
  send_request(&link, 6, 1, OPENBREW_LINK_STOP, 0, 108);
  assert(received.last_result == OPENBREW_LINK_APPLIED && sim.status == SIM_STOPPING);
  profile_sim_step(&sim, 110, (ProfileSimInput){0});
  openbrew_controller_link_tick(&link, 208);
  assert(sim.status == SIM_STOPPED && received.flags == 0);
  send_request(&link, 7, 1, OPENBREW_LINK_STOP, 0, 209);
  assert(received.last_result == OPENBREW_LINK_REJECTED);
}

int main(void) {
  test_ids_and_stop();
  test_classic();
  test_londinium();
  test_adaptive();
  test_filter();
  test_blooming();
  test_predictive_finish();
  test_link();
  puts("OpenBrew simulated recipes and controller requests passed");
}
