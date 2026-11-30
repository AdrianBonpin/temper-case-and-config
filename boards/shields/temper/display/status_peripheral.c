/*
 * SPDX-License-Identifier: MIT
 *
 * The Peripheral half's Status Screen: the Artwork, with this half's own
 * battery, percentage and Charging Indicator in a reserved bottom-right corner,
 * and the mark for this half's link to the Central at the corner's right end.
 *
 * This file is compiled only into the Peripheral half's firmware
 * (boards/shields/temper/CMakeLists.txt selects it when ZMK_SPLIT_ROLE_CENTRAL
 * is not set), which is why the Central half's screen and Widgets are absent
 * from that image rather than switched off inside it.
 *
 * Supplying zmk_display_status_screen() is the whole contract: ZMK declares it
 * weak and returning NULL, which leaves the panel blanked forever and takes the
 * "No status screen provided" branch in app/src/display/main.c. A strong
 * definition is what unblanks the panel and starts the display tick. It is
 * called on the display work queue, not at SYS_INIT.
 *
 * Composition, in drawing order: the screen's background, then one image object
 * carrying the chosen Artwork, then the reserved corner over it. The picture is
 * not clipped to the area the corner leaves, and it does not have to be: the
 * Artwork data this build compiles has the corner cleared out of it already
 * (scripts/artwork/generate_artwork.py zeroes the region layout.h declares, in
 * every frame, before packing), so the drawing order is a matter of the corner
 * having a background rather than of covering a picture. That is what keeps the
 * Artwork set independent of the corner geometry — a master may be drawn straight
 * through the corner, and the dog's is — while what is emitted never uses it.
 *
 * One object, with the piece's frame table as its source, is the cheapest way to
 * carry an Artwork: the frames live in flash as image descriptors and the only
 * RAM this spends is that one object inside the LVGL heap. Ticket 07 drew
 * `frames[0]` and nothing else; ticket 08 is where a piece with more than one
 * frame steps through `temper_artwork.frames` — see create_artwork() below,
 * which is the whole of the display code an animated piece needs, and needs no
 * change to gain a fifth piece.
 *
 * The whole screen is eleven objects — the screen, the Artwork, the corner's box,
 * the battery outline, its nub, three Segments, the percentage label, the bolt and
 * the link mark — whether the piece animates or not, and they all come out of
 * CONFIG_LV_Z_MEM_POOL_SIZE, which is 8192 B on this half (Kconfig.defconfig). It
 * was 4096 B for ten objects, and the eleventh did not fit: see the note on that
 * setting, which is where the boot loop and the noise on the panel came from.
 * Nothing here allocates a frame buffer: the picture is not 4 KB of render
 * buffer, it is 520 bytes of flash per frame, and the two-artwork build has the
 * same RAM figure either way. What animation *does* add to the pool is a larger
 * object and one entry in the graphics library's animation list — the numbers
 * are at create_artwork() — and a static piece pays neither. Whether the pool
 * covers the objects and their styles is not something a build can answer (the
 * object size is private to the library), and the answer this hardware gave was
 * no: 4096 B did not cover eleven, and the failure is a fault rather than a
 * message. Hence 8192, and hence the null checks below — a screen that is short of
 * pool should draw less, not reset the half.
 */

#include <lvgl.h>

#include <zephyr/sys/util.h>

/*
 * The multi-frame path below is the graphics library's own frame-sequence
 * widget, which this build has to be told to compile: `LV_USE_ANIMIMG` defaults
 * to n here because the display stack implies LV_CONF_MINIMAL
 * (.research/display-api.md §5). It is switched on for the Peripheral half in
 * boards/shields/temper/temper_right.conf rather than per piece, because which
 * piece a build carries is data and this file may not have to change when that
 * data does.
 *
 * Failing loudly here rather than falling back to the first frame is deliberate:
 * a build that dropped the symbol would compile, produce a working panel and
 * silently lose the animation the piece declares.
 */
#if !LV_USE_ANIMIMG
#error "the Peripheral Status Screen animates multi-frame Artworks with lv_animimg: CONFIG_LV_USE_ANIMIMG=y belongs in boards/shields/temper/temper_right.conf"
#endif

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/display/status_screen.h>

