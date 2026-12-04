#include "openbrew_display.h"
#include "system_menu.h"
#include <stdio.h>
#include <string.h>

const OpenBrewDisplayProfile openbrew_display_profiles[OPENBREW_PROFILE_COUNT] = {
  {"IUIUIU Classic", 9300, 360},
  {"Londinium", 9200, 400},
  {"Adaptive", 9500, 360},
  {"Filter 2.1", 8900, 360},
  {"Blooming espresso", 9300, 360},
};

#if LV_FONT_MONTSERRAT_20
#define FONT_LABEL (&lv_font_montserrat_20)
#else
#define FONT_LABEL LV_FONT_DEFAULT
#endif
#if LV_FONT_MONTSERRAT_28
#define FONT_TITLE (&lv_font_montserrat_28)
#else
#define FONT_TITLE FONT_LABEL
#endif
#if LV_FONT_MONTSERRAT_44
#define FONT_NUMBER (&lv_font_montserrat_44)
#else
#define FONT_NUMBER FONT_TITLE
#endif

enum {
  BG = 0x161a17, CARD = 0x222823, LINE = 0x3a453b, INK = 0xf4efe0, MUTED = 0xaebbaa,
  AMBER = 0xffb67d, TEAL = 0x85e0d0, BLUE = 0x97bcf0, GREEN = 0xa3e6a6, RED = 0xa83631,
  PROFILE_DOTS = 0xc3b49f,
  HISTORY = 41,
};

enum { TEMP_TRACE = 0, WEIGHT_TRACE, PRESSURE_TRACE, NUM_TRACES };

typedef struct {
  uint32_t second;
  int32_t values[NUM_TRACES];
  int32_t expected[NUM_TRACES];
} ShotSample;

struct OpenBrewDisplay {
  OpenBrewDisplayActionHandler handler;
  void *context;
  OpenBrewDisplaySnapshot current;
  const OpenBrewPreferenceStore *store;
  bool auxiliary_visible;
  bool shot_visible;
  bool shot_active;
  OpenBrewSystemMenu system;
  lv_obj_t *system_button;
  uint32_t shot_second;
  ShotSample samples[HISTORY];
  lv_obj_t *connection;
  lv_obj_t *idle;
  lv_obj_t *brew;
  lv_obj_t *temperature;
  lv_obj_t *target_temperature;
  lv_obj_t *target_weight;
  lv_obj_t *water;
  lv_obj_t *scale;
  lv_obj_t *aux_button_label;
  lv_obj_t *aux_readings;
  lv_obj_t *profile;
  lv_obj_t *adjusters[4];
  lv_obj_t *chart[NUM_TRACES];
  lv_chart_series_t *series[NUM_TRACES];
  lv_chart_series_t *expected_series[NUM_TRACES];
  lv_obj_t *trace_readout[NUM_TRACES];
  lv_obj_t *ticks[5];
  lv_obj_t *shot_status;
  lv_obj_t *shot_caption;
  lv_obj_t *stop;
  lv_obj_t *stop_label;
};

static void position(lv_obj_t *object, int32_t x, int32_t y, int32_t width, int32_t height) {
  lv_obj_set_pos(object, x, y);
  lv_obj_set_size(object, width, height);
}

