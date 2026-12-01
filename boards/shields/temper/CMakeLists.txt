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

# ---------------------------------------------------------------------------
# Which Artwork the Peripheral half carries.
#
# A plain CMake cache variable, set per matrix entry in build.yaml:
#
#     cmake-args: -DTEMPER_ARTWORK=chocolate
#
# The reusable build workflow passes `matrix.cmake-args` straight through to
# `west build` (unquoted, so it is word-split by the shell), which is why this is
# a CMake variable and not a Kconfig one. A string-valued `-DCONFIG_...=` would
# have to survive that shell word-splitting with its quotes intact and lands in
# Kconfig as a malformed literal, and an undefined symbol assignment is either a
# fatal error or — worse — silently inert when the symbol is dependency-gated.
# A cache variable has neither problem: no Kconfig namespace, no quoting rules,
# and one place to validate it.
#
# Valid names are the committed data files in display/art/, so adding a piece
# does not mean editing this file: the generator writes display/art/<name>.c and
# the name is accepted here automatically.
#
# The default is a real piece rather than "none", because a build with no
# argument must still produce a working panel: the Peripheral half always has a
# Status Screen, and a screen with no picture would be a regression in the
# artifact even though it would compile.
set(TEMPER_ARTWORK "chocolate" CACHE STRING
    "Artwork the Peripheral half carries; a name from boards/shields/temper/display/art")

