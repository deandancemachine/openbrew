idf_component_register(
  SRCS "openbrew_display.c" "system_menu.c" "display_nvs.c" "display_link.c" "esp32_uart_link.c"
       "../common/machine_link.c" "../common/uart_frame.c"
  INCLUDE_DIRS "include" "../common"
  REQUIRES esp_driver_uart
  PRIV_REQUIRES nvs_flash
)
