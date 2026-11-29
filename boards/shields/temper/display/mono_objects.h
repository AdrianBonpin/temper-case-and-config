/*
 * SPDX-License-Identifier: MIT
 *
 * The objects both Status Screens draw with, in the panel's lit colour.
 *
 * These are not Widgets: nothing here subscribes to a firmware event or knows
 * what a battery is. They are the four shapes this panel can show plus the one
 * state reading both halves happen to need, kept in one place because the
 * Central half's battery level Widget and the Peripheral half's reserved corner
 * had byte-identical copies of them and the two drifted only in their sizes.
 *
 * Why every property is set rather than inherited: this build has no theme at
 * all (CONFIG_LV_USE_THEME_* are all n, because ZMK_DISPLAY implies
 * LV_CONF_MINIMAL and only the built-in status screen implies the mono theme).
 * An object left alone is therefore transparent with no border, and a label left
 * alone draws in the style default colour — which on a one-bit panel is an unlit
 * pixel, i.e. invisible.
 */

#pragma once

#include <lvgl.h>
#include <zephyr/kernel.h>

/*
 * A filled rectangle of the panel's lit colour, positioned in the parent's
 * coordinates. The nub of a battery icon and every block of a Segmented Fill.
 */
lv_obj_t *temper_mono_filled_rect(lv_obj_t *parent, int32_t x, int32_t y, int32_t width,
                                  int32_t height);

/*
 * A 1 px outline of the panel's lit colour, drawn inside the object's own bounds:
 * a 19x11 outline at (2, 1) has its stroke on pixels 2..20 by 1..11. The body of
 * a battery icon.
 */
lv_obj_t *temper_mono_outline(lv_obj_t *parent, int32_t x, int32_t y, int32_t width,
                              int32_t height);

/* A label in `font`, positioned in the parent's coordinates, drawn lit. */
lv_obj_t *temper_mono_label(lv_obj_t *parent, const lv_font_t *font, int32_t x, int32_t y);

/*
 * Light `count` blocks of a Segmented Fill for `percent`, rounding to the nearest
 * whole block.
 *
 * The blocks are hidden and shown, never resized or moved: that is what keeps the
 * fixed gaps between them, and it is what makes a 0 % icon read as empty rather
 * than as a solid bar. `segments` holds `count` objects, created up front by the
 * caller with temper_mono_filled_rect().
 */
void temper_mono_set_segmented_fill(lv_obj_t *const *segments, uint32_t count, uint8_t percent);

/* Show or hide `obj`, for the marks that appear and disappear with the cable. */
void temper_mono_set_shown(lv_obj_t *obj, bool shown);

/*
 * The battery reading both halves display. It is one struct with one reader
 * because the two Widgets draw the same two facts from the same two getters, and
 * a second copy of it would be a second place for `usb_powered` to be filled in
 * differently on a half without a USB stack.
 */
struct temper_battery_state {
    /* zmk_battery_state_of_charge(): 0..100, with no "unknown" value. */
    uint8_t percent;
    /* zmk_usb_is_powered(): USB is attached and configured. */
    bool usb_powered;
};

/*
 * A pure snapshot of the firmware's getters, taken on whichever thread raises the
 * event. Always false for `usb_powered` in an image built without
 * CONFIG_USB_DEVICE_STACK — the Peripheral half's, which has ZMK_USB=n.
 */
struct temper_battery_state temper_battery_state_now(void);
