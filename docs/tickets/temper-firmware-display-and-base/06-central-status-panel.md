# 06: The central half is a usable status panel

**What to build:** Looking at the Central half tells you everything you need without reaching for
anything else — battery level as both a Segmented Fill icon and a number, whether the Charging
Indicator is on, whether you are on USB or Bluetooth and on which profile, and which layer you are on.
All of it live as you use the keyboard.

**Type:** feature

**Blocked by:** 05

**Seams:**
- **On-device display inspection** — catches status panel layout regressions, elements drawn in the
  wrong place, and updates that never arrive. Misses whether the numbers are truthful and says nothing
  about anything non-visible.
- **Physical typing test** — catches whether the Charging Indicator and connection indicator track
  reality, and whether the layer name follows the layer you are actually on. Misses rendering faults.

- [ ] Battery level is shown as both a Segmented Fill icon and a percentage.
- [ ] The Segmented Fill keeps the battery outline legible at high charge.
- [ ] The Charging Indicator appears beside the percentage, not inside the battery icon.
- [x] The Charging Indicator means USB power present and does not imply charge current or completion.
- [x] The connection indicator shows Bluetooth with its profile number when on Bluetooth.
- [x] The connection indicator shows the word for USB when on USB.
- [ ] The connection indicator changes when the connection changes, without a reboot.
- [ ] The active layer name is displayed prominently and updates when the layer changes.
- [ ] Unplugging and replugging the cable changes the Charging Indicator.
- [ ] The panel is legible at the real panel size, judged on hardware rather than on a scaled preview.

**Deferred:** seven criteria are unticked, and all seven are statements about what the panel shows.
Two were always open — what a cable does to the Charging Indicator, and whether 8 px Montserrat is
legible on a 128x32 OLED at arm's length. Three more were recorded here when the ticket was
integrated. The last two (*the battery as an icon and a number*, *the indicator beside the number and
not inside the icon*) were unticked by the review pass under the spec's own test — a passing build
says the firmware compiles, and says nothing about whether the display shows the right thing:

- *Battery level is shown as both a Segmented Fill icon and a percentage.* The mechanism is all
  present: `widgets/battery_level.c` creates the icon — outline, nub, and
  `TEMPER_BATTERY_SEGMENT_COUNT` (4) segment objects — plus a label, positions all of them from
  `display/layout.h`, and each repaint lights `(percent * segments + 50) / 100` of the segments and
  writes the number. What no build can check is that the resulting picture reads as a battery with a
  fill and a number.
- *The Charging Indicator appears beside the percentage, not inside the battery icon.* Arithmetic, not
  observation: the outline is 19x11 at (2,1), so its right edge is x 20; the percentage label starts
  at x 25 (`TEMPER_PERCENT_X`); and the bolt (5x8) is a sibling placed at
  `TEMPER_PERCENT_X + lv_text_get_width("87%") + 1` = 43 — the library's own advance sum, so it stays
  beside the number at "100%" too (x 46) instead of under the '%'. A build shows the objects and their
  positions; that the drawn strip reads that way is the panel's business.
- *The Segmented Fill keeps the battery outline legible at high charge.* Judged on arithmetic only:
  at 100 % the four blocks occupy x 3..5, 7..9, 11..13, 15..17 on rows 3..9, so the outline's right
  stroke at x 20 leaves x 18..19 clear, the top and bottom strokes at y 1 and y 11 have rows 2 and 10
  clear, and the gaps at x 6, 10, 14 separate the blocks. That the frame still *reads* as a battery at
  a glance is what a panel decides.
- *The connection indicator changes when the connection changes, without a reboot.* The five
  subscription structs are decoded from the merged ELF (table below) — the event type object and the
  listener's callback are both in the image for `zmk_endpoint_changed`,
  `zmk_ble_active_profile_changed`, `zmk_battery_state_changed`, `zmk_usb_conn_state_changed` and
  `zmk_layer_state_changed`. The repaint that follows runs on the display work queue and is only
  visible on hardware.
