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
#include <zmk/hid_indicators.h>
#include <zmk/hid_indicators_types.h>
#include <zmk/events/hid_indicators_changed.h>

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
    /* The advance IS the ink. A fixed 4 px cell is wider than most glyphs' ink, and the
     * leftover is drawn as extra space: the owner measured 3 px between digits where they
     * asked for 1. Stepping by the ink and adding TEMPER_VALUE_GAP gives a gap that is
     * always exactly the gap. */
    uint8_t ink = img->header.h;      /* rotated: the sprite's height is its panel width */
    uint8_t advance = temper_digit_value_ink[digit];
    uint8_t height = temper_digit_value_height[digit];
    uint8_t foot = temper_digit_value_foot[digit];

    lv_image_set_src(widget->digits[slot], img);
    lv_obj_set_size(widget->digits[slot], img->header.w, img->header.h);

    /* The sprite's framebuffer x is the panel y of its far edge: put its ink foot
     * on the baseline and the rest follows. */
    /*
     * Right-aligned INSIDE the cell, not left-aligned into it.
     *
     * A digit's ink can be narrower than the 4 px cell - a "1" is 3 px - and placing every
     * glyph at the cell's left edge leaves the bearing on the right, so the ones digit's
     * ink stops short of where the missing-reading dash ends. The owner sees that as the
     * value not being right-aligned. Shifting by (cell - ink) puts every digit's ink
     * flush with the cell's right edge, which is the same edge the dash ends on.
     */
    /*
     * The shift may only move a glyph RIGHT, never left.
     *
     * `numbers.png` digits can carry five pixels of ink in a four pixel cell, so
     * (advance - ink) goes negative and dragged every glyph a pixel left - which read as
     * the block being left-aligned and the ones digit not reaching the dash's edge. Ink
     * wider than the cell is the artwork's business; the cell is the layout's.
     */
    int32_t cell_x = (int32_t)panel_x;

    lv_obj_set_pos(widget->digits[slot],
                   (int32_t)TEMPER_FB_X(TEMPER_VALUE_BASELINE_Y) + foot - height + 1,
                   (int32_t)TEMPER_FB_Y((uint8_t)cell_x));
    lv_obj_remove_flag(widget->digits[slot], LV_OBJ_FLAG_HIDDEN);

    return advance + TEMPER_VALUE_GAP;
}

#if TEMPER_VALUE_TEST
/* Diagnostic: show the ten glyphs and the dash, and nothing driven by the reading. */
static void draw_test_pattern(struct temper_widget_battery_level *widget, lv_obj_t *parent) {
    for (uint8_t i = 0; i < 10; i++) {
        const lv_image_dsc_t *img = temper_digit_value[i];
        widget->test[i] = lv_image_create(parent);
        lv_image_set_src(widget->test[i], img);
        lv_obj_set_size(widget->test[i], img->header.w, img->header.h);
        lv_obj_set_pos(widget->test[i],
                       (int32_t)TEMPER_FB_X_FOR_SPRITE(TEMPER_TEST_TOP + i * TEMPER_TEST_STEP,
                                                      img->header.w),
                       (int32_t)TEMPER_FB_Y(TEMPER_TEST_X));
    }

    /* Two blocks, one near each end of the panel: if the top one appears at the bottom, the
     * vertical mapping is inverted and that is the whole story. Sized differently so they
     * cannot be confused. */
    for (uint8_t k = 0; k < 2; k++) {
        widget->test[0] = NULL;   /* keep -Wall quiet about the loop being trivial */
    }
    lv_obj_t *b1 = temper_mono_filled_rect(parent,
        (int32_t)TEMPER_FB_X_FOR_SPRITE(4, 6), (int32_t)TEMPER_FB_Y(2), 6, 6);
    lv_obj_t *b2 = temper_mono_filled_rect(parent,
        (int32_t)TEMPER_FB_X_FOR_SPRITE(118, 9), (int32_t)TEMPER_FB_Y(2), 9, 9);
    ARG_UNUSED(b1); ARG_UNUSED(b2);

    /* The dash, below the stack, at the column the digits are drawn in: if its right edge
     * does not match theirs, the alignment is wrong and this shows it. */
    widget->test_dash = lv_image_create(parent);
    lv_image_set_src(widget->test_dash, &temper_mark_dash);
    lv_obj_set_size(widget->test_dash, temper_mark_dash.header.w, temper_mark_dash.header.h);
    lv_obj_set_pos(widget->test_dash,
                   (int32_t)TEMPER_FB_X_FOR_SPRITE(TEMPER_TEST_DASH_Y,
                                                  temper_mark_dash.header.w),
                   (int32_t)TEMPER_FB_Y(TEMPER_TEST_X));
}
#endif

