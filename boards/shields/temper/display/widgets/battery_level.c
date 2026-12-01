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

#include <string.h>

#include <zephyr/kernel.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>
#include <zephyr/drivers/sensor.h>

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
/*
 * Compose one glyph into the value block.
 *
 * The block is one byte per row: a rotated digit sprite is 8 px wide (its PANEL height)
 * and 4 rows tall (its PANEL width), and so is the block, so a glyph is copied row for
 * row with no shifting. `row` is the glyph's first row in the block, which is its position
 * along the panel minus the block's origin.
 */
static void compose_glyph(uint8_t *pixels, uint8_t row, const lv_image_dsc_t *img) {
    const uint8_t *src = (const uint8_t *)img->data + 8;   /* past the palette */

    for (uint8_t r = 0; r < img->header.h; r++) {
        if ((uint8_t)(row + r) < TEMPER_VALUE_BLOCK_H) {
            pixels[row + r] = src[r * img->header.stride];
        }
    }
}

/* Point the descriptor at the block and repaint. One object, one area. */
static void flush_value(struct temper_widget_battery_level *w) {
    w->value_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    w->value_dsc.header.cf = LV_COLOR_FORMAT_I1;
    w->value_dsc.header.flags = 0;
    w->value_dsc.header.w = TEMPER_VALUE_BLOCK_W;
    w->value_dsc.header.h = TEMPER_VALUE_BLOCK_H;
    w->value_dsc.header.stride = 1;
    w->value_dsc.header.reserved_2 = 0;
    w->value_dsc.data_size = (uint32_t)sizeof(w->value_data);
    w->value_dsc.data = w->value_data;

    lv_image_set_src(w->value, &w->value_dsc);
    lv_obj_set_size(w->value, TEMPER_VALUE_BLOCK_W, TEMPER_VALUE_BLOCK_H);
    lv_obj_set_pos(w->value, (int32_t)TEMPER_FB_X(TEMPER_VALUE_BASELINE_Y),
                   (int32_t)TEMPER_FB_Y(TEMPER_VALUE_LEFT_X));
    lv_obj_remove_flag(w->value, LV_OBJ_FLAG_HIDDEN);
    lv_obj_invalidate(w->value);
}

static void set_percent(struct temper_widget_battery_level *widget, uint8_t percent) {
#if TEMPER_FORCE_100
    percent = 100;
#endif
#if TEMPER_VALUE_TEST
    ARG_UNUSED(percent);
    return;
#endif
    uint8_t *pixels = widget->value_data + 8;      /* past the palette */

    /* Background first: a lit BIT is a dark pixel on this panel, so an empty area is
     * all ones. The glyph rows carry the same convention. */
    memset(pixels, 0xff, TEMPER_VALUE_BLOCK_H);

    /*
     * Zero draws the dash, not a "0".
     *
     * zmk_battery_state_of_charge() has no "unknown": it reports 0 until the first
     * successful sample and 0 again at genuinely empty, and the two are
     * indistinguishable. Drawing a confident "0" for the ambiguous one claims knowledge
     * the firmware does not have.
     */
    if (percent == 0) {
        compose_glyph(pixels, 0, &temper_mark_dash);
        flush_value(widget);
        return;
    }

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

    for (uint8_t i = 0; i < len; i++) {
        compose_glyph(pixels, (uint8_t)(i * TEMPER_VALUE_PITCH),
                      temper_digit_value[text[i] - '0']);
    }

    flush_value(widget);
}

#if TEMPER_DEBUG_MV
/*
 * DIAGNOSTIC: the raw battery voltage, as digits, so the divider can be checked without a
 * multimeter. A charged lithium cell is ~4.1-4.2 V and an empty one ~3.3 V, so the number
 * itself says whether the firmware is scaling correctly.
 */
