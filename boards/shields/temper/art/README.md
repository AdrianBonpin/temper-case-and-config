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
| `night_sky` | 1 | — | The night-sky splash from the previous keyboard, 126x24, pasted at (1, 4) — the centre of a 128x32 panel — and committed here at the panel's size. Already pixel art, not redrawn. |

Both are monochrome one-bit and carry no watermark or third-party mark. Frames
0 of each are what ticket 07 ships; the full set is selectable, and the frame
count and delay travel with the piece so nothing has to be declared twice.

## Why the corner matters here

The Peripheral half reserves the bottom-right corner of the panel for its own
battery, percentage and Charging Indicator (`../display/layout.h`,
`TEMPER_CORNER_*`). An Artwork's *source* is allowed to run straight through it —
the dog's bounding box does — because the screen draws that corner over the
picture, which is exactly what the mockup did (`hud3.py`'s `R4()` clears the
corner over a copy of the Artwork). The generator records each piece's bounding
box and whether it reaches into the corner, and prints both, so the fact is on
the record rather than in someone's head; it is not a requirement the art has to
satisfy.