#include "artwork.h"
#include "layout.h"
#include "widgets/peripheral_link.h"
#include "widgets/reserved_corner.h"

/* The reserved corner has to fit on the panel, or it would be clipped by the
 * screen's own bounds and the level would be cut off. */
BUILD_ASSERT(TEMPER_CORNER_X + TEMPER_CORNER_WIDTH <= TEMPER_PANEL_WIDTH,
             "the reserved corner runs off the right of the panel");
BUILD_ASSERT(TEMPER_CORNER_Y + TEMPER_CORNER_HEIGHT <= TEMPER_PANEL_HEIGHT,
             "the reserved corner runs off the bottom of the panel");

/* Everything in the corner is a child of the corner's box and clipped to it, so
 * an element that ran outside would simply vanish. */
BUILD_ASSERT(TEMPER_CORNER_BATTERY_X >= TEMPER_CORNER_X &&
                 TEMPER_CORNER_BATTERY_Y >= TEMPER_CORNER_Y,
             "the battery icon starts outside the reserved corner");
BUILD_ASSERT(TEMPER_CORNER_BATTERY_X + TEMPER_CORNER_BATTERY_WIDTH <=
                 TEMPER_CORNER_X + TEMPER_CORNER_WIDTH,
             "the battery icon runs past the right of the reserved corner");
BUILD_ASSERT(TEMPER_CORNER_BATTERY_Y + TEMPER_CORNER_BATTERY_HEIGHT <=
                 TEMPER_CORNER_Y + TEMPER_CORNER_HEIGHT,
             "the battery icon runs past the bottom of the reserved corner");
BUILD_ASSERT(TEMPER_CORNER_BATTERY_X + TEMPER_CORNER_BATTERY_WIDTH <=
                 TEMPER_CORNER_BATTERY_NUB_X,
             "the battery nub starts inside the battery icon");
BUILD_ASSERT(TEMPER_CORNER_BATTERY_NUB_X + TEMPER_CORNER_BATTERY_NUB_WIDTH <=
                 TEMPER_CORNER_PERCENT_X,
             "the battery nub runs into the percentage");
BUILD_ASSERT(TEMPER_CORNER_SEGMENT_X + (TEMPER_CORNER_SEGMENT_COUNT - 1) *
                     TEMPER_CORNER_SEGMENT_STEP + TEMPER_CORNER_SEGMENT_WIDTH <=
                 TEMPER_CORNER_BATTERY_X + TEMPER_CORNER_BATTERY_WIDTH,
             "the Segmented Fill runs past the battery icon");

/* The widest reading leaves room for the Charging Indicator, and the Charging
 * Indicator stays inside the corner. */
BUILD_ASSERT(TEMPER_CORNER_PERCENT_X + TEMPER_CORNER_PERCENT_MAX_WIDTH <=
                 TEMPER_CORNER_CHARGING_INDICATOR_X,
             "the Charging Indicator starts on top of the percentage");
BUILD_ASSERT(TEMPER_CORNER_CHARGING_INDICATOR_X + TEMPER_CORNER_CHARGING_INDICATOR_WIDTH <=
                 TEMPER_CORNER_X + TEMPER_CORNER_WIDTH,
             "the Charging Indicator runs past the right of the reserved corner");
BUILD_ASSERT(TEMPER_CORNER_CHARGING_INDICATOR_Y + TEMPER_CORNER_CHARGING_INDICATOR_HEIGHT <=
                 TEMPER_CORNER_Y + TEMPER_CORNER_HEIGHT,
             "the Charging Indicator runs past the bottom of the reserved corner");

/* The link mark sits inside the corner's rectangle, so it is checked against it. */
BUILD_ASSERT(TEMPER_CORNER_LINK_X >= TEMPER_CORNER_X &&
                 TEMPER_CORNER_LINK_Y >= TEMPER_CORNER_Y,
             "the link mark starts outside the reserved corner");
BUILD_ASSERT(TEMPER_CORNER_LINK_X + TEMPER_CORNER_LINK_WIDTH <=
                 TEMPER_CORNER_X + TEMPER_CORNER_WIDTH,
             "the link mark runs past the right of the reserved corner");
