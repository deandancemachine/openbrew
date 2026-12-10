#ifndef OPENBREW_PROFILE_SIM_H
#define OPENBREW_PROFILE_SIM_H

#include "machine_link.h"

typedef enum {
  SIM_PREINFUSION,
  SIM_SOAK,
  SIM_RAMP,
  SIM_HOLD,
  SIM_TRANSITION,
  SIM_EXTRACTION,
} ProfileSimStage;

typedef enum { SIM_RELEASE, SIM_FLOW, SIM_PRESSURE } ProfileSimMode;
typedef enum { SIM_IDLE, SIM_BREWING, SIM_STOPPING, SIM_STOPPED, SIM_COMPLETE } ProfileSimStatus;

/* Fixture values at a sample time. The caller supplies the archived profiler's
 * already-smoothed and predicted inputs, including cumulative shot water. */
typedef struct {
  uint16_t pressure_mbar;
  uint16_t weight_deci_g;
  uint16_t scale_load_deci_g;
  float water_ml;
  float pump_flow_ml_s;
  float weight_flow_g_s;
} ProfileSimInput;

typedef struct {
  ProfileSimStage stage;
  ProfileSimMode mode;
  float target; /* bar for pressure, ml/s for flow */
  float limit;  /* opposite unit from target, zero when absent */
} ProfileSimReference;

typedef struct {
  OpenBrewLinkState state;
  ProfileSimStatus status;
  size_t phase;
  uint32_t phase_started_ms;
  ProfileSimInput phase_start;
  ProfileSimInput input;
} ProfileSim;

void profile_sim_init(ProfileSim *sim);
bool profile_sim_start(ProfileSim *sim);
void profile_sim_step(ProfileSim *sim, uint32_t elapsed_ms, ProfileSimInput input);
bool profile_sim_reference(const ProfileSim *sim, ProfileSimReference *reference);
void profile_sim_sample(void *context, OpenBrewLinkState *state);
OpenBrewLinkResult profile_sim_apply(void *context, OpenBrewLinkOperation operation,
                                    uint16_t value, uint32_t shot_id);

#endif
