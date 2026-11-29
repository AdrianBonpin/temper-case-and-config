/*
 * SPDX-License-Identifier: MIT
 *
 * The connection Widget: which endpoint the Central half is sending keystrokes
 * to, and on which Bluetooth profile.
 */

#pragma once

#include <lvgl.h>
#include <zephyr/kernel.h>

struct temper_widget_connection {
    sys_snode_t node;

    /* Bluetooth: the rune and the profile number beside it. */
    lv_obj_t *bluetooth;
    lv_obj_t *profile;

    /* USB: the word. */
    lv_obj_t *usb;
};

/*
 * Create the Widget's objects as children of `parent` and start following
 * firmware events.
 *
 * `_create`, not `_init`: ZMK_DISPLAY_WIDGET_LISTENER generates a
 * `widget_connection_init()` whose job is to repaint from the current state.
 */
int temper_widget_connection_create(struct temper_widget_connection *widget, lv_obj_t *parent);
