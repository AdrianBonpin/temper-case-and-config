/*
 * SPDX-License-Identifier: MIT
 *
 * The connection Widget: a Bluetooth rune with the active profile number, or the
 * word USB.
 *
 * Four states, which are the four the owner can be in and the four the panel is
 * asked about:
 *
 *   USB              keystrokes go down the cable, and the word says so.
 *   rune, filled    a Bluetooth profile is connected to a host.
 *   rune + square   the profile is stored (bonded) but nothing is connected.
 *   rune, hollow    the profile is not bonded yet and is advertising for a pair.
 *
 * The last three are one icon swap — the same 9x11 mark drawn three ways
 * (icons.c), chosen by lv_image_set_src() — so the state costs one object and no
 * layout change. They are a progression rather than three unrelated glyphs
 * because at this size three unrelated glyphs would be three guesses.
 *
 * The Bluetooth/USB asymmetry is deliberately kept: the rune survives at this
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

#include "../marks/marks.h"
#include "../layout.h"
#include "connection.h"

/* Widgets register themselves here so one event updates every instance. */
static sys_slist_t widgets = SYS_SLIST_STATIC_INIT(&widgets);

/* Which of the three Bluetooth marks to draw. Meaningless for
 * ZMK_TRANSPORT_USB, where the word replaces the rune entirely. */
enum temper_bt_state {
    TEMPER_BT_LINKED,
    TEMPER_BT_IDLE,
    TEMPER_BT_OPEN,
};

struct connection_state {
    enum zmk_transport transport;
    /* 1-based, ready to display. Only meaningful for ZMK_TRANSPORT_BLE. */
    uint8_t profile;
    enum temper_bt_state bt;
};

/* The profile number is one digit on this keyboard: ZMK_BLE_PROFILE_COUNT is
 * CONFIG_BT_MAX_PAIRED - the split peripheral = 3 (temper_left.conf). The buffer
 * is sized for the count rather than for the keyboard, so raising BT_MAX_PAIRED
 * cannot silently truncate it. */
#define PROFILE_TEXT_SIZE 4

/* The mark for a Bluetooth state. One function so the three sources and the three
 * states cannot get out of step, and so the default is the state that claims the
 * least — an open profile rather than a link that is not there. */
/* Set a rotated sprite's source, size and position from its panel top-left corner. The
 * three belong together: the height comes from the descriptor, and the position depends
 * on it, so letting them drift apart is how the mark ends up off-panel. */
static void place_mark(lv_obj_t *obj, const lv_image_dsc_t *img, uint8_t panel_x,
                       uint8_t panel_bottom_y) {
    lv_image_set_src(obj, img);
    lv_obj_set_size(obj, img->header.w, img->header.h);
    lv_obj_set_pos(obj, (int32_t)TEMPER_FB_X(panel_bottom_y), (int32_t)TEMPER_FB_Y(panel_x));
}

static const void *bt_mark(enum temper_bt_state bt) {
    switch (bt) {
    case TEMPER_BT_LINKED:
        return &temper_mark_bt;
    case TEMPER_BT_IDLE:
        /* Stored but nothing connected: still hunting, so the split mark. The owner's
         * rule is that the PAIRING mark means pairing and nothing else. */
        return &temper_mark_bt_split;
    case TEMPER_BT_OPEN:
        return &temper_mark_bt_pair;      /* advertising for a pair: the only pair case */
    default:
        return &temper_mark_bt_split;
    }
}

