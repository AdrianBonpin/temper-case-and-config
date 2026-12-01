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
 * The band across the top of the Central half's panel: battery icon with its
 * Segmented Fill, the percentage, the Charging Indicator immediately to its
 * right, and the connection indicator at the far right.
 *
 * Fifteen rows (0..14), and the number is what sets it. The percentage is drawn
 * in Montserrat 14, whose digits occupy 10 px of ink 3 px below the label's top
 * (line_height 16 - base_line 3 - box_h 10 = 3, read out of
 * lv_font_montserrat_14.c), so a label at y 0 inks rows 3..12. The icon (11 px
 * at y 1, rows 1..11), the bolt (8 px at y 1) and the connection mark (11 px at
 * y 0) all ink inside the same band. Montserrat 16 was tried first and read as
 * too heavy at 0.91 in; 14 keeps the number large enough to be the biggest thing
 * in the strip while thinning the strokes.
 *
 * The layer name below it is unchanged and still sits in its own Montserrat 16
 * line, whose ink starts at row 17. So the strip's band and the layer name's box
 * overlap by rows 14..17 while their ink does not — the reason the two are
 * checked against each other by ink (TEMPER_PERCENT_INK_BOTTOM below) rather
 * than by box, which is what the 14-px strip of the first build could do when
 * the number was small enough to fit.
 */
#define TEMPER_STATUS_STRIP_HEIGHT 15

/* One line of the layer name: the line height of Montserrat 16, the font
 * CONFIG_LV_FONT_MONTSERRAT_16 provides (temper_left.conf). The label is
 * bottom-aligned, so its box is rows 14..31 and Montserrat 16's 12 px of capital
 * ink lands on rows 17..28 — centred on the line below the strip, as the mockup
 * has it, with three pixels of margin under the strip.
 *
 * The layer name's ink band, derived the same way as the percentage's: the label
 * is bottom-aligned, so its top is row 32 - 18 = 14, and the ink starts 3 px
 * below that. These two constants are what the Central screen's BUILD_ASSERTs
 * compare, so a change to either font size is a build failure rather than two
 * labels drawn through each other. */
#define TEMPER_LAYER_NAME_LINE_HEIGHT 18
#define TEMPER_LAYER_NAME_INK_TOP 17
#define TEMPER_LAYER_NAME_INK_BOTTOM 28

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

/*
 * The Central half's status block, in PANEL coordinates: 32 wide, 128 tall, with
 * x measured across the width and y down the length from the top.
 *
 * Panel coordinates are the owner's, because the owner laid these out and it is
 * their measurements that are being honoured. The framebuffer is the panel turned
 * 90 degrees clockwise, so every object position below is converted on the way to
 * the graphics library. The conversions are at the bottom of this block and are
 * the only place that knowledge lives:
 *
 *     framebuffer x = PANEL_HEIGHT - 1 - panel y
 *     framebuffer y = panel x
 *
 * There is no battery icon any more. The owner's layout is the value on its own,
 * which is why TEMPER_BATTERY_* and the Segmented Fill's constants are gone.
 */

/* The value: digits in the bold face, right-aligned to the owner's last column,
 * with their feet on one baseline. Both numbers are measured from the owner's
 * sheet, not chosen. */
/* The value stops short of the profile column. At 100% it is three digits wide and used
 * to reach x 21, which is where the profile digit sits: the two collided and read as a
 * single odd number. 18 leaves the profile its column at every reading. */
/* The value is LEFT-aligned at a fixed column. No right edge, no anchoring, no width
 * arithmetic deciding where it starts: the first digit is here and the rest follow. The
 * owner asked for this after a long fight with right-alignment that never converged. */
#define TEMPER_VALUE_LEFT_X 2
#define TEMPER_VALUE_RIGHT_X 23
#define TEMPER_VALUE_BASELINE_Y 39   /* the owner: one more pixel down */
/* The sheet's own gap between two digits, measured from the "95" in its mockup. */
#define TEMPER_VALUE_GAP 2      /* the owner: 1 px between digits, 14 px for three */
/* Every digit in the value face is 4 px wide, so the cell is fixed at 4 rather than read
 * from the sheet: three digits plus two gaps is 14 px, exactly as the owner specified,
 * and a reading cannot come out a different width because one glyph measured wider. */
