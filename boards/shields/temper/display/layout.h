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
 * CONFIG_LV_FONT_MONTSERRAT_16 provides (temper_left.conf). */
#define TEMPER_LAYER_NAME_LINE_HEIGHT 18
