#include "openbrew_display.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { WIDTH = 800, HEIGHT = 480 };
static lv_color32_t framebuffer[WIDTH * HEIGHT];
static lv_indev_data_t touch;

typedef struct {
  OpenBrewDisplay *view;
  OpenBrewDisplaySnapshot snapshot;
  OpenBrewDisplayAction last;
  unsigned actions;
} Preview;

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels) {
  (void)area;
  assert(pixels == (uint8_t *)framebuffer);
  lv_display_flush_ready(display);
}

static void read_touch(lv_indev_t *device, lv_indev_data_t *data) {
  (void)device;
  *data = touch;
}

static void tap(lv_indev_t *device, int32_t x, int32_t y) {
  lv_obj_update_layout(lv_screen_active());
  touch.point.x = x;
  touch.point.y = y;
  touch.state = LV_INDEV_STATE_PRESSED;
  lv_indev_read(device);
  touch.state = LV_INDEV_STATE_RELEASED;
  lv_indev_read(device);
}

static void action_received(void *context, OpenBrewDisplayAction action, uint16_t value) {
  Preview *preview = context;
  preview->last = action;
  ++preview->actions;
  switch (action) {
    case OPENBREW_SET_BREW_TEMPERATURE:
      preview->snapshot.target_temperature_centi_c = value;
      break;
    case OPENBREW_SET_TARGET_WEIGHT:
      preview->snapshot.target_weight_deci_g = value;
      break;
    case OPENBREW_SELECT_PROFILE:
      assert(value < OPENBREW_PROFILE_COUNT);
      preview->snapshot.profile_index = (uint8_t)value;
      preview->snapshot.target_temperature_centi_c = openbrew_display_profiles[value].temperature_centi_c;
      preview->snapshot.target_weight_deci_g = openbrew_display_profiles[value].weight_deci_g;
      break;
    case OPENBREW_STOP_BREW:
      preview->snapshot.stop_pending = true;
      break;
  }
  openbrew_display_update(preview->view, &preview->snapshot);
}

static lv_obj_t *find_widget(lv_obj_t *parent, const lv_obj_class_t *type) {
  if (lv_obj_check_type(parent, type)) return parent;
  for (uint32_t i = 0; i < lv_obj_get_child_count(parent); ++i) {
    lv_obj_t *found = find_widget(lv_obj_get_child(parent, (int32_t)i), type);
    if (found) return found;
  }
  return NULL;
}

static bool visible_label(lv_obj_t *parent, const char *text) {
  if (lv_obj_has_flag(parent, LV_OBJ_FLAG_HIDDEN)) return false;
  if (lv_obj_check_type(parent, &lv_label_class)
      && strcmp(lv_label_get_text(parent), text) == 0) return true;
  for (uint32_t i = 0; i < lv_obj_get_child_count(parent); ++i) {
    if (visible_label(lv_obj_get_child(parent, (int32_t)i), text)) return true;
  }
  return false;
}

static void screenshot(lv_display_t *display, const char *path) {
  lv_refr_now(display);
  FILE *file = fopen(path, "wb");
  assert(file);
  fprintf(file, "P6\n%d %d\n255\n", WIDTH, HEIGHT);
  for (unsigned i = 0; i < WIDTH * HEIGHT; ++i) {
    fputc(framebuffer[i].red, file);
    fputc(framebuffer[i].green, file);
    fputc(framebuffer[i].blue, file);
  }
  assert(fclose(file) == 0);
}

typedef struct {
  FILE *file;
  bool writable;
} TestStorage;

static bool load_preference(void *context, uint8_t *value) {
  TestStorage *store = context;
  rewind(store->file);
  return fread(value, 1, 1, store->file) == 1;
}

static bool save_preference(void *context, uint8_t value) {
  TestStorage *store = context;
  if (!store->writable) return false;
  rewind(store->file);
  return fwrite(&value, 1, 1, store->file) == 1 && fflush(store->file) == 0;
}

