/*
 * SPDX-License-Identifier: MIT
 *
 * Panel geometry shared by the two Status Screens.
 *
 * The numbers describe the ssd1306 node in temper.dtsi and the layout settled
 * on in the mockup (128x32). They are here rather than spelled out in each
 * screen so that the Central half's strip and the Peripheral half's reserved
 * corner cannot drift apart from the panel they are drawn on.
 */

#pragma once

/* The panel, in pixels. Matches `width = <128>` / `height = <32>` in the
 * ssd1306 node declared in temper.dtsi. */
#define TEMPER_PANEL_WIDTH 128
#define TEMPER_PANEL_HEIGHT 32

/*
 * The horizontal status strip across the top of the Central half's panel:
 * battery icon with its Segmented Fill, the percentage, the Charging Indicator
 * immediately to its right, and the connection indicator at the far right.
 *
 * Declared here, and left empty by ticket 05, because it is what the layer name
 * below it is sized against: the strip takes the top 14 pixels, the layer name
 * the remaining 18, which is exactly one Montserrat 16 line. The two are
 * checked against each other where the Central screen is composed.
 */
#define TEMPER_STATUS_STRIP_HEIGHT 14

/* One line of the layer name: the line height of Montserrat 16, the font
 * CONFIG_LV_FONT_MONTSERRAT_16 provides (temper_left.conf). The label is
 * bottom-aligned, so its box is rows 14..31 and Montserrat 16's 12 px of capital
 * ink lands on rows 17..28 — centred on the line below the strip, as the mockup
 * has it, with three pixels of margin under the strip. */
#define TEMPER_LAYER_NAME_LINE_HEIGHT 18

/*
 * The strip's geometry, in panel pixels, transcribed from the chosen mockup
 * (.research/oled-mockups/hud3.py, function L6, panel 128x32).
 *
 * hud3 draws with PIL, whose rectangle() and text() coordinates are inclusive
 * and whose fonts are not the ones the firmware links, so a coordinate here is
 * not always the same number as in the mockup. Where they differ, the comment
 * gives the arithmetic that turns the mockup's call into a pixel the graphics
 * library produces, and the mockup's own value.
 *
 * Nothing in the strip is a canvas: every element is an ordinary object, a
 * label or a one-bit image, so the whole panel costs widgets from
 * LV_Z_MEM_POOL_SIZE and no frame buffer at all.
 */

/* Battery outline: hud3 `d.rectangle([x, y, x + w, y + h], outline=255)` with
 * x=2, y=1, w=18, h=10. Inclusive coordinates, so the outline is the 19x11 box
 * at (2,1) and a 1 px stroke covers pixels 2..20 by 1..11. */
#define TEMPER_BATTERY_X 2
#define TEMPER_BATTERY_Y 1
#define TEMPER_BATTERY_WIDTH 19
#define TEMPER_BATTERY_HEIGHT 11

/* Nub, on the right: hud3 `[x+w+1, y+(h-nub_h)//2, x+w+2, y+(h+nub_h)//2]` with
 * nub_h = max(2, h-4) = 6, i.e. [21, 3, 22, 9] — 2 px wide, 7 px tall, centred
 * on the outline's vertical centre (y 6). */
#define TEMPER_BATTERY_NUB_X 21
#define TEMPER_BATTERY_NUB_Y 3
#define TEMPER_BATTERY_NUB_WIDTH 2
#define TEMPER_BATTERY_NUB_HEIGHT 7

/* Segmented Fill: hud3 `segs = 4`, `inner_w = w-1 = 17`,
 * `seg_w = (inner_w - (segs-1)) // segs = 3`, segment i drawn as
 * `[x+1+i*(seg_w+1), y+2, x+1+i*(seg_w+1)+seg_w-1, y+h-2]` — so 3 px wide, 7 px
 * tall, at x = 3, 7, 11, 15 and y 3..9. The 1 px gaps are the point: they keep
 * the outline visible through the fill at high charge.
 *
 * The lit count is hud3's `int(round(segs * pct / 100.0))`. */