- *The active layer name is displayed prominently and updates when the layer changes.* Prominence is
  checkable from the source and is machine evidence: Montserrat 16, the largest face this image
  carries (the Bluetooth profile digit is 12, the percentage 8), in a label anchored
  `LV_ALIGN_BOTTOM_MID` with `LV_LABEL_LONG_MODE_CLIP` (`widgets/layer_name.c`). The update half is
  the same mechanism ticket 05 records — `widget_layer_name_cb` with its work item and mutex and the
  generated `zmk_event_sub_widget_layer_namezmk_layer_state_changed` subscription, with
  `zmk_keymap_layer_name` (`0x2c654`) and `zmk_keymap_highest_layer_active` (`0x2c61c`) linked to
  feed it. Whether the change is visible on the panel is the owner's on-device confirmation.

Also deferred and unclaimed: that the numbers are *truthful* (the firmware reports what
`zmk_battery_state_of_charge()` says, which is unverified against a real cell), and the visual
appearance of the whole strip at high charge.

**Tracker:** https://github.com/AdrianBonpin/temper-case-and-config/issues/8
**Tracker state:** done
**Status:** done

## What was integrated

`ticket-06` at `93fdd17`, one commit, whose parent is `28a4d31` — so the merge back to
`feat/display-and-firmware-base` was a no-op and this ticket was integrated with a single
`--no-ff` merge commit, not a rebase.

Files, exactly as expected and nothing else: modified `boards/shields/temper/CMakeLists.txt`,
`display/layout.h`, `display/status_central.c`, `display/widgets/layer_name.c`, `temper_left.conf`;
added `display/icons.{c,h}`, `display/widgets/battery_level.{c,h}`,
`display/widgets/connection.{c,h}`. Untouched, as required: `status_peripheral.c`,
`temper_right.conf`, `Kconfig.defconfig`, `zephyr/module.yml`, `config/temper.keymap`,
`temper.dtsi`, `build.yaml`, `.github/`, `README.md`.

## Evidence: the build, before and after

The merger rebuilt all three matrix entries itself on both trees, keeping the build directories, so
every number here is from an artifact it produced rather than from a report. Gate command as recorded
in `run-state.md`.

| Entry | Shield | Pre-merge `28a4d31` FLASH / RAM / `.uf2` | Merged FLASH / RAM / `.uf2` |
| --- | --- | --- | --- |
| 0 | `temper_left` | 398 672 / 92 522 / 797 696 | **422 684 / 92 666 / 845 824** |
| 1 | `temper_right` | 293 868 / 46 192 / 587 776 | 293 868 / 46 192 / 587 776 |
| 2 | `settings_reset` | 57 284 / 16 160 / 114 688 | 57 284 / 16 160 / 114 688 |

Cost of the ticket: **+24 012 B flash, +144 B RAM** on the Central half. Zero `KCONFIG-INERT` lines on
all three entries. Entries 1 and 2 are byte-identical to pre-merge, which is the no-regression
criterion: this ticket touches neither the Peripheral screen nor the reset image.

The committed `assets/temper_keymap.svg` was not regenerated and still matches: the keymap and the
devicetree are untouched by the branch.

## The three display defects the branch claims to fix

Ticket 05's screen was merged unrendered. The implementer says it found three defects in that merged
code, unstuck from a self-built host-side LVGL simulator. **That simulator is not in the repository and
cannot be re-run, so none of its output is evidence here.** What follows is re-derived from the pinned
LVGL 9.3.0 sources in the `temper-ws` volume, from the font tables those sources ship, and from the
built `.config` and ELF. Two of the three stand on that basis. The third does not, and is corrected
below rather than repeated.

### (a) "Default screen background is white with `bg_opa` already COVER" — MISDIAGNOSED

This does not reproduce. `LV_STYLE_BG_OPA` is **not** in `lv_style_prop_get_default()`'s COVER list
(`src/misc/lv_style.c`: the branch covers `LV_STYLE_OPA`, `OPA_LAYERED`, `BORDER_OPA`, `TEXT_OPA`,
`IMAGE_OPA`, `BG_GRAD_OPA`, `BG_MAIN_OPA`, `BG_IMAGE_OPA`, `OUTLINE_OPA`, `SHADOW_OPA`, `LINE_OPA`,
`ARC_OPA` — and not `BG_OPA`). It therefore falls to the `default:` arm, `.ptr = NULL`, i.e. numeric 0
= `LV_OPA_TRANSP`. So an object's default background opacity is transparent, not opaque.

