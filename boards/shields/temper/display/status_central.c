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

#include "layout.h"
#include "widgets/battery_level.h"
#include "widgets/connection.h"
#include "widgets/layer_name.h"

/* The strip has to fit the panel, and the percentage's ink has to stay clear of
 * the layer name's. This is the check that fails the build if a later ticket
 * grows the number past what the layer name leaves, instead of clipping the layer
 * name on hardware.
 *
 * It is stated in ink rather than in boxes because the two Montserrat 16 lines
 * genuinely overlap: the strip's band is rows 0..14 and the layer name's box is
 * rows 14..31. Their ink does not — the number ends on row 14 and the layer name
 * starts on row 17 — so the guarantee that matters is about the ink, and saying
 * it that way is what lets the number grow from 5 px to 12 px of ink without
 * shrinking the layer name. */
BUILD_ASSERT(TEMPER_STATUS_STRIP_HEIGHT <= TEMPER_PANEL_HEIGHT,
             "the Central half's status strip is taller than the panel");
BUILD_ASSERT(TEMPER_PERCENT_INK_BOTTOM < TEMPER_LAYER_NAME_INK_TOP,
             "the percentage's ink runs down into the layer name");
BUILD_ASSERT(TEMPER_LAYER_NAME_INK_BOTTOM < TEMPER_PANEL_HEIGHT,
             "the layer name's ink runs off the bottom of the panel");

/* The percentage's ink has to fit the strip it was sized against. */
BUILD_ASSERT(TEMPER_PERCENT_INK_BOTTOM < TEMPER_STATUS_STRIP_HEIGHT,
             "the percentage's ink runs past the bottom of the status strip");

/* The icon, its nub, the percentage and the bolt have to fit the strip's height,
 * and the percentage has to start clear of the icon. */
BUILD_ASSERT(TEMPER_BATTERY_Y + TEMPER_BATTERY_HEIGHT <= TEMPER_STATUS_STRIP_HEIGHT,
             "the battery icon runs past the bottom of the status strip");
BUILD_ASSERT(TEMPER_CHARGING_INDICATOR_Y + TEMPER_CHARGING_INDICATOR_HEIGHT <=
                 TEMPER_STATUS_STRIP_HEIGHT,
             "the Charging Indicator runs past the bottom of the status strip");
BUILD_ASSERT(TEMPER_BATTERY_X + TEMPER_BATTERY_WIDTH + TEMPER_BATTERY_NUB_WIDTH <
                 TEMPER_PERCENT_X,
             "the percentage starts on top of the battery icon");

/* The widest reading leaves room for the Charging Indicator, and the Charging
 * Indicator leaves room for the connection indicator. */
BUILD_ASSERT(TEMPER_PERCENT_X + TEMPER_PERCENT_MAX_WIDTH + TEMPER_CHARGING_INDICATOR_GAP +
                     TEMPER_CHARGING_INDICATOR_WIDTH <
                 TEMPER_BLUETOOTH_X,
             "the Charging Indicator runs into the connection indicator");

/* The connection indicator ends inside the panel: the rune and the profile digit
 * share one slot, so the wider of the two is what has to fit. */
BUILD_ASSERT(TEMPER_BLUETOOTH_PROFILE_X + TEMPER_BLUETOOTH_PROFILE_MAX_WIDTH <= TEMPER_PANEL_WIDTH,
             "the Bluetooth profile number runs off the panel");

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
