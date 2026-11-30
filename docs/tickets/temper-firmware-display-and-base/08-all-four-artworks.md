# 08: All four artworks ship

**What to build:** The complete Artwork set is selectable — dog, chocolate bar, rose and the night-sky
splash carried over from the previous keyboard. Animated pieces loop at their own declared frame counts
and delays; the static piece simply sits there. Adding a piece means adding its data, not changing
display code.

**Type:** feature

**Blocked by:** 07

**Seams:**
- **On-device display inspection** — catches a piece that does not render, wrong frame order, wrong
  timing, and the static piece animating when it should not. Misses whether the owner likes it.
- **CI build matrix** — catches an unknown Artwork name failing to resolve, and whether the full
  animated set fits the application partition.

- [x] All four Artworks are individually selectable through the build matrix.
- [ ] Each animated piece loops at its own declared frame count and delay.
- [ ] The static piece renders without animating.
- [x] Selecting an unknown Artwork name fails the build rather than shipping a blank panel.
- [x] Every Artwork is monochrome one-bit, and none carries a watermark or third-party mark.
- [x] The full animated set fits the application partition, confirmed by the build's report.

**Tracker:** https://github.com/AdrianBonpin/temper-case-and-config/issues/10
**Tracker state:** done
**Status:** done

---

## Integration

Merged onto `feat/display-and-firmware-base` from parent `4fdb8e8` as
`[08] Integrate All four artworks ship` — 26 files: the branch's 25 (the 12 `chocolate`/`rose` PNG
masters, their generated `display/art/{chocolate,rose}.{c,h}`,
`art/{artwork.json,manifest.json,README.md}`,
`display/artwork.h`, `display/status_peripheral.c`, `temper_right.conf`, `build.yaml`,
`scripts/artwork/{generate_artwork,check_generated}.py`) plus this ticket. Nothing outside the
Peripheral display stack was touched: `config/temper.keymap`, `boards/shields/temper/temper.dtsi`,
`assets/`,
`.github/`, the root `README.md`, `Kconfig.defconfig`, `config/west.yml`, `zephyr/module.yml`,
`display/layout.h`, `display/widgets/reserved_corner.*` and every Central-half source are
identical to `4fdb8e8`, and the committed keymap diagram's blob is unchanged
(`a384cabc1080ce95adad8240f53efb898fdd36d1` before and after).

The merger made one documentation correction inside the merged paths: `art/README.md` listed the
duplicate frames as `dog` 6–7 = 0 and `rose` 3–4 = 1,0, which omits that `rose` frame 7 repeats
frame 5 (it does: same `pixels_sha256`). The note now lists all three and gives the reason for the
`rose` repeats — the sway is sampled at amplitudes 0, +42, +66, +42, 0, −42, −66, −42 source
pixels, so the rest pose and each 42-pixel extreme appear twice. No code, data or digest changed.

## Gate

`.ci/build-temper.sh` on the merged tree: **green, three entries, `zmk.uf2` for each, zero
`KCONFIG-INERT` lines.**

| Entry | FLASH (of 792 KB) | RAM (of 256 KB) | `zmk.uf2` |
| --- | --- | --- | --- |
| 0 LEFT (Central) | 422 684 B (52.12 %) | 92 666 B (35.35 %) | 845 824 B |
| 1 RIGHT (Peripheral) | 314 452 B (38.77 %) | 46 272 B (17.65 %) | 629 248 B |
| 2 RESET | 57 284 B (7.06 %) | 16 160 B (6.16 %) | 114 688 B |

## Criterion 1 — all four selectable through the build matrix

Each piece was built from the merged tree by passing the matrix entry's own mechanism,
`-DTEMPER_ARTWORK=<name>`, through the same west invocation CI uses (a host copy of the tree with
four matrix entries differing only in that argument; the committed `build.yaml` was not edited):

| `-DTEMPER_ARTWORK=` | `-- Temper Artwork:` | FLASH | `zmk.uf2` |
| --- | --- | --- | --- |
| `dog` | dog | 314 452 B | 629 248 B |
| `chocolate` | chocolate | 312 264 B | 624 640 B |
| `rose` | rose | 314 452 B | 629 248 B |
| `night_sky` | night_sky | 310 620 B | 621 568 B |

