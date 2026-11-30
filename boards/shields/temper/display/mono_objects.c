/*
 * SPDX-License-Identifier: MIT
 *
 * The objects both Status Screens draw with. See mono_objects.h for what this is
 * and is not, and for why every style property that matters is stated here rather
 * than inherited from a theme this build does not have.
 *
 * Everything here draws in BLACK on the WHITE screen the two Status Screens state,
 * because that is the pair this panel shows the right way round: the pipeline maps a
 * set source bit to a dark pixel, so dark ink is what comes out lit. The reasoning,
 * with the line of the graphics library's Zephyr glue that does it, is at the
 * background in status_central.c. Naming these colours "lit" and "unlit" is the
 * mistake that produced two inverted hardware builds; they are ink and paper here.
 */

#include <lvgl.h>
#include <zephyr/kernel.h>

#include <zmk/battery.h>
#include <zmk/usb.h>

#include "mono_objects.h"

lv_obj_t *temper_mono_filled_rect(lv_obj_t *parent, int32_t x, int32_t y, int32_t width,
                                  int32_t height) {
    lv_obj_t *obj = lv_obj_create(parent);

    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, width, height);
    lv_obj_set_style_radius(obj, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(obj, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(obj, 0, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(obj, lv_color_black(), LV_PART_MAIN);

    return obj;
}

lv_obj_t *temper_mono_outline(lv_obj_t *parent, int32_t x, int32_t y, int32_t width,
                              int32_t height) {
    lv_obj_t *obj = lv_obj_create(parent);

    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, width, height);
    lv_obj_set_style_radius(obj, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(obj, 0, LV_PART_MAIN);
    /* The fill is transparent and the 1 px stroke is what is drawn, so the stroke
     * sits inside the object's bounds rather than around them. */
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(obj, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(obj, lv_color_black(), LV_PART_MAIN);

    return obj;
}

lv_obj_t *temper_mono_label(lv_obj_t *parent, const lv_font_t *font, int32_t x, int32_t y) {
    lv_obj_t *label = lv_label_create(parent);

    lv_obj_set_pos(label, x, y);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(label, lv_color_black(), LV_PART_MAIN);

    return label;
}

void temper_mono_set_segmented_fill(lv_obj_t *const *segments, uint32_t count, uint8_t percent) {
    /*
     * Round half up, which is hud3.py's `int(round(segs * pct / 100.0))`: at four
     * segments 87 % lights 3 of 4, at three it lights 3 of 3, and the two agree
     * for every integer percentage because p/25 is never exactly one half.
     */
    uint32_t lit = ((uint32_t)percent * count + 50u) / 100u;

    for (uint32_t i = 0; i < count; i++) {
        temper_mono_set_shown(segments[i], i < lit);
    }
}

void temper_mono_set_shown(lv_obj_t *obj, bool shown) {
    if (shown) {
        lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    }
}

struct temper_battery_state temper_battery_state_now(void) {
    return (struct temper_battery_state){
        .percent = zmk_battery_state_of_charge(),
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
        .usb_powered = zmk_usb_is_powered(),
#else
        .usb_powered = false,
#endif
    };
}
