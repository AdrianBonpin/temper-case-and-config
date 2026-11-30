/*
 * SPDX-License-Identifier: MIT
 *
 * The layer name Widget.
 *
 * The name is drawn as images of letters rather than as text. The panel is mounted
 * on its side, and the graphics library's rotate path covers L8/RGB565/RGB888/
 * XRGB8888/ARGB8888 but not 1 bpp, so a rotated glyph has to be a rotated *bitmap*.
 * scripts/marks/build_marks.py produces those, one sprite per letter, and this file
 * stacks them.
 *
 * The stack runs down the panel because that is the direction the letters read in;
 * the owner asked for the direction to stay as it was. A letter's `advance` is
 * therefore its slice *height*, and its cap height is the slice's width — the
 * opposite of the value's digits, which run across.
 */

#include <zephyr/kernel.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/keymap.h>

#include "../layout.h"
#include "../marks/marks.h"
#include "layer_name.h"

/* Widgets register themselves here so one event updates every instance. */
static sys_slist_t widgets = SYS_SLIST_STATIC_INIT(&widgets);

struct layer_name_state {
    uint8_t index;
    const char *name;
};

/* The letter's index in the generated tables, or -1 when the character has no
 * sprite. Only A-Z are generated: the sheets are capitals, and a layer named in
 * lower case is drawn in capitals rather than dropped. */
static int letter_index(char c) {
    if (c >= 'a' && c <= 'z') {
        c = (char)(c - 'a' + 'A');
    }
    if (c < 'A' || c > 'Z') {
        return -1;
    }
    return c - 'A';
}

static void set_name(struct temper_widget_layer_name *widget, struct layer_name_state state) {
    const char *name = state.name;
    uint32_t used = 0;

    /*
     * Stack bottom-up: the first letter sits at the owner's bottom row and each one
     * after it climbs by the previous letter's advance plus the gap.
     *
     * Each sprite is placed so its real ink foot lands on `bottom`, which is why the
     * crop's own height and `foot` both appear: the crop may carry an antialiased
     * row below the ink, and aligning by the crop would lift the letter by it.
     */
    int32_t bottom = TEMPER_LAYER_BOTTOM_Y;

    for (const char *c = name; c && *c && used < TEMPER_LAYER_MAX; c++) {
        int idx = letter_index(*c);
        if (idx < 0) {
            continue;
        }

        /* Stop before the stack reaches the value above it. A count alone is not
         * enough: advances vary from 4 px (I) to 20 px (W), so five letters can mean
         * 30 px of panel or 108. */
        uint8_t advance_px = temper_letter_advance[idx];
        if (bottom - (int32_t)advance_px < TEMPER_LAYER_TOP_LIMIT) {
            break;
        }

        const lv_image_dsc_t *img = temper_letter[idx];
        uint8_t advance = temper_letter_advance[idx];
        uint8_t height = img->header.w;      /* rotated: the sprite's width is the letter's height */
        uint8_t foot = temper_letter_foot[idx];

        lv_image_set_src(widget->letters[used], img);
        lv_obj_set_size(widget->letters[used], img->header.w, img->header.h);

        /* The panel row of the crop's far edge, converted to a framebuffer x. */
        int32_t crop_bottom = bottom - foot + (int32_t)height - 1;
        lv_obj_set_pos(widget->letters[used], (int32_t)TEMPER_FB_X(crop_bottom),
                       (int32_t)TEMPER_FB_Y(TEMPER_LAYER_X));
        lv_obj_remove_flag(widget->letters[used], LV_OBJ_FLAG_HIDDEN);

        bottom -= (int32_t)advance + TEMPER_LAYER_GAP;
        used++;
    }

    for (uint32_t i = used; i < TEMPER_LAYER_MAX; i++) {
        lv_obj_add_flag(widget->letters[i], LV_OBJ_FLAG_HIDDEN);
    }
}

static void layer_name_update_cb(struct layer_name_state state) {
    struct temper_widget_layer_name *widget;

    SYS_SLIST_FOR_EACH_CONTAINER(&widgets, widget, node) { set_name(widget, state); }
}

static struct layer_name_state layer_name_get_state(const zmk_event_t *eh) {
    /*
     * Always the HIGHEST ACTIVE layer, never the event's `layer`.
     *
     * zmk_layer_state_changed names the layer that changed and whether it is now on
     * or off. A momentary layer raises it twice: once on press (on) and once on
     * release (off). Reading `ev->layer` therefore re-displays the momentary layer
     * on release, and because nothing else raises an event afterwards the name sticks
     * until some other layer changes - which is exactly the bug this replaced.
     *
     * The getter is also what makes the first paint work, since it is called with
     * eh == NULL.
     */
    ARG_UNUSED(eh);

    uint8_t index = (uint8_t)zmk_keymap_highest_layer_active();

    return (struct layer_name_state){
        .index = index,
        .name = zmk_keymap_layer_name(zmk_keymap_layer_index_to_id(index)),
    };
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_layer_name, struct layer_name_state, layer_name_update_cb,
                            layer_name_get_state)

/* Toggling, momentary, conditional and Studio-added layers all raise this. */
ZMK_SUBSCRIPTION(widget_layer_name, zmk_layer_state_changed);

int temper_widget_layer_name_create(struct temper_widget_layer_name *widget, lv_obj_t *parent) {
    for (uint32_t i = 0; i < TEMPER_LAYER_MAX; i++) {
        widget->letters[i] = lv_image_create(parent);
        lv_obj_add_flag(widget->letters[i], LV_OBJ_FLAG_HIDDEN);
    }

    sys_slist_append(&widgets, &widget->node);

    /* Paints the layer that is active now, before any event arrives.
     * `widget_layer_name_init` is generated by ZMK_DISPLAY_WIDGET_LISTENER: it
     * re-runs the listener, it does not create anything. */
    widget_layer_name_init();

    return 0;
}
