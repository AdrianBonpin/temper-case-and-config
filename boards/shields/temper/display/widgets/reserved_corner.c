/*
 * SPDX-License-Identifier: MIT
 *
 * The reserved corner Widget: the Peripheral half's battery icon with its
 * Segmented Fill, the percentage beside it, and the Charging Indicator to the
 * right of the number — all inside the bottom-right corner that the Artwork
 * does not occupy: the emitted image data has that rectangle cleared out of it
 * (scripts/artwork/generate_artwork.py), and this Widget draws the corner's own
 * content on an opaque box over it.
 *
 * This is the Peripheral half's counterpart to the Central half's battery level
 * Widget (display/widgets/battery_level.c), and it is a separate Widget rather
 * than a parameterised version of that one, deliberately:
 *
 *   - the geometry is different in kind, not in numbers. The central icon is a
 *     19x11 battery with four segments inside the top strip; this one is a 15x9
 *     battery with three, inside a box that is the background for the corner's
 *     own content rather than a cover over the picture.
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

#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>

#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
#include <zmk/events/usb_conn_state_changed.h>
#endif

#include "../icons.h"
#include "../layout.h"
#include "../mono_objects.h"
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

/* The percentage string is at most "100" plus a terminator. */
#define PERCENT_TEXT_SIZE 8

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

static void set_reserved_corner(struct temper_widget_reserved_corner *widget,
                                struct temper_battery_state state) {
    set_percent(widget, state.percent);
    /* Three blocks rather than the Central icon's four: this icon is two thirds
     * the width, and hud3.py's own `batt(... segs=3)` settles it. */
    temper_mono_set_segmented_fill(widget->segments, TEMPER_CORNER_SEGMENT_COUNT, state.percent);
    temper_mono_set_shown(widget->charging_indicator, state.usb_powered);
}

static void reserved_corner_update_cb(struct temper_battery_state state) {
    struct temper_widget_reserved_corner *widget;

    SYS_SLIST_FOR_EACH_CONTAINER(&widgets, widget, node) { set_reserved_corner(widget, state); }
}

static struct temper_battery_state reserved_corner_get_state(const zmk_event_t *eh) {
    /* Called with eh == NULL for the first paint, hence the getters rather than
     * the event's payload. */
    ARG_UNUSED(eh);

    return temper_battery_state_now();
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_reserved_corner, struct temper_battery_state,
                            reserved_corner_update_cb, reserved_corner_get_state)

/* The percentage and the fill follow the measurement. */
ZMK_SUBSCRIPTION(widget_reserved_corner, zmk_battery_state_changed);

#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
/* The Charging Indicator follows the cable: this is the event that fires when
 * USB is attached and configured, or removed. */
ZMK_SUBSCRIPTION(widget_reserved_corner, zmk_usb_conn_state_changed);
#endif

int temper_widget_reserved_corner_create(struct temper_widget_reserved_corner *widget,
                                         lv_obj_t *parent) {
    /*
     * The box. Opaque black, exactly the reserved corner, and the parent of
     * everything else — so the corner's objects are clipped to it and cannot
     * reach the rest of the panel.
     *
     * It is the background, not the clear: the Artwork data this build compiles
     * already has this rectangle empty (scripts/artwork/generate_artwork.py,
     * check_generated.py at build time). The box is still needed, because a
     * screen's default background is transparent and the corner's own objects —
     * a 1 px battery outline, its segments, a label, an image — are all either
     * transparent or drawn only where they have ink; without an opaque box under
     * them the panel's previous contents would show through between them.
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
    widget->outline = temper_mono_outline(widget->box, CORNER_LOCAL_X(TEMPER_CORNER_BATTERY_X),
                                          CORNER_LOCAL_Y(TEMPER_CORNER_BATTERY_Y),
                                          TEMPER_CORNER_BATTERY_WIDTH,
                                          TEMPER_CORNER_BATTERY_HEIGHT);

    /* The nub, on the outline's right: a sibling of the outline inside the box,
     * so it sits outside the outline's bounds rather than being clipped by them. */
    widget->nub = temper_mono_filled_rect(widget->box,
                                          CORNER_LOCAL_X(TEMPER_CORNER_BATTERY_NUB_X),
                                          CORNER_LOCAL_Y(TEMPER_CORNER_BATTERY_NUB_Y),
                                          TEMPER_CORNER_BATTERY_NUB_WIDTH,
                                          TEMPER_CORNER_BATTERY_NUB_HEIGHT);

    /* The Segmented Fill's blocks, all created up front and hidden or shown as
     * the level changes. */
    for (uint32_t i = 0; i < TEMPER_CORNER_SEGMENT_COUNT; i++) {
        widget->segments[i] = temper_mono_filled_rect(
            widget->box,
            CORNER_LOCAL_X(TEMPER_CORNER_SEGMENT_X + (int32_t)i * TEMPER_CORNER_SEGMENT_STEP),
            CORNER_LOCAL_Y(TEMPER_CORNER_SEGMENT_Y), TEMPER_CORNER_SEGMENT_WIDTH,
            TEMPER_CORNER_SEGMENT_HEIGHT);
        lv_obj_add_flag(widget->segments[i], LV_OBJ_FLAG_HIDDEN);
    }

    /* The number. The label's box is one line of Montserrat 8 (10 px), and the
     * digits' ink lands 3 px into it — the same 3 px the mockup's 8 px font had. */
    widget->percent =
        temper_mono_label(widget->box, &lv_font_montserrat_8,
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

    /* Paints the state as it is now, before any event arrives.
     * `widget_reserved_corner_init` is generated by ZMK_DISPLAY_WIDGET_LISTENER: it
     * re-runs the listener, it does not create anything. */
    widget_reserved_corner_init();

    return 0;
}
