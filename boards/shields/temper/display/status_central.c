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

/* The strip and the layer name have to fit the panel between them. This is the
 * check that fails the build if a later ticket grows the strip past what the
 * layer name leaves, instead of clipping the layer name on hardware. */
BUILD_ASSERT(TEMPER_STATUS_STRIP_HEIGHT + TEMPER_LAYER_NAME_LINE_HEIGHT <= TEMPER_PANEL_HEIGHT,
             "the Central half's status strip and layer name do not fit the panel");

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
     * A screen gets LV_OPA_COVER background opacity from the library's own
     * defaults, and the default background colour is white
     * (lv_style_prop_get_default() in src/misc/lv_style.c), so a screen that says
     * nothing about its background is filled white. On this panel a lit pixel is
     * what white means, so the consequence is a mostly-white screen with the
     * text punched out of it in black — verified by rendering the screen on the
     * host and dumping the one-bit buffer, not assumed. Black background and lit
     * foreground is the design.
     */
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(screen, lv_color_black(), LV_PART_MAIN);

    /* The strip, across the top. Each Widget places its own objects in panel
     * coordinates. */
    temper_widget_battery_level_init(&battery_level_widget, screen);
    temper_widget_connection_init(&connection_widget, screen);

    /* The layer name, bottom-centred and large — the one line below the strip,
     * unchanged from the screen that first lit this panel. */
    temper_widget_layer_name_init(&layer_name_widget, screen);
    lv_obj_align(temper_widget_layer_name_obj(&layer_name_widget), LV_ALIGN_BOTTOM_MID, 0, 0);

    return screen;
}
