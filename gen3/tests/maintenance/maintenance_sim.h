#ifndef OPENBREW_MAINTENANCE_SIM_H
#define OPENBREW_MAINTENANCE_SIM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { MAINTENANCE_HISTORY_CAPACITY = 8 };

typedef enum {
  MAINTENANCE_NONE = 0,
  MAINTENANCE_FLUSH = 1 << 0,
  MAINTENANCE_BACKFLUSH = 1 << 1,
  MAINTENANCE_DESCALE = 1 << 2,
  MAINTENANCE_PUMP_TEST = 1 << 3,
  MAINTENANCE_VALVE_TEST = 1 << 4,
  MAINTENANCE_LED_TEST = 1 << 5,
  MAINTENANCE_ALL = (1 << 6) - 1,
} MaintenanceOperation;

typedef struct {
  uint32_t capabilities;
  bool interlocks_met;
  bool brewing;
  bool fault;
} MaintenanceInputs;

typedef struct {
  uint64_t boot_id;
  uint64_t generation;
} MaintenanceSession;

typedef enum { MAINTENANCE_START, MAINTENANCE_CANCEL } MaintenanceCommand;

typedef struct {
  MaintenanceSession session;
  uint64_t sequence;
  MaintenanceCommand command;
  MaintenanceOperation operation; /* START only. */
  uint64_t run_id;                 /* CANCEL only. */
} MaintenanceRequest;

typedef enum {
  MAINTENANCE_ACCEPTED,
  MAINTENANCE_STALE,
  MAINTENANCE_INVALID,
  MAINTENANCE_BUSY,
  MAINTENANCE_UNAVAILABLE,
  MAINTENANCE_BLOCKED,
} MaintenanceResult;

typedef struct {
  MaintenanceResult result;
  uint64_t run_id;
} MaintenanceReply;

typedef struct {
  uint64_t id;
  MaintenanceOperation operation;
  uint64_t started_ms;
  uint8_t progress;
} MaintenanceRun;

typedef enum {
  MAINTENANCE_COMPLETED,
  MAINTENANCE_CANCELLED,
  MAINTENANCE_TIMED_OUT,
  MAINTENANCE_LINK_LOST,
  MAINTENANCE_INTERLOCK_LOST,
  MAINTENANCE_FAULTED,
} MaintenanceOutcome;

typedef struct {
  MaintenanceRun run;
  uint64_t ended_ms;
  MaintenanceOutcome outcome;
} MaintenanceRecord;

typedef struct {
  uint32_t run_timeout_ms;
  uint32_t heartbeat_timeout_ms;
  uint64_t now_ms;
  MaintenanceInputs inputs;
  MaintenanceSession session;
  bool online;
  uint64_t last_heartbeat_ms;
  MaintenanceRequest last_request;
  MaintenanceReply last_reply;
  uint64_t last_run_id;
  MaintenanceRun active;
  MaintenanceRecord history[MAINTENANCE_HISTORY_CAPACITY];
  size_t history_next;
  size_t history_count;
} MaintenanceSim;

bool maintenance_sim_init(MaintenanceSim *sim, uint64_t boot_id,
                          uint32_t run_timeout_ms, uint32_t heartbeat_timeout_ms);
/* Supply a new clock sample and synthetic machine inputs before events at that timestamp. */
void maintenance_sim_tick(MaintenanceSim *sim, uint64_t now_ms, MaintenanceInputs inputs);
MaintenanceSession maintenance_sim_connect(MaintenanceSim *sim);
bool maintenance_sim_heartbeat(MaintenanceSim *sim, MaintenanceSession session);
void maintenance_sim_disconnect(MaintenanceSim *sim, MaintenanceSession session);
MaintenanceReply maintenance_sim_request(MaintenanceSim *sim, MaintenanceRequest request);
/* A controller-side fixture reports progress for a specific run. 100 completes the run. */
bool maintenance_sim_report(MaintenanceSim *sim, uint64_t run_id, unsigned progress);
/* Index zero is the latest entry. */
bool maintenance_sim_history(const MaintenanceSim *sim, size_t index, MaintenanceRecord *record);

#endif
