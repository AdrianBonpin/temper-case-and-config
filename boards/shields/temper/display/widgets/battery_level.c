/*
 * SPDX-License-Identifier: MIT
 *
 * The battery level Widget: the value in the owner's bold digits, right-aligned on
 * a baseline, with the Charging Indicator pinned beside it.
 *
 * This Widget used to draw a battery icon, its Segmented Fill and a Montserrat
 * percentage. All three are gone: the owner's layout is the number on its own,
 * because at 0.91 in the number is what can actually be read and the icon was
 * costing the width the digits needed.
 *
 * The digits are images, not text. The panel is mounted on its side and the
 * graphics library cannot rotate a glyph on a one-bit display, so the digits are
 * stored already turned (scripts/marks/build_marks.py) and this file places them.
 * That means the layout is arithmetic over a metric table rather than a text
 * engine: `advance` is how far the next digit starts, `foot` is where this digit's
 * ink meets the baseline. Both are measured from the owner's sheet.
 */

#include <zephyr/kernel.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>

#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
#include <zmk/events/usb_conn_state_changed.h>
#endif

#include "../layout.h"
#include "../marks/marks.h"
#include "../mono_objects.h"
#include "battery_level.h"

/* Widgets register themselves here so one event updates every instance. */
static sys_slist_t widgets = SYS_SLIST_STATIC_INIT(&widgets);

/* The value is drawn in the SAME face as the profile number (owner's call), not in a
 * bold one: `temper_digit_value` is the regular sheet, aliased at the top of
 * marks.h so the call sites read as what they mean. */

/* Place one digit so its feet land on the baseline and its left edge starts at
 * `panel_x`, then return the panel x the next digit starts at.
 *
 * The sprite is stored rotated, so its framebuffer width is the digit's height on
 * the panel: that is what spans the baseline, and `foot` says where inside that
 * span the real ink ends.
 */
static int16_t place_digit(struct temper_widget_battery_level *widget, uint8_t slot,
                           uint8_t digit, int16_t panel_x) {
    const lv_image_dsc_t *img = temper_digit_value[digit];
    uint8_t advance = temper_digit_value_advance[digit];
    uint8_t height = temper_digit_value_height[digit];
    uint8_t foot = temper_digit_value_foot[digit];

    lv_image_set_src(widget->digits[slot], img);
    lv_obj_set_size(widget->digits[slot], img->header.w, img->header.h);

    /* The sprite's framebuffer x is the panel y of its far edge: put its ink foot
     * on the baseline and the rest follows. */
    lv_obj_set_pos(widget->digits[slot],
                   (int32_t)TEMPER_FB_X(TEMPER_VALUE_BASELINE_Y) + foot - height + 1,
                   (int32_t)TEMPER_FB_Y((uint8_t)panel_x));
    lv_obj_remove_flag(widget->digits[slot], LV_OBJ_FLAG_HIDDEN);

    return advance + TEMPER_VALUE_GAP;
}

