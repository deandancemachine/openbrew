#include "maintenance_sim.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>

static const MaintenanceInputs ready = {
  .capabilities = MAINTENANCE_ALL,
  .interlocks_met = true,
};

static MaintenanceSession setup(MaintenanceSim *sim, uint32_t run_ms, uint32_t heartbeat_ms) {
  assert(maintenance_sim_init(sim, 17, run_ms, heartbeat_ms));
  maintenance_sim_tick(sim, 0, ready);
  return maintenance_sim_connect(sim);
}

static MaintenanceRequest start(MaintenanceSession session, uint64_t sequence, MaintenanceOperation op) {
  return (MaintenanceRequest){
    .session = session, .sequence = sequence, .command = MAINTENANCE_START, .operation = op,
  };
}

static MaintenanceRequest cancel(MaintenanceSession session, uint64_t sequence, uint64_t run_id) {
  return (MaintenanceRequest){
    .session = session, .sequence = sequence, .command = MAINTENANCE_CANCEL, .run_id = run_id,
  };
}

static uint64_t accepted_run(MaintenanceSim *sim, MaintenanceRequest request) {
  MaintenanceReply reply = maintenance_sim_request(sim, request);
  assert(reply.result == MAINTENANCE_ACCEPTED && reply.run_id != 0);
  return reply.run_id;
}

static void rejected(MaintenanceSim *sim, MaintenanceRequest request, MaintenanceResult result) {
  MaintenanceReply reply = maintenance_sim_request(sim, request);
  assert(reply.result == result && reply.run_id == 0);
}

static void record_is(const MaintenanceSim *sim, size_t index, uint64_t id, MaintenanceOperation op,
                      unsigned progress, MaintenanceOutcome outcome, uint64_t start_ms, uint64_t end_ms) {
  MaintenanceRecord record;
  assert(maintenance_sim_history(sim, index, &record));
  assert(record.run.id == id && record.run.operation == op);
  assert(record.run.progress == progress && record.outcome == outcome);
  assert(record.run.started_ms == start_ms && record.ended_ms == end_ms);
}

static void test_start_gates(void) {
  MaintenanceSim sim;
  MaintenanceSession session = setup(&sim, 100, 200);
  MaintenanceInputs inputs = {.capabilities = MAINTENANCE_FLUSH};
  maintenance_sim_tick(&sim, 1, inputs);
  rejected(&sim, start(session, 1, MAINTENANCE_DESCALE), MAINTENANCE_UNAVAILABLE);
  rejected(&sim, start(session, 2, MAINTENANCE_FLUSH), MAINTENANCE_BLOCKED);

  inputs.interlocks_met = true;
  inputs.brewing = true;
  maintenance_sim_tick(&sim, 2, inputs);
  rejected(&sim, start(session, 3, MAINTENANCE_FLUSH), MAINTENANCE_BUSY);
  inputs.brewing = false;
  inputs.fault = true;
  maintenance_sim_tick(&sim, 3, inputs);
  rejected(&sim, start(session, 4, MAINTENANCE_FLUSH), MAINTENANCE_BLOCKED);
  inputs.fault = false;
  maintenance_sim_tick(&sim, 4, inputs);
  rejected(&sim, start(session, 5, MAINTENANCE_ALL), MAINTENANCE_INVALID);
  rejected(&sim, start(session, 6, (MaintenanceOperation)(1 << 6)), MAINTENANCE_INVALID);
  assert(sim.active.id == 0 && sim.history_count == 0);
  assert(accepted_run(&sim, start(session, 7, MAINTENANCE_FLUSH)) == 1);
}

