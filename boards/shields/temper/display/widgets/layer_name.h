/*
 * SPDX-License-Identifier: MIT
 *
 * The layer name Widget: the active layer's name, as written in the Keymap.
 */

#pragma once

#include <lvgl.h>
#include <zephyr/kernel.h>

struct temper_widget_layer_name {
    sys_snode_t node;
    lv_obj_t *obj;
};

/*
 * Create the Widget as a child of `parent` and start following firmware
 * events. The text comes from the active layer's `display-name` property, so
 * renaming a layer is a Keymap edit and not a change here.
 *
 * Central half only: the Peripheral half has no layer of its own to show.
 *
 * `_create`, not `_init`: ZMK_DISPLAY_WIDGET_LISTENER generates a
 * `widget_layer_name_init()` whose job is to repaint from the current state. The
 * object is anchored where it belongs by this function, so no caller has to.
 */
int temper_widget_layer_name_create(struct temper_widget_layer_name *widget, lv_obj_t *parent);
