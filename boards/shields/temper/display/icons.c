/*
 * SPDX-License-Identifier: MIT
 *
 * The Charging Indicator's bolt and the Bluetooth rune, as one-bit images.
 *
 * Layout of an LV_COLOR_FORMAT_I1 image in this graphics library version, in
 * the order the bytes below are written:
 *
 *   1. the palette: two lv_color32_t entries, 8 bytes, B,G,R,A each. Index 0 is
 *      the unlit pixel and index 1 the lit one. On a one-bit-per-pixel display
 *      the palette is not consulted at all (the I1-to-I1 blend copies bits),
 *      but it is part of the format and is written correctly rather than left
 *      to guesswork.
 *   2. the pixels: row-major, most significant bit first, `stride` bytes per
 *      row where stride = lv_draw_buf_width_to_stride(width, LV_COLOR_FORMAT_I1)
 *      rounded up to CONFIG_LV_DRAW_BUF_STRIDE_ALIGN. That align is 1 on this
 *      build (zephyr/modules/lvgl/Kconfig), so a 5 px row is 1 byte and a 9 px
 *      row is 2.
 *
 * data_size = 8 + stride * height.
 *
 * **The stored bits are the complement of the shape**, for the same reason the
 * Artwork data is (scripts/artwork/generate_artwork.py, pack_i1()): the panel shows a
 * set source bit as a dark pixel, so a pixel that must appear lit is stored clear.
 * The row comments below are the *shape* — they are what the mark looks like on the
 * panel — and the bytes beside them are that shape inverted. Reading a byte and its
 * comment as the same picture is the one mistake to avoid in this file; it is how
 * the bolt and the three runes shipped inverted once, while every other pixel on the
 * screen was correct.
 *
 * Unused bits in a row are cleared rather than complemented: a 5 px bolt is one byte
 * with its low three bits zero, and a 9 px rune is two bytes with only the top bit of
 * the second used. That keeps `stride` and `width` meaning what the descriptor says
 * instead of leaving stray lit bits outside the mark.
 *
 * This is the same layout, and the same initialiser, as the verified I1 sprite
 * example in .research/art/sprites.c.
 */

#include "icons.h"

/*
 * Charging Indicator bolt, 5x8, hud3.py BOLT_ROWS:
 *
 *     ...#.      ..##.      .##..      ####.      ...#.      ..#..      .#...      #....
 *
 * which is 0x10, 0x30, 0x60, 0xf0, 0x10, 0x20, 0x40, 0x80 in one byte per row.
 * The bolt is drawn pixel by pixel in the mockup so the shape is guaranteed
 * legible rather than depending on polygon rasterisation; these bytes are that
 * shape, not a re-derivation of it.
 */
static const uint8_t temper_icon_charging_indicator_data[] = {
    /* palette: index 0 opaque black, index 1 opaque white */
    0x00, 0x00, 0x00, 0xff,
    0xff, 0xff, 0xff, 0xff,

    /* rows, one byte each (5 px wide, MSB first) */
    0xe8, /* ...#. */
    0xc8, /* ..##. */
    0x98, /* .##.. */
    0x08, /* ####. */
    0xe8, /* ...#. */
    0xd8, /* ..#.. */
    0xb8, /* .#... */
    0x78, /* #.... */
};

const lv_image_dsc_t temper_icon_charging_indicator = {
    .header.magic = LV_IMAGE_HEADER_MAGIC, /* 0x19 */
    .header.cf = LV_COLOR_FORMAT_I1,       /* 0x07 */
    .header.flags = 0,
    .header.w = 5,
    .header.h = 8,
    .header.stride = 1, /* (5 * 1 + 7) >> 3 */
    .header.reserved_2 = 0,
    .data_size = 8 + 1 * 8, /* palette + pixels */
    .data = temper_icon_charging_indicator_data,
    .reserved = NULL,
};

/*
 * Bluetooth rune, 9x11, icons.py bluetooth(9, 11):
 *
 *     .........
 *     ....##...
 *     ....##...
 *     ..#.#.#..
 *     ...###...
 *     ....#....
 *     ...###...
 *     ..#.#.#..
 *     ....##...
 *     ....##...
 *     .........
 *
 * Two bytes per row: the first holds x 0..7, the second holds x 8 in its top
 * bit. No row reaches x 8, so every second byte is zero — kept because the
 * stride is the format's, not a choice.
 */
static const uint8_t temper_icon_bluetooth_data[] = {
    /* palette: index 0 opaque black, index 1 opaque white */
    0x00, 0x00, 0x00, 0xff,
    0xff, 0xff, 0xff, 0xff,

    /* rows, two bytes each (9 px wide, MSB first) */
    0xff, 0x80, /* ......... */
    0xf3, 0x80, /* ....##... */
    0xf3, 0x80, /* ....##... */
    0xd5, 0x80, /* ..#.#.#.. */
    0xe3, 0x80, /* ...###... */
    0xf7, 0x80, /* ....#.... */
    0xe3, 0x80, /* ...###... */
    0xd5, 0x80, /* ..#.#.#.. */
    0xf3, 0x80, /* ....##... */
    0xf3, 0x80, /* ....##... */
    0xff, 0x80, /* ......... */
};

