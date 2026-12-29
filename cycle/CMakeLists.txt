if(NOT CONFIG_ZMK_SPLIT OR CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
  target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/behavior_cycle.c)
endif()

if(CONFIG_ZMK_SPLIT_ROLE_CENTRAL AND CONFIG_NICE_VIEW_WIDGET_STATUS)
  target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/dial.c)
  target_include_directories(app PRIVATE ${CMAKE_SOURCE_DIR}/boards/shields/nice_view/widgets)
endif()
