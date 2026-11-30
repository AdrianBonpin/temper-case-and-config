/*
 * SPDX-License-Identifier: MIT
 *
 * The marks the two halves draw as pixels rather than as text: the Charging
 * Indicator's bolt, and the three Bluetooth runes the connection indicator and the
 * Peripheral half's link mark choose between — a live link, a stored profile with
 * nothing connected, and an open profile advertising for a pair.
 *
 * Both are one-bit images in the graphics library's own I1 layout — a two-entry
 * palette followed by row-major, MSB-first pixel bits — so they cost the heap
 * one image object each and no run-time conversion: an I1 source drawn onto a
 * one-bit-per-pixel display is copied bit for bit.
 *
 * The shapes are not invented here. The bolt is hud3.py's BOLT_ROWS, drawn
 * pixel by pixel in the mockup precisely so its shape does not depend on how a
 * polygon rasteriser rounds; the rune is icons.py's `bluetooth(9, 11)`, the
 * Lucide `bluetooth` path ("m7 7 10 10-5 5V2l5 5L7 17") rendered at 9x11 and
 * thresholded to one bit. Both are reproduced below as literal rows so the
 * bytes in this file can be checked against the mockup by eye.
 *
 * The rune is drawn as an image and USB as the word because the rune survives
 * at this size and the USB trident does not; that asymmetry is deliberate.
 */

#pragma once

#include <lvgl.h>

/* The Charging Indicator: a 5x8 bolt. It means USB is supplying power. */
LV_IMAGE_DECLARE(temper_icon_charging_indicator);

/* The Bluetooth rune: 9x11, from the Lucide `bluetooth` path. A live link. */
LV_IMAGE_DECLARE(temper_icon_bluetooth);

/* The same rune with a 2x2 square at its lower right: a profile is stored, but
 * nothing is connected through it. */
LV_IMAGE_DECLARE(temper_icon_bluetooth_idle);

/* The same rune with its risers cut out: no bond yet, advertising for a pair.
 * Drawn with the same geometry as the other two, so switching between them is one
 * lv_image_set_src() and one object. */
LV_IMAGE_DECLARE(temper_icon_bluetooth_open);