int main(void) {
  lv_init();
  lv_display_t *display = lv_display_create(WIDTH, HEIGHT);
  lv_display_set_color_format(display, LV_COLOR_FORMAT_XRGB8888);
  lv_display_set_buffers(display, framebuffer, NULL, sizeof(framebuffer), LV_DISPLAY_RENDER_MODE_FULL);
  lv_display_set_flush_cb(display, flush);
  lv_indev_t *device = lv_indev_create();
  lv_indev_set_type(device, LV_INDEV_TYPE_POINTER);
  lv_indev_set_mode(device, LV_INDEV_MODE_EVENT);
  lv_indev_set_read_cb(device, read_touch);
  lv_obj_t *screen = lv_screen_active();
  Preview demo = {.snapshot = {
    .connected = true, .temperature_valid = true, .pressure_valid = true,
    .water_level_valid = true, .scale_weight_valid = true, .temperature_centi_c = 9210,
    .target_temperature_centi_c = 9300, .target_weight_deci_g = 360, .water_percent = 72,
  }};
  TestStorage storage = {.file = tmpfile(), .writable = true};
  assert(storage.file);
  OpenBrewPreferenceStore store = {load_preference, save_preference, &storage};
  assert(save_preference(&storage, 0xff)); /* damaged or unknown format */
  demo.view = openbrew_display_create_with_store(screen, action_received, &demo, &store);
  assert(demo.view);
  openbrew_display_update(demo.view, &demo.snapshot);
  screenshot(display, "openbrew-idle.ppm");
  assert(visible_label(screen, "72%"));
  tap(device, 500, 33);
  assert(visible_label(screen, "Maintenance"));
  tap(device, 119, 388);
  assert(visible_label(screen, "Service history"));
  assert(visible_label(screen, "Flush and backflush"));
  assert(visible_label(screen, "Descale"));
  assert(visible_label(screen, "Pump test"));
  assert(demo.actions == 0);
  screenshot(display, "openbrew-maintenance.ppm");
  tap(device, 121, 192);
  assert(visible_label(screen, "Water & scale panel"));
  tap(device, 711, 133);
  tap(device, 723, 36);
  assert(!visible_label(screen, "72%"));
  tap(device, 714, 339);
  assert(visible_label(screen, "72%"));

  assert(visible_label(screen, "0.0 g"));
  lv_obj_t *dropdown = find_widget(screen, &lv_dropdown_class);
  assert(dropdown && lv_dropdown_get_option_count(dropdown) == OPENBREW_PROFILE_COUNT);
  assert(strcmp(lv_dropdown_get_options(dropdown),
                "IUIUIU Classic\nLondinium\nAdaptive\nFilter 2.1\nBlooming espresso") == 0);

  tap(device, 343, 251);
  assert(demo.last == OPENBREW_SET_BREW_TEMPERATURE && demo.snapshot.target_temperature_centi_c == 9400);
  tap(device, 284, 251);
  assert(demo.snapshot.target_temperature_centi_c == 9300);
  tap(device, 722, 251);
  assert(demo.last == OPENBREW_SET_TARGET_WEIGHT && demo.snapshot.target_weight_deci_g == 370);
  tap(device, 668, 251);
  assert(demo.snapshot.target_weight_deci_g == 360);
  tap(device, 714, 339);
  assert(!visible_label(screen, "72%"));
  tap(device, 714, 339);
  assert(visible_label(screen, "72%"));
  lv_dropdown_set_selected(dropdown, 1);
  lv_obj_send_event(dropdown, LV_EVENT_VALUE_CHANGED, NULL);
  assert(demo.last == OPENBREW_SELECT_PROFILE && demo.snapshot.profile_index == 1);
  assert(demo.snapshot.target_temperature_centi_c == 9200 && demo.snapshot.target_weight_deci_g == 400);

  demo.snapshot.brewing = true;
  demo.snapshot.predicted_weight_valid = true;
  demo.snapshot.expected_temperature_valid = true;
  demo.snapshot.expected_weight_valid = true;
  demo.snapshot.expected_pressure_valid = true;
  demo.snapshot.expected_temperature_centi_c = 9200;
  for (uint32_t sec = 0; sec <= 24; ++sec) {
    demo.snapshot.elapsed_ms = 1000u * sec;
    demo.snapshot.temperature_centi_c = (int16_t)(9040 + sec * 5u + (sec % 6u) * 4u);
    demo.snapshot.pressure_mbar = (uint16_t)(sec < 8 ? sec * 1100u : 8800u - (sec - 8u) * 140u);
    demo.snapshot.predicted_weight_deci_g = (uint16_t)(sec < 7 ? 0 : (sec - 7u) * 16u);
    demo.snapshot.expected_weight_deci_g = (uint16_t)(sec < 5 ? 0 : (sec - 5u) * 17u);
    demo.snapshot.expected_pressure_mbar = (uint16_t)(sec < 6 ? sec * 1500u : 9000u - (sec - 6u) * 90u);
    openbrew_display_update(demo.view, &demo.snapshot);
  }
  assert(visible_label(screen, "27.2 g"));
  assert(visible_label(screen, "Weight"));
  assert(visible_label(screen, "Londinium  /  24 s"));
  screenshot(display, "openbrew-brewing.ppm");
  unsigned profile_dots = 0;
  for (unsigned y = 122; y < 340; ++y) {
    for (unsigned x = 226; x < 748; ++x) {
      const lv_color32_t pixel = framebuffer[y * WIDTH + x];
      if (pixel.red == 0xc3 && pixel.green == 0xb4 && pixel.blue == 0x9f) ++profile_dots;
    }
  }
  assert(profile_dots > 100);

  tap(device, 659, 425);
  assert(demo.last == OPENBREW_STOP_BREW && demo.snapshot.stop_pending);
  const unsigned actions = demo.actions;
  tap(device, 659, 425);
  assert(demo.actions == actions);
  assert(visible_label(screen, "Stop requested"));
  demo.snapshot.stop_pending = false;
  demo.snapshot.brewing = false;
  openbrew_display_update(demo.view, &demo.snapshot);
  assert(visible_label(screen, "Shot ended"));
  tap(device, 659, 425);
  assert(visible_label(screen, "Tank water"));

  tap(device, 500, 33);
  tap(device, 121, 192);
  tap(device, 711, 329);
  tap(device, 723, 36);
  demo.snapshot.brewing = true;
  demo.snapshot.shot_id++;
  openbrew_display_update(demo.view, &demo.snapshot);
  assert(visible_label(screen, "Stop brew"));
  demo.snapshot.brewing = false;
  openbrew_display_update(demo.view, &demo.snapshot);
  assert(visible_label(screen, "Tank water"));

  demo.snapshot.connected = false;
  openbrew_display_update(demo.view, &demo.snapshot);
  tap(device, 722, 251);
  assert(demo.actions == actions);
  assert(visible_label(screen, "Controller offline"));
  storage.writable = false;
  tap(device, 714, 339);
  assert(visible_label(screen, "Tank water"));
  storage.writable = true;
  tap(device, 714, 339);
  assert(!visible_label(screen, "Tank water"));
  assert(demo.actions == actions);

  lv_obj_clean(screen);
  demo.view = openbrew_display_create_with_store(screen, action_received, &demo, &store);
  assert(demo.view && visible_label(screen, "Controller offline"));
  assert(!visible_label(screen, "Tank water"));
  demo.snapshot.connected = true;
  demo.snapshot.brewing = true;
  ++demo.snapshot.shot_id;
  openbrew_display_update(demo.view, &demo.snapshot);
  assert(visible_label(screen, "Stop brew"));
  demo.snapshot.brewing = false;
  openbrew_display_update(demo.view, &demo.snapshot);
  assert(visible_label(screen, "System") && !visible_label(screen, "Shot ended"));
  assert(demo.actions == actions);
  lv_display_delete(display);
  assert(fclose(storage.file) == 0);
  puts("OpenBrew LVGL display interactions passed");
  return 0;
}
