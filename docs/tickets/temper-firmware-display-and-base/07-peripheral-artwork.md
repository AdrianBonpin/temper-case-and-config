# 07: The peripheral half shows artwork

**What to build:** The Peripheral half draws a one-bit picture filling the panel, with its own battery,
percentage and Charging Indicator in a reserved corner the Artwork does not occupy. Which Artwork ships
is chosen by an argument in the build matrix, so changing the picture needs no source edit.

The generation step that turns a drawing into firmware image data verifies that the emitted data
decodes back to its source, so a corrupted sprite cannot ship silently. That is the check that would
have caught a wrong row stride back when it was only a suspicion.

**Type:** feature

**Blocked by:** 06

**Seams:**
- **On-device display inspection** — catches sprite corruption, wrong stride or palette, the Artwork
  covering the battery corner, and a blank peripheral panel. Misses whether the numbers are truthful.
- **CI build matrix** — catches whether generated image data compiles and whether the declared Artwork
  name resolves. Misses whether it looks right.

- [ ] The Peripheral half draws a one-bit Artwork filling the panel.
- [ ] It shows its own battery, percentage and Charging Indicator in a reserved corner.
- [x] The Artwork never overlaps the reserved corner.
- [x] Which Artwork ships is chosen by a per-entry argument in the build matrix, with no source edit.
- [x] The generation step verifies the emitted data decodes back to its source sprite.
- [x] A deliberately corrupted sprite fails verification instead of shipping.
- [x] The Central half's panel is unchanged by this work.
- [ ] The picture reads as the intended subject on the real panel.
- [ ] The reserved corner is legible at the real panel size: 8 px digits and a 5x8 bolt inside 46x12.
- [ ] The corner reads as *cleared* rather than as a black rectangle of a shade that disagrees.
- [ ] The panel shows no I2C artefacts with an image plus ten objects being drawn.
- [ ] Ten objects fit the 4 KB peripheral LVGL pool (`CONFIG_LV_Z_MEM_POOL_SIZE`).

**Deferred:** seven criteria are unticked and only a panel can settle them. Two more were unticked by
the review pass under the spec's own test — "a passing build says the firmware compiles; it says
nothing about whether the display shows the right thing" — and they are the two that read as the most
obviously satisfied, which is why they were ticked first:

- *The Peripheral half draws a one-bit Artwork filling the panel.* What a build does prove: every
  descriptor is I1 (`header.cf = 0x07`), the panel's 128x32, stride 16, and the image object is
  positioned at (0,0) and sized `TEMPER_PANEL_WIDTH` x `TEMPER_PANEL_HEIGHT` in
  `status_peripheral.c`, so the picture is the panel's size by construction rather than by the
  descriptor it was handed. Whether it is drawn, and what it looks like, is the panel's answer.
- *It shows its own battery, percentage and Charging Indicator in a reserved corner.* What a build
  does prove: `widgets/reserved_corner.c` creates an opaque box at the reserved rectangle with the
  outline, segments, number and bolt as children in local coordinates, subscribes to
  `zmk_battery_state_changed` and `zmk_usb_conn_state_changed`, and the region is clear in the emitted
  data (checked pixel by pixel at configure time). That the corner is legible, and that the number
  agrees with a real cell, is deferred with the rest.

Everything the seven depend on is proven present in the image (below): the descriptors are I1 and land
in flash, all ten objects are created, the corner's box is exactly the reserved rectangle and opaque.
What is *not* claimed: that the dog reads as a dog at 128x32 on an OLED at arm's length, that the
numbers are truthful (the firmware reports what `zmk_battery_state_of_charge()` says, unverified
against a real cell), and that 4096 B of LVGL pool actually holds ten objects and their styles —
object size is private to the library, so no build can answer that one. If it is short, the fix is one
Kconfig line.

**Tracker:** https://github.com/AdrianBonpin/temper-case-and-config/issues/9
**Tracker state:** done
**Status:** done

## What was integrated

`ticket-07` at `ac9b2ba`, one commit, whose parent **is** `959d856` — so the merge back to
`feat/display-and-firmware-base` was a no-op and this ticket was integrated with a single `--no-ff`
merge commit, not a rebase.

