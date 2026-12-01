# Artwork masters

The pictures the Peripheral half can draw. Each Artwork is a set of one-bit PNGs
here, named `<name>-<frame>.png`, numbered from 0 with no gaps, every one
exactly the panel size — 128x32 today, taken from
`../display/layout.h`, not restated here. `artwork.json` declares which pieces
exist and how fast a frame sequence steps.

Firmware cannot read a PNG, and the picture it draws is not one: it is the
graphics library's I1 image layout, an eight-byte two-entry palette followed by
row-major, most-significant-bit-first pixels, sixteen bytes to a 128-pixel row.
`scripts/artwork/generate_artwork.py` is the conversion:

```sh
scripts/artwork.sh            # regenerate ../display/art/*.c and manifest.json
scripts/artwork.sh --check    # verify the committed data, no image library needed
```

Regenerating is not optional when a master changes: the generated data and the
manifest are committed, and the firmware build verifies the committed data
against the manifest before it compiles anything. A master edited without a
regenerate therefore fails the build rather than shipping yesterday's picture.
The reverse is also true, which is the point of the check: a hand-edited or
truncated `.c` file fails the build instead of corrupting the panel.

Adding a piece is: drop its PNG frames here, add an entry to `artwork.json`, run
`scripts/artwork.sh`, commit the PNGs, the JSON, the generated
`../display/art/<name>.{c,h}` and `manifest.json`. Nothing in the display code
changes — the build matrix names the piece (`-DTEMPER_ARTWORK=<name>`) and
`../CMakeLists.txt` compiles that piece's data.

## What is here

| Piece | Frames | Frame delay | Source |
| --- | --- | --- | --- |
| `dog` | 8 | 125 ms | Hand-drawn on the destination pixel grid (`.research/art/render.py` in the feature workspace). Breathing plus a blink run. |
| `chocolate` | 4 | 180 ms | The owner's own chocolate-bar drawing, carried over from the previous keyboard and re-cut for this panel. The four frames differ along the wrapper's lower edge: the shimmer. |
| `rose` | 8 | 150 ms | The owner's own rose drawing, carried over from the previous keyboard and re-cut for this panel. A slow sway, with the bloom anchored so only the stem and the leaf tips move. |
| `night_sky` | 8 | 160 ms | The owner's own night sky — stars, a UFO, a palm and a hut on the shore — drawn at 32x88 in panel orientation and rotated into the 88-pixel safe area. Three things move: a few stars blink, the UFO's thruster tail retracts and regrows, and the palm rocks by one pixel. |

All four are monochrome one-bit — PNG bit depth 1, colour type 0 (greyscale),
no ancillary chunks at all, so no text, no comment, no time stamp and no profile
travels with the picture — and none of the committed frames carries a watermark
or third-party mark: every lit pixel in all 21 frames belongs to the drawing, and
there is no signature, attribution text or logo anywhere in them (the frames were
read back as ASCII and as bitmaps to check, not assumed).

Where each drawing comes from, because it is not the same for all four:

* `dog` and `chocolate` are drawn directly on the 128x32 destination grid by
  `.research/art/render.py` — no resampling, no antialiasing, no dithering — and
  carried over from the previous keyboard's artwork set.
* `rose` is converted from `.research/art/rose-source-bold.jpg`, a bold-pen ink
drawing, by `.research/art/rose_convert.py`: binarise at ink threshold 140,
  dilate to the downscale factor, area-average, then repair in sprite space. That
  converter's own header records that the source carries a faint watermark in the
  200-230 grey range, which the same threshold is what keeps out — so the
  watermark is gone before a pixel reaches this directory, and the 1-bit masters
  here are the ink only. The reduction is lossy by nature (a 1024 px drawing on a
  128 px-wide panel); what is committed is the resulting one-bit art, which the
  firmware data reproduces exactly.
* `night_sky` is the owner's own drawing, supplied in panel orientation — 32 wide,
  88 down — and rotated 90° clockwise into framebuffer orientation, so it fills
  the Artwork's 88-pixel safe area exactly, the panel's bottom row landing on
  framebuffer x 0. Its three motions are a blink schedule over a handful of
  isolated stars (two dark in any one frame, none in frame 0), the thruster's
  tail retracting and regrowing against a lit core, and the palm rocking one
  pixel either side of a rest pose that frame 0 holds.

Frame 0 of each is what ticket 07 shipped. Since ticket 08 the frame count and
the delay travel with the piece and the Peripheral Status Screen animates a
piece that has more than one frame at that piece's own rate
(`../display/status_peripheral.c`, `create_artwork()`), so nothing has to be
declared twice and a fifth piece needs no display-code change either.

Two of these sequences repeat a frame: `dog` frames 6 and 7 are frame 0 again,
and `rose` frames 3 and 4 repeat frames 1 and 0, while `rose` frame 7 repeats
frame 5. `dog`'s repeats are how the drawing was authored — the hold is part of
the loop's rhythm — and `rose`'s are inherent to sampling a periodic sway: the
sway amplitudes per frame are 0, +42, +66, +42, 0, −42, −66, −42 source pixels,
so the rest pose appears twice and each 42-pixel extreme twice. It is recorded
here because the frame *count* is what the frame sequence divides its duration by and
a reader of the generated data will notice the duplicate digests.

## Why the corner matters here

The Peripheral half reserves the bottom-right corner of the panel for its own
battery, percentage and Charging Indicator (`../display/layout.h`,
`TEMPER_CORNER_*`). The frames in this directory are pictures of the whole panel,
so several of them are drawn straight through that corner — the dog's body is —
and that is allowed: **the generator clears the corner out of every frame before
it packs anything** (`scripts/artwork/generate_artwork.py`), so the data a build
compiles carries no art in that rectangle. Nothing here has to avoid it.

The region is read from `../display/layout.h`, not repeated in the generator, so a
corner that moves takes the clearing with it. The generator then asserts the
result: no lit pixel inside the corner, in any frame, and the manifest records each
piece as `intrudes_reserved_corner: false`. `scripts/artwork/check_generated.py`
re-proves both on the committed data at every firmware build, so a hand-edited
file cannot put the overlap back — and it reads the same `TEMPER_CORNER_*` defines
and compares them with the corner the manifest recorded, so moving the corner
without regenerating this data fails the build instead of passing against the old
rectangle.
