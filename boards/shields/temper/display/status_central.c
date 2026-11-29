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
 */

#include <lvgl.h>

#include <zephyr/sys/util.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/display/status_screen.h>

#include "layout.h"
#include "widgets/layer_name.h"

/* The strip and the layer name have to fit the panel between them. This is the
 * check that fails the build if ticket 06 grows the strip past what the layer
 * name leaves, instead of clipping the layer name on hardware. */
BUILD_ASSERT(TEMPER_STATUS_STRIP_HEIGHT + TEMPER_LAYER_NAME_LINE_HEIGHT <= TEMPER_PANEL_HEIGHT,
             "the Central half's status strip and layer name do not fit the panel");

static struct temper_widget_layer_name layer_name_widget;

lv_obj_t *zmk_display_status_screen(void) {
    lv_obj_t *screen = lv_obj_create(NULL);

    /*
     * The layer name, bottom-centred and large.
     *
     * Seam for ticket 06: the rest of the panel is the status strip —
     * TEMPER_STATUS_STRIP_HEIGHT pixels across the top — and it is deliberately
     * left empty rather than given a container of its own. Ticket 06 adds the
     * battery icon with its Segmented Fill, the percentage and the Charging
     * Indicator as children of this screen aligned TOP_LEFT, and the connection
     * indicator aligned TOP_RIGHT. Nothing has to move to make room: the layer
     * name is already anchored to the opposite edge.
     */
    temper_widget_layer_name_init(&layer_name_widget, screen);
    lv_obj_align(temper_widget_layer_name_obj(&layer_name_widget), LV_ALIGN_BOTTOM_MID, 0, 0);

    return screen;
}
