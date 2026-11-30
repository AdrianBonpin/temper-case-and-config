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
    0x10, /* ...#. */
    0x30, /* ..##. */
    0x60, /* .##.. */
    0xf0, /* ####. */
    0x10, /* ...#. */
    0x20, /* ..#.. */
    0x40, /* .#... */
    0x80, /* #.... */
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
    0x00, 0x00, /* ......... */
    0x0c, 0x00, /* ....##... */
    0x0c, 0x00, /* ....##... */
    0x2a, 0x00, /* ..#.#.#.. */
    0x1c, 0x00, /* ...###... */
    0x08, 0x00, /* ....#.... */
    0x1c, 0x00, /* ...###... */
    0x2a, 0x00, /* ..#.#.#.. */
    0x0c, 0x00, /* ....##... */
    0x0c, 0x00, /* ....##... */
    0x00, 0x00, /* ......... */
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
