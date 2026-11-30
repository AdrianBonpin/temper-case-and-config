/*
 * SPDX-License-Identifier: MIT
 *
 * The two marks the Central half draws as pixels rather than as text: the
 * Charging Indicator's bolt and the Bluetooth rune of the connection indicator.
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

/* The Bluetooth rune: 9x11, from the Lucide `bluetooth` path. */
LV_IMAGE_DECLARE(temper_icon_bluetooth);
