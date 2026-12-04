#include "openbrew_display.h"
#include "nvs.h"

static bool load(void *context, uint8_t *value) {
  (void)context;
  nvs_handle_t handle;
  if (nvs_open("openbrew_ui", NVS_READONLY, &handle) != ESP_OK) return false;
  esp_err_t result = nvs_get_u8(handle, "preferences", value);
  nvs_close(handle);
  return result == ESP_OK;
}

static bool save(void *context, uint8_t value) {
  (void)context;
  nvs_handle_t handle;
  if (nvs_open("openbrew_ui", NVS_READWRITE, &handle) != ESP_OK) return false;
  esp_err_t result = nvs_set_u8(handle, "preferences", value);
  if (result == ESP_OK) result = nvs_commit(handle);
  nvs_close(handle);
  return result == ESP_OK;
}

const OpenBrewPreferenceStore openbrew_nvs_store = {load, save, NULL};
