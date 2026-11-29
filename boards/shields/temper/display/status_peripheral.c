/*
 * SPDX-License-Identifier: MIT
 *
 * The Peripheral half's Status Screen: the Artwork, with this half's own
 * battery, percentage and Charging Indicator in a reserved bottom-right corner.
 *
 * This file is compiled only into the Peripheral half's firmware
 * (boards/shields/temper/CMakeLists.txt selects it when ZMK_SPLIT_ROLE_CENTRAL
 * is not set), which is why the Central half's screen and Widgets are absent
 * from that image rather than switched off inside it.
 *
 * Supplying zmk_display_status_screen() is the whole contract: ZMK declares it
 * weak and returning NULL, which leaves the panel blanked forever and takes the
 * "No status screen provided" branch in app/src/display/main.c. A strong
 * definition is what unblanks the panel and starts the display tick. It is
 * called on the display work queue, not at SYS_INIT.
 *
 * Composition, in drawing order: the screen's background, then one image object
 * carrying the chosen Artwork's first frame, then the reserved corner over it.
 * The picture is not clipped to the area the corner leaves: it is drawn whole
 * and the corner clears itself on top, which is exactly what the mockup does
 * (hud3.py's R4() copies the Artwork and then fills the corner black) and what
 * keeps the Artwork set independent of this geometry — a piece may run through
 * the corner, and the dog does.
 *
 * One image object, with the frame pointer as its source, is the cheapest way to
 * carry a piece: the frames live in flash as image descriptors and the only RAM
 * this spends is the one `lv_image_t` inside the LVGL heap. Ticket 07 displays
 * one frame; ticket 08 is where a piece with more than one frame steps through
 * `temper_artwork.frames`, which is why the artwork describes its own frame count
 * and delay rather than leaving that to this file.
 *
 * The whole screen is ten objects — the screen, the Artwork, the corner's box,
 * the battery outline, its nub, three Segments, the percentage label and the
 * bolt — and they all come out of CONFIG_LV_Z_MEM_POOL_SIZE, which is 4096 B on
 * this half (Kconfig.defconfig). Nothing here allocates a frame buffer: the
 * picture is not 4 KB of render buffer, it is 520 bytes of flash per frame, and
 * the two-artwork build has the same RAM figure either way. Whether 4096 B
 * covers ten objects and their styles is not something a build can answer — the
 * object size is private to the library — so it is part of the on-device
 * inspection (spec S4), and the fix, if it is short, is that one Kconfig line.
 */

#include <lvgl.h>

#include <zephyr/sys/util.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/display/status_screen.h>

#include "artwork.h"
#include "layout.h"
#include "widgets/reserved_corner.h"

/* The reserved corner has to fit on the panel, or it would be clipped by the
 * screen's own bounds and the level would be cut off. */
BUILD_ASSERT(TEMPER_CORNER_X + TEMPER_CORNER_WIDTH <= TEMPER_PANEL_WIDTH,
             "the reserved corner runs off the right of the panel");
BUILD_ASSERT(TEMPER_CORNER_Y + TEMPER_CORNER_HEIGHT <= TEMPER_PANEL_HEIGHT,
             "the reserved corner runs off the bottom of the panel");

/* Everything in the corner is a child of the corner's box and clipped to it, so
 * an element that ran outside would simply vanish. */
BUILD_ASSERT(TEMPER_CORNER_BATTERY_X >= TEMPER_CORNER_X &&
                 TEMPER_CORNER_BATTERY_Y >= TEMPER_CORNER_Y,
             "the battery icon starts outside the reserved corner");
BUILD_ASSERT(TEMPER_CORNER_BATTERY_X + TEMPER_CORNER_BATTERY_WIDTH <=
                 TEMPER_CORNER_X + TEMPER_CORNER_WIDTH,
             "the battery icon runs past the right of the reserved corner");
BUILD_ASSERT(TEMPER_CORNER_BATTERY_Y + TEMPER_CORNER_BATTERY_HEIGHT <=
                 TEMPER_CORNER_Y + TEMPER_CORNER_HEIGHT,
             "the battery icon runs past the bottom of the reserved corner");