static void draw_mv(struct temper_widget_battery_level *widget) {
#if DT_HAS_CHOSEN(zmk_battery)
    static const struct device *const batt = DEVICE_DT_GET(DT_CHOSEN(zmk_battery));
    struct sensor_value v;

    if (sensor_sample_fetch_chan(batt, SENSOR_CHAN_VOLTAGE) == 0 &&
        sensor_channel_get(batt, SENSOR_CHAN_VOLTAGE, &v) == 0) {
        int32_t mv = v.val1 * 1000 + v.val2 / 1000;   /* volts -> millivolts */
        char buf[5];
        uint8_t n = 0;
        if (mv >= 10000) mv = 9999;
        buf[n++] = (char)('0' + (mv / 1000) % 10);
        buf[n++] = (char)('0' + (mv / 100) % 10);
        buf[n++] = (char)('0' + (mv / 10) % 10);
        buf[n++] = (char)('0' + mv % 10);

        int16_t x = TEMPER_VALUE_LEFT_X;
        for (uint8_t i = 0; i < n; i++) {
            const lv_image_dsc_t *img = temper_digit_value[buf[i] - '0'];
            lv_image_set_src(widget->mv[i], img);
            lv_obj_set_size(widget->mv[i], img->header.w, img->header.h);
            lv_obj_set_pos(widget->mv[i],
                           (int32_t)TEMPER_FB_X(TEMPER_DEBUG_Y), (int32_t)TEMPER_FB_Y((uint8_t)x));
            lv_obj_remove_flag(widget->mv[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_invalidate(widget->mv[i]);
            x += temper_digit_value_ink[buf[i] - '0'] + TEMPER_VALUE_GAP;
        }
    }
#endif
}
#endif

static void set_battery_level(struct temper_widget_battery_level *widget,
                              struct temper_battery_state state) {
    set_percent(widget, state.percent);
#if TEMPER_DEBUG_MV
    draw_mv(widget);
#endif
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

/* Caps Lock is a HID indicator, and a HID indicator only exists where the host link
 * does — the Central half. This file is compiled into both halves (the Peripheral draws
 * the same value and Charging Indicator), so the listener is built only where the event
 * it subscribes to exists. Without this the Peripheral image fails to link on
 * zmk_hid_indicators_get_current_profile. */
#if !IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#define TEMPER_HAS_CAPS 1
#else
#define TEMPER_HAS_CAPS 0
#endif

#if TEMPER_HAS_CAPS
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
#endif /* TEMPER_HAS_CAPS */

int temper_widget_battery_level_create(struct temper_widget_battery_level *widget,
                                       lv_obj_t *parent) {
    /* The palette is part of the I1 format even though a one-bit panel never consults it:
     * index 0 the unlit entry, index 1 the lit one, matching the generated sprites. */
    static const uint8_t palette[8] = {0x00, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff, 0xff};
    memcpy(widget->value_data, palette, sizeof(palette));

    widget->value = lv_image_create(parent);
    if (widget->value == NULL) {
        return -ENOMEM;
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

#if TEMPER_DEBUG_MV
    for (uint32_t i = 0; i < 4; i++) {
        widget->mv[i] = lv_image_create(parent);
        lv_obj_add_flag(widget->mv[i], LV_OBJ_FLAG_HIDDEN);
    }
#endif

#if TEMPER_HAS_CAPS
    /* Caps Lock, under the value. */
    widget->caps = lv_image_create(parent);
    lv_image_set_src(widget->caps, &temper_mark_caps);
    lv_obj_set_size(widget->caps, temper_mark_caps.header.w, temper_mark_caps.header.h);
    lv_obj_set_pos(widget->caps,
                   (int32_t)TEMPER_FB_X_FOR_SPRITE(TEMPER_CAPS_Y, temper_mark_caps.header.h),
                   (int32_t)TEMPER_FB_Y(TEMPER_CAPS_X));
    lv_obj_add_flag(widget->caps, LV_OBJ_FLAG_HIDDEN);
#endif /* TEMPER_HAS_CAPS */

    sys_slist_append(&widgets, &widget->node);

    /* Paints the state as it is now, before any event arrives. Generated by
     * ZMK_DISPLAY_WIDGET_LISTENER: it re-runs the listener, it does not create
     * anything. */
    widget_battery_level_init();
#if TEMPER_HAS_CAPS
    widget_caps_init();
#endif

    return 0;
}