All four produce firmware; RAM is 46 272 B for every one of them. The valid names are the committed
data files, not a list in build code: `CMakeLists.txt` globs `display/art/*.c` only to *print* the
choices for an error message and accepts a name with `EXISTS(<name>.c)`, so a new piece file is
selectable with no edit anywhere. `build.yaml` gained **a comment only** — one matrix entry with
`cmake-args: -DTEMPER_ARTWORK=dog` as the default, and prose explaining why the other three are not
separate entries (three more artifacts identical except for a picture, every run). Real CI confirms
the argument reaches `west build`: run 46290947013's job name is
`Build (nice_nano//zmk, temper_right, …, -DTEMPER_ARTWORK=dog)` and it passed (recorded in
`run-state.md`; reproduced locally for all four names).

## Criterion 2 — each animated piece loops at its own declared count and delay

`temper_artwork` decoded out of each built `zmk.elf` (independent ELF reader, `nm` for the symbol,
struct = `name`@+0, `frames`@+4, `frame_count`@+8, `frame_delay_ms`@+10):

| Piece | `name` | `frame_count` | `frame_delay_ms` | duration built | spec table |
| --- | --- | --- | --- | --- | --- |
| dog | `"dog"` | 8 | 125 | 1 000 ms | 8 @ 125 ms ✔ |
| chocolate | `"chocolate"` | 4 | 180 | 720 ms | 4 @ 180 ms ✔ |
| rose | `"rose"` | 8 | 150 | 1 200 ms | 8 @ 150 ms ✔ |
| night_sky | `"night_sky"` | 1 | 0 | 0 (static) | 1 static ✔ |

Each piece's `temper_artwork.frames` is at its own table (`temper_art_<name>_frames`, 0x6b88c in
each image) and points at its own descriptors (`temper_art_<name>_frame0..N`), so no piece can be
served another's frames.

`create_artwork()` was inlined into `zmk_display_status_screen`; the disassembly of that function in
the `chocolate` build is the duration computation, and there is no constant in it:

```
2b414: ldrb r6, [r7, #8]        ; frame_count   from temper_artwork+8
2b416: ldr.w r8, [r7, #4]       ; frames        from temper_artwork+4
2b41a: cmp  r6, #1
2b41e: bls.n 2b46c              ; <=1 frame -> still-image path
2b420: bl   lv_animimg_create
2b42a: bl   lv_animimg_set_src(r0=obj, r1=frames, r2=frame_count)
2b42e: ldrh r1, [r7, #10]       ; frame_delay_ms from temper_artwork+10 (uint16)
2b432: muls r1, r6              ; r1 = frame_delay_ms * frame_count   <-- the multiply
2b434: bl   lv_animimg_set_duration
2b43a: mov.w r1, #4294967295    ; LV_ANIM_REPEAT_INFINITE
2b43e: bl   lv_animimg_set_repeat_count
2b444: bl   lv_animimg_start
...
2b46c: bl   lv_image_create     ; one frame: no duration, no repeat, no start
2b470: ldr  r1, [r8]            ; frames[0]
2b476: bl   lv_image_set_src
```

`lv_animimg_set_src` sets the animation's value range to `0..count` and `set_duration` spreads the
given total over it, so each frame is held `duration / count = frame_delay_ms` in the animation's own
time base — exactly the piece's declared delay, from the piece's own fields. Infinite repeat is
`0xFFFFFFFF`, and the `reverse_delay` the setter also writes is inert: `anim_completed_handler`
only enters its reverse branch when `reverse_duration != 0`, which the widget leaves 0, so the loop
restarts forwards.

### Documented limitation: the delivered cadence is quantised by the library's tick

`lv_anim` steps on a timer of `LV_DEF_REFR_PERIOD` = 33 ms (`CONFIG_LV_DEF_REFR_PERIOD=33`,
`lv_anim.c:72`), and LVGL timers only run when `lv_task_handler()` runs — ZMK calls it every
`CONFIG_ZMK_DISPLAY_TICK_PERIOD_MS` = 10 ms (`app/src/display/main.c:70`). A timer with a 33 ms
period is therefore due on the first 10 ms tick at or after 33 ms, i.e. **every ~40 ms, not 33**.
The implementer's report said 33 ms and «132/198/165 ms (4/5/6 ticks)»; that is wrong on this stack —
the sampling interval is one display tick coarser. Corrected figures (`act_time` accumulates real
elapsed ms via `lv_tick_set_cb(k_uptime_get_32)`, so the *loop period* is exact and drift-free):