static void set_percent(struct temper_widget_battery_level *widget, uint8_t percent) {
#if TEMPER_VALUE_TEST
    ARG_UNUSED(percent);
    return;
#endif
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

    /*
     * A reading the firmware cannot give is drawn as a dash, not as a zero.
     *
     * zmk_battery_state_of_charge() has no "unknown": it reports 0 until the first
     * successful sample and 0 again at genuinely empty. Those two are indistinguishable
     * here, and drawing a confident "0" for the ambiguous one claims knowledge the
     * firmware does not have. So 0 draws the dash.
     */
    if (percent == 0) {
        lv_image_set_src(widget->digits[0], &temper_mark_dash);
        lv_obj_set_size(widget->digits[0], temper_mark_dash.header.w, temper_mark_dash.header.h);
        lv_obj_set_pos(widget->digits[0],
                       (int32_t)TEMPER_FB_X(TEMPER_VALUE_BASELINE_Y),
                       (int32_t)TEMPER_FB_Y(TEMPER_VALUE_RIGHT_X - temper_mark_dash_advance + 1));
        lv_obj_remove_flag(widget->digits[0], LV_OBJ_FLAG_HIDDEN);
        for (uint8_t i = 1; i < TEMPER_VALUE_MAX_DIGITS; i++) {
            lv_obj_add_flag(widget->digits[i], LV_OBJ_FLAG_HIDDEN);
        }
        return;
    }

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

    /* Signed throughout: TEMPER_VALUE_GAP is negative, so the block is tighter than the
     * sheet and a uint8_t would wrap. */
    int16_t width_i = 0;
    for (uint8_t i = 0; i < len; i++) {
        width_i += temper_digit_value_ink[text[i] - '0'];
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

/* Caps Lock. Its own listener because it is its own event: HID indicators change when the
 * host changes them, not when the battery does. */
struct caps_state {
    bool on;
};

static void caps_update_cb(struct caps_state state) {
    struct temper_widget_battery_level *widget;

    SYS_SLIST_FOR_EACH_CONTAINER(&widgets, widget, node) {
        temper_mono_set_shown(widget->caps, state.on);
    }
}

static struct caps_state caps_get_state(const zmk_event_t *eh) {
    ARG_UNUSED(eh);

    return (struct caps_state){
        .on = (zmk_hid_indicators_get_current_profile() & HID_KBD_LED_CAPS_LOCK) != 0,
    };
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_caps, struct caps_state, caps_update_cb, caps_get_state)
ZMK_SUBSCRIPTION(widget_caps, zmk_hid_indicators_changed);

int temper_widget_battery_level_create(struct temper_widget_battery_level *widget,
                                       lv_obj_t *parent) {
    for (uint32_t i = 0; i < TEMPER_VALUE_MAX_DIGITS; i++) {
        widget->digits[i] = lv_image_create(parent);
        lv_obj_add_flag(widget->digits[i], LV_OBJ_FLAG_HIDDEN);
    }

#if TEMPER_VALUE_TEST
    draw_test_pattern(widget, parent);
#endif

    /* The Charging Indicator, pinned: its position is the owner's and does not
     * depend on how wide the value is. */
    widget->charging_indicator = lv_image_create(parent);
    lv_image_set_src(widget->charging_indicator, &temper_mark_charge);
    lv_obj_set_size(widget->charging_indicator, TEMPER_CHARGE_HEIGHT, TEMPER_CHARGE_WIDTH);
    lv_obj_set_pos(widget->charging_indicator,
                   (int32_t)TEMPER_FB_X_FOR_SPRITE(TEMPER_CHARGE_Y, TEMPER_CHARGE_HEIGHT),
                   (int32_t)TEMPER_FB_Y(TEMPER_CHARGE_X));
    lv_obj_add_flag(widget->charging_indicator, LV_OBJ_FLAG_HIDDEN);

    /* Caps Lock, under the value. */
    widget->caps = lv_image_create(parent);
    lv_image_set_src(widget->caps, &temper_mark_caps);
    lv_obj_set_size(widget->caps, temper_mark_caps.header.w, temper_mark_caps.header.h);
    lv_obj_set_pos(widget->caps,
                   (int32_t)TEMPER_FB_X_FOR_SPRITE(TEMPER_CAPS_Y, temper_mark_caps.header.h),
                   (int32_t)TEMPER_FB_Y(TEMPER_CAPS_X));
    lv_obj_add_flag(widget->caps, LV_OBJ_FLAG_HIDDEN);

    sys_slist_append(&widgets, &widget->node);

    /* Paints the state as it is now, before any event arrives. Generated by
     * ZMK_DISPLAY_WIDGET_LISTENER: it re-runs the listener, it does not create
     * anything. */
    widget_battery_level_init();
    widget_caps_init();

    return 0;
}