#define TEMPER_BATTERY_SEGMENT_COUNT 4
#define TEMPER_BATTERY_SEGMENT_X 3
#define TEMPER_BATTERY_SEGMENT_Y 3
#define TEMPER_BATTERY_SEGMENT_WIDTH 3
#define TEMPER_BATTERY_SEGMENT_HEIGHT 7
#define TEMPER_BATTERY_SEGMENT_STEP 4

/* Percentage: hud3 `d.text((25, 2), "87%", font=F8)`.
 *
 * The label's position is the same (25,2) and the ink lands on the same pixels,
 * because Montserrat 8 places a digit's ink `line_height - base_line - box_h` =
 * 10 - 2 - 5 = 3 px below the label's top and hud3's 8 px font puts it 3 px
 * below its own y: both put "87%" on rows 5..9 and columns 25..40.
 *
 * The advance sum differs from the ink: Montserrat 8 advances 17 px for "87%"
 * (the digits 5 px, '%' 7 px after kerning) where the mockup's font advanced 15.
 * That matters only for where the bolt goes, and it is measured, not assumed. */
#define TEMPER_PERCENT_X 25
#define TEMPER_PERCENT_Y 2
/* The widest reading is "100%": 20 px of advance, and no more than 21 px even
 * without the kerning that trims it. */
#define TEMPER_PERCENT_MAX_WIDTH 21

/* Charging Indicator: hud3 `bolt(d, 43, 1)`, a 5x8 bolt, i.e. beside the
 * percentage and outside the battery icon.
 *
 * 43 is not a constant here but the end of the percentage text plus one pixel
 * of gap: 25 + width("87%") + 1 = 25 + 17 + 1 = 43 in the firmware's font, and
 * 46 at "100%", where hud3's fixed 43 would have put the bolt under the '%'.
 * The bolt therefore stays beside the number whatever the number is. */
#define TEMPER_CHARGING_INDICATOR_WIDTH 5
#define TEMPER_CHARGING_INDICATOR_HEIGHT 8
#define TEMPER_CHARGING_INDICATOR_Y 1
#define TEMPER_CHARGING_INDICATOR_GAP 1

/* Connection indicator, Bluetooth: hud3 pastes the 9x11 rune at (100, 0) and
 * draws the profile digit at (111, 1) in the 12 px font. The digit's ink lands
 * on the mockup's rows because Montserrat 12 places a digit's ink
 * 15 - 3 - 9 = 3 px below the label's top, so a label at y=1 has ink at y 4..12,
 * which is where the mockup's 12 px font put it. */
#define TEMPER_BLUETOOTH_X 100
#define TEMPER_BLUETOOTH_Y 0
#define TEMPER_BLUETOOTH_WIDTH 9
#define TEMPER_BLUETOOTH_HEIGHT 11
#define TEMPER_BLUETOOTH_PROFILE_X 111
#define TEMPER_BLUETOOTH_PROFILE_Y 1
/* Widest profile digit at Montserrat 12: 8 px of advance. */
#define TEMPER_BLUETOOTH_PROFILE_MAX_WIDTH 8

/* Connection indicator, USB: hud3 right-aligns the word to `W - 3` in the 8 px
 * font (`d.text((W - 3 - tw2, 2), "USB")`), so its ink ends 3 px from the right
 * edge, at x 124. Its y is 1 rather than the mockup's 2 because Montserrat 8's
 * capitals are 6 px tall where its digits are 5, so a label at y=1 has ink on
 * rows 3..8 where the mockup's has it on 3..7. The word is also two pixels wider
 * than the mockup's (Montserrat 8 advances 16 px for it), so its ink starts at
 * x 109 rather than 111 — the right edge is what is aligned, and it holds. */
#define TEMPER_USB_RIGHT_INSET 3
#define TEMPER_USB_Y 1