| Piece | declared | loop period built | samples/loop | on-screen time per frame |
| --- | --- | --- | --- | --- |
| dog | 8 × 125 ms | 1 000 ms exact | 25 | 160, 120, 120, 120, 120, 120, 120, 120 ms |
| chocolate | 4 × 180 ms | 720 ms exact | 18 | 200, 160, 200, 160 ms |
| rose | 8 × 150 ms | 1 200 ms exact | 30 | 160, 160, 160, 120, 160, 160, 160, 120 ms |

Verdict: the criterion is **satisfied**, with this on-screen quantisation recorded as a known,
visible limitation. What is exact is everything the image controls — frame count, duration
`= count × delay`, and the real-time loop period; what is approximate is the instant a frame
changes, because a 4-frame-per-second-ish panel is refreshed on the library's tick. It cannot be
made exact cheaply: the display refresh timer *also* runs at `LV_DEF_REFR_PERIOD`, so a cadence
finer than that tick cannot reach the panel, and lowering both `CONFIG_LV_DEF_REFR_PERIOD` and
`CONFIG_ZMK_DISPLAY_TICK_PERIOD_MS` to a common divisor of 125/150/180 (5 ms) would wake the
application core twice as often on a battery keyboard. **Recommendation for the review gate:** leave
it; if per-frame exactness ever matters, those two Kconfig lines are the knob and that is their cost.
Whether it reads as smooth or as a flicker on the physical panel is the deferred hardware check below.

## Criterion 3 — the static piece does not animate

`night_sky` decodes to `frame_count = 1`, and the still-image path is entered on
`cmp r6, #1; bls.n` (unsigned ≤ 1) — `lv_image_create` + `lv_image_set_src(frames[0])`, with no
duration, no repeat count and no anim start (disassembly above). No animation is added to the
library's list, so `anim_mark_list_change()` — which `lv_anim_core_init` calls once with the list
empty *specifically* to pause the timer — never resumes it: `lv_timer_exec` skips a paused timer, so
no animation wake-up runs for a static piece. The widget code is still linked (`LV_USE_ANIMIMG=y` for
the half, +284 B flash) but never called. Its pool cost is **zero** beyond ticket 07: the same plain
`lv_image_t` is allocated.

## Criterion 4 — an unknown Artwork name fails the build

Reproduced on the merged tree:

```
$ west build … -DTEMPER_ARTWORK=unicorn
CMake Error at boards/shields/temper/CMakeLists.txt:68 (message):
  TEMPER_ARTWORK='unicorn' is not a known Artwork: there is no
  …/display/art/unicorn.c.  Available: chocolate, dog, night_sky, rose.
  Add a piece with scripts/artwork.sh, or pick one of those.
FATAL ERROR: command exited with status 1 …
```

Fails at configure time, listing all four valid names, so no firmware is produced. A path-like name is
rejected by the identifier rule **before** any path is used — the error is at `CMakeLists.txt:62`
(the `^[a-z][a-z0-9_]*$` test), not at the `EXISTS()` on line 68:

```
$ west build … -DTEMPER_ARTWORK=../../etc/passwd
CMake Error at boards/shields/temper/CMakeLists.txt:62 (message):
  TEMPER_ARTWORK='../../etc/passwd' is not a valid Artwork name (lower-case
  letters, digits and underscores, starting with a letter).  Available: …
```

## Criterion 5 — monochrome one-bit, no watermark or third-party mark

**One-bit, verified from the committed masters and from the linked images.** All 21 PNGs are
`128x32`, bit depth 1, colour type 0 (greyscale), non-interlaced, with chunk list `IHDR, IDAT, IEND`
only — no ancillary chunk at all, so no `tEXt`, `zTXt`, `iTXt`, `tIME` or `iCCP` (no text, comment,
time stamp or profile) and every CRC valid. In the firmware every one of the 21 frame descriptors
decodes to `magic=0x19`, `cf=0x07` (`LV_COLOR_FORMAT_I1`), `128x32`, `stride=16`, `data_size=520`,
palette `000000ff ffffffff` = two entries, opaque black and opaque white. The committed firmware
frames are **bit-identical to the committed masters** (independently decoded from the ELF and
compared with my own PNG decode): 8 + 4 + 8 + 1 = 21 frames, 512 bytes of pixels each, all identical.