`LV_STYLE_BG_COLOR` *does* default to white (`lv_style_prop_get_default()` returns
`LV_COLOR_MAKE(0xff,0xff,0xff)`), but it is inert while the opacity is 0: `lv_obj_init_draw_rect_dsc()`
(`src/core/lv_obj_draw.c`) only reads the colour `if(draw_dsc->bg_opa > LV_OPA_MIN)`, and the opacity it
tests is the style value it has just read — 0. `lv_obj_draw()`'s `LV_EVENT_DRAW_POST` arm sets
`bg_opa = LV_OPA_TRANSP` *before* calling the same initialiser when it wants no background, which is
only meaningful if the initialiser would otherwise leave it non-transparent; and LVGL's own mono theme
sets `lv_style_set_bg_opa(&theme->styles.scr, LV_OPA_COVER)` explicitly (`src/themes/mono/`
`lv_theme_mono.c`), which would be redundant if the default were already opaque.

A screen that says nothing about its background therefore paints **nothing**, and nothing else fills
the panel either — `src/core/lv_refr.c` has no display-level background fill. The visible result is
whatever the render buffer already held, which on a fresh BSS buffer is zeros, i.e. an unlit (dark)
panel. There was no white panel with the text punched out of it.

The claim is also internally inconsistent with (b): a black layer name on a white screen would have
been clearly visible, yet (b) says it was invisible. Both cannot hold. The branch itself says so
elsewhere — `battery_level.c`'s `create_filled_rect()` comment states that in this themeless build "an
object left alone is transparent with no border", which is the correct reading and the opposite of the
`status_central.c` comment.

**What was kept, and why.** The two lines that set an opaque black background are retained, because
they are right for a reason the misdiagnosis obscures: on a panel that is only ever partially redrawn,
a transparent screen leaves stale pixels in every area it does not paint, and stating the background
makes each frame start from a known colour. They cost two style properties and no flash. What was
**not** kept is the comment's assertion, which claimed a mechanism that the library does not have and
attributed the finding to a render nobody can reproduce. The comment now states the actual mechanism.
This is a correction made during integration, not the implementer's text.

### (b) "With no theme a label's text colour is black" — REAL, and it was ticket 05's bug

Verified three ways:

1. `lv_style_prop_get_default()` returns **black** for `LV_STYLE_TEXT_COLOR` (`src/misc/lv_style.c`),
   and `lv_obj_get_style_prop()` falls through to that function when no style sets the property
   (`src/core/lv_obj_style.c`, final `return lv_style_prop_get_default(prop);`).
2. There is no theme. `LV_USE_THEME_MONO` is implied only by the *built-in* status screen
   (`app/src/display/Kconfig`: `imply LV_USE_THEME_MONO if LV_Z_BITS_PER_PIXEL=1` sits under
   `ZMK_DISPLAY_STATUS_SCREEN_BUILT_IN`), and this shield selects the custom one —
   `CONFIG_ZMK_DISPLAY_STATUS_SCREEN_CUSTOM=y`, `# CONFIG_ZMK_DISPLAY_STATUS_SCREEN_BUILT_IN is not
   set` in the merged entry 0 `.config`. Hence `# CONFIG_LV_USE_THEME_MONO is not set`, and
   `initialize_theme()` in `app/src/display/main.c` is compiled to nothing, so
   `lv_theme_mono_init()` never runs.
3. On a one-bit panel an unlit pixel is what black means, so black-on-dark is invisible.

Every label in the merged display code now sets an explicit white colour, and there are exactly four:
`layer_name.c:88`, `mono_objects.c:54` (the percentage, through the shared label helper the review
pass moved it into), `connection.c:148` (the profile digit) and
`connection.c:156` (the word USB). Ticket 05's layer name is one of them — it was drawn in the
default colour and would not have appeared. **Real defect, correctly fixed.**

### (c) "`LV_DRAW_SW_I1_LUM_THRESHOLD=127` makes anti-aliased text invisible" — REAL for this half's 8 px text