Files, exactly as expected and nothing else — 28 of them: modified `boards/shields/temper/CMakeLists.txt`,
`display/layout.h`, `display/status_peripheral.c`, `temper_right.conf`, `build.yaml`; added
`display/artwork.h`, `display/widgets/reserved_corner.{c,h}`, `display/art/{dog,night_sky}.{c,h}`,
`boards/shields/temper/art/` (13 one-bit masters, `artwork.json`, `manifest.json`, `README.md`),
`scripts/artwork.sh`, `scripts/artwork/{generate_artwork.py,check_generated.py,requirements.txt}`.

Untouched, confirmed by diff against `959d856`: `config/temper.keymap`,
`boards/shields/temper/temper.dtsi`, `assets/temper_keymap.svg`, `.github/`, `README.md`,
`Kconfig.defconfig`, `config/west.yml`, `zephyr/module.yml`, `temper_left.conf`, `config/temper.conf`,
and every Central-half widget (`battery_level.c`, `connection.c`, `layer_name.c`, `icons.c`,
`status_central.c`). Because the keymap and the devicetree are untouched and those are the only two
inputs `scripts/keymap-diagram.sh` reads, the committed `assets/temper_keymap.svg` still matches and
was deliberately not regenerated.

## Evidence: the build, before and after

The merger built both trees itself with the gate recorded in `run-state.md`, keeping the numbers from
its own runs rather than from the implementer's report.

```
.ci/build-temper.sh <checkout>
```

| Entry | Shield | Pre-merge `959d856` FLASH / RAM / `.uf2` | Merged FLASH / RAM / `.uf2` |
| --- | --- | --- | --- |
| 0 | `temper_left` | 422684 / 92666 / 845824 | **422684 / 92666 / 845824** |
| 1 | `temper_right` | 293868 / 46192 / 587776 | 314168 / 46272 / 628736 |
| 2 | `settings_reset` | 57284 / 16160 / 114688 | **57284 / 16160 / 114688** |

Gate green: `build-temper: all requested entries built (3)`, a `zmk.uf2` for each, and **no
`KCONFIG-INERT` lines** — every symbol this ticket sets actually exists in the Kconfig tree.

Entries 0 and 2 are byte-identical to the pre-merge build in all three figures. That is the
Central-half no-change proof, and it is stronger than a source diff: the Central firmware did not move
by a single byte, so nothing shared (`layout.h`, `icons.c`, `CMakeLists.txt`) perturbed it.

The Peripheral grows 293868 → 314168 = **+20300 B (19.8 KB)** of flash and **+80 B** of RAM. The
80 bytes are static object pointers (`struct temper_widget_reserved_corner` lives in `.bss`); no frame
buffer, no canvas, no render alloc. That is the whole RAM story, and it is what makes the I1 design
worth having.

## Per-criterion evidence

### "The Peripheral half draws a one-bit Artwork filling the panel" — MET

Not from the source: from the built image. `zephyr/zmk.elf` was exported out of the build container and
its `rodata` section extracted, then the `lv_image_dsc_t` decoded by hand against
`modules/lib/gui/lvgl/src/draw/lv_image_dsc.h`. For `-DTEMPER_ARTWORK=dog`, frame 0 at `0x6b864`:

| Field | Value | Required |
| --- | --- | --- |
| `header.magic` | `0x19` | `LV_IMAGE_HEADER_MAGIC` |
| `header.cf` | `0x07` | `LV_COLOR_FORMAT_I1` |
| `header.flags` | `0` | none |
| `header.w` × `header.h` | 128 × 32 | the panel |
| `header.stride` | 16 B | 128 bits/row |
| `header.reserved_2` | 0 | 0 |
| `data_size` | 520 | 8 palette + 16×32 |
| `data` | `0x0006f9bc` | in `rodata` |
| `reserved` | `0` | 0 |

All 8 dog frames were decoded MSB-first and compared, pixel for pixel, against the committed one-bit
master PNGs read independently with Pillow 12.2.0: **every frame matches exactly**. `night_sky` likewise
(1 frame). The picture is drawn by one `lv_image` at the panel origin and `lv_obj_set_size`d to
128×32, so "fills the panel" is a property of the screen, not of whatever descriptor it was handed.