static void test_requests_and_cancellation(void) {
  MaintenanceSim sim;
  MaintenanceSession session = setup(&sim, 100, 200);
  MaintenanceRequest flush = start(session, 1, MAINTENANCE_BACKFLUSH);
  uint64_t first = accepted_run(&sim, flush);
  assert(accepted_run(&sim, flush) == first && sim.last_run_id == 1);
  rejected(&sim, start(session, 1, MAINTENANCE_FLUSH), MAINTENANCE_STALE);
  MaintenanceRequest busy = start(session, 2, MAINTENANCE_LED_TEST);
  rejected(&sim, busy, MAINTENANCE_BUSY);
  rejected(&sim, flush, MAINTENANCE_STALE);
  rejected(&sim, cancel(session, 3, first + 1), MAINTENANCE_STALE);

  maintenance_sim_tick(&sim, 20, ready);
  assert(maintenance_sim_report(&sim, first, 55));
  assert(maintenance_sim_report(&sim, first, 55));
  assert(!maintenance_sim_report(&sim, first, 54));
  assert(!maintenance_sim_report(&sim, first, 101));
  assert(sim.active.progress == 55 && sim.history_count == 0);
  MaintenanceRequest stop = cancel(session, 4, first);
  assert(accepted_run(&sim, stop) == first);
  assert(accepted_run(&sim, stop) == first);
  assert(!maintenance_sim_report(&sim, first, 100));
  assert(sim.active.id == 0 && sim.history_count == 1);
  record_is(&sim, 0, first, MAINTENANCE_BACKFLUSH, 55, MAINTENANCE_CANCELLED, 0, 20);

  uint64_t second = accepted_run(&sim, start(session, 5, MAINTENANCE_LED_TEST));
  assert(second > first);
  rejected(&sim, stop, MAINTENANCE_STALE);
  rejected(&sim, cancel(session, 6, first), MAINTENANCE_STALE);
  maintenance_sim_tick(&sim, 30, ready);
  assert(!maintenance_sim_report(&sim, first, 100));
  assert(maintenance_sim_report(&sim, second, 100));
  assert(!maintenance_sim_report(&sim, second, 100));
  assert(sim.active.id == 0 && sim.history_count == 2);
  record_is(&sim, 0, second, MAINTENANCE_LED_TEST, 100, MAINTENANCE_COMPLETED, 20, 30);
  record_is(&sim, 1, first, MAINTENANCE_BACKFLUSH, 55, MAINTENANCE_CANCELLED, 0, 20);
}

static void test_timeout(void) {
  MaintenanceSim sim;
  MaintenanceSession session = setup(&sim, 100, 60);
  MaintenanceRequest descale = start(session, 1, MAINTENANCE_DESCALE);
  uint64_t run = accepted_run(&sim, descale);
  maintenance_sim_tick(&sim, 50, ready);
  assert(maintenance_sim_heartbeat(&sim, session));
  assert(maintenance_sim_report(&sim, run, 99));
  maintenance_sim_tick(&sim, 99, ready);
  assert(sim.active.id == run && sim.history_count == 0);
  maintenance_sim_tick(&sim, 100, ready);
  assert(sim.online && sim.active.id == 0);
  assert(accepted_run(&sim, descale) == run); /* Replays ACK after termination. */
  assert(!maintenance_sim_report(&sim, run, 100));
  maintenance_sim_tick(&sim, 200, ready);
  assert(sim.history_count == 1);
  record_is(&sim, 0, run, MAINTENANCE_DESCALE, 99, MAINTENANCE_TIMED_OUT, 0, 100);
}

static void test_delayed_tick(void) {
  MaintenanceSim sim;
  MaintenanceSession session = setup(&sim, 50, 80);
  uint64_t run = accepted_run(&sim, start(session, 1, MAINTENANCE_FLUSH));
  maintenance_sim_tick(&sim, 100, ready);
  assert(!sim.online && sim.active.id == 0 && sim.history_count == 1);
  record_is(&sim, 0, run, MAINTENANCE_FLUSH, 0, MAINTENANCE_TIMED_OUT, 0, 100);

  session = setup(&sim, 80, 50);
  run = accepted_run(&sim, start(session, 1, MAINTENANCE_FLUSH));
  maintenance_sim_tick(&sim, 100, ready);
  assert(!sim.online && sim.active.id == 0 && sim.history_count == 1);
  record_is(&sim, 0, run, MAINTENANCE_FLUSH, 0, MAINTENANCE_LINK_LOST, 0, 100);
}