The arithmetic is in `src/draw/sw/blend/lv_draw_sw_blend_to_i1.c`:
`uint8_t src_color = lv_color_luminance(dsc->color) / (I1_LUM_THRESHOLD + 1);` (line 212) and, in the
masked full-opacity branch, `new_bit = (mask_val * src_color + (255 - mask_val) * current_bit) / 255`
(line 270). The divisor is not scaled to 255, so at threshold 127 `src_color = 255/128 = **1**`, and on
an unlit destination `new_bit = mask_val / 255`, which is 0 for every `mask_val < 255`. Only a mask of
exactly 255 lights a pixel. Confirmed.

Whether that matters depends on the glyph masks. Montserrat ships 4 bits per pixel
(`.bpp = 4`, `.bitmap_format = 0` in each `lv_font_montserrat_*.c`), and
`lv_font_get_bitmap_fmt_txt()` expands nibbles to the 8-bit mask through
`opa4_table[] = {0,17,34,...,238,255}`, so nibble 15 is the only route to 255. Measured from the font
tables in the volume, over exactly the characters this half draws:

| Face | Character set drawn | Highest nibble reached | 8-bit mask peak | Lights at 127? |
| --- | --- | --- | --- | --- |
| Montserrat 8 | `0123456789%` and `USB` | 14 (`'1'`,`'2'`,`'3'`); `'9'` only 11, `'%'` only 8 | 238 | **no, all 14 characters** |
| Montserrat 12 | `123` (profile digit) | 15 | 255 | yes, fully-covered pixels only |
| Montserrat 16 | `A`–`Z` (layer name) | 15 | 255 | yes, fully-covered pixels only |

So at the default threshold the percentage and the word USB light **zero pixels** — re-rendered
through the same integer rule the library uses, `"87%"`, `"100%"` and `"USB"` come out 0/85, 0/100 and
0/85 lit. The 12 and 16 px faces survive, but as their fully-covered pixels only, i.e. thinner than
designed. **Real defect** for the 8 px text, and a quality defect for the rest.

Threshold **100** gives `src_color = 255/101 = 2`, so a pixel lights when `mask ≥ 128`, i.e. coverage
≥ 8/15 ≈ 53 % — the conventional half-coverage rule. Through the same rule the strings render 25/85
(`"87%"`), 33/100 (`"100%"`) and 36/85 (`"USB"`), as recognisable glyphs. Any value in 85..126 yields
the identical `src_color` of 2 and therefore identical output; 100 is a reasonable middle of that
plateau, not a uniquely correct number. `CONFIG_LV_DRAW_SW_I1_LUM_THRESHOLD=100` is present in the
**merged entry 0 `.config` and only there** — the Peripheral half's config still reads 127 (handoff
below).

Two inaccuracies in the branch's own justification were corrected in `temper_left.conf`: "at 8 px its
stems reach 187 and nothing reaches 255" understates the measured peaks (238 for `'1'/'2'/'3'`), and
"its I1 icons do not consult the threshold at all" is not true of the file as a whole — three of
`i1_image_blend()`'s four branches compare against `I1_LUM_THRESHOLD`. The conclusion is right for the
path that is actually taken (an untransformed image at full opacity reaches the branch at line 374,
which copies source bits through `get_bit`/`set_bit` with no threshold), and the comment now says that
precisely instead of overstating it.

## The cost, and the headroom

**The `.config` diff is three symbols, not four.** Pre-merge versus merged, entry 0, the entire diff is
`LV_DRAW_SW_I1_LUM_THRESHOLD 127 → 100`, `LV_FONT_MONTSERRAT_8 n → y`, `LV_USE_IMAGE n → y`. Nothing
else moved. `CONFIG_LV_FONT_MONTSERRAT_12=y` was *already* set before this ticket (ZMK's small-font
default), and `LV_FONT_MONTSERRAT_16=y` likewise; both were being compiled out as unreferenced.

**Font tables, measured from the ELF rather than assumed.** Newly *linked* font data, by nm sizes:
Montserrat 8 — bitmap 2 901 + glyph descriptors 1 264 + kerning class values 2 989 + two class
mappings 316 + unicode list 124 + cmaps 40 + kern struct 16 + font struct 36 = **7 686 B**.
Montserrat 12 — the same shape with a 6 671 B bitmap = **11 456 B**. Together **19 142 B**, four fifths
of the 24 012 B. The rest is `LV_USE_IMAGE`'s draw and decode code, the two Widgets, and the icon
assets (two 24 B descriptors and 46 B of pixels). Worth naming for the review gate: the single largest
line item is the *second* font, ~11.5 KB for one Bluetooth profile digit, justified only by the mockup
using its 12 px face there. Headroom is comfortable (52 % of flash in use), so it is not a problem
now, but it is the obvious thing to question.