### "It shows its own battery, percentage and Charging Indicator in a reserved corner" — MET

Geometry checked against `hud3.py`'s `R4()`, which is the target composition:

| Element | `hud3.py R4()` | `layout.h` | Drawn pixels |
| --- | --- | --- | --- |
| corner clear | `rectangle([82,20,127,31], fill=0)` | `X 82 Y 20 46×12` | 82..127 × 20..31 |
| battery outline | `batt(84,21,…,w=14,h=8)` → inclusive `[84,21,98,29]` | `X 84 Y 21 15×9` | 84..98 × 21..29 |
| nub | `[99,23,100,27]` | `X 99 Y 23 2×5` | 99..100 × 23..27 |
| Segmented Fill | `segs=3`, `seg_w=3`, x 85/89/93, rows 23..27 | `COUNT 3 X 85 Y 23 3×5 STEP 4` | 3 blocks + 2 gaps |
| percentage | `text((101,21), "87", F8)` | `X 101 Y 21` | ink rows 24..28 |
| bolt | `bolt(d,116,21)` | `X 116 Y 21 5×8` | 116..120 × 21..28 |

Two deviations, both deliberate and both documented in `layout.h`:

1. **The battery outline is 15×9, not 14×8.** `w=14, h=8` are `R4()`'s *arguments*; PIL's `rectangle`
   is inclusive, so `[84,21,84+14,21+8]` paints 15×9 pixels. The firmware draws a 15×9 object with a
   1 px border, which puts the stroke on the same 15×9 pixels. The drawn result agrees with the mockup;
   only the counting convention differs. This is a correct transcription, not a bug.
2. **The percentage omits the `%`.** `101 + 5 + 5 + 5 + 7 + 1 + 5 = 129 > 128`, so `"87%"` plus the bolt
   does not fit. `R4()` itself uses `"87"` for the same reason. The digits are unambiguous beside a
   battery icon.

The bolt is the Central half's own `temper_icon_charging_indicator` descriptor, shared rather than
re-cut, and it is the same 24-byte pattern: `magic 0x19 cf 0x07 w 5 h 8 stride 1 data_size 16`, data
`000000ffffffffff 103060f010204080`. The Bluetooth rune in the same `icons.c` is unreferenced here and
the linker drops it.

### "The Artwork never overlaps the reserved corner" — MET on the emitted data (ruling below)

### "Which Artwork ships is chosen by a per-entry argument in the build matrix, with no source edit" — MET

`build.yaml`'s peripheral entry carries `cmake-args: -DTEMPER_ARTWORK=dog`. The gate script reads
`build.yaml`, word-splits `cmake-args` and passes it to `west build`, so it exercises this — confirmed
in the build's own configure output: `-- Temper Artwork: dog`.

`CMakeLists.txt` validates the name and turns it into the compile definition the display
sources see, failing the build loudly (the messages below are transcripts of that build — two pieces
existed then and four do now, and the `CMakeLists.txt` line numbers have moved since; the wording has
not changed):

- unknown name → `CMake Error at CMakeLists.txt:68: TEMPER_ARTWORK='bogus' is not a known Artwork: there is no …/display/art/bogus.c. Available: dog, night_sky.` No firmware produced.
- illegal characters (`../evil`) → rejected by an identifier regex *before* it reaches a path, at
  `CMakeLists.txt:62`. Path traversal is closed off, not merely unlikely.
- **no argument at all** → falls back to `set(TEMPER_ARTWORK "dog" CACHE STRING …)`, builds clean and
  produces the *identical* image (314168 / 46272 / 628736) to the explicit build. A build with no
  argument works, as required.

Adding a piece needs no build-code edit, and this is structural rather than promised: the accept test is
`EXISTS(display/art/<name>.c)` and the choices list is a glob of the committed data files, so the valid
names *are* the committed data. `dog` and `night_sky` appear in the build code only as the documented
default and the matrix argument — nowhere is there a list to maintain. Building the other piece changes
the image with no source edit at all: `dog` gives `.uf2` 628736 B, `night_sky` 621056 B.