static void test_display_loss(void) {
  MaintenanceSim sim;
  MaintenanceSession original = setup(&sim, 500, 100);
  uint64_t first = accepted_run(&sim, start(original, 1, MAINTENANCE_PUMP_TEST));
  maintenance_sim_tick(&sim, 10, ready);
  maintenance_sim_disconnect(&sim, original);
  maintenance_sim_disconnect(&sim, original);
  assert(!sim.online && sim.active.id == 0 && sim.history_count == 1);
  record_is(&sim, 0, first, MAINTENANCE_PUMP_TEST, 0, MAINTENANCE_LINK_LOST, 0, 10);
  rejected(&sim, start(original, 2, MAINTENANCE_PUMP_TEST), MAINTENANCE_STALE);

  MaintenanceSession session = maintenance_sim_connect(&sim);
  assert(session.generation != original.generation);
  rejected(&sim, start(original, 2, MAINTENANCE_PUMP_TEST), MAINTENANCE_STALE);
  MaintenanceSession old_boot = session;
  --old_boot.boot_id;
  rejected(&sim, start(old_boot, 1, MAINTENANCE_VALVE_TEST), MAINTENANCE_STALE);

  uint64_t second = accepted_run(&sim, start(session, 1, MAINTENANCE_VALVE_TEST));
  maintenance_sim_disconnect(&sim, original);
  maintenance_sim_tick(&sim, 49, ready);
  assert(maintenance_sim_heartbeat(&sim, session));
  maintenance_sim_tick(&sim, 148, ready);
  assert(!maintenance_sim_heartbeat(&sim, original));
  assert(!maintenance_sim_heartbeat(&sim, old_boot));
  assert(maintenance_sim_report(&sim, second, 25));
  maintenance_sim_tick(&sim, 149, ready);
  assert(!sim.online && sim.active.id == 0 && sim.history_count == 2);
  assert(!maintenance_sim_heartbeat(&sim, session));
  assert(!maintenance_sim_report(&sim, second, 100));
  rejected(&sim, cancel(session, 2, second), MAINTENANCE_STALE);
  record_is(&sim, 0, second, MAINTENANCE_VALVE_TEST, 25, MAINTENANCE_LINK_LOST, 10, 149);
}

static void test_interlocks_and_fault(void) {
  MaintenanceSim sim;
  MaintenanceSession session = setup(&sim, 100, 200);
  const MaintenanceInputs faults[] = {
    {.capabilities = MAINTENANCE_ALL},
    {.capabilities = MAINTENANCE_ALL, .interlocks_met = true, .brewing = true},
    {.capabilities = MAINTENANCE_LED_TEST, .interlocks_met = true},
    {.capabilities = MAINTENANCE_ALL, .interlocks_met = true, .fault = true},
  };
  for (size_t i = 0; i < sizeof(faults) / sizeof(faults[0]); ++i) {
    maintenance_sim_tick(&sim, i * 10, ready);
    uint64_t run = accepted_run(&sim, start(session, i + 1, MAINTENANCE_FLUSH));
    assert(maintenance_sim_report(&sim, run, 40));
    maintenance_sim_tick(&sim, i * 10 + 1, faults[i]);
    assert(sim.active.id == 0 && sim.history_count == i + 1);
    assert(!maintenance_sim_report(&sim, run, 100));
    record_is(&sim, 0, run, MAINTENANCE_FLUSH, 40,
              faults[i].fault ? MAINTENANCE_FAULTED : MAINTENANCE_INTERLOCK_LOST, i * 10, i * 10 + 1);
  }
}

static void test_history_retention(void) {
  MaintenanceSim sim;
  MaintenanceSession session = setup(&sim, 100, 200);
  const unsigned runs = MAINTENANCE_HISTORY_CAPACITY + 3;
  for (unsigned i = 0; i < runs; ++i) {
    maintenance_sim_tick(&sim, i * 2, ready);
    uint64_t run = accepted_run(&sim, start(session, i + 1, MAINTENANCE_FLUSH));
    assert(run == i + 1);
    assert(!maintenance_sim_report(&sim, run + 1, 100));
    maintenance_sim_tick(&sim, i * 2 + 1, ready);
    assert(maintenance_sim_report(&sim, run, 100));
    assert(!maintenance_sim_report(&sim, run, 100));
  }
  assert(sim.history_count == MAINTENANCE_HISTORY_CAPACITY);
  for (size_t index = 0; index < MAINTENANCE_HISTORY_CAPACITY; ++index) {
    uint64_t run = runs - index;
    record_is(&sim, index, run, MAINTENANCE_FLUSH, 100, MAINTENANCE_COMPLETED, (run - 1) * 2, run * 2 - 1);
  }
  MaintenanceRecord record;
  assert(!maintenance_sim_history(&sim, MAINTENANCE_HISTORY_CAPACITY, &record));
}

int main(void) {
  test_start_gates();
  test_requests_and_cancellation();
  test_timeout();
  test_delayed_tick();
  test_display_loss();
  test_interlocks_and_fault();
  test_history_retention();
  puts("OpenBrew maintenance lifecycle and service history passed");
  return 0;
}
