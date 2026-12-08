#include "esp32_uart_link.h"
#include "esp_attr.h"
#include "esp_err.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

enum { DISPLAY_WIDTH = 800, DISPLAY_HEIGHT = 480, STRIP_ROWS = 16 };
static WORD_ALIGNED_ATTR uint16_t draw_buffer[DISPLAY_WIDTH * STRIP_ROWS];
static const uart_port_t peer_port = UART_NUM_1;

static uint32_t milliseconds(void) {
  return (uint32_t)(esp_timer_get_time() / 1000);
}

static void flush_memory(lv_display_t *display, const lv_area_t *area, uint8_t *pixels) {
  (void)area;
  (void)pixels;
  lv_display_flush_ready(display);
}

static void configure_loopback(void) {
  const uart_config_t config = {
    .baud_rate = 115200,
    .data_bits = UART_DATA_8_BITS,
    .parity = UART_PARITY_DISABLE,
    .stop_bits = UART_STOP_BITS_1,
    .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
    .source_clk = UART_SCLK_DEFAULT,
  };
  ESP_ERROR_CHECK(uart_param_config(peer_port, &config));
  ESP_ERROR_CHECK(uart_driver_install(peer_port, 256, 0, 0, NULL, 0));
  /* Keep the test peer inside the UART peripheral, with no GPIO routing. */
  ESP_ERROR_CHECK(uart_set_loop_back(peer_port, true));
}

static void publish_peer_state(uint16_t sequence) {
  const OpenBrewLinkMessage message = {
    .type = OPENBREW_LINK_STATE,
    .sequence = sequence,
    .data.state = {
      .boot_id = 1,
      .next_request_id = 1,
      .flags = OPENBREW_LINK_TEMP_VALID,
      .temperature_centi_c = 9210,
      .target_temperature_centi_c = 9300,
      .target_weight_deci_g = 360,
    },
  };
  uint8_t wire[OPENBREW_LINK_MAX_FRAME];
  const size_t size = openbrew_link_encode(&message, wire, sizeof(wire));
  ESP_ERROR_CHECK(size && uart_write_bytes(peer_port, wire, size) == (int)size
                  ? ESP_OK : ESP_FAIL);
}

void app_main(void) {
  ESP_ERROR_CHECK(nvs_flash_init());
  configure_loopback();
  OpenBrewEsp32Uart uart;
  ESP_ERROR_CHECK(openbrew_esp32_uart_init(&uart, peer_port) ? ESP_OK : ESP_FAIL);

  lv_init();
  lv_tick_set_cb(milliseconds);
  lv_display_t *panel = lv_display_create(DISPLAY_WIDTH, DISPLAY_HEIGHT);
  ESP_ERROR_CHECK(panel ? ESP_OK : ESP_ERR_NO_MEM);
  lv_display_set_color_format(panel, LV_COLOR_FORMAT_RGB565);
  lv_display_set_buffers(panel, draw_buffer, NULL, sizeof(draw_buffer), LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(panel, flush_memory);
  OpenBrewDisplay *view = openbrew_display_create(lv_display_get_screen_active(panel),
                                                 openbrew_display_link_action, &uart.display);
  ESP_ERROR_CHECK(view ? ESP_OK : ESP_ERR_NO_MEM);

  uint16_t sequence = 0;
  uint32_t last_state = milliseconds() - OPENBREW_LINK_STATE_PERIOD_MS;
  for (;;) {
    const uint32_t now = milliseconds();
    if (now - last_state >= OPENBREW_LINK_STATE_PERIOD_MS) {
      publish_peer_state(sequence++);
      last_state = now;
    }
    openbrew_esp32_uart_poll(&uart, now);
    openbrew_display_update(view, &uart.display.snapshot);
    lv_timer_handler();
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}
