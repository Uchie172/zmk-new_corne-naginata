add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../zmk-naginata-universal" naginata-universal)

if(NOT CONFIG_ZMK_SPLIT OR CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
  target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/behavior_cycle.c)
endif()

if(CONFIG_NICE_VIEW_WIDGET_STATUS)
  target_include_directories(app PRIVATE ${CMAKE_SOURCE_DIR}/boards/shields/nice_view/widgets)
  if(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/dial.c ${CMAKE_CURRENT_LIST_DIR}/os_logo.c)
  endif()
  if(CONFIG_ZMK_SPLIT_RELAY_EVENT)
    target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/dial_sync.c)
  endif()
endif()

# Both stock nice!view widgets call draw_battery before rotating their top canvas.
if(CONFIG_NICE_VIEW_WIDGET_STATUS AND CONFIG_ZMK_BATTERY)
  target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/battery_percent.c)
  zephyr_ld_options(-Wl,--wrap=draw_battery,--wrap=lv_canvas_draw_text)
endif()

if(CONFIG_NICE_VIEW_WIDGET_STATUS AND CONFIG_ZMK_SPLIT_ROLE_CENTRAL AND CONFIG_ZMK_RGB_UNDERGLOW)
  target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/notice_hooks.c)
  foreach(command on off select_effect set_hsb change_spd)
    zephyr_ld_options(-Wl,--wrap=zmk_rgb_underglow_${command})
  endforeach()
endif()

if(CONFIG_ZMK_RGB_UNDERGLOW AND CONFIG_ZMK_SPLIT_RELAY_EVENT)
  target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/rgb_idle.c)
endif()

# The Zephyr strip API is static inline. Intercept only ZMK's underglow frames.
if(CONFIG_ZMK_RGB_UNDERGLOW AND CONFIG_NICE_VIEW_WIDGET_STATUS AND CONFIG_ZMK_SPLIT_RELAY_EVENT)
  set_property(SOURCE ${CMAKE_SOURCE_DIR}/src/rgb_underglow.c TARGET_DIRECTORY app
    APPEND PROPERTY COMPILE_OPTIONS "-include${CMAKE_CURRENT_LIST_DIR}/rgb_frame.h")
endif()
