/*
 * SPDX-License-Identifier: MIT
 *
 * The Peripheral half's Status Screen.
 *
 * This file is compiled only into the Peripheral half's firmware
 * (boards/shields/temper/CMakeLists.txt selects it when ZMK_SPLIT_ROLE_CENTRAL
 * is not set), which is why the Central half's screen and Widgets are absent
 * from that image rather than switched off inside it.
 *
 * Ticket 07 composes this half's Artwork here, with this half's own battery,
 * percentage and Charging Indicator in a reserved bottom-right corner. Until
 * then it is an empty root, which is still a Status Screen: it is not NULL, so
 * the panel is unblanked and the display tick started, instead of the panel
 * staying dark because ZMK's weak fallback returned NULL.
 */

#include <lvgl.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/display/status_screen.h>

lv_obj_t *zmk_display_status_screen(void) {
    /*
     * Seam for ticket 07: the Artwork fills TEMPER_PANEL_WIDTH x
     * TEMPER_PANEL_HEIGHT, and the reserved corner it must not occupy is the
     * bottom right — as in .research/oled-mockups/hud3.py, roughly
     * x 82..127, y 20..31.
     */
    return lv_obj_create(NULL);
}