### "The generation step verifies the emitted data decodes back to its source sprite" — MET

`generate_artwork.py` packs, writes, then **re-reads its own emitted C text**, extracts the byte arrays
and descriptors with regexes, decodes the pixels the way the panel's flush path does
(`(row[x/8] >> (7 - (x%8))) & 1`, MSB-first, stride 16) and compares the SHA-256 of the decoded pixels
with the digest it recorded from the *source PNG*. A mismatch exits non-zero.

The build-time checker (`check_generated.py`) is genuinely standard-library-only — verified by parsing
its own AST: `argparse, hashlib, json, pathlib, re, struct, sys, typing, zlib, __future__`, every one in
`sys.stdlib_module_names` (`struct` and `zlib` arrived with the master-PNG check the review pass added;
see the handoff below). So the firmware build needs no virtualenv, no network, no image library, and
runs inside the container with the interpreter Zephyr already found. The generation dependency is pinned
to an exact version: `Pillow==12.2.0`.

Determinism, checked rather than assumed: re-running the generator from the committed masters in a
scratch tree produced **byte-identical** `dog.c`, `night_sky.c`, the two headers and `manifest.json` to
what is committed. So the committed data is exactly what the generator emits, and the output carries no
timestamps or checkout-dependent paths.

One imprecision, recorded rather than papered over: the module docstring says a mismatch exits "without
a manifest", but the code writes the `.c` files and the manifest *before* calling `verify()`, so a
mismatch leaves them on disk and exits 1. It is not a shipping risk — the manifest's digests are derived
from the source PNG, not from the emitted C, so hand-written bad data still fails the *build* — but the
docstring over-claims and should say "leaves the tree dirty and exits non-zero". (Since the review pass
the build re-derives those digests from the masters as well, which is what makes that sentence true for
the masters and not only for the emitted C.)

### "A deliberately corrupted sprite fails verification instead of shipping" — MET, reproduced

Four cases in a scratch copy at `/tmp/corrupt`, each run by the merger:

| Corruption | Standalone check | Firmware build |
| --- | --- | --- |
| one bit flipped in `dog.c` frame 0 (`0x3c`→`0x3d`) | exit 1: `dog.c: frame 0: pixels hash to ba5753e6…, but dog-0.png hashes to 67267a95…` | exit 1, `CMake Error at CMakeLists.txt:121 … The committed Artwork data failed verification`; **no `zmk.uf2`, no `zmk.elf`** |
| **wrong row pack** — every row moved down one (16 B), length/palette/descriptor untouched | exit 1: `pixels hash to 93bbe5c1…` | exit 1, same fatal; **no firmware** |
| descriptor `.header.stride` 16→17, data untouched | exit 1: `descriptor .header.stride is 17, expected 16` | — |
| **clean tree, restored** | exit 0: `2 Artwork(s) verified against manifest.json` | exit 0, 314168 / 46272 / 628736 — identical to the merge build |

The second row is the specific defect the spec names. It is the important one: the file is the right
length, the palette is intact, every descriptor field is correct, and nothing about it *looks* wrong.
Only decoding and comparing against the source catches it, which is precisely why the check exists.

### "The Central half's panel is unchanged by this work" — MET

Entries 0 and 2 identical to the byte in FLASH, RAM and `.uf2` (table above), from the merger's own
pre-merge and merged gate runs. `temper_left.conf` was not modified (empty diff against `959d856`), and
the `layout.h` change is purely additive — zero lines removed, so no Central geometry was rewritten.

## The corner-overlap ruling

The criterion is that *the Artwork* never overlaps the reserved corner, and this tree settles what
"the Artwork" means: the data a build compiles, not the master it was drawn from.