**Watermark — verified, not taken on trust.** The `rose` source
(`.research/art/rose-source-bold.jpg`, 1024×1024) is a bold ink rose drawing in tattoo-flash style
and it does carry a third-party mark: a Xiaohongshu logo box and ID text in the bottom right. My own
measurements on the source's grey plane:

- the whole bottom-right region that contains the mark (x 600–1024, y 800–1024) has **minimum
  grey 181** and **no pixel at all below 140** (nor below 100), so the mark cannot become ink even
  if it were in shot; the darkest mark pixels are 181–195, on the same faint level as the paper's
  woven texture;
- the converter's `ImageOps.autocontrast(cutoff=(0,1))` maps the source's `[0, 250]` range onto
  `[0, 255]`, so original greys 181–240 become 185–245 — all far above the `< 140` test. The
  200–230 band the converter's comment names (paper grain plus the mark) maps to 204–235: excluded;
- the mark is additionally outside `rose-orbit`'s crop, `x ∈ [300, 630)` vs the mark at `x ≥ 690`.

The decisive structural check on the committed art: **every `dog`, `chocolate` and `rose` frame is a
single 8-connected lit component** (dog 1403–1417 lit pixels, chocolate 1468, rose 687–744), and the
converter's `repair()` pass removes any lit pixel without a lit neighbour. A watermark, signature or
logo would appear as extra disconnected components — there are none. (`night_sky` has 36
components; it is a starfield splash, expected.) So no mark survives in any of the 21 frames, and
none is present in the data that ships.

The committed `chocolate-*` and `rose-*` PNGs are byte-identical to the verified research originals
(`shasum -a256`), and the manifest's `pixels_sha256` per frame matches the pixels I decoded.

## Criterion 6 — the full animated set fits the application partition

From the gate (above): the largest piece images (`dog` and `rose`, both 8 frames) are 314 452 B of
792 KB — **496 556 B (484.9 KB) free**, 38.77 % used. `chocolate` is 312 264 B and `night_sky`
310 620 B, so the animated pieces differ from the static one by only 3 832 B.

The set as *data*: 21 frames × 520 B = 10 920 B, plus 21 descriptors × 24 B = 504 B, 21 frame-table
pointers = 84 B, 4 `struct temper_artwork` = 48 B and 29 B of name strings → **11 585 B ≈ 11.3 KiB**,
about 1.4 % of the partition and 2.3 % of the current headroom. (The 29 B of name strings dates from
this ticket, when `struct temper_artwork` carried a `const char *name`; the review pass deleted that
field because nothing read it, so the set as data is 29 B smaller than this figure — the conclusion is
unaffected.)

Why one image carries exactly one piece, and therefore why "the set fits" has to be evidenced as data
rather than as one build: every `display/art/<name>.c` defines the same selected symbol,
`temper_artwork`. Compiling two pieces into one image was tried and the link fails —
`ld.bfd: chocolate.c.obj: multiple definition of 'temper_artwork'; dog.c.obj: first defined here`.
Selection is one piece per firmware by design (spec: "one choice per build"), the union is 11.5 KB,
and the largest single image fits with 484.9 KB to spare — so the set comfortably fits, and the size
question is not what constrains it.

## Pool arithmetic (4096 B, unchanged)

`lvgl_heap_mem` is `0x1000` = 4096 B in both the animated and the static builds, and
`CONFIG_LV_Z_MEM_POOL_SIZE=4096` — not enlarged (`Kconfig.defconfig` untouched). Sizes read out of
the built ELF's DWARF: `sizeof(lv_animimg_t)=196`, `sizeof(lv_image_t)=92`, `sizeof(lv_anim_t)=96`.
The animation list node is `lv_ll_init(…, sizeof(lv_anim_t))` → `n_size=96` plus
`LL_NODE_META_SIZE` (two pointers) = 104 B requested. `CONFIG_SYS_HEAP_SMALL_ONLY=y`, so the Zephyr
heap charges `ceil((4 + n) / 8) × 8` (4-byte chunk header, 8-byte chunk unit):

