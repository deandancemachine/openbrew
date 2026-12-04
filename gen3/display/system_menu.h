#ifndef OPENBREW_SYSTEM_MENU_H
#define OPENBREW_SYSTEM_MENU_H

#include "lvgl.h"

typedef struct {
  lv_obj_t *root;
  lv_obj_t *list;
  lv_obj_t *heading;
  lv_obj_t *navigation;
  lv_obj_t *aux_label;
  void (*toggle_aux)(void *context);
  bool (*set_close_graph)(void *context, bool enabled);
  void *context;
  bool auxiliary_visible;
  bool close_graph_at_brew_off;
} OpenBrewSystemMenu;

void openbrew_system_menu_init(OpenBrewSystemMenu *menu, lv_obj_t *parent,
                               void (*toggle_aux)(void *), bool (*set_close_graph)(void *, bool), void *context);
void openbrew_system_menu_show(OpenBrewSystemMenu *menu, bool visible);
void openbrew_system_menu_set_aux(OpenBrewSystemMenu *menu, bool visible);

#endif
