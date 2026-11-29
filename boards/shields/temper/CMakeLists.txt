# SPDX-License-Identifier: MIT
#
# The temper shield's own build file. This is what makes the display stack in
# this directory part of the firmware at all.
#
# A Zephyr module with no `cmake:` hook in zephyr/module.yml compiles nothing,
# and this repository has none. It does not need one: because the module sets
# `settings: board_root: .`, this shield directory is found by
# zephyr/cmake/modules/shields.cmake, and zephyr/boards/shields/CMakeLists.txt
# adds the directory of every *selected* shield with add_subdirectory(). This is
# the same file position and the same mechanism the in-tree nice_view shield
# uses for its status screen.
#
# The consequence is relied on deliberately: a build that selects neither
# temper_left nor temper_right — the settings reset artifact — does not
# evaluate this file, so no display source is compiled into it and the display
# sources never have to be written for a build with no display.
#
# The second guard is the display's own Kconfig, so that selecting a temper
# shield with the display switched off compiles nothing either.

if(CONFIG_ZMK_DISPLAY AND CONFIG_ZMK_DISPLAY_STATUS_SCREEN_CUSTOM)
  zephyr_library()

  # The app's own headers (zmk/display.h, zmk/display/status_screen.h,
  # zmk/keymap.h) are PRIVATE to the app target, so a library created here has
  # to be pointed at them. Same line as the in-tree nice_view shield.
  zephyr_library_include_directories(${CMAKE_SOURCE_DIR}/include)

  # Each half supplies its own Status Screen, and exactly one of these files
  # defines zmk_display_status_screen(). They are selected at build time, not
  # branched on at runtime: the two halves are two separate firmware images
  # built from temper_left and temper_right, and ZMK_SPLIT_ROLE_CENTRAL is set
  # for temper_left only (boards/shields/temper/Kconfig.defconfig). A half
  # therefore cannot compile, let alone draw, the other half's screen.
  if(NOT CONFIG_ZMK_SPLIT OR CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    zephyr_library_sources(display/status_central.c)
    zephyr_library_sources(display/icons.c)
    zephyr_library_sources(display/widgets/battery_level.c)
    zephyr_library_sources(display/widgets/connection.c)
    zephyr_library_sources(display/widgets/layer_name.c)
  else()
    zephyr_library_sources(display/status_peripheral.c)
  endif()
endif()
