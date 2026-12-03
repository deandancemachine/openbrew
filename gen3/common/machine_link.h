#ifndef OPENBREW_MACHINE_LINK_H
#define OPENBREW_MACHINE_LINK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
  OPENBREW_LINK_MAX_FRAME = 52,
  OPENBREW_LINK_PROFILE_COUNT = 5,
  OPENBREW_LINK_STATE_PERIOD_MS = 100,
  OPENBREW_LINK_STALE_MS = 500,
  OPENBREW_LINK_BREWING = 1u << 0,
  OPENBREW_LINK_STOPPING = 1u << 1,
  OPENBREW_LINK_TEMP_VALID = 1u << 2,
  OPENBREW_LINK_PRESSURE_VALID = 1u << 3,
  OPENBREW_LINK_WEIGHT_VALID = 1u << 4,
  OPENBREW_LINK_SCALE_VALID = 1u << 5,
  OPENBREW_LINK_WATER_VALID = 1u << 6,
  OPENBREW_LINK_EXPECTED_TEMP = 1u << 7,
  OPENBREW_LINK_EXPECTED_WEIGHT = 1u << 8,
  OPENBREW_LINK_EXPECTED_PRESSURE = 1u << 9,
  OPENBREW_LINK_FAULT = 1u << 10,
};

typedef enum {
  OPENBREW_LINK_NONE = 0,
  OPENBREW_LINK_APPLIED = 1,
  OPENBREW_LINK_REJECTED = 2,
  OPENBREW_LINK_BUSY = 3,
} OpenBrewLinkResult;

typedef enum {
  OPENBREW_LINK_SET_TEMPERATURE = 1,
  OPENBREW_LINK_SET_WEIGHT = 2,
  OPENBREW_LINK_SELECT_PROFILE = 3,
  OPENBREW_LINK_STOP = 4,
} OpenBrewLinkOperation;

typedef struct {
  uint32_t boot_id;
  uint32_t shot_id;
  uint32_t elapsed_ms;
  uint16_t flags;
  int16_t temperature_centi_c;
  uint16_t target_temperature_centi_c;
  uint16_t target_weight_deci_g;
  uint16_t weight_deci_g;
  int16_t scale_weight_deci_g;
  uint16_t pressure_mbar;
  int16_t expected_temperature_centi_c;
  uint16_t expected_weight_deci_g;
  uint16_t expected_pressure_mbar;
  uint8_t profile_index;
  uint8_t water_percent;
  uint16_t next_request_id;
  OpenBrewLinkResult last_result;
} OpenBrewLinkState;

typedef struct {
  uint32_t boot_id;
  uint32_t shot_id;
  OpenBrewLinkOperation operation;
  uint16_t value;
} OpenBrewLinkRequest;

typedef enum {
  OPENBREW_LINK_STATE = 1,
  OPENBREW_LINK_REQUEST = 2,
} OpenBrewLinkType;

typedef struct {
  OpenBrewLinkType type;
  uint16_t sequence;
  union {
    OpenBrewLinkState state;
    OpenBrewLinkRequest request;
  } data;
} OpenBrewLinkMessage;

typedef struct {
  uint8_t encoded[OPENBREW_LINK_MAX_FRAME - 1];
  size_t length;
  bool discarding;
} OpenBrewLinkReceiver;

/* The writer copies a complete frame before returning true. False queues no bytes. */
typedef bool (*OpenBrewLinkWrite)(void *context, const uint8_t *frame, size_t length);

size_t openbrew_link_encode(const OpenBrewLinkMessage *message, uint8_t *wire, size_t capacity);
bool openbrew_link_receive(OpenBrewLinkReceiver *receiver, uint8_t byte, OpenBrewLinkMessage *message);

#ifdef __cplusplus
}
#endif

#endif
