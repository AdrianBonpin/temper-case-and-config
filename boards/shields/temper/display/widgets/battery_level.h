/*
 * SPDX-License-Identifier: MIT
 *
 * The battery level Widget: the value in the bold digits, right-aligned on a
 * baseline, and the Charging Indicator pinned beside it.
 *
 * There is no battery icon: the owner's layout is the number on its own. The digits
 * are images rather than text because the graphics library cannot rotate a glyph on
 * a one-bit display, so the layout is arithmetic over a metric table.
 */

#pragma once

#include <lvgl.h>
#include <zephyr/kernel.h>

#include "../layout.h"

struct temper_widget_battery_level {
    sys_snode_t node;

    /* One object per digit slot, hidden and re-sourced as the value changes. Three
     * is the widest reading: "100". */
    lv_obj_t *digits[TEMPER_VALUE_MAX_DIGITS];

    /* The Charging Indicator. It means USB is supplying power, and its position is
     * the owner's, independent of how wide the value is. */
    lv_obj_t *charging_indicator;

    /* Caps Lock, below the value. */
    lv_obj_t *caps;

#if TEMPER_DEBUG_MV
    lv_obj_t *mv[4];
#endif


    /* Diagnostic only: the ten digits, stacked. */
    lv_obj_t *test[3];
    lv_obj_t *test_dash;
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
