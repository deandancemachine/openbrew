#include "maintenance_sim.h"

bool maintenance_sim_init(MaintenanceSim *sim, uint64_t boot_id,
                          uint32_t run_timeout_ms, uint32_t heartbeat_timeout_ms) {
  if (!boot_id || !run_timeout_ms || !heartbeat_timeout_ms) return false;
  *sim = (MaintenanceSim){
    .session.boot_id = boot_id,
    .run_timeout_ms = run_timeout_ms,
    .heartbeat_timeout_ms = heartbeat_timeout_ms,
  };
  return true;
}

static bool connected(const MaintenanceSim *sim, MaintenanceSession session) {
  return sim->online && session.boot_id == sim->session.boot_id
      && session.generation == sim->session.generation;
}

static void finish(MaintenanceSim *sim, MaintenanceOutcome outcome) {
  if (!sim->active.id) return;
  sim->history[sim->history_next] = (MaintenanceRecord){sim->active, sim->now_ms, outcome};
  sim->history_next = (sim->history_next + 1) % MAINTENANCE_HISTORY_CAPACITY;
  if (sim->history_count < MAINTENANCE_HISTORY_CAPACITY) ++sim->history_count;
  sim->active = (MaintenanceRun){0};
}

static bool permitted(const MaintenanceSim *sim, MaintenanceOperation operation) {
  return (sim->inputs.capabilities & (uint32_t)operation) != 0;
}

static bool blocked(const MaintenanceSim *sim) {
  return !sim->inputs.interlocks_met || sim->inputs.brewing;
}

void maintenance_sim_tick(MaintenanceSim *sim, uint64_t now_ms, MaintenanceInputs inputs) {
  if (now_ms < sim->now_ms) return;
  sim->now_ms = now_ms;
  sim->inputs = inputs;
  const uint64_t heartbeat_age = now_ms - sim->last_heartbeat_ms;
  const bool link_expired = sim->online && heartbeat_age >= sim->heartbeat_timeout_ms;
  if (link_expired) sim->online = false;
  if (!sim->active.id) return;

  const uint64_t run_age = now_ms - sim->active.started_ms;
  /* If both deadlines passed between ticks, use the one overdue for longer. */
  if (run_age >= sim->run_timeout_ms &&
      (!link_expired || run_age - sim->run_timeout_ms > heartbeat_age - sim->heartbeat_timeout_ms))
    finish(sim, MAINTENANCE_TIMED_OUT);
  else if (link_expired) finish(sim, MAINTENANCE_LINK_LOST);
  else if (inputs.fault) finish(sim, MAINTENANCE_FAULTED);
  else if (blocked(sim) || !permitted(sim, sim->active.operation))
    finish(sim, MAINTENANCE_INTERLOCK_LOST);
}

MaintenanceSession maintenance_sim_connect(MaintenanceSim *sim) {
  if (!sim->online) {
    ++sim->session.generation;
    sim->online = true;
    sim->last_heartbeat_ms = sim->now_ms;
    sim->last_request = (MaintenanceRequest){0};
  }
  return sim->session;
}

bool maintenance_sim_heartbeat(MaintenanceSim *sim, MaintenanceSession session) {
  if (!connected(sim, session)) return false;
  sim->last_heartbeat_ms = sim->now_ms;
  return true;
}

void maintenance_sim_disconnect(MaintenanceSim *sim, MaintenanceSession session) {
  if (!connected(sim, session)) return;
  sim->online = false;
  finish(sim, MAINTENANCE_LINK_LOST);
}

static MaintenanceReply apply(MaintenanceSim *sim, MaintenanceRequest request) {
  if (request.command == MAINTENANCE_CANCEL) {
    if (request.operation != MAINTENANCE_NONE || !request.run_id)
      return (MaintenanceReply){.result = MAINTENANCE_INVALID};
    if (request.run_id != sim->active.id)
      return (MaintenanceReply){.result = MAINTENANCE_STALE};
    finish(sim, MAINTENANCE_CANCELLED);
    return (MaintenanceReply){MAINTENANCE_ACCEPTED, request.run_id};
  }

  uint32_t operation = (uint32_t)request.operation;
  if (request.command != MAINTENANCE_START || request.run_id || !operation
      || (operation & (operation - 1)) || (operation & ~(uint32_t)MAINTENANCE_ALL))
    return (MaintenanceReply){.result = MAINTENANCE_INVALID};
  if (sim->active.id || sim->inputs.brewing) return (MaintenanceReply){.result = MAINTENANCE_BUSY};
  if (!permitted(sim, request.operation)) return (MaintenanceReply){.result = MAINTENANCE_UNAVAILABLE};
  if (!sim->inputs.interlocks_met || sim->inputs.fault) return (MaintenanceReply){.result = MAINTENANCE_BLOCKED};

  sim->active = (MaintenanceRun){++sim->last_run_id, request.operation, sim->now_ms, 0};
  return (MaintenanceReply){MAINTENANCE_ACCEPTED, sim->active.id};
}

MaintenanceReply maintenance_sim_request(MaintenanceSim *sim, MaintenanceRequest request) {
  if (!connected(sim, request.session) || !request.sequence)
    return (MaintenanceReply){.result = MAINTENANCE_STALE};
  const MaintenanceRequest *previous = &sim->last_request;
  if (request.sequence <= previous->sequence) {
    if (request.sequence == previous->sequence && request.command == previous->command
        && request.operation == previous->operation && request.run_id == previous->run_id)
      return sim->last_reply;
    return (MaintenanceReply){.result = MAINTENANCE_STALE};
  }
  sim->last_reply = apply(sim, request);
  sim->last_request = request;
  return sim->last_reply;
}

bool maintenance_sim_report(MaintenanceSim *sim, uint64_t run_id, unsigned progress) {
  if (!run_id || run_id != sim->active.id || progress > 100 || progress < sim->active.progress)
    return false;
  sim->active.progress = (uint8_t)progress;
  if (progress == 100) finish(sim, MAINTENANCE_COMPLETED);
  return true;
}

bool maintenance_sim_history(const MaintenanceSim *sim, size_t index, MaintenanceRecord *record) {
  if (index >= sim->history_count) return false;
  const size_t slot = (sim->history_next + MAINTENANCE_HISTORY_CAPACITY - 1 - index)
                      % MAINTENANCE_HISTORY_CAPACITY;
  *record = sim->history[slot];
  return true;
}