const lv_image_dsc_t temper_icon_bluetooth = {
    .header.magic = LV_IMAGE_HEADER_MAGIC, /* 0x19 */
    .header.cf = LV_COLOR_FORMAT_I1,       /* 0x07 */
    .header.flags = 0,
    .header.w = 9,
    .header.h = 11,
    .header.stride = 2, /* (9 * 1 + 7) >> 3 */
    .header.reserved_2 = 0,
    .data_size = 8 + 2 * 11, /* palette + pixels */
    .data = temper_icon_bluetooth_data,
    .reserved = NULL,
};

/*
 * The rune with its two vertical risers cut out: the same mark, drawn open.
 *
 * This firmware has three Bluetooth marks and they are read as a progression:
 * filled is a live link, filled with a square at the lower right is a profile that
 * exists but is not connected, and this — the skeleton, nothing above or below the
 * arms — is a profile that is not bonded yet and is advertising for a pair. At
 * 9x11 that is the most that separates them: a slash drawn through the rune
 * disappears into it, which was tried and rejected (`.research` mock, this
 * commit's message).
 *
 * The two removed risers are rows 2 and 8, and the kept ones rows 1 and 9, so the
 * mark still has the rune's outline while reading as broken.
 */
static const uint8_t temper_icon_bluetooth_open_data[] = {
    /* palette: index 0 opaque black, index 1 opaque white */
    0x00, 0x00, 0x00, 0xff,
    0xff, 0xff, 0xff, 0xff,

    /* rows, two bytes each (9 px wide, MSB first) */
    0xff, 0x80, /* ......... */
    0xf3, 0x80, /* ....##... */
    0xff, 0x80, /* ......... */
    0xd5, 0x80, /* ..#.#.#.. */
    0xe3, 0x80, /* ...###... */
    0xf7, 0x80, /* ....#.... */
    0xe3, 0x80, /* ...###... */
    0xd5, 0x80, /* ..#.#.#.. */
    0xff, 0x80, /* ......... */
    0xf3, 0x80, /* ....##... */
    0xff, 0x80, /* ......... */
};

const lv_image_dsc_t temper_icon_bluetooth_open = {
    .header.magic = LV_IMAGE_HEADER_MAGIC, /* 0x19 */
    .header.cf = LV_COLOR_FORMAT_I1,       /* 0x07 */
    .header.flags = 0,
    .header.w = 9,
    .header.h = 11,
    .header.stride = 2, /* (9 * 1 + 7) >> 3 */
    .header.reserved_2 = 0,
    .data_size = 8 + 2 * 11, /* palette + pixels */
    .data = temper_icon_bluetooth_open_data,
    .reserved = NULL,
};

/*
 * The rune with a 2x2 square at its lower right: a profile is stored but nothing is
 * connected through it.
 *
 * The square sits at x 7..8 on rows 9..10, clear of the rune's own arm at x 4..5,
 * with a one-pixel gap — the gap is what keeps the two shapes readable as two. The
 * first attempt put it at x 6..7, where it fused with the arm into a single
 * four-pixel bar; the columns are the fix and they are the reason this comment
 * carries the coordinates.
 */
static const uint8_t temper_icon_bluetooth_idle_data[] = {
    /* palette: index 0 opaque black, index 1 opaque white */
    0x00, 0x00, 0x00, 0xff,
    0xff, 0xff, 0xff, 0xff,

    /* rows, two bytes each (9 px wide, MSB first) */
    0xff, 0x80, /* ......... */
    0xf3, 0x80, /* ....##... */
    0xf3, 0x80, /* ....##... */
    0xd5, 0x80, /* ..#.#.#.. */
    0xe3, 0x80, /* ...###... */
    0xf7, 0x80, /* ....#.... */
    0xe3, 0x80, /* ...###... */
    0xd5, 0x80, /* ..#.#.#.. */
    0xf3, 0x80, /* ....##... */
    0xf2, 0x00, /* ....##.## */
    0xfe, 0x00, /* .......## */
};

const lv_image_dsc_t temper_icon_bluetooth_idle = {
    .header.magic = LV_IMAGE_HEADER_MAGIC, /* 0x19 */
    .header.cf = LV_COLOR_FORMAT_I1,       /* 0x07 */
    .header.flags = 0,
    .header.w = 9,
    .header.h = 11,
    .header.stride = 2, /* (9 * 1 + 7) >> 3 */
    .header.reserved_2 = 0,
    .data_size = 8 + 2 * 11, /* palette + pixels */
    .data = temper_icon_bluetooth_idle_data,
    .reserved = NULL,
};
