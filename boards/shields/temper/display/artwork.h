/*
 * SPDX-License-Identifier: MIT
 *
 * The chosen Artwork, as the Peripheral half's Status Screen sees it.
 *
 * An Artwork is a one-bit image set (GLOSSARY.md): one frame or a sequence of
 * them, at the panel's size, with its own frame delay. Which one a build carries
 * is chosen by -DTEMPER_ARTWORK=<name> in the build matrix, not at runtime and
 * not by a branch in this code: `boards/shields/temper/CMakeLists.txt` validates
 * the name and compiles exactly one data file from display/art/, and that file
 * defines the single `temper_artwork` object below. Adding a piece therefore
 * adds data, not display code.
 *
 * The data itself is generated and verified — see boards/shields/temper/art/
 * README.md, scripts/artwork.sh, and the configure-time check in the CMakeLists.
 * Nothing here parses or converts it at run time: an I1 descriptor pointed at by
 * lv_image is drawn bit for bit onto this panel's one-bit-per-pixel render
 * buffer, so a frame costs no frame buffer and no conversion, only its own
 * `lv_image_t` in the LVGL heap while it is displayed.
 */

#pragma once

#include <lvgl.h>
#include <zephyr/sys/util.h>

/*
 * A build that compiled a display source without going through the shield's
 * CMake hook has no Artwork selected and would otherwise link a screen that
 * draws nothing. What this file tests is the macro's *presence*; its value is the
 * selected piece's name and nothing here reads it. It is a string because a string
 * costs nothing to keep — an unreferenced literal reaches no object file — and
 * because spelling it needs no list of pieces to be maintained here.
 */
#ifndef TEMPER_ARTWORK_SELECTED
#error "-DTEMPER_ARTWORK=<name> was not passed: no Artwork is selected for this build"
#endif

/*
 * The two descriptor numbers the generator writes as literals, because the
 * build-time verifier (scripts/artwork/check_generated.py) has to read them out
 * of C text and cannot evaluate a macro. Pinning them here means a graphics
 * library that ever changed either value fails this build instead of leaving the
 * committed data quietly wrong.
 */
BUILD_ASSERT(LV_IMAGE_HEADER_MAGIC == 0x19, "the I1 descriptor magic changed");
BUILD_ASSERT(LV_COLOR_FORMAT_I1 == 0x07, "the I1 colour format changed");

struct temper_artwork {
    /* The frames, in order: at least one, all at the panel's size. */
    const lv_image_dsc_t * const *frames;
    uint8_t frame_count;

    /*
     * How long each frame is held. 0 means the piece has nothing to animate.
     *
     * A piece with more than one frame has to declare a non-zero delay: the
     * Peripheral Status Screen turns this pair into one animation duration
     * (`frame_count * frame_delay_ms`, display/status_peripheral.c) and a zero
     * would hand the graphics library a zero-length animation, which it draws as
     * the last frame forever. That is checked where the numbers are produced
     * (scripts/artwork/generate_artwork.py) and where they are verified before a
     * build (scripts/artwork/check_generated.py), not only where they are used.
     */
    uint16_t frame_delay_ms;
};

/* Defined by the one display/art/<name>.c file this build compiles. */
extern const struct temper_artwork temper_artwork;