set(TEMPER_ART_DIR ${CMAKE_CURRENT_LIST_DIR}/display/art)
# The glob only builds the list of names for an error message; the test that
# accepts or rejects a name is the EXISTS() below, which cannot go stale. (A glob
# is evaluated when CMake configures, so a piece added mid-build would be missing
# from the message until the next configure — which the mistake would trigger.)
file(GLOB TEMPER_ARTWORK_NAMES RELATIVE ${TEMPER_ART_DIR} ${TEMPER_ART_DIR}/*.c)
list(TRANSFORM TEMPER_ARTWORK_NAMES REPLACE "\\.c$" "")
list(SORT TEMPER_ARTWORK_NAMES)
string(REPLACE ";" ", " TEMPER_ARTWORK_CHOICES "${TEMPER_ARTWORK_NAMES}")

# The name reaches a file path and a preprocessor definition, so it is allowed to
# be nothing but a lower-case identifier: no slashes, no dots, no dashes.
if(NOT TEMPER_ARTWORK MATCHES "^[a-z][a-z0-9_]*$")
  message(FATAL_ERROR
    "TEMPER_ARTWORK='${TEMPER_ARTWORK}' is not a valid Artwork name "
    "(lower-case letters, digits and underscores, starting with a letter). "
    "Available: ${TEMPER_ARTWORK_CHOICES}")
endif()
if(NOT EXISTS ${TEMPER_ART_DIR}/${TEMPER_ARTWORK}.c)
  message(FATAL_ERROR
    "TEMPER_ARTWORK='${TEMPER_ARTWORK}' is not a known Artwork: there is no "
    "${TEMPER_ART_DIR}/${TEMPER_ARTWORK}.c. Available: ${TEMPER_ARTWORK_CHOICES}. "
    "Add a piece with scripts/artwork.sh, or pick one of those.")
endif()

message(STATUS "Temper Artwork: ${TEMPER_ARTWORK}")

if(CONFIG_ZMK_DISPLAY AND CONFIG_ZMK_DISPLAY_STATUS_SCREEN_CUSTOM)
  zephyr_library()

  # The app's own headers (zmk/display.h, zmk/display/status_screen.h,
  # zmk/keymap.h) are PRIVATE to the app target, so a library created here has
  # to be pointed at them. Same line as the in-tree nice_view shield.
  zephyr_library_include_directories(${CMAKE_SOURCE_DIR}/include)

  # The shapes both halves draw with — a lit rectangle, an outline, a lit label,
  # the Segmented Fill's lit count, and the battery reading. Compiled into either
  # half, so it is added here rather than inside the role branches below.
  zephyr_library_sources(display/mono_objects.c)

  # Each half supplies its own Status Screen, and exactly one of these files
  # defines zmk_display_status_screen(). They are selected at build time, not
  # branched on at runtime: the two halves are two separate firmware images
  # built from temper_left and temper_right, and ZMK_SPLIT_ROLE_CENTRAL is set
  # for temper_left only (boards/shields/temper/Kconfig.defconfig). A half
  # therefore cannot compile, let alone draw, the other half's screen.
  if(NOT CONFIG_ZMK_SPLIT OR CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    zephyr_library_sources(display/status_central.c)
    zephyr_library_sources(display/icons.c)
    # The digits and letters the owner drew, with their metric tables. Generated by
    # scripts/marks/build_marks.py; every glyph is stored rotated and complemented.
    zephyr_library_sources(display/marks/marks.c)
    zephyr_library_sources(display/widgets/battery_level.c)
    zephyr_library_sources(display/widgets/connection.c)
    zephyr_library_sources(display/widgets/layer_name.c)
  else()
    # The Artwork data is generated from the committed masters and checked
    # before it is compiled. Both halves of that live in scripts/artwork/:
    # generate_artwork.py writes the data and proves it decodes back to the
    # sprite it came from, check_generated.py re-proves the committed copy still
    # decodes to what the manifest recorded. This is the second one, run here so
    # that corrupted or hand-edited image data fails the build instead of
    # reaching a panel. It needs nothing but Python, which Zephyr has already
    # found by the time this file is read.
    #
    # It is given display/layout.h as well, because the corner the data was
    # cleared with and the panel it was packed for are recorded in the manifest
    # and nothing else in a build compares them with the header the firmware
    # draws from. Moving TEMPER_CORNER_* and not regenerating would otherwise
    # pass here while re-verifying the old rectangle.
    if(NOT Python3_EXECUTABLE)
      message(FATAL_ERROR
        "No Python interpreter: the Artwork data cannot be verified before it is "
        "compiled. Zephyr finds one for its own build scripts, so this is a "
        "broken environment rather than a supported configuration.")
    endif()
    execute_process(
      COMMAND ${Python3_EXECUTABLE}
              ${CMAKE_CURRENT_LIST_DIR}/../../../scripts/artwork/check_generated.py
              --manifest ${CMAKE_CURRENT_LIST_DIR}/art/manifest.json
              --out ${TEMPER_ART_DIR}
              --layout ${CMAKE_CURRENT_LIST_DIR}/display/layout.h
              --quiet
      RESULT_VARIABLE TEMPER_ARTWORK_CHECK_RESULT
      OUTPUT_VARIABLE TEMPER_ARTWORK_CHECK_OUTPUT
      ERROR_VARIABLE TEMPER_ARTWORK_CHECK_ERROR)
    if(NOT TEMPER_ARTWORK_CHECK_RESULT EQUAL 0)
      message(FATAL_ERROR
        "The committed Artwork data failed verification, so this build would ship "
        "a corrupted picture:\n${TEMPER_ARTWORK_CHECK_ERROR}${TEMPER_ARTWORK_CHECK_OUTPUT}")
    endif()

    # What the C sources see: **the definition itself is the signal, and its value
    # is not read.** display/artwork.h refuses to compile when the macro is absent,
    # so a hand-run build that never reached this file fails loudly instead of
    # drawing nothing; nothing anywhere tests the value. It carries the selected
    # name anyway because a definition that said nothing would be a worse thing to
    # read in a build log, and because a string literal used nowhere in the sources
    # reaches no object file — the preprocessor drops it, so it costs no flash and
    # needs no list of pieces maintained here.
    #
    # Deliberately one definition and not one per piece: nothing reads a
    # `TEMPER_ARTWORK_<NAME>` switch, and a build that had one would invite a
    # `#ifdef` in the display code that makes adding a fifth piece a code change
    # rather than a data one. A piece that ever genuinely needs different code is
    # the moment to add the switch back, not before.
    zephyr_library_compile_definitions(TEMPER_ARTWORK_SELECTED="${TEMPER_ARTWORK}")

    zephyr_library_sources(display/status_peripheral.c)
    # The marks this half draws come from the generated set, which is shared by both
    # halves; icons.c is no longer compiled into either.
    zephyr_library_sources(display/marks/marks.c)
    # The value and Charging Indicator, shared with the Central half so the two
    # halves cannot lay the number out differently.
    zephyr_library_sources(display/widgets/battery_level.c)
    # This half's link to the Central: the only connection fact a Peripheral can
    # establish about itself.
    zephyr_library_sources(display/widgets/peripheral_link.c)
    # Exactly one Artwork is compiled into an image; that file defines both the
    # image data and the `temper_artwork` the Status Screen draws.
    zephyr_library_sources(display/art/${TEMPER_ARTWORK}.c)
  endif()

  # ---------------------------------------------------------------------------
  # Exactly one Status Screen, checked rather than intended.
  #
  # ZMK declares zmk_display_status_screen() weak, returning NULL. A half whose
  # image contains no strong definition therefore links cleanly and boots to a
  # blank panel: app/src/display/main.c returns before lv_scr_load() and
  # unblank_display_cb(), and the images build with CONFIG_LOG=n, so even the
  # "No status screen provided" message is not compiled in. Nothing about that
  # failure is visible in a build log or a symbol table unless you go looking, and
  # the panel simply stays dark. The opposite mistake — both screens compiled —
  # is already loud ("multiple definition of 'zmk_display_status_screen'"), so the
  # silent direction is the one worth a check.
  #
  # The check reads the sources that were actually registered on this library, so
  # it is not a restatement of the `if()` above: deleting a
  # zephyr_library_sources() line for a screen, or letting both branches add one,
  # changes the count. The second half of it verifies that each registered screen
  # really defines the symbol, because a rename inside the file would otherwise
  # link against the weak stub and ship the same dark panel.
  # ---------------------------------------------------------------------------
  get_target_property(TEMPER_LIBRARY_SOURCES ${ZEPHYR_CURRENT_LIBRARY} SOURCES)
  set(TEMPER_STATUS_SCREENS "")
  foreach(source IN LISTS TEMPER_LIBRARY_SOURCES)
    if(source MATCHES "status_(central|peripheral)\\.c$")
      list(APPEND TEMPER_STATUS_SCREENS "${source}")
    endif()
  endforeach()
  list(LENGTH TEMPER_STATUS_SCREENS TEMPER_STATUS_SCREEN_COUNT)
  if(NOT TEMPER_STATUS_SCREEN_COUNT EQUAL 1)
    message(FATAL_ERROR
      "This image must contain exactly one Status Screen, but "
      "${TEMPER_STATUS_SCREEN_COUNT} were registered (${TEMPER_STATUS_SCREENS}). "
      "With none, zmk_display_status_screen() falls back to ZMK's weak NULL stub "
      "and the panel never lights — silently, because CONFIG_LOG is off in these "
      "images. With two, the link fails on a duplicate definition. Add or remove a "
      "zephyr_library_sources() line above; one half supplies one screen.")
  endif()
  foreach(screen IN LISTS TEMPER_STATUS_SCREENS)
    set(TEMPER_SCREEN_FILE ${CMAKE_CURRENT_LIST_DIR}/${screen})
    if(NOT EXISTS ${TEMPER_SCREEN_FILE})
      message(FATAL_ERROR
        "${screen} is registered as this half's Status Screen but "
        "${TEMPER_SCREEN_FILE} does not exist.")
    endif()
    file(READ ${TEMPER_SCREEN_FILE} TEMPER_SCREEN_TEXT)
    if(NOT TEMPER_SCREEN_TEXT MATCHES "lv_obj_t[ ]*\\*[ ]*zmk_display_status_screen[ ]*\\(")
      message(FATAL_ERROR
        "${screen} is registered as this half's Status Screen but does not define "
        "lv_obj_t *zmk_display_status_screen(...). Without that strong definition "
        "the image links against ZMK's weak NULL stub and ships a panel that never "
        "lights.")
    endif()
  endforeach()
endif()
