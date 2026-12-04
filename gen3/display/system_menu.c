#include "system_menu.h"

enum { BACKGROUND = 0x161a17, SURFACE = 0x222823, LINE = 0x3a453b, TEXT = 0xf4efe0, MUTED = 0xaebbaa };
enum { BOILER, MACHINE, DISPLAY, SCALES, WATER_LIGHT, NETWORK, MAINTENANCE, ABOUT, CATEGORY_COUNT };

typedef struct {
  const char *title;
  const char *rows[11];
} MenuPage;

static const MenuPage pages[CATEGORY_COUNT] = {
  [BOILER] = {"Boiler", {"Steam temperature", "Temperature offset", "Brew Delta", "DreamSteam",
                        "Heater pulse width (HPWR)", "Main divider", "Brew divider", "Startup heat delta"}},
  [MACHINE] = {"Machine", {"Pump Zero", "Mains frequency", "Momentary switches", "Alternative flush", "Cafe mode"}},
  [DISPLAY] = {"Display", {"Water & scale panel", "Brightness", "Sleep timeout", "Return home after brew",
                          "Close graph at brew off", "Dark mode", "Theme and accent", "Home tiles", "Simple UI", "Language"}},
  [SCALES] = {"Scales", {"Hardware scales", "Load cell calibration", "Bluetooth scales", "Auto-connect and pinned scale",
                        "Predictive weighing", "Tare"}},
  [WATER_LIGHT] = {"Water & lighting", {"Tank level calibration", "LED enable", "LED color and brightness", "Brew lighting mode"}},
  [NETWORK] = {"Network & services", {"Wi-Fi and access point", "Time zone", "MQTT and Home Assistant",
                                    "Shot uploads and service tokens"}},
  [MAINTENANCE] = {"Maintenance", {"Service history", "Flush and backflush", "Descale",
                                   "Pump test", "Valve tests", "LED test"}},
  [ABOUT] = {"About & updates", {"Display and controller versions", "Firmware updates", "Release channel"}},
};

static lv_obj_t *text(lv_obj_t *parent, const char *value, int32_t x, int32_t y, uint32_t color) {
  lv_obj_t *label = lv_label_create(parent);
  lv_label_set_text(label, value);
  lv_obj_set_pos(label, x, y);
  lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
  return label;
}

static lv_obj_t *button(lv_obj_t *parent, const char *value, int32_t x, int32_t y,
                        int32_t width, int32_t height) {
  lv_obj_t *obj = lv_button_create(parent);
  lv_obj_set_pos(obj, x, y);
  lv_obj_set_size(obj, width, height);
  lv_obj_set_style_bg_color(obj, lv_color_hex(SURFACE), 0);
  lv_obj_set_style_bg_color(obj, lv_color_hex(LINE), LV_STATE_PRESSED);
  lv_obj_set_style_shadow_width(obj, 0, 0);
  lv_obj_set_style_radius(obj, 9, 0);
  lv_obj_center(text(obj, value, 0, 0, TEXT));
  return obj;
}

static void toggle(lv_event_t *event) {
  OpenBrewSystemMenu *menu = lv_event_get_user_data(event);
  menu->toggle_aux(menu->context);
}

static void toggle_close_graph(lv_event_t *event) {
  OpenBrewSystemMenu *menu = lv_event_get_user_data(event);
  bool enabled = !menu->close_graph_at_brew_off;
  if (!menu->set_close_graph(menu->context, enabled)) return;
  menu->close_graph_at_brew_off = enabled;
  lv_obj_t *control = lv_event_get_target_obj(event);
  lv_label_set_text(lv_obj_get_child(control, 0), menu->close_graph_at_brew_off ? "On" : "Off");
}

