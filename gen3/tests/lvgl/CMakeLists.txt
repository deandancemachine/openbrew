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

add_library(openbrew_display_ui STATIC ../../display/openbrew_display.c ../../display/system_menu.c)
target_include_directories(openbrew_display_ui PUBLIC ../../display/include)
target_compile_features(openbrew_display_ui PUBLIC c_std_99)
target_link_libraries(openbrew_display_ui PUBLIC lvgl::lvgl)

add_executable(openbrew_display_preview preview.c)
target_link_libraries(openbrew_display_preview PRIVATE openbrew_display_ui)

add_executable(openbrew_machine_link_test machine_link_test.c
  ../../controller/controller_link.c ../../display/display_link.c
  ../../common/machine_link.c ../../common/uart_frame.c)
target_include_directories(openbrew_machine_link_test PRIVATE ../../controller ../../common)
target_link_libraries(openbrew_machine_link_test PRIVATE openbrew_display_ui)

add_executable(openbrew_maintenance_sim_test
  ../maintenance/maintenance_sim.c ../maintenance/maintenance_sim_test.c)
target_compile_features(openbrew_maintenance_sim_test PRIVATE c_std_99)
if(NOT MSVC)
  target_compile_options(openbrew_maintenance_sim_test PRIVATE -Wall -Wextra -Werror)
endif()

add_executable(openbrew_uart_v1_test ../test_uart_protocol.c ../../common/uart_protocol.c ../../common/uart_frame.c)
target_compile_features(openbrew_uart_v1_test PRIVATE c_std_99)
target_include_directories(openbrew_uart_v1_test PRIVATE ../../common)
add_executable(openbrew_profile_sim_test ../profiles/profile_sim.c ../profiles/profile_sim_test.c
  ../../controller/controller_link.c ../../common/machine_link.c ../../common/uart_frame.c)
target_include_directories(openbrew_profile_sim_test PRIVATE ../../controller ../../common)
target_link_libraries(openbrew_profile_sim_test PRIVATE openbrew_display_ui)

add_executable(openbrew_profile_display_test profile_display_test.c ../profiles/profile_sim.c
  ../../controller/controller_link.c ../../display/display_link.c
  ../../common/machine_link.c ../../common/uart_frame.c)
target_include_directories(openbrew_profile_display_test PRIVATE ../profiles ../../controller ../../common)
target_link_libraries(openbrew_profile_display_test PRIVATE openbrew_display_ui)
if(NOT MSVC)
  target_link_libraries(openbrew_profile_sim_test PRIVATE m)
  target_link_libraries(openbrew_profile_display_test PRIVATE m)
  foreach(target openbrew_display_ui openbrew_display_preview openbrew_machine_link_test openbrew_uart_v1_test
                 openbrew_profile_sim_test openbrew_profile_display_test)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror)
  endforeach()
endif()

enable_testing()
add_test(NAME maintenance_simulation COMMAND openbrew_maintenance_sim_test)
add_test(NAME display_interactions COMMAND openbrew_display_preview)
add_test(NAME machine_link COMMAND openbrew_machine_link_test)
add_test(NAME uart_v1_regression COMMAND openbrew_uart_v1_test)
add_test(NAME profile_simulation COMMAND openbrew_profile_sim_test)
add_test(NAME profile_display_integration COMMAND openbrew_profile_display_test)