The masters are pictures of the whole panel, and every one of them puts pixels inside the corner
rectangle — substantially for the chocolate bar's right end, the dog's body and the night sky's
stars, and by two pixels (row 20, x 103..104) in one frame of the rose. That is allowed, and for a
picture authored on a panel-shaped canvas it is unavoidable.
`scripts/artwork/generate_artwork.py` clears the corner out of every frame **before** anything is
measured or packed, so the digests, the bounding box and the packed bits all describe the same
picture and there is no path where the manifest says one thing and the bits say another. It then
asserts the result exactly as a build does — `check_generated.lit_in_corner`, run over every frame —
and fails rather than emitting data that still has a lit pixel inside the rectangle.

Lit pixels inside the 46×12 corner (x 82..127, y 20..31) in the committed masters, from the
generator's own count and an independent per-pixel walk of the same crop, which agree pixel for
pixel:

| Piece | Frames | lit ART pixels inside the corner | `intrudes_reserved_corner` |
| --- | --- | --- | --- |
| `chocolate` | 4 | 138 in every frame | `false` |
| `dog` | 8 | 114 in frames 1–4, 113 in the rest | `false` |
| `night_sky` | 1 | 39 | `false` |
| `rose` | 8 | 2 in frame 2, 0 in the rest | `false` |

All four pieces are recorded as clear of the corner because they are clear of it. The count above
is what the clearing removed from the master; the manifest's `false` is a statement about the
emitted pixels, which the build re-proves at every configure. The bounding boxes still reach into
the rectangle — the dog's `lit_bbox` is `[34, 1, 96, 30]` — and that is not a contradiction: a box
can overlap the corner while every pixel inside it is unlit, which is exactly why the check counts
pixels instead of testing the box.

The opaque box is still drawn over the same rectangle (`display/widgets/reserved_corner.c`), but it
is not what makes the criterion true. It is the background the corner's own content is drawn on:

1. One `lv_obj` — the corner box — is created at exactly `(82,20)` sized `46×12`, the reserved
   rectangle, with `bg_opa = LV_OPA_COVER` and `bg_color = black`, `radius 0`, `border 0`, `pad 0`,
   `SCROLLABLE` removed.
2. It is created **after** the `lv_image`, so it is drawn over the region the picture no longer uses.
3. Every other corner element (outline, nub, three segments, percentage label, bolt) is a child of
   that box, positioned in *local* coordinates via `CORNER_LOCAL_X/Y`.
4. Nothing sets `LV_OBJ_FLAG_OVERFLOW_VISIBLE` anywhere in the display sources, so the library clips
   children to the box: nothing the corner draws can escape into the picture.

A 1 px outline, three segments, a label and a 24-byte image each draw only where they have ink, and a
screen's default background is transparent, so without an opaque box the panel's previous contents
would show between them. That is what the box is for; the clearing is what keeps the picture out.

Rows 18 and 19 lie above the corner, so the clearing leaves them exactly as the masters have them —
the night sky's stars reach x 118 there. From row 20 down, the emitted data has nothing from x 82
onward, and what the panel shows inside the corner is only the box and the corner's own objects: the
battery outline, its three segments, the digits and the bolt.

**History, kept because it is how this criterion was first ticked.** At this ticket's integration
the criterion was met on a weaker reading: in the emitted data the art did run through the corner,
the manifest recorded `intrudes_reserved_corner: true` for both pieces that existed then (with a
`source_bbox` key, which the manifest no longer has — it records `lit_bbox`), and the opaque box
painted over the region on the device. The property itself was fixed afterwards: the generator now
clears the rectangle out of every frame before packing and the build-time checker fails data that
puts any of it back. The tick above therefore rests on the property, not on a repaint.

## Handoff to 08

Handed over **verified**, not assumed:

1. **The valid-name list comes from the committed data files.** The accept test is
   `EXISTS(display/art/<name>.c)`; the choices list is a glob. So 08 adds a piece as data plus an
   `artwork.json` entry plus a regenerated manifest — no `CMakeLists.txt` or `build.yaml` edit.
