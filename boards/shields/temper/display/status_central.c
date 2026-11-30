/*
 * SPDX-License-Identifier: MIT
 *
 * The Central half's Status Screen.
 *
 * This file is compiled only into the Central half's firmware
 * (boards/shields/temper/CMakeLists.txt selects it on ZMK_SPLIT_ROLE_CENTRAL).
 * The Peripheral half supplies its own, so neither half draws the other's.
 *
 * Supplying zmk_display_status_screen() is the whole contract: ZMK declares it
 * weak and returning NULL, which leaves the panel blanked forever and takes the
 * "No status screen provided" branch in app/src/display/main.c. A strong
 * definition is what unblanks the panel and starts the display tick. (Those
 * images build with CONFIG_LOG=n, so that message is not compiled in; the visible
 * consequence of returning NULL is a panel that never lights.) It is called on
 * the display work queue, not at SYS_INIT.
 *
 * The screen is the strip plus the layer name: battery icon with its Segmented
 * Fill, percentage and Charging Indicator on the top line, the connection
 * indicator at the far right of that line, and the active layer's name centred
 * below. There is no container between the screen and the Widgets' objects:
 * layout.h's coordinates are panel pixels, and a container would add a padding
 * and a clipping box between them and the panel.
 */

#include <lvgl.h>

#include <zephyr/sys/util.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/display/status_screen.h>

#include "mono_objects.h"
#include "layout.h"
#include "widgets/battery_level.h"
#include "widgets/connection.h"
#include "widgets/layer_name.h"

/* The value's last column has to stay clear of the Charging Indicator, which is
 * pinned: this is the check that fails the build if either number moves rather than
 * the two of them overlapping on hardware. */
BUILD_ASSERT(TEMPER_VALUE_RIGHT_X < TEMPER_CHARGE_X,
             "the value runs into the Charging Indicator");
BUILD_ASSERT(TEMPER_CHARGE_X + TEMPER_CHARGE_WIDTH <= TEMPER_PANEL_WIDTH,
             "the Charging Indicator runs off the right of the panel");
BUILD_ASSERT(TEMPER_VALUE_BASELINE_Y < TEMPER_LAYER_TOP_LIMIT,
             "the value's baseline is below the floor the layer name may reach");

/* The connection indicator still shares the top of the block. */
BUILD_ASSERT(TEMPER_VALUE_RIGHT_X < TEMPER_BLUETOOTH_X,
             "the value runs into the connection mark");

static struct temper_widget_battery_level battery_level_widget;
static struct temper_widget_connection connection_widget;
static struct temper_widget_layer_name layer_name_widget;

lv_obj_t *zmk_display_status_screen(void) {
    lv_obj_t *screen = lv_obj_create(NULL);

    /*
     * The panel's background, stated rather than inherited.
     *
     * A screen that says nothing about its background paints no background at
     * all, and nothing else on this half fills the panel: the display task does
     * not pre-fill the area (src/core/lv_refr.c has no background fill), so an
     * area the screen leaves transparent keeps whatever the render buffer held.
     * On a panel that is only ever partially redrawn that is stale pixels, not a
     * clean slate. Stating an opaque background makes every frame start from a
     * known colour.
     *
     * The colour is WHITE, and every Widget draws in BLACK. That is not an aesthetic
     * choice, it is what this panel's pipeline requires, and getting it backwards is
     * what made the first hardware builds look inverted.
     *
     * The panel shows a *set* source bit as a *dark* pixel. Zephyr's LVGL glue does
     * that: lvgl_transform_buffer() in zephyr/modules/lvgl/lvgl_display_mono.c starts
     * the destination at 0xFF and calls set_px_at_pos() — which clears the bit — for
     * every lit source pixel, so lit arrives at the SSD1306 as a 0, and a 0 is off.
     * The same is true of the other pixel format the ssd1306 driver offers: its
     * set_pixel_format() sends SSD1306_SET_REVERSE_DISPLAY along with MONO10, so both
     * settings invert once each and neither is a way out. That is why this firmware
     * states a light background with dark ink, which is also what the graphics
     * library's own defaults do, and why the Artwork data is stored inverted
     * (scripts/artwork/generate_artwork.py, pack_i1()).
     *
     * (Note for anyone reading the library: the *colour* defaults to white —
     * lv_style_prop_get_default() in src/misc/lv_style.c returns white for
     * LV_STYLE_BG_COLOR — but LV_STYLE_BG_OPA is absent from that function's
     * LV_OPA_COVER list, so the opacity defaults to LV_OPA_TRANSP and the white
     * default is inert until an opacity is set. Both properties are therefore set
     * here, and neither is redundant.)
     */
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(screen, lv_color_white(), LV_PART_MAIN);

    /*
     * CALIBRATION MARKERS - TEMPORARY, REMOVE ONCE THE MAPPING IS KNOWN.
     *
     * Four marks, one in each corner of the FRAMEBUFFER, each a different size so a
     * single photograph identifies all four:
     *
     *     framebuffer (0,0)      3x3
     *     framebuffer (127,0)    1x1
     *     framebuffer (0,31)     2x2
     *     framebuffer (127,31)   4x4
     *
     * Whichever corner of the mounting each size lands in is the mapping, measured
     * rather than inferred. Delete this block, and its includes if they become
     * unused, when the layout is finally placed.
     */
    temper_mono_filled_rect(screen, 0, 0, 3, 3);
    temper_mono_filled_rect(screen, TEMPER_PANEL_WIDTH - 1, 0, 1, 1);
    temper_mono_filled_rect(screen, 0, TEMPER_PANEL_HEIGHT - 1, 2, 2);
    temper_mono_filled_rect(screen, TEMPER_PANEL_WIDTH - 4, TEMPER_PANEL_HEIGHT - 4, 4, 4);

    /* The strip, across the top. Each Widget places its own objects in panel
     * coordinates. */
    temper_widget_battery_level_create(&battery_level_widget, screen);
    temper_widget_connection_create(&connection_widget, screen);

    /* The layer name, bottom-centred and large — the one line below the strip,
     * unchanged from the screen that first lit this panel. It anchors itself in
     * temper_widget_layer_name_create(); aligning it again here would be a second
     * copy of a decision that belongs with the object. */
    temper_widget_layer_name_create(&layer_name_widget, screen);

    return screen;
}
