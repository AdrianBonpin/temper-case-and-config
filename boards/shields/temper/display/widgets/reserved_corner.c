/*
 * SPDX-License-Identifier: MIT
 *
 * The reserved corner Widget: the Peripheral half's battery icon with its
 * Segmented Fill, the percentage beside it, and the Charging Indicator to the
 * right of the number — all inside the bottom-right corner that the Artwork
 * must not occupy.
 *
 * This is the Peripheral half's counterpart to the Central half's battery level
 * Widget (display/widgets/battery_level.c), and it is a separate Widget rather
 * than a parameterised version of that one, deliberately:
 *
 *   - the geometry is different in kind, not in numbers. The central icon is a
 *     19x11 battery with four segments inside the top strip; this one is a 15x9
 *     battery with three, inside a box that is itself the mask over the picture.
 *   - the text is different. The central Widget writes "87%"; there is no room
 *     for the '%' here (layout.h has the arithmetic), so this one writes "87".
 *   - the Central half's panel is the thing ticket 06 delivered and this ticket
 *     must not change, so the safer place for the difference is a new file.
 *
 * What *is* shared is the Charging Indicator itself: the same 5x8 bolt
 * descriptor from display/icons.c, because it is the same mark meaning the same
 * thing. The Widget pattern — a listener macro taking a pure snapshot of the
 * firmware's getters on the thread that raises the event, and a callback that
 * touches the graphics library only on the display work queue — is copied from
 * ZMK's own app/src/display/widgets/battery_status.c, as the central Widget's is.
 *
 * "Charging" names the indicator, not a measurement: this hardware has no
 * charge-status pin, so what is drawn is zmk_usb_is_powered() — VBUS present and
 * the controller configured — and nothing about charge current or completion.
 */

#include <stdio.h>

#include <zephyr/kernel.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/battery.h>
#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/usb.h>

#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
#include <zmk/events/usb_conn_state_changed.h>
#endif

#include "../icons.h"
#include "../layout.h"
#include "reserved_corner.h"

/* Widgets register themselves here so one event updates every instance. */
static sys_slist_t widgets = SYS_SLIST_STATIC_INIT(&widgets);

/*
 * Everything inside the box is positioned in the box's own coordinates, which
 * are the panel's minus the corner's origin. Stating the subtraction once, here,
 * keeps layout.h the only place a panel coordinate is written down.
 */
#define CORNER_LOCAL_X(panel_x) ((int32_t)((panel_x) - TEMPER_CORNER_X))
#define CORNER_LOCAL_Y(panel_y) ((int32_t)((panel_y) - TEMPER_CORNER_Y))

struct reserved_corner_state {
    /* zmk_battery_state_of_charge(): 0..100, with no "unknown" value. */
    uint8_t percent;
    /* zmk_usb_is_powered(): USB is attached and configured. */
    bool usb_powered;
};

/* The percentage string is at most "100" plus a terminator. */
#define PERCENT_TEXT_SIZE 8

/*
 * A filled rectangle of the panel's lit colour, positioned in the parent's
 * coordinates. Used for the nub and the Segmented Fill's segments.
 *
 * Every style property that matters is set rather than inherited: this build has
 * no theme at all (CONFIG_LV_USE_THEME_* are n, because ZMK_DISPLAY implies
 * LV_CONF_MINIMAL and only the built-in status screen implies the mono theme),
 * so an object left alone is transparent with no border — and a label left alone
 * draws in the style default colour, which on a one-bit panel is an unlit pixel.
 */
