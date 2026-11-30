/*
 * SPDX-License-Identifier: MIT
 *
 * The connection Widget: a Bluetooth rune with the active profile number, or the
 * word USB.
 *
 * The asymmetry is deliberate and is the spec's: the rune survives at this
 * size and the USB trident does not, and an illegible mark is worse than a
 * legible word. So the Bluetooth side is a 9x11 one-bit icon (icons.c) and the
 * USB side is three characters of Montserrat 8.
 *
 * What is reported is zmk_endpoint_get_selected() — the endpoint keystrokes
 * actually go to — not a preference. The profile number comes from
 * zmk_ble_active_profile_index(), which is 0-based in firmware and is displayed
 * 1-based: the number the owner counts when pairing, the one the keymap's
 * BT_SEL bindings take, and the one ZMK's own output_status widget shows
 * (app/src/display/widgets/output_status.c does `profile_index + 1`).
 */

#include <stdio.h>

#include <zephyr/kernel.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/display.h>
#include <zmk/endpoints.h>
#include <zmk/endpoints_types.h>
#include <zmk/event_manager.h>
#include <zmk/events/endpoint_changed.h>

#if IS_ENABLED(CONFIG_ZMK_BLE)
#include <zmk/ble.h>
#include <zmk/events/ble_active_profile_changed.h>
#endif

#include "../icons.h"
#include "../layout.h"
#include "connection.h"

/* Widgets register themselves here so one event updates every instance. */
static sys_slist_t widgets = SYS_SLIST_STATIC_INIT(&widgets);

struct connection_state {
    enum zmk_transport transport;
    /* 1-based, ready to display. Only meaningful for ZMK_TRANSPORT_BLE. */
    uint8_t profile;
};

/* The profile number is one digit on this keyboard: ZMK_BLE_PROFILE_COUNT is
 * CONFIG_BT_MAX_PAIRED - the split peripheral = 3 (temper_left.conf). The buffer
 * is sized for the count rather than for the keyboard, so raising BT_MAX_PAIRED
 * cannot silently truncate it. */
#define PROFILE_TEXT_SIZE 4

static void set_connection(struct temper_widget_connection *widget,
                           struct connection_state state) {
    switch (state.transport) {
    case ZMK_TRANSPORT_BLE: {
        char text[PROFILE_TEXT_SIZE];

        snprintf(text, sizeof(text), "%u", (unsigned int)state.profile);
        lv_label_set_text(widget->profile, text);

        lv_obj_remove_flag(widget->bluetooth, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(widget->profile, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(widget->usb, LV_OBJ_FLAG_HIDDEN);
        break;
    }

    case ZMK_TRANSPORT_USB:
        lv_obj_add_flag(widget->bluetooth, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(widget->profile, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(widget->usb, LV_OBJ_FLAG_HIDDEN);
        break;

    default:
        /*
         * No endpoint selected, which zmk_endpoint_get_selected() reports as
         * ZMK_TRANSPORT_NONE. The mockup has no glyph for it and a rune would
         * claim a Bluetooth link that is not there, so the indicator shows
         * nothing — a state of its own, and still a change when the connection
         * comes back.
         */
        lv_obj_add_flag(widget->bluetooth, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(widget->profile, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(widget->usb, LV_OBJ_FLAG_HIDDEN);
        break;
    }
}

static void connection_update_cb(struct connection_state state) {
    struct temper_widget_connection *widget;

    SYS_SLIST_FOR_EACH_CONTAINER(&widgets, widget, node) { set_connection(widget, state); }
}

static struct connection_state connection_get_state(const zmk_event_t *eh) {
    struct zmk_endpoint_instance endpoint = zmk_endpoint_get_selected();
    uint8_t profile = 0;

#if IS_ENABLED(CONFIG_ZMK_BLE)
    profile = (uint8_t)(zmk_ble_active_profile_index() + 1);
#endif

    /* Called with eh == NULL for the first paint, hence the getters rather than
     * the event's payload. */
    ARG_UNUSED(eh);

    return (struct connection_state){
        .transport = endpoint.transport,
        .profile = profile,
    };
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_connection, struct connection_state, connection_update_cb,
                            connection_get_state)

/* Switching between USB and Bluetooth. */
ZMK_SUBSCRIPTION(widget_connection, zmk_endpoint_changed);

#if IS_ENABLED(CONFIG_ZMK_BLE)
/*
 * The profile number on its own. ZMK's own output_status widget records why this
 * second subscription is needed (app/src/display/widgets/output_status.c): no
 * endpoint_changed event is raised when the active profile changes but there was
 * no other endpoint to switch to or from, so without this the number would go
 * stale. This event is also what arrives when a profile connects or disconnects.
 */
ZMK_SUBSCRIPTION(widget_connection, zmk_ble_active_profile_changed);
#endif

int temper_widget_connection_create(struct temper_widget_connection *widget, lv_obj_t *parent) {
    /* The rune. */
    widget->bluetooth = lv_image_create(parent);
    lv_image_set_src(widget->bluetooth, &temper_icon_bluetooth);
    lv_obj_set_pos(widget->bluetooth, TEMPER_BLUETOOTH_X, TEMPER_BLUETOOTH_Y);
    lv_obj_set_size(widget->bluetooth, TEMPER_BLUETOOTH_WIDTH, TEMPER_BLUETOOTH_HEIGHT);

    /* The profile number beside it, in the 12 px font the mockup uses for the
     * digit. Montserrat 12 is already enabled by ZMK's small-font default; it is
     * also stated in temper_left.conf so this dependency is not a consequence of
     * a symbol that is there for another reason. */
    widget->profile = lv_label_create(parent);
    lv_obj_set_pos(widget->profile, TEMPER_BLUETOOTH_PROFILE_X, TEMPER_BLUETOOTH_PROFILE_Y);
    lv_obj_set_style_text_font(widget->profile, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_set_style_text_color(widget->profile, lv_color_white(), LV_PART_MAIN);

    /* The word, right-aligned to three pixels from the panel's edge. Aligning the
     * object is more robust than computing the text's width: the label ends where
     * the panel says it ends whatever the font's advances are. */
    widget->usb = lv_label_create(parent);
    lv_label_set_text(widget->usb, "USB");
    lv_obj_set_style_text_font(widget->usb, &lv_font_montserrat_8, LV_PART_MAIN);
    lv_obj_set_style_text_color(widget->usb, lv_color_white(), LV_PART_MAIN);
    lv_obj_align(widget->usb, LV_ALIGN_TOP_RIGHT, -TEMPER_USB_RIGHT_INSET, TEMPER_USB_Y);

    sys_slist_append(&widgets, &widget->node);

    /* Paints the endpoint as it is now, before any event arrives.
     * `widget_connection_init` is generated by ZMK_DISPLAY_WIDGET_LISTENER: it
     * re-runs the listener, it does not create anything. */
    widget_connection_init();

    return 0;
}