**`LV_USE_IMAGE` plus two fonts, judged: not a design smell.** The alternative to an I1 image
descriptor for the bolt and the rune is a canvas, and a canvas costs a heap frame buffer — the number
that would have broken this. A one-bit descriptor points at constant data in flash, is copied bit for
bit onto this panel, and costs the pool one `lv_image_t` each. The fonts are the only way to draw text;
the choice of *which* two is the judgement above.

**The pool was not enlarged.** `lvgl_heap_mem` is `0x2000` = **8 192 B** in the merged ELF, and
`CONFIG_LV_Z_MEM_POOL_SIZE=8192` in both `.config`s. It is not enlarged anywhere in this branch.

**Does the object graph fit?** Thirteen objects: the screen, six rectangles (battery outline, nub, four
Segmented Fill blocks), one percentage label, the bolt image, the rune image, the profile label, the
USB label, and the layer-name label. **This is an estimate, not a measurement** — a pool reading needs
`lv_mem_monitor()` on the device. Method: `sizeof` taken from the merged ELF's own DWARF
(`arm-zephyr-eabi-gdb`: `lv_obj_t` 44, `lv_obj_spec_attr_t` 52, `lv_label_t` 96, `lv_image_t` 92,
`lv_style_t` 12), one local style per object that sets anything, 8 B per style property, and Zephyr's
`sys_heap` charging 4 B per chunk on 8-byte granularity. Summing that gives **≈ 2.0 KB raw, ≈ 2.1 KB
with chunk overhead**, i.e. **25 % of the 8 KiB, leaving ≈ 6.1 KB**. That is inside ticket 05's
1.4–2.2 KB projection for the full HUD and leaves room for ticket 07's artwork *provided* artwork stays
a descriptor pointing at flash (a rotated 128x128 L8 canvas is still 16 388 B and still does not fit).

**No canvas, no `lv_animimg`.** Both symbols are absent from the merged ELF
(`# CONFIG_LV_USE_CANVAS is not set`, `# CONFIG_LV_USE_ANIMIMG is not set`); the only image symbols
present are `lv_image_create` and `lv_image_set_src`.

## Per-criterion evidence

**Battery as a Segmented Fill and a percentage.** `layout.h`'s geometry is `hud3.py`'s `batt()`
transcribed: the mockup's inclusive `rectangle([2,1,20,11])` is a 19x11 outline whose 1 px stroke
covers 2..20 × 1..11; `nub_h = max(2, h-4) = 6` gives `[21,3,22,9]`, a 2x7 nub at 21..22 × 3..9;
`inner_w = 17`, `seg_w = (17-3)//4 = 3`, and segment *i* at `sx = 2+1+4i` covers `sx..sx+2` × 3..9, so
blocks at x 3, 7, 11, 15. Every one of those numbers is the `#define` in `layout.h`. The level comes
from `zmk_battery_state_of_charge()` (`battery_level_get_state()`), which is linked and is the same
getter chain ZMK's own battery widget uses. The percentage is `snprintf("%u%%", percent)`.

*Before the first reading* the panel shows `0%` with an empty icon. The getter has no unknown
sentinel — it reads 0 until the first successful sample and 0 again at genuinely empty, and the two are
indistinguishable — so the Widget prints the measurement as it stands rather than inventing a sentinel
that would also be printed for a real 0 %. The window is the boot window: `app/src/battery.c` starts
the reporting timer with `K_NO_WAIT`, so the first sample is queued immediately and the first change
repaints. This is a defensible choice and is stated in the code.