static lv_obj_t *create_filled_rect(lv_obj_t *parent, int32_t x, int32_t y, int32_t width,
                                    int32_t height) {
    lv_obj_t *obj = lv_obj_create(parent);

    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, width, height);
    lv_obj_set_style_radius(obj, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(obj, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(obj, 0, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(obj, lv_color_white(), LV_PART_MAIN);

    return obj;
}

static lv_obj_t *create_label(lv_obj_t *parent, const lv_font_t *font, int32_t x, int32_t y) {
    lv_obj_t *label = lv_label_create(parent);

    lv_obj_set_pos(label, x, y);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(label, lv_color_white(), LV_PART_MAIN);

    return label;
}

static void set_percent(struct temper_widget_reserved_corner *widget, uint8_t percent) {
    char text[PERCENT_TEXT_SIZE];

    /*
     * The number the firmware holds, with no invented sentinel.
     *
     * zmk_battery_state_of_charge() is 0..100 and has no "unknown" value: it
     * reads 0 until the first successful sample and 0 again at genuinely empty,
     * and the two are indistinguishable. The window in which 0 means "not
     * measured yet" is the boot window: the reporting timer is started with
     * K_NO_WAIT (app/src/battery.c), so the first sample is queued immediately
     * and the first change repaints this label.
     *
     * The label does not move and the Charging Indicator does not move with it,
     * as in hud3.py's R4(). Nothing has to: the widest reading, "100", is 15 px
     * of Montserrat 8 and ends at x 115, and the bolt starts at x 116. The
     * central Widget has to move its bolt because "%" makes the text 7 px wider
     * there; here the corner's own width already bounds the text.
     */
    snprintf(text, sizeof(text), "%u", (unsigned int)percent);
    lv_label_set_text(widget->percent, text);
}

static void set_segmented_fill(struct temper_widget_reserved_corner *widget, uint8_t percent) {
    /*
     * One lit segment per third, rounded — the same rounding as hud3.py's
     * `int(round(segs * pct / 100.0))` and as the central icon's. 87 % lights 3
     * of 3, 66 % lights 2, and 0 % lights none so the icon reads as empty rather
     * than as a solid bar.
     *
     * The segments are never resized or moved; an unlit one is hidden, which is
     * what keeps the fixed 1 px gaps that make this a Segmented Fill rather than
     * a bar.
     */
    uint32_t lit = ((uint32_t)percent * TEMPER_CORNER_SEGMENT_COUNT + 50u) / 100u;

    for (uint32_t i = 0; i < TEMPER_CORNER_SEGMENT_COUNT; i++) {
        if (i < lit) {
            lv_obj_remove_flag(widget->segments[i], LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(widget->segments[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static void set_charging_indicator(struct temper_widget_reserved_corner *widget,
                                   bool usb_powered) {
    if (usb_powered) {
        lv_obj_remove_flag(widget->charging_indicator, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(widget->charging_indicator, LV_OBJ_FLAG_HIDDEN);
    }
}

static void set_reserved_corner(struct temper_widget_reserved_corner *widget,
                                struct reserved_corner_state state) {
    set_percent(widget, state.percent);
    set_segmented_fill(widget, state.percent);
    set_charging_indicator(widget, state.usb_powered);
}

static void reserved_corner_update_cb(struct reserved_corner_state state) {
    struct temper_widget_reserved_corner *widget;

    SYS_SLIST_FOR_EACH_CONTAINER(&widgets, widget, node) { set_reserved_corner(widget, state); }
}

static struct reserved_corner_state reserved_corner_get_state(const zmk_event_t *eh) {
    /* Called with eh == NULL for the first paint, hence the getters rather than
     * the event's payload. */
    ARG_UNUSED(eh);

    return (struct reserved_corner_state){
        .percent = zmk_battery_state_of_charge(),
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
        .usb_powered = zmk_usb_is_powered(),
#else
        .usb_powered = false,
#endif
    };
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_reserved_corner, struct reserved_corner_state,
                            reserved_corner_update_cb, reserved_corner_get_state)

/* The percentage and the fill follow the measurement. */
ZMK_SUBSCRIPTION(widget_reserved_corner, zmk_battery_state_changed);

#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
/* The Charging Indicator follows the cable: this is the event that fires when
 * USB is attached and configured, or removed. */
ZMK_SUBSCRIPTION(widget_reserved_corner, zmk_usb_conn_state_changed);
#endif

int temper_widget_reserved_corner_init(struct temper_widget_reserved_corner *widget,
                                       lv_obj_t *parent) {
    /*
     * The box. Opaque black, exactly the reserved corner, and drawn after the
     * Artwork — this is the clear. It is also the parent of everything else, so
     * the corner's objects are clipped to it and cannot reach the picture.
     *
     * A screen's default background is transparent and an Artwork fills the
     * panel, so under the picture this box is the only opaque thing the corner
     * has; without it the art would show between the battery and the number.
     */
    widget->box = lv_obj_create(parent);
    lv_obj_set_pos(widget->box, TEMPER_CORNER_X, TEMPER_CORNER_Y);
    lv_obj_set_size(widget->box, TEMPER_CORNER_WIDTH, TEMPER_CORNER_HEIGHT);
    lv_obj_set_style_radius(widget->box, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(widget->box, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(widget->box, 0, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(widget->box, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(widget->box, lv_color_black(), LV_PART_MAIN);
    lv_obj_remove_flag(widget->box, LV_OBJ_FLAG_SCROLLABLE);

    /* The icon: a 1 px outline inside the object's own bounds, so a 15x9 object
     * at (2,1) in the box puts the stroke on the mockup's pixels. */
    widget->outline = lv_obj_create(widget->box);
    lv_obj_set_pos(widget->outline, CORNER_LOCAL_X(TEMPER_CORNER_BATTERY_X),
                   CORNER_LOCAL_Y(TEMPER_CORNER_BATTERY_Y));
    lv_obj_set_size(widget->outline, TEMPER_CORNER_BATTERY_WIDTH,
                    TEMPER_CORNER_BATTERY_HEIGHT);
    lv_obj_set_style_radius(widget->outline, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(widget->outline, 0, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(widget->outline, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(widget->outline, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(widget->outline, lv_color_white(), LV_PART_MAIN);

    /* The nub, on the outline's right: a sibling of the outline inside the box,
     * so it sits outside the outline's bounds rather than being clipped by them. */
    widget->nub = create_filled_rect(widget->box, CORNER_LOCAL_X(TEMPER_CORNER_BATTERY_NUB_X),
                                     CORNER_LOCAL_Y(TEMPER_CORNER_BATTERY_NUB_Y),
                                     TEMPER_CORNER_BATTERY_NUB_WIDTH,
                                     TEMPER_CORNER_BATTERY_NUB_HEIGHT);

    /* The Segmented Fill's blocks, all created up front and hidden or shown as
     * the level changes. */
    for (uint32_t i = 0; i < TEMPER_CORNER_SEGMENT_COUNT; i++) {
        widget->segments[i] = create_filled_rect(
            widget->box,
            CORNER_LOCAL_X(TEMPER_CORNER_SEGMENT_X + (int32_t)i * TEMPER_CORNER_SEGMENT_STEP),
            CORNER_LOCAL_Y(TEMPER_CORNER_SEGMENT_Y), TEMPER_CORNER_SEGMENT_WIDTH,
            TEMPER_CORNER_SEGMENT_HEIGHT);
        lv_obj_add_flag(widget->segments[i], LV_OBJ_FLAG_HIDDEN);
    }

    /* The number. The label's box is one line of Montserrat 8 (10 px), and the
     * digits' ink lands 3 px into it — the same 3 px the mockup's 8 px font had. */
    widget->percent =
        create_label(widget->box, &lv_font_montserrat_8,
                     CORNER_LOCAL_X(TEMPER_CORNER_PERCENT_X),
                     CORNER_LOCAL_Y(TEMPER_CORNER_PERCENT_Y));

    /* The bolt: the Central half's own 5x8 Charging Indicator descriptor. */
    widget->charging_indicator = lv_image_create(widget->box);
    lv_image_set_src(widget->charging_indicator, &temper_icon_charging_indicator);
    lv_obj_set_pos(widget->charging_indicator,
                   CORNER_LOCAL_X(TEMPER_CORNER_CHARGING_INDICATOR_X),
                   CORNER_LOCAL_Y(TEMPER_CORNER_CHARGING_INDICATOR_Y));
    lv_obj_set_size(widget->charging_indicator, TEMPER_CORNER_CHARGING_INDICATOR_WIDTH,
                    TEMPER_CORNER_CHARGING_INDICATOR_HEIGHT);
    lv_obj_add_flag(widget->charging_indicator, LV_OBJ_FLAG_HIDDEN);

    sys_slist_append(&widgets, &widget->node);

    /* Paints the state as it is now, before any event arrives. */
    widget_reserved_corner_init();

    return 0;
}