2. **Per-piece frame count and delay already travel with the piece.** Confirmed by decoding
   `struct temper_artwork` out of the ELF's debug information, not by reading the header. The struct
   is `{const lv_image_dsc_t * const *frames; uint8_t frame_count; uint16_t frame_delay_ms}` — three
   fields, and no `name`: the one that lived here then (`const char *name`) was deleted later in the
   review because nothing read it, and the generator no longer emits it. The selected `dog` object
   reads `{frames = 0x6b908 <temper_art_dog_frames>, frame_count = 8, frame_delay_ms = 125}` (read
   again on the merged tree; the object is at `0x6b900` and the address depends on everything else in
   flash, so only the field values are the point); `night_sky` is
   `{frame_count = 1, frame_delay_ms = 0}`. Both are defined by the generated `.c`, so adding an
   animated piece needs no display-code edit. **What 08 must still change, once:** `status_peripheral.c`
   currently draws `temper_artwork.frames[0]` only. The other 7 dog frames are already in flash behind
   the `temper_art_<name>_frames[]` pointer array; 08 adds the stepping logic and per-piece timing, not
   per-piece data plumbing.
3. **`CONFIG_LV_USE_ANIMIMG` is still unset** on the peripheral (read from the merged `.config`:
   `# CONFIG_LV_USE_ANIMIMG is not set`). If 08 uses `lv_animimg` it is a **new** flash cost, plus its
   object and animation state in the pool.
4. **The generator must stay deterministic and its check must cover every new piece.** The checker
   iterates `manifest["pieces"]`, so a new piece is covered automatically — provided it is regenerated
   and the manifest committed. **What this ticket could not yet claim, and the build now can:** the
   digests in the manifest were taken over pixels *after* the corner was cleared, and nothing in a
   build read the masters, so a master edited without a regenerate left data that still verified
   against itself. Since the review pass, `check_generated.py` decodes each committed master PNG
   itself (`zlib` and `struct`, both standard library) and compares its cleared pixels with the
   recorded digest, so a master changed without a regenerate fails the build for every pixel outside
   the reserved corner. An edit confined to the corner is still invisible to that digest — it hashes
   the cleared picture — and cannot reach the panel, because the generator clears that rectangle out
   of the data whatever the master holds there: proven by painting the whole corner white in
   `dog-1.png` and regenerating, which reproduced every committed file byte for byte.

## The cost, and whether there is room for 08

Flash, itemised from the measurements the implementer recorded and the merger re-derived (the +20300 B
is arithmetic from its own two builds):

| Item | Bytes |
| --- | --- |
| `LV_FONT_MONTSERRAT_8` | 7666 |
| `LV_USE_LABEL` (+24 properties) | 4559 |
| `LV_USE_IMAGE` (+24 properties) | 3068 |
| `dog` data, 8 × 520 B | 4160 |
| 8 descriptors × 24 B, frames array, `temper_artwork` | 236 |
| `LV_DRAW_SW_I1_LUM_THRESHOLD` (one different immediate) | 2 |
| **widget + composition code** | **609** |
| **total** | **20300** |

That is a **sound** breakdown: the three library features are the bulk, the art data is exactly
`frames × 520`, and the hand-written code is the smallest line item. Montserrat 8 dominating is a real
finding and justifies the corner using the smallest face the library has.

The Peripheral now uses **314168 B of 811008 B = 38.74 %**, leaving **~485 KB free**. Comfortable — about
two-thirds of flash unused.

For 08: the chocolate bar (4 frames) and the rose (8 frames) add `(4+8) × 520 = 6240 B` ≈ 6.1 KB of
artwork data, plus the night-sky piece is already present. Add the `LV_USE_ANIMIMG` cost and a little
stepping code and 08 lands comfortably under 40 KB more, against 485 KB of headroom. **Flash is not the
constraint for 08; the LVGL pool is.** The pool is 4096 B on this half (`Kconfig.defconfig`), the screen
currently creates exactly ten objects, and "ten objects plus styles in 4096 B" is precisely the thing a
build cannot answer — which is why it is deferred to hardware. If 08 adds an animation object and its
state, the pool is the line to watch, and the fix is one Kconfig value.

## Corrections made during integration

None to the code. The branch was integrated as delivered. Two things are recorded above rather than
fixed: the generator's docstring over-claims "without a manifest", and the Peripheral's battery outline
is 15×9 because PIL's `w=14, h=8` is an inclusive box (both documented, neither a defect).
