#include "profile_sim.h"
#include <math.h>

typedef enum { INSTANT, EASE_OUT, EASE_IN_OUT } Curve;

typedef struct {
  ProfileSimStage stage;
  ProfileSimMode mode;
  float start;
  float end;
  float limit;
  Curve curve;
  uint32_t slope_ms;
  bool timed;
  uint32_t duration_ms;
  uint16_t pressure_above_mbar;
  uint16_t pressure_below_mbar;
  uint16_t weight_above_deci_g;
  float water_ml;
} Phase;

typedef struct {
  uint16_t temperature_centi_c;
  uint16_t weight_deci_g;
  const Phase *phases;
  size_t count;
} Recipe;

/* Archived defaults and phase builder at 3b19e86. The optional basket
 * prefill is disabled by default. Ramps and zero-time transitions retain
 * their position in the archived phase sequence. */
static const Phase classic[] = {
  {SIM_PREINFUSION, SIM_FLOW, .end = 3, .limit = 4, .timed = true, .duration_ms = 20000,
   .pressure_above_mbar = 4000, .weight_above_deci_g = 40, .water_ml = 600},
  {SIM_SOAK, SIM_RELEASE, .timed = true, .duration_ms = 30000,
   .pressure_below_mbar = 2000, .weight_above_deci_g = 40},
  {SIM_RAMP, SIM_PRESSURE, .end = 7.5f, .curve = EASE_OUT, .slope_ms = 5000,
   .timed = true, .duration_ms = 5000},
  {SIM_TRANSITION, SIM_PRESSURE, .start = 7.5f, .end = 6, .limit = 3, .curve = EASE_IN_OUT,
   .slope_ms = 4000, .timed = true, .duration_ms = 4000},
  {SIM_EXTRACTION, SIM_FLOW, .start = 2.5f, .end = 1, .limit = 6, .curve = EASE_IN_OUT, .slope_ms = 15000},
};

static const Phase londinium[] = {
  {SIM_PREINFUSION, SIM_FLOW, .end = 9, .limit = 4, .timed = true, .duration_ms = 10000,
   .pressure_above_mbar = 4000, .water_ml = 650},
  {SIM_SOAK, SIM_RELEASE, .timed = true, .duration_ms = 10000, .pressure_below_mbar = 700},
  {SIM_RAMP, SIM_PRESSURE, .end = 9, .curve = EASE_OUT, .slope_ms = 1000,
   .timed = true, .duration_ms = 1000},
  {SIM_HOLD, SIM_PRESSURE, .end = 9, .limit = 3, .timed = true, .duration_ms = 4000},
  {SIM_TRANSITION, SIM_PRESSURE, .end = 9, .limit = 3, .timed = true},
  {SIM_EXTRACTION, SIM_PRESSURE, .start = 9, .end = 3, .limit = 3, .curve = EASE_IN_OUT, .slope_ms = 20000},
};

static const Phase adaptive[] = {
  {SIM_PREINFUSION, SIM_FLOW, .end = 7, .limit = 3, .timed = true, .duration_ms = 20000,
   .pressure_above_mbar = 3000, .water_ml = 600},
  {SIM_SOAK, SIM_PRESSURE, .end = 3, .limit = 2.5f, .timed = true, .duration_ms = 6000},
  {SIM_TRANSITION, SIM_PRESSURE, .end = 9, .curve = EASE_IN_OUT, .slope_ms = 6000,
   .timed = true, .duration_ms = 6000},
  {SIM_EXTRACTION, SIM_FLOW, .end = 2.5f, .limit = 9, .curve = EASE_IN_OUT, .slope_ms = 30000},
};

static const Phase filter[] = {
  {SIM_PREINFUSION, SIM_FLOW, .end = 4, .limit = 1, .timed = true, .duration_ms = 15000,
   .pressure_above_mbar = 1000, .water_ml = 600},
  {SIM_SOAK, SIM_FLOW, .end = 0.2f, .timed = true, .duration_ms = 90000, .weight_above_deci_g = 450},
  {SIM_TRANSITION, SIM_FLOW, .start = 0.2f, .end = 3, .limit = 9, .curve = EASE_IN_OUT,
   .slope_ms = 10000, .timed = true, .duration_ms = 10000},
  {SIM_EXTRACTION, SIM_FLOW, .start = 3, .end = 3, .limit = 9, .curve = EASE_IN_OUT, .slope_ms = 5000},
};