static void set_connection(struct temper_widget_connection *widget,
                           struct connection_state state) {
    switch (state.transport) {
    case ZMK_TRANSPORT_BLE: {
        char text[PROFILE_TEXT_SIZE];

        /* The profile number is a glyph from the regular face, not text: the value
         * beside it is drawn from the bold face, and a Montserrat label between two
         * bitmaps reads as a third style. */
        const lv_image_dsc_t *digit = temper_digit_regular[state.profile % 10];
        lv_image_set_src(widget->profile, digit);
        lv_obj_set_size(widget->profile, digit->header.w, digit->header.h);
        lv_obj_set_pos(widget->profile,
                       (int32_t)TEMPER_FB_X_FOR_SPRITE(TEMPER_CONN_PROFILE_Y, digit->header.w),
                       (int32_t)TEMPER_FB_Y(TEMPER_CONN_PROFILE_X));

        place_mark(widget->bluetooth, bt_mark(state.bt), TEMPER_CONN_X, TEMPER_CONN_BOTTOM_Y);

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
         * No endpoint selected: ZMK_TRANSPORT_NONE. This used to draw nothing, on the
         * reasoning that a mark would claim a link that is not there.
         *
         * It was wrong, and it is the reason the pairing mark was never seen. Nothing
         * is selected precisely when the board has just booted or is advertising for a
         * pair — which is exactly when the owner needs to see the mark. Blanking the
         * indicator hid the one state it existed for.
         *
         * So draw the Bluetooth mark for the state the profile is actually in: open
         * means advertising for a pair, and anything else is a stored profile with no
         * link. Both are truthful, and both are what "nothing selected" means.
         */
        place_mark(widget->bluetooth, bt_mark(state.bt), TEMPER_CONN_X, TEMPER_CONN_BOTTOM_Y);
        {
            const lv_image_dsc_t *digit = temper_digit_regular[state.profile % 10];
            lv_image_set_src(widget->profile, digit);
            lv_obj_set_size(widget->profile, digit->header.w, digit->header.h);
            lv_obj_set_pos(widget->profile,
                           (int32_t)TEMPER_FB_X_FOR_SPRITE(TEMPER_CONN_PROFILE_Y,
                                                          digit->header.w),
                           (int32_t)TEMPER_FB_Y(TEMPER_CONN_PROFILE_X));
        }
        lv_obj_remove_flag(widget->bluetooth, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(widget->profile, LV_OBJ_FLAG_HIDDEN);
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
    /* The state that claims the least, used when there is no Bluetooth stack to
     * ask at all. */
    enum temper_bt_state bt = TEMPER_BT_OPEN;

#if IS_ENABLED(CONFIG_ZMK_BLE)
    profile = (uint8_t)(zmk_ble_active_profile_index() + 1);

    /*
     * zmk_ble_active_profile_is_connected() is a live link; is_open() is a profile
     * with no bond, which is what advertising for a pair looks like; neither, on a
     * profile that exists, is a stored profile with nothing connected. The active
     * profile is the only one worth reporting, because it is the one
     * zmk_ble_active_profile_index() has just named on the panel.
     */
    if (zmk_ble_active_profile_is_connected()) {
        bt = TEMPER_BT_LINKED;
    } else if (zmk_ble_active_profile_is_open()) {
        bt = TEMPER_BT_OPEN;
    } else {
        bt = TEMPER_BT_IDLE;
    }
#endif

    /* Called with eh == NULL for the first paint, hence the getters rather than
     * the event's payload. */
    ARG_UNUSED(eh);

    return (struct connection_state){
        .transport = endpoint.transport,
        .profile = profile,
        .bt = bt,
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
    /* The rune. Its source is the open state to begin with — the same "claim the
     * least" default as get_state() — and set_connection() swaps it. */
    widget->bluetooth = lv_image_create(parent);
    place_mark(widget->bluetooth, &temper_mark_bt_split, TEMPER_CONN_X, TEMPER_CONN_BOTTOM_Y);
    lv_obj_set_size(widget->bluetooth, TEMPER_BLUETOOTH_WIDTH, TEMPER_BLUETOOTH_HEIGHT);

    /* The profile number beside the mark: a glyph, sized and placed when the state
     * arrives, because its height differs per digit. */
    widget->profile = lv_image_create(parent);

    /* USB is a mark now, not the word: the owner drew one, and at this size a drawn
     * trident is legible where three letters were not. */
    widget->usb = lv_image_create(parent);
    place_mark(widget->usb, &temper_mark_usb, TEMPER_CONN_X, TEMPER_CONN_BOTTOM_Y);


    sys_slist_append(&widgets, &widget->node);

    /* Paints the endpoint as it is now, before any event arrives.
     * `widget_connection_init` is generated by ZMK_DISPLAY_WIDGET_LISTENER: it
     * re-runs the listener, it does not create anything. */
    widget_connection_init();

    return 0;
}
