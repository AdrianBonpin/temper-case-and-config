# 05: The panel shows something of ours

**What to build:** The Central half's panel lights up with text drawn by this repository instead of a
third-party module: the name of the active layer, updating as layers change.

This is the smallest complete path through the whole display stack — the panel declared, the shield's
build file picked up, a Status Screen supplied, and a Widget subscribed to firmware events. Everything
after it composes more widgets into the same structure.

**Type:** feature

**Blocked by:** 01

**Seams:**
- **On-device display inspection** — catches a panel that fails to initialise, a Status Screen that is
  never supplied, a Widget that never receives events, and the wrong screen on the wrong half. Misses
  anything not visible and says nothing about battery accuracy.
- **CI build matrix** — catches whether the shield's own build file is actually picked up and the
  display code compiles. Misses whether anything appears on the panel.

- [ ] The Central half's panel shows text drawn by this repository, with no third-party display module
      present.
- [ ] The text shows the active layer name and changes when the layer changes.
- [ ] The display does not blank while the keyboard is idle.
- [x] The shield's own build file is demonstrably compiled in — removing the screen makes the build
      report no status screen at runtime.
- [x] Both halves build, and the Peripheral half builds without the Central half's screen.
- [x] The build's memory report shows headroom remaining for further display work.

**Deferred:** the criteria that remain ticked are ticked on artifact evidence — a built image each,
read out of the archive members, the symbol table, the subscription data and the generated
`.config`. Three are statements about what the panel *does* and are therefore unticked:

- *The Central half's panel shows text drawn by this repository, with no third-party display module
  present.* The second half is proven mechanically (`git grep -niE 'nice_oled|oled_adapter|NICE_OLED'`
  finds only prose); the first half rests on a strong `zmk_display_status_screen` linked from the
  shield archive and a layer-name Widget whose subscription and callback are in the ELF — the
  mechanism, not the lit pixels.
- *The display does not blank while the keyboard is idle.* `# CONFIG_ZMK_DISPLAY_BLANK_ON_IDLE is not
  set` in both halves' built `.config`, so the blanking timer is not compiled in; that the panel in
  fact stays lit through an idle is an on-device observation.
- *The text shows the active layer name and changes when the layer changes.* The mechanism is in the
  Central ELF, read out of the rebuilt image rather than out of the source: `widget_layer_name_cb`
  with its `widget_layer_name_work_cb`, `widget_layer_name_work` and `widget_layer_name_mutex`
  siblings, the generated subscription object
  `zmk_event_sub_widget_layer_namezmk_layer_state_changed`, and the two getters it paints from —
  `zmk_keymap_layer_name` (`0x2c654`, `T`) and `zmk_keymap_highest_layer_active` (`0x2c61c`, `T`).
  So the label is subscribed to the layer event and draws the name the firmware holds. That the
  pixels on the panel actually change when a layer key is pressed is the typing observation, and it
  is the owner's (spec S4/S5).

What only a panel can settle is left open and unclaimed: that the screen initialises, that the layer
name is legible, centred and changes *visibly* when the layer changes, that the panel stays lit
through a short idle, and what the Peripheral half's empty root looks like (S4). The implementer did
not claim those and neither does this integration.

## What the merged tree contains, per entry

Merged at `feat/display-and-firmware-base`; the merger rebuilt all three matrix entries itself and kept
each one's build directory, then read the shield archive and the ELF rather than trusting a report.

| Entry | Shield | Shield archive members | `zmk_display_status_screen` | FLASH | RAM |
| --- | --- | --- | --- | --- | --- |
| 0 | `temper_left` | `status_central.c.obj`, `layer_name.c.obj` | one strong `T` | 398 672 B | 92 522 B |
| 1 | `temper_right` | `status_peripheral.c.obj` | one strong `T` | 293 868 B | 46 192 B |
| 2 | `settings_reset` | no archive at all | none | 57 284 B | 16 160 B |

Against the same three commands on the pre-merge tree (`15b3bc2`: 378 572 / 92 498, 294 008 / 46 224,
57 284 / 16 160), this ticket costs the Central half **+20 100 B flash and +24 B RAM**, and *removes*
140 B flash and 32 B RAM from the Peripheral half — turning idle blanking off drops `display_event_handler`
and the two blanking `k_work` objects, which is worth slightly more than the peripheral screen adds. The
implementer's absolute figures differ because they measured on their own base, two merges behind; their
deltas (+24 / −32) match these exactly.

