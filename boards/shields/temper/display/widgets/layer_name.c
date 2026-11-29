/*
 * SPDX-License-Identifier: MIT
 *
 * The layer name Widget.
 *
 * A Widget here is what the glossary says it is: a drawable registered against
 * firmware events, redrawn on the display work queue. It is code, not a device
 * tree node. The pattern is ZMK's own (app/src/display/widgets/layer_status.c):
 * a listener macro takes a pure snapshot of the firmware's getters on whichever
 * thread raises the event, and a callback touches the graphics library on the
 * display work queue only.
 */

#include <stdio.h>

#include <zephyr/kernel.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/keymap.h>

#include "layer_name.h"
#include "../layout.h"

/* Widgets register themselves here so one event updates every instance. */
static sys_slist_t widgets = SYS_SLIST_STATIC_INIT(&widgets);

struct layer_name_state {
    zmk_keymap_layer_index_t index;
    const char *name;
};

static void set_layer_name(lv_obj_t *label, struct layer_name_state state) {
    if (state.name == NULL || state.name[0] == '\0') {
        /* A layer with no display-name, which is every Reserved Layer. */
        char text[8];

        snprintf(text, sizeof(text), "L%u", (unsigned int)state.index);
        lv_label_set_text(label, text);
        return;
    }

    lv_label_set_text(label, state.name);
}

static void layer_name_update_cb(struct layer_name_state state) {
    struct temper_widget_layer_name *widget;

    SYS_SLIST_FOR_EACH_CONTAINER(&widgets, widget, node) { set_layer_name(widget->obj, state); }
}

static struct layer_name_state layer_name_get_state(const zmk_event_t *eh) {
    zmk_keymap_layer_index_t index = zmk_keymap_highest_layer_active();

    /* Called with eh == NULL for the first paint, hence the getters rather than
     * the event's payload. */
    ARG_UNUSED(eh);

    return (struct layer_name_state){
        .index = index,
        .name = zmk_keymap_layer_name(zmk_keymap_layer_index_to_id(index)),
    };
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_layer_name, struct layer_name_state, layer_name_update_cb,
                            layer_name_get_state)

/* Toggling, momentary, conditional and Studio-added layers all raise this. */
ZMK_SUBSCRIPTION(widget_layer_name, zmk_layer_state_changed);

int temper_widget_layer_name_init(struct temper_widget_layer_name *widget, lv_obj_t *parent) {
    widget->obj = lv_label_create(parent);

    lv_obj_set_style_text_font(widget->obj, &lv_font_montserrat_16, LV_PART_MAIN);

    /* Draw in the panel's lit colour.
     *
     * This build has no theme: CONFIG_LV_USE_THEME_MONO is only implied by the
     * *built-in* status screen (app/src/display/Kconfig), and this shield
     * selects the custom one, so lv_theme_mono_init() is never called
     * (app/src/display/main.c). A label with no theme and no local colour draws
     * with the style default, which is black — and on a one-bit panel black is an
     * unlit pixel, so the name would be drawn and not be visible. */
    lv_obj_set_style_text_color(widget->obj, lv_color_white(), LV_PART_MAIN);

    lv_obj_set_style_text_align(widget->obj, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_width(widget->obj, TEMPER_PANEL_WIDTH);

    /* Clip rather than wrap: a Studio-added layer name can be up to
     * CONFIG_ZMK_KEYMAP_LAYER_NAME_MAX_LEN characters, and a second line would
     * run off the bottom of the panel. */
    lv_label_set_long_mode(widget->obj, LV_LABEL_LONG_MODE_CLIP);

    /* Anchored to the bottom, so the status strip above it is the only thing
     * that has to fit there. */
    lv_obj_align(widget->obj, LV_ALIGN_BOTTOM_MID, 0, 0);

    sys_slist_append(&widgets, &widget->node);

    /* Paints the layer that is active now, before any event arrives. */
    widget_layer_name_init();

    return 0;
}

lv_obj_t *temper_widget_layer_name_obj(struct temper_widget_layer_name *widget) {
    return widget->obj;
}