static lv_obj_t *box(lv_obj_t *parent, int32_t x, int32_t y, int32_t width, int32_t height,
                     uint32_t color, int32_t radius) {
  lv_obj_t *object = lv_obj_create(parent);
  lv_obj_remove_style_all(object);
  position(object, x, y, width, height);
  lv_obj_remove_flag(object, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_color(object, lv_color_hex(color), 0);
  lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(object, radius, 0);
  return object;
}

static lv_obj_t *label(lv_obj_t *parent, const char *text, int32_t x, int32_t y,
                       const lv_font_t *font, uint32_t color) {
  lv_obj_t *object = lv_label_create(parent);
  lv_label_set_text(object, text);
  lv_obj_set_pos(object, x, y);
  lv_obj_set_style_text_font(object, font, 0);
  lv_obj_set_style_text_color(object, lv_color_hex(color), 0);
  return object;
}

static lv_obj_t *button(lv_obj_t *parent, const char *text, int32_t x, int32_t y,
                        int32_t width, int32_t height, uint32_t color) {
  lv_obj_t *object = lv_button_create(parent);
  position(object, x, y, width, height);
  lv_obj_set_style_bg_color(object, lv_color_hex(color), 0);
  lv_obj_set_style_bg_color(object, lv_color_hex(LINE), LV_STATE_PRESSED);
  lv_obj_set_style_bg_color(object, lv_color_hex(CARD), LV_STATE_DISABLED);
  lv_obj_set_style_radius(object, 11, 0);
  lv_obj_set_style_shadow_width(object, 0, 0);
  lv_obj_set_style_border_width(object, 1, 0);
  lv_obj_set_style_border_color(object, lv_color_hex(LINE), 0);
  lv_obj_center(label(object, text, 0, 0, FONT_LABEL, INK));
  return object;
}

static void enable(lv_obj_t *object, bool enabled) {
  if (enabled) lv_obj_remove_state(object, LV_STATE_DISABLED);
  else lv_obj_add_state(object, LV_STATE_DISABLED);
}

static void show(lv_obj_t *object, bool visible) {
  if (visible) lv_obj_remove_flag(object, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
}

static void reading(lv_obj_t *object, bool valid, int32_t tenths, const char *unit) {
  if (!valid) {
    lv_label_set_text(object, "--");
    return;
  }
  const long magnitude = tenths < 0 ? -(long)tenths : (long)tenths;
  char text[32];
  snprintf(text, sizeof(text), "%s%ld.%ld %s", tenths < 0 ? "-" : "",
           magnitude / 10, magnitude % 10, unit);
  lv_label_set_text(object, text);
}

static unsigned profile_slot(uint8_t index) {
  return index < OPENBREW_PROFILE_COUNT ? index : 0u;
}

static void adjust(lv_event_t *event) {
  OpenBrewDisplay *view = lv_event_get_user_data(event);
  if (!view->current.connected || view->current.settings_pending || view->shot_visible || !view->handler) return;

  lv_obj_t *target = lv_event_get_target_obj(event);
  const bool temperature = target == view->adjusters[0] || target == view->adjusters[1];
  const bool increase = target == view->adjusters[1] || target == view->adjusters[3];
  const int32_t step = temperature ? 100 : 10;
  const int32_t current = temperature ? view->current.target_temperature_centi_c
                                     : view->current.target_weight_deci_g;
  const int32_t requested = current + (increase ? step : -step);
  if (requested < 0 || requested > UINT16_MAX) return;
  view->handler(view->context, temperature ? OPENBREW_SET_BREW_TEMPERATURE : OPENBREW_SET_TARGET_WEIGHT,
                (uint16_t)requested);
}

static void select_profile(lv_event_t *event) {
  OpenBrewDisplay *view = lv_event_get_user_data(event);
  const uint16_t selected = lv_dropdown_get_selected(view->profile);
  /* The selection changes on an acknowledged snapshot. */
  lv_dropdown_set_selected(view->profile, (uint16_t)profile_slot(view->current.profile_index));
  if (view->current.connected && !view->current.settings_pending && !view->shot_visible && view->handler
      && selected < OPENBREW_PROFILE_COUNT && selected != view->current.profile_index) {
    view->handler(view->context, OPENBREW_SELECT_PROFILE, selected);
  }
}

enum { PREF_V1 = 0x10, PREF_AUX = 1, PREF_CLOSE_GRAPH = 2 };

static bool save_preferences(OpenBrewDisplay *view, bool auxiliary, bool close_graph) {
  uint8_t value = PREF_V1 | (auxiliary ? PREF_AUX : 0) | (close_graph ? PREF_CLOSE_GRAPH : 0);
  return !view->store || view->store->save(view->store->context, value);
}

static bool set_close_graph(void *context, bool enabled) {
  OpenBrewDisplay *view = context;
  return save_preferences(view, view->auxiliary_visible, enabled);
}

static void show_auxiliary(OpenBrewDisplay *view, bool visible) {
  view->auxiliary_visible = visible;
  show(view->aux_readings, visible);
  lv_label_set_text(view->aux_button_label, visible ? "Hide" : "Show");
  openbrew_system_menu_set_aux(&view->system, visible);
}

static void toggle_auxiliary(void *context) {
  OpenBrewDisplay *view = context;
  bool visible = !view->auxiliary_visible;
  if (save_preferences(view, visible, view->system.close_graph_at_brew_off))
    show_auxiliary(view, visible);
}

static void toggle_aux(lv_event_t *event) {
  toggle_auxiliary(lv_event_get_user_data(event));
}

static void open_system(lv_event_t *event) {
  OpenBrewDisplay *view = lv_event_get_user_data(event);
  if (!view->shot_visible) openbrew_system_menu_show(&view->system, true);
}

static void shot_action(lv_event_t *event) {
  OpenBrewDisplay *view = lv_event_get_user_data(event);
  if (!view->shot_active) {
    view->shot_visible = false;
    openbrew_display_update(view, &view->current);
  } else if (view->current.connected && !view->current.stop_pending && view->handler) {
    view->handler(view->context, OPENBREW_STOP_BREW, 0);
  }
}

static void make_idle(OpenBrewDisplay *view, lv_obj_t *screen) {
  view->idle = box(screen, 0, 68, 800, 412, BG, 0);
  lv_obj_t *temperature = box(view->idle, 24, 7, 368, 215, CARD, 16);
  lv_obj_t *weight = box(view->idle, 408, 7, 368, 215, CARD, 16);
  label(temperature, "Boiler temperature", 20, 17, FONT_LABEL, INK);
  view->temperature = label(temperature, "--", 20, 51, FONT_NUMBER, AMBER);
  label(temperature, "Current", 22, 110, LV_FONT_DEFAULT, MUTED);
  box(temperature, 20, 137, 328, 1, LINE, 0);
  label(temperature, "Target", 20, 159, LV_FONT_DEFAULT, MUTED);
  view->target_temperature = label(temperature, "--", 20, 179, FONT_LABEL, INK);
  view->adjusters[0] = button(temperature, "-", 235, 151, 50, 48, BG);
  view->adjusters[1] = button(temperature, "+", 296, 151, 50, 48, BG);

  label(weight, "Target shot weight", 20, 17, FONT_LABEL, INK);
  view->target_weight = label(weight, "--", 20, 51, FONT_NUMBER, TEAL);
  box(weight, 20, 137, 328, 1, LINE, 0);
  view->adjusters[2] = button(weight, "-", 235, 151, 50, 48, BG);
  view->adjusters[3] = button(weight, "+", 296, 151, 50, 48, BG);
  for (unsigned i = 0; i < 4; ++i) {
    lv_obj_add_event_cb(view->adjusters[i], adjust, LV_EVENT_CLICKED, view);
  }

  lv_obj_t *aux = box(view->idle, 24, 235, 752, 75, CARD, 14);
  label(aux, "Water & scale", 18, 26, FONT_LABEL, INK);
  view->aux_readings = box(aux, 203, 0, 424, 74, CARD, 0);
  label(view->aux_readings, "Tank water", 0, 14, LV_FONT_DEFAULT, MUTED);
  view->water = label(view->aux_readings, "--", 0, 35, FONT_LABEL, INK);
  label(view->aux_readings, "Scale weight", 190, 14, LV_FONT_DEFAULT, MUTED);
  view->scale = label(view->aux_readings, "--", 190, 35, FONT_LABEL, INK);
  lv_obj_t *aux_button = button(aux, "Hide", 646, 15, 88, 44, BG);
  view->aux_button_label = lv_obj_get_child(aux_button, 0);
  lv_obj_add_event_cb(aux_button, toggle_aux, LV_EVENT_CLICKED, view);

  lv_obj_t *profile = box(view->idle, 24, 324, 752, 65, CARD, 14);
  label(profile, "Brew profile", 18, 22, FONT_LABEL, INK);
  view->profile = lv_dropdown_create(profile);
  position(view->profile, 200, 10, 534, 45);
  lv_dropdown_set_dir(view->profile, LV_DIR_TOP);
  char options[160];
  snprintf(options, sizeof(options), "%s\n%s\n%s\n%s\n%s",
           openbrew_display_profiles[0].name, openbrew_display_profiles[1].name,
           openbrew_display_profiles[2].name, openbrew_display_profiles[3].name,
           openbrew_display_profiles[4].name);
  lv_dropdown_set_options(view->profile, options);
  lv_obj_set_style_bg_color(view->profile, lv_color_hex(BG), 0);
  lv_obj_set_style_text_color(view->profile, lv_color_hex(INK), 0);
  lv_obj_set_style_text_font(view->profile, FONT_LABEL, 0);
  lv_obj_set_style_border_color(view->profile, lv_color_hex(LINE), 0);
  lv_obj_set_style_radius(view->profile, 10, 0);
  lv_obj_set_style_bg_color(lv_dropdown_get_list(view->profile), lv_color_hex(CARD), 0);
  lv_obj_set_style_text_color(lv_dropdown_get_list(view->profile), lv_color_hex(INK), 0);
  lv_obj_add_event_cb(view->profile, select_profile, LV_EVENT_VALUE_CHANGED, view);
}

static const int32_t chart_min[NUM_TRACES] = {8800, 0, 0};
static const int32_t chart_max[NUM_TRACES] = {9800, 600, 12000};

static void draw_profile_dots(lv_event_t *event) {
  lv_obj_t *chart = lv_event_get_target_obj(event);
  lv_chart_series_t *series = lv_event_get_user_data(event);
  lv_layer_t *layer = lv_event_get_layer(event);
  const int32_t *values = lv_chart_get_series_y_array(chart, series);
  lv_area_t plot;
  lv_obj_get_content_coords(chart, &plot);

  lv_draw_rect_dsc_t dot;
  lv_draw_rect_dsc_init(&dot);
  dot.bg_color = lv_color_hex(PROFILE_DOTS);
  dot.radius = LV_RADIUS_CIRCLE;

  /* Draw round dots on sloped segments as well as horizontal ones. */
  enum { DOT_SPACING = 6 };
  for (uint32_t i = 1; i < HISTORY; ++i) {
    if (values[i - 1] == LV_CHART_POINT_NONE || values[i] == LV_CHART_POINT_NONE) continue;
    lv_point_t from, to;
    lv_chart_get_point_pos_by_id(chart, series, i - 1, &from);
    lv_chart_get_point_pos_by_id(chart, series, i, &to);
    const int32_t span = to.x - from.x;
    if (span <= 0) continue;
    for (int32_t x = ((from.x + DOT_SPACING - 1) / DOT_SPACING) * DOT_SPACING;
         x < to.x; x += DOT_SPACING) {
      const int32_t y = from.y + (to.y - from.y) * (x - from.x) / span;
      const int32_t center_x = plot.x1 + x;
      const int32_t center_y = LV_CLAMP(plot.y1 + 1, plot.y1 + y, plot.y2 - 1);
      const lv_area_t area = {center_x - 1, center_y - 1, center_x + 1, center_y + 1};
      lv_draw_rect(layer, &dot, &area);
    }
  }
}

static void make_brew(OpenBrewDisplay *view, lv_obj_t *screen) {
  static const char *const names[NUM_TRACES] = {"Temperature", "Weight", "Brew pressure"};
  static const uint32_t colors[NUM_TRACES] = {AMBER, TEAL, BLUE};
  view->brew = box(screen, 0, 68, 800, 412, BG, 0);
  lv_obj_t *panel = box(view->brew, 24, 7, 752, 311, CARD, 16);
  view->shot_status = label(panel, "Brewing", 18, 12, FONT_LABEL, INK);
  label(panel, "Solid: live   Dotted: profile", 542, 15, LV_FONT_DEFAULT, MUTED);
  for (unsigned i = 0; i < NUM_TRACES; ++i) {
    const int32_t y = 47 + (int32_t)i * 78;
    label(panel, names[i], 18, y + 2, LV_FONT_DEFAULT, MUTED);
    view->trace_readout[i] = label(panel, "--", 18, y + 23, FONT_TITLE, colors[i]);
    view->chart[i] = lv_chart_create(panel);
    position(view->chart[i], 201, y, 525, 62);
    lv_obj_set_style_pad_all(view->chart[i], 0, 0);
    lv_obj_set_style_bg_color(view->chart[i], lv_color_hex(CARD), 0);
    lv_obj_set_style_border_width(view->chart[i], 0, 0);
    lv_obj_set_style_line_color(view->chart[i], lv_color_hex(LINE), LV_PART_MAIN);
    lv_obj_set_style_line_width(view->chart[i], 2, LV_PART_ITEMS);
    lv_obj_set_style_size(view->chart[i], 0, 0, LV_PART_INDICATOR);
    lv_chart_set_type(view->chart[i], LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(view->chart[i], HISTORY);
    lv_chart_set_div_line_count(view->chart[i], 3, 5);
    lv_chart_set_axis_range(view->chart[i], LV_CHART_AXIS_PRIMARY_Y, chart_min[i], chart_max[i]);
    view->series[i] = lv_chart_add_series(view->chart[i], lv_color_hex(colors[i]), LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_set_all_values(view->chart[i], view->series[i], LV_CHART_POINT_NONE);
    view->expected_series[i] = lv_chart_add_series(view->chart[i], lv_color_hex(PROFILE_DOTS),
                                                 LV_CHART_AXIS_PRIMARY_Y);
    lv_chart_hide_series(view->chart[i], view->expected_series[i], true);
    lv_chart_set_all_values(view->chart[i], view->expected_series[i], LV_CHART_POINT_NONE);
    lv_obj_add_event_cb(view->chart[i], draw_profile_dots, LV_EVENT_DRAW_POST_END,
                        view->expected_series[i]);
  }
  for (unsigned i = 0; i < 5; ++i) {
    view->ticks[i] = label(panel, "", 201 + (int32_t)i * 123, 284, LV_FONT_DEFAULT, MUTED);
  }
  view->shot_caption = label(view->brew, "", 25, 351, FONT_LABEL, INK);
  view->stop = button(view->brew, "Stop brew", 537, 331, 239, 58, RED);
  view->stop_label = lv_obj_get_child(view->stop, 0);
  lv_obj_add_event_cb(view->stop, shot_action, LV_EVENT_CLICKED, view);
}

static void record_sample(OpenBrewDisplay *view, const OpenBrewDisplaySnapshot *snapshot) {
  view->shot_second = snapshot->elapsed_ms / 1000u;
  ShotSample *point = &view->samples[view->shot_second % HISTORY];
  point->second = view->shot_second;
  point->values[TEMP_TRACE] = snapshot->temperature_valid ? snapshot->temperature_centi_c : LV_CHART_POINT_NONE;
  point->values[WEIGHT_TRACE] = snapshot->predicted_weight_valid ? snapshot->predicted_weight_deci_g : LV_CHART_POINT_NONE;
  point->values[PRESSURE_TRACE] = snapshot->pressure_valid ? snapshot->pressure_mbar : LV_CHART_POINT_NONE;
  point->expected[TEMP_TRACE] = snapshot->expected_temperature_valid
                               ? snapshot->expected_temperature_centi_c : LV_CHART_POINT_NONE;
  point->expected[WEIGHT_TRACE] = snapshot->expected_weight_valid
                                 ? snapshot->expected_weight_deci_g : LV_CHART_POINT_NONE;
  point->expected[PRESSURE_TRACE] = snapshot->expected_pressure_valid
                                   ? snapshot->expected_pressure_mbar : LV_CHART_POINT_NONE;

  const uint32_t first = view->shot_second >= HISTORY ? view->shot_second - (HISTORY - 1u) : 0;
  for (unsigned trace = 0; trace < NUM_TRACES; ++trace) {
    int32_t minimum = chart_min[trace];
    int32_t maximum = chart_max[trace];
    int32_t *values = lv_chart_get_series_y_array(view->chart[trace], view->series[trace]);
    int32_t *expected = lv_chart_get_series_y_array(view->chart[trace], view->expected_series[trace]);
    for (uint32_t i = 0; i < HISTORY; ++i) {
      const uint32_t second = first + i;
      const ShotSample *sample = &view->samples[second % HISTORY];
      const int32_t value = sample->second == second ? sample->values[trace] : LV_CHART_POINT_NONE;
      values[i] = value;
      const int32_t target = sample->second == second ? sample->expected[trace] : LV_CHART_POINT_NONE;
      expected[i] = target;
      if (value != LV_CHART_POINT_NONE) {
        if (value < minimum) minimum = value;
        if (value > maximum) maximum = value;
      }
      if (target != LV_CHART_POINT_NONE) {
        if (target < minimum) minimum = target;
        if (target > maximum) maximum = target;
      }
    }
    lv_chart_set_axis_range(view->chart[trace], LV_CHART_AXIS_PRIMARY_Y, minimum, maximum);
    lv_chart_refresh(view->chart[trace]);
  }
  for (unsigned i = 0; i < 5; ++i) {
    lv_label_set_text_fmt(view->ticks[i], "%lu s", (unsigned long)(first + 10u * i));
  }
  reading(view->trace_readout[TEMP_TRACE], snapshot->temperature_valid, snapshot->temperature_centi_c / 10, "°C");
  reading(view->trace_readout[WEIGHT_TRACE], snapshot->predicted_weight_valid, snapshot->predicted_weight_deci_g, "g");
  reading(view->trace_readout[PRESSURE_TRACE], snapshot->pressure_valid, snapshot->pressure_mbar / 100, "bar");
}

void openbrew_display_update(OpenBrewDisplay *view, const OpenBrewDisplaySnapshot *snapshot) {
  const bool new_shot = snapshot->boot_id != view->current.boot_id || snapshot->shot_id != view->current.shot_id;
  view->current = *snapshot;
  const char *connection = snapshot->connected ? "Controller online" : "Controller offline";
  if (snapshot->connected) {
    switch (snapshot->notice) {
      case OPENBREW_DISPLAY_NOTICE_REJECTED: connection = "Request rejected"; break;
      case OPENBREW_DISPLAY_NOTICE_BUSY: connection = "Controller busy"; break;
      case OPENBREW_DISPLAY_NOTICE_TIMEOUT: connection = "Request timed out"; break;
      default: break;
    }
  }
  lv_label_set_text(view->connection, connection);
  lv_obj_set_style_text_color(view->connection,
                             lv_color_hex(snapshot->connected && !snapshot->notice ? GREEN : AMBER), 0);

  if (snapshot->connected && snapshot->brewing) {
    if (new_shot || !view->shot_active || snapshot->elapsed_ms / 1000u < view->shot_second) {
      for (unsigned i = 0; i < HISTORY; ++i) view->samples[i].second = UINT32_MAX;
    }
    view->shot_visible = true;
    view->shot_active = true;
    record_sample(view, snapshot);
  } else if (snapshot->connected) {
    if (view->shot_active && view->system.close_graph_at_brew_off) view->shot_visible = false;
    view->shot_active = false;
  } else if (view->shot_active) {
    for (unsigned i = 0; i < NUM_TRACES; ++i) lv_label_set_text(view->trace_readout[i], "--");
  }
  show(view->idle, !view->shot_visible);
  show(view->brew, view->shot_visible);
  show(view->system_button, !view->shot_visible);
  if (view->shot_visible) openbrew_system_menu_show(&view->system, false);

  const bool editable = snapshot->connected && !view->shot_visible && view->handler != NULL
                        && !snapshot->settings_pending;
  for (unsigned i = 0; i < 4; ++i) enable(view->adjusters[i], editable);
  enable(view->profile, editable);
  lv_dropdown_set_selected(view->profile, (uint16_t)profile_slot(snapshot->profile_index));
  reading(view->temperature, snapshot->connected && snapshot->temperature_valid,
          snapshot->temperature_centi_c / 10, "°C");
  reading(view->target_temperature, snapshot->connected, snapshot->target_temperature_centi_c / 10, "°C");
  reading(view->target_weight, snapshot->connected, snapshot->target_weight_deci_g, "g");
  if (snapshot->connected && snapshot->water_level_valid) {
    lv_label_set_text_fmt(view->water, "%u%%", (unsigned)snapshot->water_percent);
  } else {
    lv_label_set_text(view->water, "--");
  }
  reading(view->scale, snapshot->connected && snapshot->scale_weight_valid, snapshot->scale_weight_deci_g, "g");

  const unsigned profile = profile_slot(snapshot->profile_index);
  lv_label_set_text_fmt(view->shot_caption, "%s  /  %lu s", openbrew_display_profiles[profile].name,
                        (unsigned long)view->shot_second);
  const char *status = "Shot ended";
  if (view->shot_active) {
    if (!snapshot->connected) status = "Link lost";
    else status = snapshot->stop_pending ? "Stop requested" : "Brewing";
  }
  lv_label_set_text(view->shot_status, status);
  lv_label_set_text(view->stop_label, view->shot_active ? "Stop brew" : "Done");
  lv_obj_set_style_bg_color(view->stop, lv_color_hex(view->shot_active ? RED : LINE), 0);
  enable(view->stop, !view->shot_active ||
                     (snapshot->connected && !snapshot->stop_pending && view->handler));
}

static void free_view(lv_event_t *event) {
  lv_free(lv_event_get_user_data(event));
}

OpenBrewDisplay *openbrew_display_create(lv_obj_t *screen,
                                        OpenBrewDisplayActionHandler handler, void *context) {
#ifdef ESP_PLATFORM
  extern const OpenBrewPreferenceStore openbrew_nvs_store;
  return openbrew_display_create_with_store(screen, handler, context, &openbrew_nvs_store);
#else
  return openbrew_display_create_with_store(screen, handler, context, NULL);
#endif
}

OpenBrewDisplay *openbrew_display_create_with_store(lv_obj_t *screen,
    OpenBrewDisplayActionHandler handler, void *context, const OpenBrewPreferenceStore *store) {
  if (store && (!store->load || !store->save)) return NULL;
  OpenBrewDisplay *view = lv_malloc_zeroed(sizeof(*view));
  if (!view) return NULL;
  view->handler = handler;
  view->context = context;
  view->store = store;
  lv_obj_t *root = box(screen, 0, 0, 800, 480, BG, 0);
  lv_obj_add_event_cb(root, free_view, LV_EVENT_DELETE, view);
  label(root, "OpenBrew", 24, 21, FONT_TITLE, INK);
  view->system_button = button(root, "System", 449, 14, 105, 43, CARD);
  lv_obj_add_event_cb(view->system_button, open_system, LV_EVENT_CLICKED, view);
  view->connection = label(root, "", 0, 0, FONT_LABEL, GREEN);
  lv_obj_align(view->connection, LV_ALIGN_TOP_RIGHT, -24, 27);
  make_idle(view, root);
  make_brew(view, root);
  openbrew_system_menu_init(&view->system, root, toggle_auxiliary, set_close_graph, view);
  uint8_t value;
  if (!store || !store->load(store->context, &value) || (value & 0xfc) != PREF_V1)
    value = PREF_V1 | PREF_AUX;
  view->system.close_graph_at_brew_off = (value & PREF_CLOSE_GRAPH) != 0;
  show_auxiliary(view, (value & PREF_AUX) != 0);
  openbrew_display_update(view, &view->current);
  return view;
}