**No third-party display module.** `git grep -niE 'nice_oled|oled_adapter|NICE_OLED'` returns three
markdown files and nothing else: `README.md` and `AGENTS.md` (both ticket 09's to rewrite) and
`case/BOM.md`, which names the physical adapter board the OLED is soldered through — a hardware fact,
not a dependency. `config/west.yml` has one project (`zmk`, pinned). The only code that draws is
`status_central.c`, `status_peripheral.c` and `widgets/layer_name.c`.

**The layer name is the keymap's, and the subscription is in the image.** The seven `display-name`
strings from `config/temper.keymap` — `KEY CTL NAV NUM FUN FPS FRG` — are in the Central image's
`.rodata`, next to the widget's `L%u` fallback for a layer with no name. The link-time wiring was read
out of the ELF rather than the source: `zmk_event_sub_widget_layer_namezmk_layer_state_changed`
(8 bytes at `0x85788`) holds exactly `{0x0007c29c, 0x0007d690}` = `{&zmk_event_zmk_layer_state_changed,
&zmk_listener_widget_layer_name}`, and that listener's callback word is `0x32bc9` = `widget_layer_name_cb`
with the Thumb bit. The state comes from `zmk_keymap_layer_name(zmk_keymap_layer_index_to_id(
zmk_keymap_highest_layer_active()))` — the documented getter chain, not an event payload — and all three
getters are linked in. `zmk_layer_state_changed` is raised by toggling, momentary, conditional and
Studio-added layers alike, so one subscription covers every way a layer changes.

**Idle blanking is off in both built images.** The criterion most at risk from the conflict resolution:
`# CONFIG_ZMK_DISPLAY_BLANK_ON_IDLE is not set` in **both** entry 0's and entry 1's generated `.config`.
The same files read `ZMK_IDLE_TIMEOUT=30000`, `ZMK_SLEEP=y`, `ZMK_IDLE_SLEEP_TIMEOUT=600000`.

**Memory headroom, measured and judged.** The pool is the static `lvgl_heap_mem` array: **8192 B**
(`0x2000` in the ELF) on the Central half, 4096 B on the Peripheral. The rendering buffer is not in it
(`buf0` is 335 B of static RAM). Measured in this exact configuration, `sizeof(lv_obj_t)` is 44 B,
`lv_obj_spec_attr_t` 52 B, `lv_label_t` 96 B, `lv_style_t` 12 B, and the Zephyr `sys_heap` charges 4 B
per chunk at 8-byte granularity. So ticket 05's screen — one object, one label, two style properties and
a text buffer — commits roughly 0.35 KB of the 8 KiB. Ticket 06's HUD as specified is about eleven
objects (battery outline, its segments, percentage, bolt, connection indicator, profile number) which
costs roughly **1.4–2.2 KB**, leaving **~5.5–6.5 KiB**. That is credible for the full HUD plus artwork
*provided* artwork stays what the spec says it is: descriptors pointing at constant data in flash, which
cost the pool one `lv_image_t` each and no pixels. The number that would break it is named so ticket 07
cannot walk into it: a rotated 128x128 L8 canvas is 16 388 B and cannot fit in 8 KiB. This judgement is
computed from measured type sizes, not from a runtime `lv_mem_monitor()` reading, which needs the device.

## The negative case, reproduced

The criterion says "removing the screen makes the build report no status screen at runtime". Reproduced
in a scratch copy under `/tmp`: with both `zephyr_library_sources()` lines for the Central half deleted,
**the build still succeeds** (exit 0, a 757 248-byte `zmk.uf2`, 378 432 B flash) — a missing Status Screen
is not a build failure, so the build cannot be the observable.

What actually changes is the symbol: `T zmk_display_status_screen`, four instructions in at
`0x32af4` calling `lv_obj_create`, becomes `W zmk_display_status_screen` whose body is the app's weak
default — `movs r0, #0; bx lr` — and the shield archive disappears from the build entirely. The literal
message is **not** the observable, because `# CONFIG_LOG is not set` in this image (so `strings` finds no
"No status screen provided"; it is not compiled in at all). The honest observable is therefore the
strong-versus-weak symbol swap, and the runtime consequence is in `app/src/display/main.c:132-140`: with
`screen == NULL` the code logs (compiled out), `return`s **before** `lv_scr_load()` and
`unblank_display_cb()`, so the panel is never unblanked and stays dark. That consequence is visible only
on hardware and is deferred; the *build file is compiled in* — the claim the criterion exists to prove —
is demonstrated twice over, by the symbol swap and by the probe below.

Both halves' `.config` also show the guard's two configurations actually taken: `ZMK_SPLIT_ROLE_CENTRAL=y`
on entry 0 and absent on entry 1, so the same build file selected a different source per half.

## Ruling: the shield directory is already a compiled directory

Endorsed, and verified from the base's own CMake rather than from the claim. `zephyr/CMakeLists.txt:665`
does `add_subdirectory(boards)`; `zephyr/boards/CMakeLists.txt` ends with `add_subdirectory(shields)`;
`zephyr/boards/shields/CMakeLists.txt` iterates `SHIELD_DIRS` and `add_subdirectory()`s each one that
contains a `CMakeLists.txt`; and `SHIELD_DIRS` is built in `zephyr/cmake/modules/shields.cmake:76-93`
only from shields named in `SHIELD`, not from every shield on disk. So the directory is evaluated exactly
when a temper shield is selected, no `build: cmake: .` module hook is involved, and the file position and
guard shape are the same ones `app/boards/shields/nice_view/CMakeLists.txt` already uses in-tree —
including the identical `zephyr_library_include_directories(${CMAKE_SOURCE_DIR}/include)` line, which is
needed because the app's headers are private to the app target.

The non-evaluation for `settings_reset` was proven independently by the merger, with a
`message(FATAL_ERROR)` at line 2 of that file: entry 0 stops at configure with
`CMake Error at /repo/boards/shields/temper/CMakeLists.txt:2`, and entry 2 builds green with the same
file in place and no message. Entry 2 also has no shield archive, no display symbol, and its generated
`.config` is **byte-identical** to the pre-merge tree's (`diff` clean, 57 284 B flash / 16 160 B RAM both
sides).