static const Phase blooming[] = {
  {SIM_PREINFUSION, SIM_FLOW, .end = 4, .limit = 7, .timed = true, .duration_ms = 20000,
   .pressure_above_mbar = 7000, .water_ml = 650},
  {SIM_SOAK, SIM_RELEASE, .timed = true, .duration_ms = 30000,
   .pressure_below_mbar = 600, .weight_above_deci_g = 50},
  {SIM_RAMP, SIM_FLOW, .end = 2, .curve = EASE_OUT, .slope_ms = 5000,
   .timed = true, .duration_ms = 5000},
  {SIM_HOLD, SIM_FLOW, .end = 2, .limit = 9, .timed = true, .duration_ms = 1000},
  {SIM_TRANSITION, SIM_FLOW, .end = 2, .limit = 9, .timed = true},
  {SIM_EXTRACTION, SIM_FLOW, .start = 2, .end = 2, .limit = 6, .curve = EASE_IN_OUT, .slope_ms = 15000},
};

#define RECIPE(temp, weight, stages) {temp, weight, stages, sizeof(stages) / sizeof(stages[0])}
static const Recipe recipes[OPENBREW_LINK_PROFILE_COUNT] = {
  [0] = RECIPE(9300, 360, classic),
  [1] = RECIPE(9200, 400, londinium),
  [2] = RECIPE(9500, 360, adaptive),
  [3] = RECIPE(8900, 360, filter),
  [4] = RECIPE(9300, 360, blooming),
};

static void select_recipe(ProfileSim *sim, uint8_t id) {
  sim->state.profile_index = id;
  sim->state.target_temperature_centi_c = recipes[id].temperature_centi_c;
  sim->state.target_weight_deci_g = recipes[id].weight_deci_g;
}

void profile_sim_init(ProfileSim *sim) {
  *sim = (ProfileSim){0};
  select_recipe(sim, 0);
}

bool profile_sim_start(ProfileSim *sim) {
  if (sim->status == SIM_BREWING || sim->status == SIM_STOPPING) return false;
  ++sim->state.shot_id;
  sim->state.elapsed_ms = 0;
  sim->status = SIM_BREWING;
  sim->phase = 0;
  sim->phase_started_ms = 0;
  sim->phase_start = (ProfileSimInput){0};
  sim->input = (ProfileSimInput){0};
  return true;
}

static bool phase_finished(const ProfileSim *sim, const Phase *phase) {
  const ProfileSimInput *in = &sim->input;
  return (phase->timed && sim->state.elapsed_ms - sim->phase_started_ms >= phase->duration_ms)
      || (phase->pressure_above_mbar && in->pressure_mbar > phase->pressure_above_mbar)
      || (phase->pressure_below_mbar && in->pressure_mbar < phase->pressure_below_mbar)
      || (phase->weight_above_deci_g && in->weight_deci_g > phase->weight_above_deci_g)
      || (phase->water_ml > 0 && in->water_ml - sim->phase_start.water_ml >= phase->water_ml);
}

static bool target_weight_reached(const ProfileSim *sim) {
  if (sim->state.elapsed_ms < 1000) return false;
  float flow = sim->input.scale_load_deci_g > 4 ? sim->input.weight_flow_g_s : sim->input.pump_flow_ml_s;
  float remaining_g = ((int)sim->state.target_weight_deci_g - (int)sim->input.weight_deci_g) / 10.0f;
  return flow == 0 ? remaining_g == 0 : remaining_g / flow < 0.5f;
}

void profile_sim_step(ProfileSim *sim, uint32_t elapsed_ms, ProfileSimInput input) {
  if (sim->status == SIM_STOPPING) {
    sim->status = SIM_STOPPED;
    return;
  }
  if (sim->status != SIM_BREWING || elapsed_ms < sim->state.elapsed_ms) return;
  sim->state.elapsed_ms = elapsed_ms;
  sim->input = input;
  const Recipe *recipe = &recipes[sim->state.profile_index];
  if (target_weight_reached(sim)) {
    sim->status = SIM_COMPLETE;
    return;
  }
  while (sim->phase < recipe->count && phase_finished(sim, &recipe->phases[sim->phase])) {
    ++sim->phase;
    sim->phase_started_ms = elapsed_ms;
    sim->phase_start = input;
  }
  if (sim->phase == recipe->count) sim->status = SIM_COMPLETE;
}