/* Four pixels per digit, from the owner's own pixel map of "100". The sheet's "1" trims
 * to 3 px of ink, so taking the cell from the measurement made a reading 11 px where the
 * artwork says 14. The cell is the constant and the ink is right-aligned inside it. */
#define TEMPER_VALUE_CELL 4
/* The widest reading is three digits; a fourth would run past the charge mark. */
#define TEMPER_VALUE_MAX_DIGITS 3

/* The Charging Indicator: pinned, so it does not move when the value gets wider.
 * It sits at the sheet's own x for it, two pixels clear of the value's last
 * column. */
#define TEMPER_CHARGE_X 26
#define TEMPER_CHARGE_Y 32
/* The dash sits well clear of the profile column. Adjacent, "dash then profile digit" read
 * as a two-digit number - the owner saw it as "|01" - so the missing-reading mark moves
 * to the middle of the value's own space rather than hugging the profile. */
/* The dash takes the place a single digit would: right-aligned on the value's own edge,
 * so a missing reading sits where the number is, not off to one side of it. */
/* DIAGNOSTIC, TEMPORARY. One build to settle the value row: ten digits stacked down the
 * panel, because ten across would need 50 px and the panel is 32 wide. Set to 0 to restore
 * the live value. */
#define TEMPER_VALUE_TEST 0
/* DIAGNOSTIC: 1 draws a fixed 100 - three digits - regardless of the battery. */
#define TEMPER_FORCE_100 0
#define TEMPER_TEST_X 18
#define TEMPER_TEST_TOP 2
#define TEMPER_TEST_STEP 9
#define TEMPER_TEST_DASH_Y 100

#define TEMPER_DASH_X (TEMPER_VALUE_RIGHT_X - 3)   /* travels with the value, one more pixel down */
/* Caps Lock sits under the value, two rows below its baseline. */
#define TEMPER_CAPS_X 14
#define TEMPER_CAPS_Y 41
#define TEMPER_CHARGE_WIDTH 5
#define TEMPER_CHARGE_HEIGHT 8

/* The layer name: letters in the bold face, stacked down the panel, bottom-anchored
 * at the owner's row, shifted right by their offset, five letters at most. */
#define TEMPER_LAYER_BOTTOM_Y 123
#define TEMPER_LAYER_X 14
#define TEMPER_LAYER_GAP 2
#define TEMPER_LAYER_MAX 4   /* the owner: four letters, locked down */
/* The highest a letter may reach. Five wide letters (W is 20 px) would climb into the
 * value, so the stack stops here rather than trusting the letter count alone: the
 * worst case is a runtime fact, not a constant, because advances are a table. */
#define TEMPER_LAYER_TOP_LIMIT 46

/* Panel -> framebuffer, stated once so no widget carries its own copy.
 *
 * The panel is 32 across and 128 down; the framebuffer is 128 across and 32 down, so
 * the panel's LENGTH is the framebuffer's WIDTH. Getting that wrong is not subtle:
 * using PANEL_HEIGHT here folds the whole layout into the bottom quarter of the
 * panel, because 31 - panel_y only ever reaches 31 of the 127 columns there are. It
 * was wrong once, and the four-corner calibration is what found it.
 */
#define TEMPER_FB_X(panel_y) (TEMPER_PANEL_WIDTH - 1 - (panel_y))
#define TEMPER_FB_Y(panel_x) (panel_x)

/* A stored sprite is rotated, so its framebuffer width is its PANEL HEIGHT. Placing
 * one by its top row therefore means converting the row its far edge lands on, not
 * the row it starts at - which is `top + height - 1`, and the height is the sprite's
 * own. Getting this wrong by one sprite height is what put the connection mark twenty
 * pixels too high. */
