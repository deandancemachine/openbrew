#ifndef OPENBREW_DISPLAY_H
#define OPENBREW_DISPLAY_H

#include "lvgl.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { OPENBREW_PROFILE_COUNT = 5 };

typedef struct {
  const char *name;
  uint16_t temperature_centi_c;
  uint16_t weight_deci_g;
} OpenBrewDisplayProfile;

/* Indices match the five default profile slots in the inherited firmware. */
extern const OpenBrewDisplayProfile openbrew_display_profiles[OPENBREW_PROFILE_COUNT];

typedef enum {
  OPENBREW_SET_BREW_TEMPERATURE, /* value in hundredths of a degree Celsius */
  OPENBREW_SET_TARGET_WEIGHT,    /* value in tenths of a gram */
  OPENBREW_SELECT_PROFILE,       /* value is a default profile index */
  OPENBREW_STOP_BREW,            /* value is unused */
} OpenBrewDisplayAction;

typedef void (*OpenBrewDisplayActionHandler)(void *context, OpenBrewDisplayAction action,
                                            uint16_t value);

typedef enum {
  OPENBREW_DISPLAY_NOTICE_NONE,
  OPENBREW_DISPLAY_NOTICE_REJECTED,
  OPENBREW_DISPLAY_NOTICE_BUSY,
  OPENBREW_DISPLAY_NOTICE_TIMEOUT,
} OpenBrewDisplayNotice;

typedef struct {
  bool connected;
  bool brewing;
  bool stop_pending;
  bool settings_pending;
  bool temperature_valid;
  bool pressure_valid;
  bool predicted_weight_valid;
  bool scale_weight_valid;
  bool water_level_valid;
  bool expected_temperature_valid;
  bool expected_weight_valid;
  bool expected_pressure_valid;
  uint8_t profile_index;
  uint8_t water_percent;
  int16_t temperature_centi_c;
  uint16_t target_temperature_centi_c;
  uint16_t target_weight_deci_g;
  uint16_t predicted_weight_deci_g;
  int16_t scale_weight_deci_g;
  uint16_t pressure_mbar;
  int16_t expected_temperature_centi_c;
  uint16_t expected_weight_deci_g;
  uint16_t expected_pressure_mbar;
  /* Expected values correspond to the same elapsed time as the live values. */
  uint32_t elapsed_ms;
  uint32_t boot_id;
  uint32_t shot_id;
  OpenBrewDisplayNotice notice;
} OpenBrewDisplaySnapshot;

typedef struct OpenBrewDisplay OpenBrewDisplay;

/* Create on an 800 by 480 LVGL screen. Deleting the screen releases the view. */
OpenBrewDisplay *openbrew_display_create(lv_obj_t *screen,
                                        OpenBrewDisplayActionHandler handler, void *context);

/* A versioned byte stores both local toggles atomically. Board startup owns NVS
 * initialization. A caller-supplied store must live as long as the view. */
typedef struct {
  bool (*load)(void *context, uint8_t *value);
  bool (*save)(void *context, uint8_t value);
  void *context;
} OpenBrewPreferenceStore;

OpenBrewDisplay *openbrew_display_create_with_store(lv_obj_t *screen,
    OpenBrewDisplayActionHandler handler, void *context, const OpenBrewPreferenceStore *store);

/* Call from the LVGL task. Only acknowledged settings belong in the snapshot. */
void openbrew_display_update(OpenBrewDisplay *view, const OpenBrewDisplaySnapshot *snapshot);

#ifdef __cplusplus
}
#endif

#endif