static void set_percent(struct temper_widget_battery_level *widget, uint8_t percent) {
    /*
     * The number the firmware holds, with no invented sentinel.
     *
     * zmk_battery_state_of_charge() is 0..100 and has no "unknown" value: it reads 0
     * until the first successful sample and 0 again at genuinely empty, and the two
     * are indistinguishable. Rather than draw a sentinel that would also have to be
     * drawn for a real 0 %, this shows the measurement as it is.
     */
    char text[TEMPER_VALUE_MAX_DIGITS + 1];
    uint8_t len = 0;

    if (percent >= 100) {
        text[len++] = '1';
        text[len++] = '0';
        text[len++] = '0';
    } else if (percent >= 10) {
        text[len++] = (char)('0' + percent / 10);
        text[len++] = (char)('0' + percent % 10);
    } else {
        text[len++] = (char)('0' + percent);
    }
    text[len] = '\0';

    /* Right-aligned: the block's total width comes from the advances, and its last
     * pixel column is the owner's TEMPER_VALUE_RIGHT_X. */
    uint16_t width = 0;
    for (uint8_t i = 0; i < len; i++) {
        uint8_t d = (uint8_t)(text[i] - '0');
        width += temper_digit_value_advance[d];
        if (i + 1 < len) {
            width += TEMPER_VALUE_GAP;
        }
    }

    /* Signed throughout: TEMPER_VALUE_GAP is negative, so the block is tighter than the
     * sheet and a uint8_t would wrap. */
    int16_t width_i = 0;
    for (uint8_t i = 0; i < len; i++) {
        width_i += temper_digit_value_advance[text[i] - '0'];
        if (i + 1 < len) {
            width_i += TEMPER_VALUE_GAP;
        }
    }
    int16_t panel_x = (int16_t)(TEMPER_VALUE_RIGHT_X - width_i + 1);
    for (uint8_t i = 0; i < len; i++) {
        panel_x = place_digit(widget, i, (uint8_t)(text[i] - '0'), (int16_t)panel_x);
    }
    for (uint8_t i = len; i < TEMPER_VALUE_MAX_DIGITS; i++) {
        lv_obj_add_flag(widget->digits[i], LV_OBJ_FLAG_HIDDEN);
    }
}

static void set_battery_level(struct temper_widget_battery_level *widget,
                              struct temper_battery_state state) {
    set_percent(widget, state.percent);
    temper_mono_set_shown(widget->charging_indicator, state.usb_powered);
}

static void battery_level_update_cb(struct temper_battery_state state) {
    struct temper_widget_battery_level *widget;

    SYS_SLIST_FOR_EACH_CONTAINER(&widgets, widget, node) { set_battery_level(widget, state); }
}

static struct temper_battery_state battery_level_get_state(const zmk_event_t *eh) {
    /* Called with eh == NULL for the first paint, hence the getters rather than the
     * event's payload. */
    ARG_UNUSED(eh);

    return temper_battery_state_now();
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_battery_level, struct temper_battery_state,
                            battery_level_update_cb, battery_level_get_state)

/* The value follows the measurement. */
ZMK_SUBSCRIPTION(widget_battery_level, zmk_battery_state_changed);

#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
/* The Charging Indicator follows the cable. */
ZMK_SUBSCRIPTION(widget_battery_level, zmk_usb_conn_state_changed);
#endif

int temper_widget_battery_level_create(struct temper_widget_battery_level *widget,
                                       lv_obj_t *parent) {
    for (uint32_t i = 0; i < TEMPER_VALUE_MAX_DIGITS; i++) {
        widget->digits[i] = lv_image_create(parent);
        lv_obj_add_flag(widget->digits[i], LV_OBJ_FLAG_HIDDEN);
    }

    /* The Charging Indicator, pinned: its position is the owner's and does not
     * depend on how wide the value is. */
    widget->charging_indicator = lv_image_create(parent);
    lv_image_set_src(widget->charging_indicator, &temper_mark_charge);
    lv_obj_set_size(widget->charging_indicator, TEMPER_CHARGE_HEIGHT, TEMPER_CHARGE_WIDTH);
    lv_obj_set_pos(widget->charging_indicator,
                   (int32_t)TEMPER_FB_X_FOR_SPRITE(TEMPER_CHARGE_Y, TEMPER_CHARGE_HEIGHT),
                   (int32_t)TEMPER_FB_Y(TEMPER_CHARGE_X));
    lv_obj_add_flag(widget->charging_indicator, LV_OBJ_FLAG_HIDDEN);

    sys_slist_append(&widgets, &widget->node);

    /* Paints the state as it is now, before any event arrives. Generated by
     * ZMK_DISPLAY_WIDGET_LISTENER: it re-runs the listener, it does not create
     * anything. */
    widget_battery_level_init();

    return 0;
}
