/*
 * SPDX-License-Identifier: MIT
 *
 * The reserved corner Widget: the Peripheral half's own battery, percentage and
 * Charging Indicator, in the bottom-right corner the Artwork must not occupy.
 */

#pragma once

#include <lvgl.h>
#include <zephyr/kernel.h>

#include "../layout.h"

struct temper_widget_reserved_corner {
    sys_snode_t node;

    /*
     * The corner's box: an opaque rectangle of exactly the reserved area, and
     * the parent of everything below. It is the background the battery, the
     * number and the bolt are drawn on — without it the screen's own background
     * would be all there is under them — and because the graphics library clips
     * a child to its parent's bounds, it is also the guarantee that nothing here
     * spills onto the rest of the panel. The Artwork data this build carries has
     * this rectangle cleared out of it (see layout.h), so the box is not what
     * hides a picture; it is what the corner's own objects are drawn on.
     */
    lv_obj_t *box;

    /* The battery icon: an outline, its nub, and one object per segment of the
     * Segmented Fill. The segments are hidden and shown rather than resized, so
     * the gaps between them never move. */
    lv_obj_t *outline;
    lv_obj_t *nub;
    lv_obj_t *segments[TEMPER_CORNER_SEGMENT_COUNT];

    /* "87" — the number alone; see layout.h for why not "87%". */
    lv_obj_t *percent;

    /* The bolt. Beside the number and outside the icon, for the reason the
     * Central half draws it there: inside the icon it would obscure the level it
     * is reporting. */
    lv_obj_t *charging_indicator;
};

/*
 * Create the Widget's objects as children of `parent` and start following
 * firmware events. `parent` is the Peripheral half's Status Screen; the box is
 * positioned in its coordinates from layout.h and the rest inside the box.
 *
 * This must be called after the Artwork has been added to the same parent, so the
 * corner is composited after the picture rather than underneath it — the emitted
 * data has this rectangle empty, but the box's own background and contents still
 * have to land on top of the panel's background. `_create`, not `_init`, because
 * ZMK_DISPLAY_WIDGET_LISTENER generates a `widget_reserved_corner_init()` whose
 * job is to repaint from the current state.
 */
int temper_widget_reserved_corner_create(struct temper_widget_reserved_corner *widget,
                                         lv_obj_t *parent);
