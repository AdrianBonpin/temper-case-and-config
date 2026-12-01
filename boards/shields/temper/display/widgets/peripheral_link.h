/*
 * SPDX-License-Identifier: MIT
 *
 * The Peripheral half's link mark: whether this half is talking to the Central.
 *
 * This is the one connection fact a Peripheral can establish about itself.
 * zmk_split_bt_peripheral_is_connected() is answered from this half's own
 * Bluetooth stack, and zmk_split_peripheral_status_changed is raised on this
 * half when that answer changes (app/src/split/bluetooth/peripheral.c, in the
 * connected and disconnected callbacks). The reverse direction does not exist:
 * there is no API a Central can call to ask how many of its peripherals are
 * connected, which is why the Central half reports its own host link and not the
 * splits' — see widgets/connection.c.
 *
 * Drawn as the same 9x11 rune the Central half uses, in two of its three forms
 * (icons.c): filled when linked, hollow when not. The hollow form means "no bond"
 * on the Central half and "no live link" here; both are the state that claims the
 * least, and it is the same mark for the same reason — there is nothing to draw
 * that is smaller and still legible.
 *
 * The mark is not a child of the reserved corner's box even though it is drawn
 * inside the corner's rectangle. It does not need to be: it is inside the
 * rectangle by construction (the screen's BUILD_ASSERTs check that), and the box
 * exists to give the battery a background and to clip the corner, not to own
 * everything drawn there. Keeping it a sibling means the corner Widget stays
 * about the battery and this file stays about the link.
 */

#pragma once

#include <lvgl.h>

struct temper_widget_peripheral_link {
    lv_obj_t *mark;
    sys_snode_t node;
};

/* Creates the mark and paints the link state as it is now. `parent` is the
 * screen; the mark places itself at TEMPER_CONN_X / TEMPER_CONN_BOTTOM_Y. */
int temper_widget_peripheral_link_create(struct temper_widget_peripheral_link *widget,
                                         lv_obj_t *parent);
