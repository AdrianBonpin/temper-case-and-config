/*
 * SPDX-License-Identifier: MIT
 *
 * The battery level Widget.
 *
 * Three things the owner reads at a glance, drawn as ordinary objects: a
 * battery icon whose fill is segmented so the outline survives at high charge,
 * the level as a percentage in Montserrat 14, and — beside the percentage, outside
 * the icon — the Charging Indicator, which means USB is supplying power and
 * nothing more.
 *
 * "Charging" appears in this file only in the name of that indicator. There is
 * no charge state to report: this hardware has no charge-status pin, so the
 * firmware cannot measure charge current or completion and the Widget must not
 * suggest it does. What is drawn is zmk_usb_is_powered(): VBUS is present and
 * the controller is configured.
 *
 * A Widget here is what the glossary says it is: a drawable registered against
 * firmware events and redrawn on the display work queue. The pattern is ZMK's
 * own (app/src/display/widgets/battery_status.c): a listener macro takes a pure
 * snapshot of the firmware's getters on whichever thread raises the event, and a
 * callback touches the graphics library on the display work queue only.
 */

#include <stdio.h>
#include <string.h>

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
#include "battery_level.h"

/* Widgets register themselves here so one event updates every instance. */
static sys_slist_t widgets = SYS_SLIST_STATIC_INIT(&widgets);

/* The percentage string is at most "100%" plus a terminator. */
#define PERCENT_TEXT_SIZE 8

static void set_percent(struct temper_widget_battery_level *widget, uint8_t percent) {
    char text[PERCENT_TEXT_SIZE];

    /*
     * The number the firmware holds, with no invented sentinel.
     *
     * zmk_battery_state_of_charge() is 0..100 and has no "unknown" value: it
     * reads 0 until the first successful sample and 0 again at genuinely empty,
     * and the two are indistinguishable. Rather than print a sentinel that would
     * also have to be printed for a real 0 %, this shows the measurement as it
     * is. The window in which 0 means "not measured yet" is the boot window: the
     * reporting timer is started with K_NO_WAIT (app/src/battery.c), so the first
     * sample is queued immediately and the first change repaints this label.
     */
    snprintf(text, sizeof(text), "%u%%", (unsigned int)percent);
    lv_label_set_text(widget->percent, text);

    /*
     * The Charging Indicator sits immediately to the right of the percentage, so
     * its x follows the text's width: 25 + width("87%") + 1 = 43, which is the
     * mockup's bolt position, and 46 at "100%", where a fixed position would have
     * drawn the bolt through the '%'.
     *
     * lv_text_get_width() is the graphics library's own advance sum for this font
     * and string, so this cannot drift from what the label actually draws. The font
     * is named here and at the label's creation, and those two mentions are the
     * only place the size appears: at Montserrat 14 the widest reading is 36 px, so
     * "87%" puts the bolt at 25 + 23 + 1 = 49 and "100%" at 25 + 36 + 1 = 62.
     */
    lv_obj_set_x(widget->charging_indicator,
                 TEMPER_PERCENT_X +
                     lv_text_get_width(text, strlen(text), &lv_font_montserrat_14, 0) +
                     TEMPER_CHARGING_INDICATOR_GAP);
}

static void set_battery_level(struct temper_widget_battery_level *widget,
                              struct temper_battery_state state) {
    set_percent(widget, state.percent);
    temper_mono_set_segmented_fill(widget->segments, TEMPER_BATTERY_SEGMENT_COUNT, state.percent);
    temper_mono_set_shown(widget->charging_indicator, state.usb_powered);
}

static void battery_level_update_cb(struct temper_battery_state state) {
    struct temper_widget_battery_level *widget;

    SYS_SLIST_FOR_EACH_CONTAINER(&widgets, widget, node) { set_battery_level(widget, state); }
}

static struct temper_battery_state battery_level_get_state(const zmk_event_t *eh) {
    /* Called with eh == NULL for the first paint, hence the getters rather than
     * the event's payload. */
    ARG_UNUSED(eh);

    return temper_battery_state_now();
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_battery_level, struct temper_battery_state,
                            battery_level_update_cb, battery_level_get_state)

/* The percentage and the fill follow the measurement. */
ZMK_SUBSCRIPTION(widget_battery_level, zmk_battery_state_changed);

#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
/* The Charging Indicator follows the cable: this is the event that fires when
 * USB is attached and configured, or removed. */
ZMK_SUBSCRIPTION(widget_battery_level, zmk_usb_conn_state_changed);
#endif

int temper_widget_battery_level_create(struct temper_widget_battery_level *widget,
                                       lv_obj_t *parent) {
    /* The icon: a 1 px outline drawn inside the object's own bounds, so a 19x11
     * object at (2,1) puts the stroke on pixels 2..20 by 1..11. */
    widget->outline = temper_mono_outline(parent, TEMPER_BATTERY_X, TEMPER_BATTERY_Y,
                                          TEMPER_BATTERY_WIDTH, TEMPER_BATTERY_HEIGHT);

    /* The nub, on the outline's right: outside the outline, so a sibling rather
     * than a child (children are clipped to the parent's bounds). */
    widget->nub = temper_mono_filled_rect(parent, TEMPER_BATTERY_NUB_X, TEMPER_BATTERY_NUB_Y,
                                          TEMPER_BATTERY_NUB_WIDTH, TEMPER_BATTERY_NUB_HEIGHT);

    /* The Segmented Fill's blocks, all created up front and hidden or shown as
     * the level changes. */
    for (uint32_t i = 0; i < TEMPER_BATTERY_SEGMENT_COUNT; i++) {
        widget->segments[i] = temper_mono_filled_rect(
            parent, TEMPER_BATTERY_SEGMENT_X + (int32_t)i * TEMPER_BATTERY_SEGMENT_STEP,
            TEMPER_BATTERY_SEGMENT_Y, TEMPER_BATTERY_SEGMENT_WIDTH,
            TEMPER_BATTERY_SEGMENT_HEIGHT);
        lv_obj_add_flag(widget->segments[i], LV_OBJ_FLAG_HIDDEN);
    }

    /* The percentage, in the largest font this half enables: the label's box is one
     * line of Montserrat 14 (16 px) and the digits' ink lands 3 px into it, on rows
     * 3..12. That is the whole point of the size — at Montserrat 8 the number was 5
     * px of ink on a 0.91 in panel — and 14 rather than 16 because 16 read as too
     * heavy. */
    widget->percent =
        temper_mono_label(parent, &lv_font_montserrat_14, TEMPER_PERCENT_X, TEMPER_PERCENT_Y);

    /* The bolt. Its x is set with the text in set_percent(); its y is fixed. */
    widget->charging_indicator = lv_image_create(parent);
    lv_image_set_src(widget->charging_indicator, &temper_icon_charging_indicator);
    lv_obj_set_pos(widget->charging_indicator, TEMPER_PERCENT_X,
                   TEMPER_CHARGING_INDICATOR_Y);
    lv_obj_set_size(widget->charging_indicator, TEMPER_CHARGING_INDICATOR_WIDTH,
                    TEMPER_CHARGING_INDICATOR_HEIGHT);
    lv_obj_add_flag(widget->charging_indicator, LV_OBJ_FLAG_HIDDEN);

    sys_slist_append(&widgets, &widget->node);

    /* Paints the state as it is now, before any event arrives. `widget_battery_level_init`
     * is generated by ZMK_DISPLAY_WIDGET_LISTENER: it re-runs the listener, it does
     * not create anything — the objects were created just above. */
    widget_battery_level_init();

    return 0;
}