static void render_page(OpenBrewSystemMenu *menu, unsigned category) {
  const MenuPage *page = &pages[category];
  for (unsigned i = 0; i < CATEGORY_COUNT; ++i) {
    lv_obj_t *nav_button = lv_obj_get_child(menu->navigation, (int32_t)i);
    lv_obj_set_style_bg_color(nav_button, lv_color_hex(i == category ? LINE : SURFACE), 0);
  }
  lv_label_set_text(menu->heading, page->title);
  lv_obj_clean(menu->list);
  menu->aux_label = NULL;
  lv_obj_scroll_to_y(menu->list, 0, LV_ANIM_OFF);
  for (unsigned i = 0; i < sizeof(page->rows) / sizeof(page->rows[0]) && page->rows[i]; ++i) {
    lv_obj_t *row = lv_obj_create(menu->list);
    lv_obj_remove_style_all(row);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(row, 506, 46);
    lv_obj_set_pos(row, 0, (int32_t)i * 49);
    lv_obj_set_style_bg_color(row, lv_color_hex(SURFACE), 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(row, 7, 0);
    text(row, page->rows[i], 12, 15, TEXT);
    if (category == DISPLAY && i == 0) {
      lv_obj_t *control = button(row, menu->auxiliary_visible ? "On" : "Off", 408, 1, 86, 44);
      menu->aux_label = lv_obj_get_child(control, 0);
      lv_obj_add_event_cb(control, toggle, LV_EVENT_CLICKED, menu);
    } else if (category == DISPLAY && i == 4) {
      lv_obj_t *control = button(row, menu->close_graph_at_brew_off ? "On" : "Off", 408, 1, 86, 44);
      lv_obj_add_event_cb(control, toggle_close_graph, LV_EVENT_CLICKED, menu);
    } else {
      lv_obj_t *status = text(row, "Backend required", 0, 0, MUTED);
      lv_obj_align(status, LV_ALIGN_RIGHT_MID, -13, 0);
    }
  }
}

static void select_page(lv_event_t *event) {
  OpenBrewSystemMenu *menu = lv_event_get_user_data(event);
  lv_obj_t *category = lv_event_get_target_obj(event);
  render_page(menu, (unsigned)lv_obj_get_index(category));
}

static void close_menu(lv_event_t *event) {
  OpenBrewSystemMenu *menu = lv_event_get_user_data(event);
  openbrew_system_menu_show(menu, false);
}

void openbrew_system_menu_init(OpenBrewSystemMenu *menu, lv_obj_t *parent,
                               void (*toggle_aux)(void *), bool (*set_close_graph)(void *, bool), void *context) {
  menu->toggle_aux = toggle_aux;
  menu->set_close_graph = set_close_graph;
  menu->context = context;
  menu->auxiliary_visible = true;
  menu->root = lv_obj_create(parent);
  lv_obj_remove_style_all(menu->root);
  lv_obj_set_size(menu->root, 800, 480);
  lv_obj_remove_flag(menu->root, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(menu->root, lv_color_hex(BACKGROUND), 0);
  lv_obj_set_style_bg_opa(menu->root, LV_OPA_COVER, 0);

  lv_obj_t *title = text(menu->root, "System", 24, 22, TEXT);
#if LV_FONT_MONTSERRAT_28
  lv_obj_set_style_text_font(title, &lv_font_montserrat_28, 0);
#else
  (void)title;
#endif
  lv_obj_add_event_cb(button(menu->root, "Back", 674, 13, 102, 46), close_menu, LV_EVENT_CLICKED, menu);
  lv_obj_t *nav = menu->navigation = lv_obj_create(menu->root);
  lv_obj_remove_style_all(nav);
  lv_obj_remove_flag(nav, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_pos(nav, 24, 72);
  lv_obj_set_size(nav, 207, 400);
  for (unsigned i = 0; i < CATEGORY_COUNT; ++i) {
    lv_obj_t *category = button(nav, pages[i].title, 0, (int32_t)i * 49, 207, 44);
    lv_obj_add_event_cb(category, select_page, LV_EVENT_CLICKED, menu);
  }

  menu->heading = text(menu->root, "", 254, 78, TEXT);
#if LV_FONT_MONTSERRAT_20
  lv_obj_set_style_text_font(menu->heading, &lv_font_montserrat_20, 0);
#endif
  menu->list = lv_obj_create(menu->root);
  lv_obj_remove_style_all(menu->list);
  lv_obj_set_pos(menu->list, 254, 111);
  lv_obj_set_size(menu->list, 522, 350);
  lv_obj_set_scroll_dir(menu->list, LV_DIR_VER);
  render_page(menu, MACHINE);
  openbrew_system_menu_show(menu, false);
}

void openbrew_system_menu_show(OpenBrewSystemMenu *menu, bool visible) {
  if (visible) lv_obj_remove_flag(menu->root, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(menu->root, LV_OBJ_FLAG_HIDDEN);
}

void openbrew_system_menu_set_aux(OpenBrewSystemMenu *menu, bool visible) {
  menu->auxiliary_visible = visible;
  if (menu->aux_label) lv_label_set_text(menu->aux_label, visible ? "On" : "Off");
}