**The Segmented Fill keeps the outline legible at high charge — judged on arithmetic.** At 100 % all
four blocks are lit and they occupy x 3..5, 7..9, 11..13, 15..17, rows 3..9. The outline's right stroke
is at x 20, so 18 and 19 stay unlit; the top and bottom strokes at y 1 and y 11 have row 2 and row 10
clear; the gaps at x 6, 10, 14 keep the four blocks separate; and the left stroke at x 2 is adjacent to
but distinct from the first block at x 3. All four sides of the frame therefore remain separate runs of
pixels at full charge. A single solid bar spanning the interior (3..19 × 2..10) would instead merge
with all four strokes into one mass. The lit count is `(percent*4 + 50)/100`, which is round-half-up;
`hud3.py` uses `int(round(segs*pct/100.0))`, and the two agree for every integer percentage because
`p/25` is never exactly one half. The blocks are hidden and shown, never resized, so the 1 px gaps
cannot move.

**The Charging Indicator is beside the percentage, not inside the battery.** Its x is computed, not
fixed: `TEMPER_PERCENT_X + lv_text_get_width(text, strlen(text), &lv_font_montserrat_8, 0) + 1`. With
Montserrat 8's advances and the library's per-glyph rounding the width is 17 px for `"87%"` → x = 43
(the mockup's constant) and 20 px for `"100%"` → x = 46. The deviation from `hud3.py` is correct: at a
fixed x of 43 a 5 px bolt would sit on 43..47 while `"100%"` advances to 45.3 from x 25, so the bolt
would be drawn through the `%`. A `BUILD_ASSERT` pins the worst case (25 + 21 + 1 + 5 < 100) so the
strip cannot grow into the connection indicator unnoticed.

**The indicator means USB power present, and nothing more.** It is driven by
`zmk_usb_is_powered()` — a `static inline` over `zmk_usb_get_conn_state()`, which is linked
(`T zmk_usb_get_conn_state`) — and by the `zmk_usb_conn_state_changed` subscription. There is no
charge-status pin on this hardware, so no charge current or completion is measured or implied. The
glossary bans "charging state"; the only occurrences of that phrase in the merged code are the two
lines of `battery_level.c` that explicitly *deny* it ("there is no charge state to report"), and the
identifiers use the glossary's own term, `temper_widget_battery_level.charging_indicator`. The bolt is
a child of the screen, not of the battery icon, so it cannot obscure the level it sits beside.

**Bluetooth with its profile number.** `zmk_endpoint_get_selected()` (linked) supplies the transport
and `zmk_ble_active_profile_index()` (linked) the profile. The 0-based/1-based question was decided and
stated in `connection.c`: the getter returns ZMK's internal 0-based `active_profile`, and the Widget
displays `+ 1`. That is checked against ZMK rather than asserted — `zmk_ble_active_profile_index()`
returns `active_profile` (`app/src/ble.c:253`) and ZMK's own `output_status` widget prints
`state.selected_endpoint.ble.profile_index + 1` (`app/src/display/widgets/output_status.c:66`). It is
also the number the keymap's `BT_SEL` bindings take. `BT_MAX_PAIRED=4`, minus the split peripheral, is
three profiles, so one digit; the buffer is sized 4 for the general case.

**The word for USB.** `connection.c` right-aligns a label reading `"USB"` to three pixels from the
panel edge (`LV_ALIGN_TOP_RIGHT, -3, 1`) and shows it only for `ZMK_TRANSPORT_USB`; the rune is hidden
in that case. The rune is an image and USB is text because the trident does not survive at this size
and an illegible mark is worse than a legible word — the asymmetry the spec calls deliberate, and it is
stated in both `icons.h` and `connection.c`.

**The connection indicator changes without a reboot.** From the merged ELF, not from a table:

| Subscription (8 B, `.data`) | Address | Decoded words |
| --- | --- | --- |
| `..._widget_connectionzmk_endpoint_changed` | `0x8b504` | `{0x0007bbb0, 0x0007e8a4}` |
| `..._widget_connectionzmk_ble_active_profile_changed` | `0x8b4fc` | `{0x0007d488, 0x0007e8a4}` |
| `..._widget_battery_levelzmk_battery_state_changed` | `0x8b4f4` | `{0x0007d680, 0x0007e8a0}` |
| `..._widget_battery_levelzmk_usb_conn_state_changed` | `0x8b4ec` | `{0x0007b5f8, 0x0007e8a0}` |
| `..._widget_layer_namezmk_layer_state_changed` | `0x8b50c` | `{0x0007d47c, 0x0007e8a8}` |

Raw bytes (`objdump -s -j rodata`, from `0x8b4ec`):
`f8b50700 a0e80700 80d60700 a0e80700 88d40700 a4e80700 b0bb0700 a4e80700 7cd40700 a8e80700`.
The first word of each pair is the `zmk_event_zmk_*` type object
(`zmk_event_zmk_usb_conn_state_changed` `0x7b5f8`, `zmk_event_zmk_battery_state_changed` `0x7d680`,
`zmk_event_zmk_ble_active_profile_changed` `0x7d488`, `zmk_event_zmk_endpoint_changed` `0x7bbb0`,
`zmk_event_zmk_layer_state_changed` `0x7d47c`); the second is the listener. The listener table at
`0x7e8a0` reads `6d2c0300 a52e0300 55300300` = `0x32c6d`, `0x32ea5`, `0x33055`, i.e.
`widget_battery_level_cb` (`T 0x32c6c`), `widget_connection_cb` (`T 0x32ea4`) and
`widget_layer_name_cb` (`T 0x33054`) with the Thumb bit. Everything a connection change or a cable
plug has to reach is therefore in the image. What is *not* verified is the repaint itself, which runs
on the display work queue and needs a panel.

**The layer name is still prominent and still updating.** Its subscription and callback are in the
table above (`0x8b50c` → `0x33055`), unchanged from ticket 05, and `zmk_keymap_layer_name` is still
linked. It was not regressed by the colour fix: the only change to `layer_name.c` is the added
`lv_obj_set_style_text_color(..., lv_color_white(), ...)`, and its font, width, alignment and
subscription are untouched. The `BUILD_ASSERT` that keeps the strip from crowding it out still holds
(14 + 18 ≤ 32).

**Unplug/replug, and legibility on hardware** — unticked and deferred. The subscription half of the
first is proven above; the physical act is not. The second is what the deferred seam is for.

## Corrections made during integration

Comment-only, no behaviour change, disclosed rather than silent:

1. `status_central.c` — the background comment asserted that a screen's `bg_opa` defaults to COVER and
   that the panel was being filled white, and cited a host render as proof. Both are withdrawn and
   replaced with the mechanism the library actually has (transparent by default, white colour inert,
   stale pixels the real hazard). The code it justifies is unchanged.
2. `temper_left.conf` — the glyph measurements were tightened to the values re-derived from the font
   tables, and the claim that I1 icons never consult the luminance threshold was narrowed to the
   branch they actually take.

Nothing else in the branch was altered. The build gate above was re-run on the corrected tree and is
identical, as comments must be.

## Handoff to 07 (the Peripheral half)

1. **`CONFIG_LV_DRAW_SW_I1_LUM_THRESHOLD=100` was set on the Central half only.** Ticket 07 draws a
   battery and a percentage on the *Peripheral* half, whose config still reads
   `CONFIG_LV_DRAW_SW_I1_LUM_THRESHOLD=127` — verified in that entry's built `.config`. At 8 px
   Montserrat no glyph pixel reaches mask 255, so at 127 the numbers and any label will lay out and
   paint **zero pixels**. Set the same symbol in `temper_right.conf` or the peripheral's text will be
   invisible for exactly the reason documented here.
2. **The peripheral half is themeless too, and less well equipped.** Its `.config` also has
   `# CONFIG_LV_USE_THEME_MONO is not set` (same custom-screen cause), plus
   `# CONFIG_LV_USE_LABEL is not set`, `# CONFIG_LV_USE_IMAGE is not set` and
   `# CONFIG_LV_FONT_MONTSERRAT_8 is not set`. So ticket 07 must enable the pieces it draws with, and
   must set an explicit white text colour on every label, or it will repeat (b).
3. **All three defect classes apply to any new screen widget** on either half: a transparent default
   background is not a clean slate on a partially-redrawn panel, an unset text colour is black and
   black is unlit here, and the I1 luminance threshold makes sub-255 coverage vanish. Ticket 07 must
   not repeat any of them.
4. **The offline-render evidence in this ticket is not reproducible from the repository.** The
   implementer's LVGL host simulator is not committed anywhere. Nothing above rests on it; if a later
   ticket wants rendered proof, that harness has to be built and committed first, or the work has to be
   judged from source and the artifacts as this ticket was.