| Allocation | requested | pool |
| --- | --- | --- |
| animated: `lv_animimg_t` | 196 B | 200 B |
| animated: animation list node | 104 B | 112 B |
| still: `lv_image_t` | 92 B | 96 B |

Animated Artwork = 200 + 112 = **312 B**; still Artwork = **96 B**; **delta +216 B of the 4096 B**.
The implementer's summary (+216 B) is right; note that the still side is 96 B, not the 92 B struct
size, and the parenthetical "200 and 112" refers to the two animated-side allocations. The static
piece costs exactly what ticket 07 spent. Whether ten objects plus this animation actually fit 4096 B
cannot be answered by a build (the object sizes are the library's); it is the deferred hardware item,
and the fix if the pool is short is one Kconfig line.

## Checker, generator and determinism

- **Corrupting any of the four pieces fails.** A single flipped pixel byte in each of `dog.c`,
  `chocolate.c`, `rose.c`, `night_sky.c` is caught by name:
  `frame 0: pixels hash to 32313c46…, but dog-0.png hashes to 67267a95…`; likewise for the other
  three (two of them new pieces). A real build of the corrupted `rose.c` dies at configure time:
  `CMake Error at …/CMakeLists.txt:121 (message): The committed Artwork data failed verification…`.
  A corrupted palette byte in each piece is caught too.
- **A doctored delay fails.** `rose.c` `.frame_delay_ms = 150` → `149`:
  `temper_artwork.frame_delay_ms is 149, expected 150`.
- **A multi-frame piece with zero delay is refused by both halves.** The generator:
  `rose: 8 frames but frame_delay_ms is 0 in artwork.json; an animated piece has to declare a delay`.
  The checker (given a manifest that declares it):
  `rose.c: frame_count is 8 but frame_delay_ms is 0: an animated piece has to declare a delay, and a
  zero-length animation is drawn as its last frame forever`.
- **Determinism.** Two full generator runs are byte-identical, and both reproduce every committed
  file exactly (`chocolate.c/.h`, `rose.c/.h`, `dog.c/.h`, `night_sky.c/.h`, `manifest.json`) — so
  the existing `dog`/`night_sky` data and digests are unchanged by this ticket.
- The supported path always passes absolute paths; hand-running the generator with a relative
  `--out` crashes its final summary line *after* writing and verifying everything (macOS `/tmp` →
  `/private/tmp` symlink). Cosmetic, cannot fire through `scripts/artwork.sh`.

## No regression

Entries 0 (Central) and 2 (settings reset) were rebuilt from `4fdb8e8` and from the merged tree with
identical flags and compared: **ELF and UF2 are byte-identical** for both.

| Entry | pre-merge | post-merge |
| --- | --- | --- |
| 0 ELF / UF2 | `e7ecbad4…` / `d94181c4…` | `e7ecbad4…` / `d94181c4…` |
| 2 ELF / UF2 | `2e055117…` / `95ec2d9c…` | `2e055117…` / `95ec2d9c…` |

The Peripheral changes only in ways accounted for: +284 B flash for `LV_USE_ANIMIMG` (`lv_anim.c` was
already linked; the widget's own symbols are 222 B of that), RAM unchanged at 46 272 B. The reserved
corner is still created **after** the Artwork — `create_artwork()` returns and both of its paths
converge on `lv_obj_set_pos/lv_obj_set_size` then `temper_widget_reserved_corner_create` (renamed from
`_init` during the review, which is how this paragraph used to name it) — so it is drawn over the
picture rather than under it.

**Corrected during the review pass:** this paragraph also said "`layout.h` / `reserved_corner.c` are
unmodified, so its opaque box still clears the corner". Neither half of that holds now. `layout.h`'s
corner numbers are still 82/20/46/12 and its two panel numbers are unchanged, but its corner comment
was rewritten; `reserved_corner.c` was refactored as well as edited — its byte-identical helpers (a lit
rectangle, an outline, a lit label, the Segmented Fill's lit count) moved into `mono_objects.c`, where
the Central half's battery Widget uses the same ones. And the box does not clear anything: it is the
opaque background the battery, the number and the bolt are drawn on. What keeps the Artwork out of the
corner is the emitted data, which the generator cleared before packing, plus the build-time check that
fails data with a lit pixel in the region. Nothing here rests on a repaint; see ticket 07's corner
ruling and `display/layout.h`.

## Quality notes assessed

1. **Duplicated frames** — `dog` frames 6–7 are frame 0 (digest-identical) and `rose` 3 = 1, 4 = 0,
   7 = 5. For `rose` this is not padding: the sway is a periodic sample at amplitudes
   0, +42, +66, +42, 0, −42, −66, −42, so the duplicates are the same phase returning. For `dog` the
   hold is an authored pause at the end of the breathing cycle, but three identical frames cost
   1 040 B of flash and 25 % of a 1 s loop. **Acceptable as shipped and documented**; recorded here
   for the owner, who is the only one who can say whether the dog's 375 ms rest reads as breathing
   or as a stutter. The README's enumeration was incomplete (frame 7) and has been corrected in this
   merge.
2. **`rose` is a redrawing, not a shrink** — confirmed. The source is a bold-ink line drawing, not a
   tonal photograph, and the committed 1-bit art was produced by binarise → dilate → area-average →
   repair, then bent for the sway; the result is clean connected strokes with no dither noise —
   each `rose` frame is a single 8-connected component, not a dithered cloud. That is what story 17
   asks for. Caveat worth
   the review gate's eye: the converter (`rose_convert.py`) and the source JPEG live in the research
   workspace, not in this repository, so the `rose`'s derivation is documented but not replayable
   from the repo alone — the committed PNG masters are the sources of record, which is enough for
   regeneration.

## Deferred — hardware and owner (seams S4 / CI cannot settle these)

**Two criteria unticked by the review pass**, under the spec's own test — "a passing build says the
firmware compiles; it says nothing about whether the display shows the right thing". Both were ticked
on the disassembly in Criteria 2 and 3 above, which is real mechanism evidence and not an observation
of the panel; the evidence is kept, the ticks are withdrawn:

- *Each animated piece loops at its own declared frame count and delay.* Proven from the image, not
  observed: in the `chocolate` build's `zmk_display_status_screen` the duration is
  `frame_delay_ms * frame_count` read from the piece's own `temper_artwork` fields —
  `ldrh r1, [r7, #10]; muls r1, r6` — with no constant in it, and the loop is
  `LV_ANIM_REPEAT_INFINITE`. Which piece is built is the data file, so the dog's 8x125 and the rose's
  8x150 follow from the same two instructions. That the loop *runs* — and at what cadence on a real
  panel — is the deferred check below.
- *The static piece renders without animating.* Proven the same way: `night_sky` decodes to
  `frame_count = 1`, and the `cmp r6, #1; bls.n` branch takes `lv_image_create` +
  `lv_image_set_src(frames[0])` — no duration, no repeat count, no start, so no animation is ever
  added to the library's list and its timer stays paused. That nothing animates on the panel is
  visible only there.


- [ ] Each piece reads as its subject on the physical 0.91″ panel (`dog`, `chocolate` and `rose` read
      correctly as data — a wrapped chocolate bar with segment lines and a zig-zag edge, an ink rose
      in outline, a dog head — but readability at size is an eye test).
- [ ] The cadence looks smooth rather than flickering, given the ~40 ms sampling quantified above.
- [ ] The 4096 B pool holds the screen's ten objects plus the animation object and its list node.
- [ ] The owner likes the set, and is content with the `dog` hold and the `rose` sway rhythm.

## Open items raised for the review gate

- `art/README.md` cites the `rose` converter and its source from `.research/art/`, which is outside
  this repository; the committed PNG masters are the sources of record.
- The 33 ms → ~40 ms correction above: the animation's *instant* of frame change is the library's
  tick, so per-frame on-screen times differ from the declared delay by up to one sample even though
  the loop period is exact. Leave, unless the review gate wants `CONFIG_LV_DEF_REFR_PERIOD` and
  `CONFIG_ZMK_DISPLAY_TICK_PERIOD_MS` reduced together (they cost battery wake-ups).
- Carried forward from `run-state.md`: O13 (only `frames[0]` used) is **resolved** by this ticket.