#define TEMPER_FB_X_FOR_SPRITE(panel_top_y, sprite_panel_height) \
    (TEMPER_FB_X((panel_top_y) + (sprite_panel_height) - 1))

/* The connection mark, in panel coordinates: alone at the top of the block, with the
 * profile digit to its right. The mark itself is still the placeholder rune until the
 * owner's isolated sheets arrive; its position is already the owner's, so swapping the
 * glyph does not move anything else. */
/* The marks share a BOTTOM, not a top. Placed by their top row, a 15 px mark and a
 * 17 px mark sit at different heights and the shorter one reads as "too low" - which is
 * exactly what the owner reported about the pairing mark. */
#define TEMPER_CONN_BOTTOM_Y 24   /* the owner: 4 px up */
#define TEMPER_CONN_X 5
#define TEMPER_CONN_PROFILE_X 20   /* the owner: 3 px right */
#define TEMPER_CONN_PROFILE_Y 12   /* travels with the marks, 4 px up */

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

/*
 * The Peripheral half's reserved corner, in panel pixels: hud3.py's R4() (panel
 * 128x32), widened to hold this half's link mark.
 *
 *     img = art.copy()
 *     d.rectangle([82, 20, 127, 31], fill=0)      # clear the reserved corner
 *     batt(d, 84, 21, 87, w=14, h=8, segs=3)
 *     d.text((101, 21), "87", font=F8, fill=255)
 *     bolt(d, 116, 21)
 *
 * That rectangle is 46 px wide and the three things in it end at x 120, leaving
 * 7 px spare — not enough for the 9x11 mark that reports whether this half is
 * linked to the Central (widgets/peripheral_link.c). So the corner starts 10 px
 * earlier, at x 72, and everything inside it moves 10 px left of hud3's numbers;
 * the mark takes the space that opened at the right. The panel is the same
 * panel and the mark would otherwise have been drawn over the picture.
 *
 * An Artwork's *master* may be drawn straight through this corner — the dog spans
 * x 34..96 by y 1..30 and does — because a picture is authored on a panel-shaped
 * canvas. Its *emitted data* may not: scripts/artwork/generate_artwork.py clears
 * exactly this rectangle out of every frame before packing, so the committed
 * image carries no art in the corner, and check_generated.py fails a build whose
 * data puts any back.
 *
 * The generator reads these numbers out of this file, so a corner that moves
 * takes the clearing with it — but the committed data is a separate file, so
 * moving them here is only half a change. The other half is what makes it
 * enforceable: check_generated.py reads the same defines and compares them with
 * the corner recorded in art/manifest.json, and fails the build when the two
 * rectangles disagree. A corner moved without a regenerate is therefore a build
 * failure, not a build that re-verifies the old rectangle and ships Artwork
 * inside the region the panel now reserves. Widening it from 46 to 56 px is
 * exactly that kind of move: the data was regenerated in the same commit.
 *
 * The Peripheral Status Screen then draws its own objects over the same rectangle
 * inside one opaque box, which serves two purposes: the battery, the number and
 * the link mark need a background, and the box — clipped to its own bounds by the
 * graphics library — guarantees nothing the corner draws escapes into the
 * picture.
 *
 * The corner is 56x12 because that is what is left of the last two 8 px text
 * rows plus a 9 px battery plus a 9 px link mark: it starts one pixel left of the
 * battery outline and one row above it, and its bottom and right edges are the
 * panel's.
 */
#define TEMPER_CORNER_X 72
#define TEMPER_CORNER_Y 20
#define TEMPER_CORNER_WIDTH 56
#define TEMPER_CORNER_HEIGHT 12

/* Battery outline: hud3 `batt(d, 84, 21, ..., w=14, h=8)`, whose
 * `d.rectangle([x, y, x + w, y + h], outline=255)` is the inclusive box
 * [84, 21, 98, 29] — 15 px wide, 9 px tall, a 1 px stroke. Moved 10 px left to
 * [74, 21, 88, 29]. */