BUILD_ASSERT(TEMPER_CORNER_BATTERY_X + TEMPER_CORNER_BATTERY_WIDTH <=
                 TEMPER_CORNER_BATTERY_NUB_X,
             "the battery nub starts inside the battery icon");
BUILD_ASSERT(TEMPER_CORNER_BATTERY_NUB_X + TEMPER_CORNER_BATTERY_NUB_WIDTH <=
                 TEMPER_CORNER_PERCENT_X,
             "the battery nub runs into the percentage");
BUILD_ASSERT(TEMPER_CORNER_SEGMENT_X + (TEMPER_CORNER_SEGMENT_COUNT - 1) *
                     TEMPER_CORNER_SEGMENT_STEP + TEMPER_CORNER_SEGMENT_WIDTH <=
                 TEMPER_CORNER_BATTERY_X + TEMPER_CORNER_BATTERY_WIDTH,
             "the Segmented Fill runs past the battery icon");

/* The widest reading leaves room for the Charging Indicator, and the Charging
 * Indicator stays inside the corner. */
BUILD_ASSERT(TEMPER_CORNER_PERCENT_X + TEMPER_CORNER_PERCENT_MAX_WIDTH <=
                 TEMPER_CORNER_CHARGING_INDICATOR_X,
             "the Charging Indicator starts on top of the percentage");
BUILD_ASSERT(TEMPER_CORNER_CHARGING_INDICATOR_X + TEMPER_CORNER_CHARGING_INDICATOR_WIDTH <=
                 TEMPER_CORNER_X + TEMPER_CORNER_WIDTH,
             "the Charging Indicator runs past the right of the reserved corner");
BUILD_ASSERT(TEMPER_CORNER_CHARGING_INDICATOR_Y + TEMPER_CORNER_CHARGING_INDICATOR_HEIGHT <=
                 TEMPER_CORNER_Y + TEMPER_CORNER_HEIGHT,
             "the Charging Indicator runs past the bottom of the reserved corner");

static struct temper_widget_reserved_corner reserved_corner_widget;

lv_obj_t *zmk_display_status_screen(void) {
    lv_obj_t *screen = lv_obj_create(NULL);

    /*
     * The panel's background, stated rather than inherited.
     *
     * The Artwork covers the whole panel, so this is not what makes the picture
     * visible — but a screen that says nothing about its background paints no
     * background at all, and an area left transparent keeps whatever the render
     * buffer held, which on a panel that is only ever partially redrawn is stale
     * pixels rather than a clean slate. Stating an opaque background makes every
     * frame start from a known colour, and it is the colour the corner's box is
     * filled with, so the picture, the background and the corner all agree.
     *
     * (The *colour* defaults to white — lv_style_prop_get_default() returns white
     * for LV_STYLE_BG_COLOR — but LV_STYLE_BG_OPA is not in that function's
     * LV_OPA_COVER list, so the opacity defaults to LV_OPA_TRANSP and the white
     * default is inert until an opacity is set. Both are therefore set.)
     */
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(screen, lv_color_black(), LV_PART_MAIN);

    /*
     * The Artwork: one image object at the panel's origin, its source a one-bit
     * descriptor in flash. No canvas, no animation object, no frame buffer — an
     * I1 image drawn onto this panel's one-bit-per-pixel render buffer is copied
     * bit for bit, so the picture costs flash and one object.
     *
     * The source is the build-selected piece's first frame. `temper_artwork` is
     * defined by the one display/art/<name>.c file this build compiles, which is
     * chosen by -DTEMPER_ARTWORK=<name> in build.yaml.
     */
    lv_obj_t *artwork = lv_image_create(screen);
    lv_image_set_src(artwork, temper_artwork.frames[0]);
    lv_obj_set_pos(artwork, 0, 0);
    /* The image sizes itself from its source, which is the panel; stating the
     * size as well is what makes "the picture fills the panel" a property of
     * this screen rather than of the descriptor it was handed. */
    lv_obj_set_size(artwork, TEMPER_PANEL_WIDTH, TEMPER_PANEL_HEIGHT);

    /*
     * The reserved corner, added last so it is drawn over the Artwork: the box
     * clears the corner, and the battery, number and bolt sit inside the box.
     */
    temper_widget_reserved_corner_init(&reserved_corner_widget, screen);

    return screen;
}
