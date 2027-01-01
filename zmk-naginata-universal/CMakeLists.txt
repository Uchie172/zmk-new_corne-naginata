if (CONFIG_NAGINATA AND ((NOT CONFIG_ZMK_SPLIT) OR CONFIG_ZMK_SPLIT_ROLE_CENTRAL))
  set(NAGINATA_LAYOUT "${CMAKE_CURRENT_LIST_DIR}/layouts/sadie" CACHE PATH "Layout YAML directory")
  set(ng_generated "${CMAKE_CURRENT_BINARY_DIR}/layout")
  set(generator "${CMAKE_CURRENT_LIST_DIR}/tools/generate.py")
  file(GLOB layout_files CONFIGURE_DEPENDS "${NAGINATA_LAYOUT}/*.yaml")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${layout_files} "${generator}" "${CMAKE_CURRENT_LIST_DIR}/src/naginata_func.c")
  execute_process(COMMAND "${Python3_EXECUTABLE}" "${generator}" --layout "${NAGINATA_LAYOUT}"
    --out "${ng_generated}" COMMAND_ERROR_IS_FATAL ANY)
  target_include_directories(app PRIVATE "${ng_generated}")
  target_sources(app PRIVATE src/behaviors/behavior_naginata.c)
  target_sources(app PRIVATE src/naginata_func.c)
endif()

zephyr_include_directories(include)
