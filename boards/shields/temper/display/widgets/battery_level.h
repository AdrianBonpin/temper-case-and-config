/*
 * SPDX-License-Identifier: MIT
 *
 * The battery level Widget: the battery icon with its Segmented Fill, the
 * percentage beside it, and the Charging Indicator to the right of the
 * percentage.
 */

#pragma once

#include <lvgl.h>
#include <zephyr/kernel.h>

#include "../layout.h"

struct temper_widget_battery_level {
    sys_snode_t node;

    /* The battery icon: an outline, its nub, and one object per segment of the
     * Segmented Fill. The segments are hidden and shown rather than resized, so
     * the gaps between them never move. */
    lv_obj_t *outline;
    lv_obj_t *nub;
    lv_obj_t *segments[TEMPER_BATTERY_SEGMENT_COUNT];

    /* "87%". */
    lv_obj_t *percent;

    /* The bolt. It is a child of the screen like everything else, not of the
     * battery icon: it means USB is supplying power, and inside the icon it
     * would obscure the level it is reporting. */
    lv_obj_t *charging_indicator;
};

/*
 * Create the Widget's objects as children of `parent` and start following
 * firmware events. `parent` is the Central half's Status Screen, and the
 * objects are positioned in its coordinates rather than in a container's,
 * because layout.h's numbers are panel pixels.
 *
 * `_create`, not `_init`: ZMK_DISPLAY_WIDGET_LISTENER generates a
 * `widget_battery_level_init()` whose job is to repaint from the current state,
 * and two functions one character apart doing different things is a trap.
 */
int temper_widget_battery_level_create(struct temper_widget_battery_level *widget,
                                       lv_obj_t *parent);
