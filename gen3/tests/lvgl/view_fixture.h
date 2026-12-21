#ifndef OPENBREW_TEST_VIEW_FIXTURE_H
#define OPENBREW_TEST_VIEW_FIXTURE_H

#include "lvgl.h"
#include <string.h>

static lv_indev_data_t touch;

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

static lv_indev_t *create_pointer(void) {
  lv_indev_t *device = lv_indev_create();
  lv_indev_set_type(device, LV_INDEV_TYPE_POINTER);
  lv_indev_set_mode(device, LV_INDEV_MODE_EVENT);
  lv_indev_set_read_cb(device, read_touch);
  return device;
}

static lv_obj_t *find_widget(lv_obj_t *parent, const lv_obj_class_t *type) {
  if (lv_obj_check_type(parent, type)) return parent;
  for (uint32_t i = 0; i < lv_obj_get_child_count(parent); ++i) {
    lv_obj_t *found = find_widget(lv_obj_get_child(parent, (int32_t)i), type);
    if (found) return found;
  }
  return NULL;
}

static lv_obj_t *find_visible_label(lv_obj_t *parent, const char *text) {
  if (lv_obj_has_flag(parent, LV_OBJ_FLAG_HIDDEN)) return NULL;
  if (lv_obj_check_type(parent, &lv_label_class)
      && strcmp(lv_label_get_text(parent), text) == 0) return parent;
  for (uint32_t i = 0; i < lv_obj_get_child_count(parent); ++i) {
    lv_obj_t *found = find_visible_label(lv_obj_get_child(parent, (int32_t)i), text);
    if (found) return found;
  }
  return NULL;
}

#endif