static float phase_target(const ProfileSim *sim, const Phase *phase) {
  if (phase->slope_ms == 0 || phase->curve == INSTANT) return phase->end;
  const float elapsed = (float)(sim->state.elapsed_ms - sim->phase_started_ms);
  float progress = fminf(1, elapsed / phase->slope_ms);
  if (phase->curve == EASE_OUT) progress = 1 - powf(1 - progress, 1.675f);
  if (phase->curve == EASE_IN_OUT) progress = (1 - cosf(progress * 3.14159265358979323846f)) / 2;
  float start = phase->start;
  if (start == 0)
    start = phase->mode == SIM_PRESSURE ? sim->phase_start.pressure_mbar / 1000.0f
                                       : sim->phase_start.pump_flow_ml_s;
  /* Archived targets were rounded to a tenth of a bar or ml/s. */
  return roundf((start + (phase->end - start) * progress) * 10) / 10;
}

bool profile_sim_reference(const ProfileSim *sim, ProfileSimReference *reference) {
  if (sim->status != SIM_BREWING) return false;
  const Phase *phase = &recipes[sim->state.profile_index].phases[sim->phase];
  *reference = (ProfileSimReference){phase->stage, phase->mode, phase_target(sim, phase), phase->limit};
  return true;
}

void profile_sim_sample(void *context, OpenBrewLinkState *state) {
  const ProfileSim *sim = context;
  *state = sim->state;
  if (sim->status == SIM_STOPPING) {
    state->flags = OPENBREW_LINK_BREWING | OPENBREW_LINK_STOPPING;
    return;
  }
  ProfileSimReference reference;
  if (!profile_sim_reference(sim, &reference)) return;
  state->flags = OPENBREW_LINK_BREWING | OPENBREW_LINK_EXPECTED_TEMP
               | OPENBREW_LINK_PRESSURE_VALID | OPENBREW_LINK_WEIGHT_VALID;
  state->pressure_mbar = sim->input.pressure_mbar;
  state->weight_deci_g = sim->input.weight_deci_g;
  state->expected_temperature_centi_c = (int16_t)state->target_temperature_centi_c;
  if (reference.mode == SIM_PRESSURE) {
    state->flags |= OPENBREW_LINK_EXPECTED_PRESSURE;
    state->expected_pressure_mbar = (uint16_t)lroundf(reference.target * 1000);
  }
}

OpenBrewLinkResult profile_sim_apply(void *context, OpenBrewLinkOperation operation,
                                    uint16_t value, uint32_t shot_id) {
  ProfileSim *sim = context;
  if (shot_id != sim->state.shot_id) return OPENBREW_LINK_REJECTED;
  if (operation == OPENBREW_LINK_STOP) {
    if (value || (sim->status != SIM_BREWING && sim->status != SIM_STOPPING))
      return OPENBREW_LINK_REJECTED;
    sim->status = SIM_STOPPING;
    return OPENBREW_LINK_APPLIED;
  }
  if (sim->status == SIM_BREWING || sim->status == SIM_STOPPING) return OPENBREW_LINK_BUSY;

  switch (operation) {
    case OPENBREW_LINK_SELECT_PROFILE:
      if (value >= OPENBREW_LINK_PROFILE_COUNT) return OPENBREW_LINK_REJECTED;
      select_recipe(sim, (uint8_t)value);
      return OPENBREW_LINK_APPLIED;
    case OPENBREW_LINK_SET_TEMPERATURE:
      if (value == 0 || value > INT16_MAX) return OPENBREW_LINK_REJECTED;
      sim->state.target_temperature_centi_c = value;
      return OPENBREW_LINK_APPLIED;
    case OPENBREW_LINK_SET_WEIGHT:
      if (value == 0) return OPENBREW_LINK_REJECTED;
      sim->state.target_weight_deci_g = value;
      return OPENBREW_LINK_APPLIED;
    default:
      return OPENBREW_LINK_REJECTED;
  }
}