### What ticket 07 should do

- **Sources:** put the artwork and its generated data under `boards/shields/temper/display/` and add them
  to the same `boards/shields/temper/CMakeLists.txt`. No `zephyr/module.yml` change, for the reason above.
- **Selection:** a shield-local Kconfig `choice` declared in `boards/shields/temper/Kconfig.defconfig`,
  which is exactly the precedent `nice_view` sets with `config NICE_VIEW_WIDGET_STATUS bool`, `select`s
  and a central-only block. Then branch on `CONFIG_TEMPER_ARTWORK_*` in the shield's CMakeLists and
  `message(FATAL_ERROR)` on anything unexpected — a fatal error there fails the build, which is what the
  "unknown name must not ship a blank panel" criterion wants. Drive the per-entry choice through the
  matrix entry's `cmake-args` (the driver already parses that key, and `build.yaml` has no such entry yet).
- **Two Kconfig switches are still off on both halves** and belong to 07: `LV_USE_IMAGE` and
  `LV_USE_ANIMIMG` are both `n` today (`# CONFIG_LV_USE_IMAGE is not set`, both entries), because
  `LV_CONF_MINIMAL` is `y`. The Peripheral half has neither `LV_USE_LABEL` nor a font either, so its
  battery and percentage need those declared in `temper_right.conf` before its screen can draw anything.
- **Do not introduce a canvas or a rotation.** 16 388 B for a rotated 128x128 L8 buffer against an 8 KiB
  pool on the Central half (4 KiB on the Peripheral) is not a near miss, it is impossible.

## A second Status Screen per half cannot be got wrong silently

Tested rather than argued. Compiling `status_central.c` and `status_peripheral.c` into the same image
fails the link: `multiple definition of 'zmk_display_status_screen'; ... status_central.c:39: first
defined here`, `ld returned 1 exit status`. There is no last-one-wins, so the direction that would be
dangerous if it were silent — two screens in one half — is a hard build failure.

The *other* direction is the silent one, and it is the residual risk worth recording: **neither** screen
compiled links cleanly against ZMK's weak NULL and ships a permanently dark panel, exactly as the
negative case above shows. Nothing in the build refuses that. The guard covers the configurations that
exist (a display-enabled split build is either central or peripheral; `ZMK_SPLIT_ROLE_CENTRAL` is the only
role symbol), but a future edit that drops a `zephyr_library_sources()` line would be caught only by
looking at the panel — S4. A `BUILD_ASSERT`-style check that exactly one screen is compiled in would
close it, and is worth considering if a third shield is ever added.

**One comment corrected during integration.** Ticket 05's prose said idle blanking would leave the status
screen "gone exactly when the owner looks at it". True when written, half-true after ticket 10 enabled
`ZMK_SLEEP`: the panel *does* go dark, after ten idle minutes, when the half powers down. Both `.conf`
comments now state both thresholds as delivered — `ZMK_IDLE_TIMEOUT` 30 s (where blanking would have
fired) and `ZMK_IDLE_SLEEP_TIMEOUT` 600 s with `ZMK_SLEEP` on — so blanking is off and deep sleep is on:
lit through short idle, dark after ten minutes, woken by a keypress. Every other comment in the merged
files was checked against delivered behaviour and holds, including `layout.h`'s claim that Montserrat 16
is an 18 px line (`lv_font_montserrat_16.c:2448` — `.line_height = 18`), which is what makes
`TEMPER_STATUS_STRIP_HEIGHT + TEMPER_LAYER_NAME_LINE_HEIGHT <= TEMPER_PANEL_HEIGHT` an honest assertion
rather than a coincidence.

**Tracker:** https://github.com/AdrianBonpin/temper-case-and-config/issues/7
**Tracker state:** done
**Status:** done
