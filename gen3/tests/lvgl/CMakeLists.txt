cmake_minimum_required(VERSION 3.20)
project(openbrew_display_preview LANGUAGES C CXX ASM)

if(NOT IS_DIRECTORY "${LVGL_SOURCE_DIR}")
  message(FATAL_ERROR "Set LVGL_SOURCE_DIR to a checkout of LVGL v9.4.0")
endif()

set(LV_BUILD_CONF_PATH "${CMAKE_CURRENT_SOURCE_DIR}/lv_conf.h" CACHE FILEPATH "")
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "")
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "")
set(CONFIG_LV_USE_THORVG_INTERNAL OFF CACHE BOOL "")
add_subdirectory("${LVGL_SOURCE_DIR}" lvgl)

add_executable(openbrew_display_preview preview.c ../../display/openbrew_display.c)
target_include_directories(openbrew_display_preview PRIVATE ../../display/include)
target_compile_features(openbrew_display_preview PRIVATE c_std_99)
target_link_libraries(openbrew_display_preview PRIVATE lvgl::lvgl)
if(NOT MSVC)
  target_compile_options(openbrew_display_preview PRIVATE -Wall -Wextra -Werror)
endif()

enable_testing()
add_test(NAME display_interactions COMMAND openbrew_display_preview)