BUILD_ASSERT(TEMPER_CORNER_LINK_Y + TEMPER_CORNER_LINK_HEIGHT <=
                 TEMPER_CORNER_Y + TEMPER_CORNER_HEIGHT,
             "the link mark runs past the bottom of the reserved corner");
/* It is drawn where the corner's box has painted, not over the battery or the
 * number: the box is opaque, so a mark that overlapped them would be drawn on top
 * of them. */
BUILD_ASSERT(TEMPER_CORNER_CHARGING_INDICATOR_X + TEMPER_CORNER_CHARGING_INDICATOR_WIDTH <=
                 TEMPER_CORNER_LINK_X,
             "the link mark starts on top of the Charging Indicator");

static struct temper_widget_reserved_corner reserved_corner_widget;
static struct temper_widget_peripheral_link peripheral_link_widget;

/*
 * The Artwork: a frame sequence when the piece has more than one frame, a still
 * image when it has one.
 *
 * Which of the two it is comes out of the piece's own data — `frame_count` — and
 * not out of a list of names here, so a fifth piece is added by dropping its
 * frames into boards/shields/temper/art/ and regenerating. Nothing in this file
 * knows how many frames any piece has or how fast it runs.
 *
 * Why lv_animimg rather than an lv_anim of our own is set out below, at the
 * animation's three calls; the short of it is that the widget's own inputs are
 * already the piece's: a `const void *[]` of descriptors, a count, a whole-
 * sequence duration and a repeat count. Using it means this file contributes no
 * stepping code, no frame index and no callback — there is nothing here that
 * could disagree with `temper_artwork`.
 *
 * Pool cost, for the pool budget, measured with the library's own structures
 * compiled for this image: an animimg object is 196 B where a plain image object
 * is 92 B (it carries an `lv_anim_t`, the source pointer and the picture count on
 * top of the `lv_image_t`), and starting it copies that `lv_anim_t` into the
 * animation list, whose node is 96 B plus the list's 8 B of pointers. So an
 * animated piece's Artwork costs 196 + 104 = 300 B of the pool against 92 B for a
 * still one — **+208 B of the 4096 B**. (The Zephyr heap rounds each allocation
 * up to 8 bytes after a 4-byte chunk header, so the real figures are 200 B and
 * 112 B: **+216 B**.) For a single-frame piece neither is allocated at all: the
 * else branch is a plain `lv_image_t`, which is what ticket 07 spent, so the
 * static piece's pool figure is unchanged.
 */