#define TEMPER_CORNER_BATTERY_X 74
#define TEMPER_CORNER_BATTERY_Y 21
#define TEMPER_CORNER_BATTERY_WIDTH 15
#define TEMPER_CORNER_BATTERY_HEIGHT 9

/* Nub: `nub_h = max(2, h - 4) = 4`, so
 * `[x + w + 1, y + (h - nub_h) // 2, x + w + 2, y + (h + nub_h) // 2]` is
 * [89, 23, 90, 27] — 2 px wide, 5 px tall, centred on the outline. It ends at
 * x 90, one pixel before the percentage starts. */
#define TEMPER_CORNER_BATTERY_NUB_X 89
#define TEMPER_CORNER_BATTERY_NUB_Y 23
#define TEMPER_CORNER_BATTERY_NUB_WIDTH 2
#define TEMPER_CORNER_BATTERY_NUB_HEIGHT 5

/* Segmented Fill: `segs = 3`, `inner_w = w - 1 = 13`,
 * `seg_w = (inner_w - (segs - 1)) // segs = 3`, segment i at
 * `[x + 1 + i * (seg_w + 1), y + 2, ... + seg_w - 1, y + h - 2]` — 3 px wide,
 * 5 px tall, at x = 75, 79, 83 and rows 23..27. Three segments rather than the
 * central icon's four because the icon is two thirds the width. */
#define TEMPER_CORNER_SEGMENT_COUNT 3
#define TEMPER_CORNER_SEGMENT_X 75
#define TEMPER_CORNER_SEGMENT_Y 23
#define TEMPER_CORNER_SEGMENT_WIDTH 3
#define TEMPER_CORNER_SEGMENT_HEIGHT 5
#define TEMPER_CORNER_SEGMENT_STEP 4

/* Percentage: hud3 `d.text((101, 21), "87", font=F8)` — the number alone, with
 * no '%', because 101 + 5 + 5 + 5 + 7 + 1 + 5 is 129 and the panel is 128 wide.
 * The digits are unambiguous beside a battery icon, and hud3 settled the same
 * way. Montserrat 8 advances 5 px per digit where the mockup's font advanced
 * less, so the widest reading is "100" at 15 px rather than the mockup's 13;
 * that still ends at x 105, one pixel before the bolt.
 *
 * A label's box is one Montserrat 8 line (10 px) starting at y 21, so its ink
 * lands on rows 24..28 — the mockup's 8 px font, given the same y, puts it
 * there too. The y is hud3's and did not move with the horizontal shift. */
#define TEMPER_CORNER_PERCENT_X 91
#define TEMPER_CORNER_PERCENT_Y 21
#define TEMPER_CORNER_PERCENT_MAX_WIDTH 15

/* Charging Indicator: hud3 `bolt(d, 116, 21)` — the same 5x8 bolt as the
 * central strip (display/icons.c), beside the number and outside the battery,
 * so the level stays readable while the keyboard is plugged in. Moved 10 px left
 * with the rest of the corner: it ends at x 110 of 127. */
#define TEMPER_CORNER_CHARGING_INDICATOR_X 106
#define TEMPER_CORNER_CHARGING_INDICATOR_Y 21
#define TEMPER_CORNER_CHARGING_INDICATOR_WIDTH 5
#define TEMPER_CORNER_CHARGING_INDICATOR_HEIGHT 8

/* The link mark: whether this half is talking to the Central. Not in hud3 — it is
 * what the widened corner was widened for. 9x11, the size of the Bluetooth rune
 * it reuses (display/icons.c), at x 116..124 and rows 21..31, so it ends one
 * pixel inside the corner's right edge and one row above the panel's bottom.
 *
 * It is the last thing in the corner and the only thing in it that is not the
 * battery, which is deliberate: the corner answers "this half's own status", and
 * on a Peripheral half that is the level and the link. */
#define TEMPER_CORNER_LINK_X 116
#define TEMPER_CORNER_LINK_Y 21
#define TEMPER_CORNER_LINK_WIDTH 9
#define TEMPER_CORNER_LINK_HEIGHT 11