static lv_obj_t *create_artwork(lv_obj_t *parent) {
    lv_obj_t *artwork;

    if (temper_artwork.frame_count > 1) {
        artwork = lv_animimg_create(parent);

        /*
         * The frame table, straight from the generated data: a
         * `const lv_image_dsc_t * const []` in flash. The widget keeps the
         * pointer and reads `dsc[i]` when it steps, so the array has to outlive
         * it — it does, it is `const` data in the image.
         *
         * The cast drops `const` from the array's *elements* only, to match the
         * library's `const void *dsc[]` parameter (a pointer to a mutable pointer
         * to const data). The library never writes through it: `lv_animimg_set_src`
         * stores it and `index_change` only reads `dsc[idx]`, then hands that to
         * `lv_image_set_src`. `.research/display-api.md` §5 records the same cast
         * against this exact revision; ZMK does not enable -Wcast-qual.
         */
        lv_animimg_set_src(artwork, (const void **)temper_artwork.frames,
                           temper_artwork.frame_count);

        /*
         * The timing, and the whole of it: the widget's duration is the length of
         * the whole sequence, and the library spreads it evenly over the frames
         * (the animation runs its value from 0 to frame_count across the
         * duration), so each frame is held for exactly `frame_delay_ms`. Two
         * numbers, both the piece's: no constant in this file, and no way for the
         * 8 frames of the dog and the 4 of the chocolate bar to be confused.
         *
         * `lv_animimg_set_duration` also sets the animation's reverse *delay* to
         * the same value — a quirk of the setter. It is inert: the animation's
         * play-in-reverse duration is 0, and the library only consults the
         * reverse delay when that is non-zero (src/misc/lv_anim.c,
         * anim_completed_handler), so this loops forwards.
         */
        lv_animimg_set_duration(
            artwork, (uint32_t)temper_artwork.frame_delay_ms * temper_artwork.frame_count);

        /* The loop. Already the constructor's default for this widget; stated
         * because looping is the requirement, not something to inherit by
         * accident from a constructor's initialiser. */
        lv_animimg_set_repeat_count(artwork, LV_ANIM_REPEAT_INFINITE);

        /* Starts the graphics library's animation, which is stepped from
         * lv_task_handler() — ZMK's display tick
         * (app/src/display/main.c:display_tick_cb) — so there is no timer of ours
         * and no thread. */
        lv_animimg_start(artwork);
    } else {
        /* One frame: no animation object, no animation in the pool, nothing to
         * step. The picture is drawn when the screen is drawn and never again. */
        artwork = lv_image_create(parent);
        lv_image_set_src(artwork, temper_artwork.frames[0]);
    }

    /*
     * NULL is the pool being short, and the graphics library says so by returning it.
     * Everything below would dereference it, so return early rather than fault: a
     * half with no picture still types and still reports its battery.
     */
    if (artwork == NULL) {
        return NULL;
    }

    lv_obj_set_pos(artwork, 0, 0);
    /* The image sizes itself from its source, which is the panel; stating the
     * size as well is what makes "the picture fills the panel" a property of
     * this screen rather than of the descriptor it was handed. */
    lv_obj_set_size(artwork, TEMPER_PANEL_WIDTH, TEMPER_PANEL_HEIGHT);

    return artwork;
}

lv_obj_t *zmk_display_status_screen(void) {
    lv_obj_t *screen = lv_obj_create(NULL);

    /*
     * The panel's background, stated rather than inherited.
     *
     * The Artwork covers the whole panel, so this is not what makes the picture
     * visible — but a screen that says nothing about its background paints no
     * background at all, and an area left transparent keeps whatever the render
     * buffer held, which on a panel that is only ever partially redrawn is stale
     * pixels rather than a clean slate. Stating an opaque background makes every
     * frame start from a known colour, and it is the colour the corner's box is
     * filled with, so the picture, the background and the corner all agree.
     *
     * White, with the corner drawing in black, because this panel shows a set source
     * bit as a dark pixel — the long form of that is at the same setting in
     * status_central.c, and the short form is that a light background with dark ink
     * is what makes the panel show a dark background with lit ink. The Artwork's data
     * is stored inverted for the same reason (generate_artwork.py, pack_i1()).
     *
     * (The *colour* defaults to white — lv_style_prop_get_default() returns white
     * for LV_STYLE_BG_COLOR — but LV_STYLE_BG_OPA is not in that function's
     * LV_OPA_COVER list, so the opacity defaults to LV_OPA_TRANSP and the white
     * default is inert until an opacity is set. Both are therefore set.)
     */
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(screen, lv_color_white(), LV_PART_MAIN);

    /*
     * The Artwork: one object at the panel's origin, its source the build-selected
     * piece's frames. No canvas, no frame buffer — an I1 image drawn onto this
     * panel's one-bit-per-pixel render buffer is copied bit for bit, so the picture
     * costs flash and one object (plus, for a piece that has more than one frame,
     * the animation that steps them).
     *
     * `temper_artwork` is defined by the one display/art/<name>.c file this build
     * compiles, which is chosen by -DTEMPER_ARTWORK=<name> in build.yaml.
     */
    create_artwork(screen);

    /*
     * The reserved corner, added last so it sits over the region the Artwork data no
     * longer uses: the box is the background the battery, number and bolt are drawn
     * on, and they are its children.
     */
    temper_widget_reserved_corner_create(&reserved_corner_widget, screen);

    /*
     * The link mark, last so it is drawn over the corner's box rather than under
     * it — it lives in the space the widened corner opened beside the bolt.
     */
    temper_widget_peripheral_link_create(&peripheral_link_widget, screen);

    return screen;
}
