#!/usr/bin/env python3
"""Verify committed Artwork data against the manifest that describes it.

This is the check that runs on every firmware build: `boards/shields/temper/
CMakeLists.txt` executes it at configure time with the interpreter Zephyr
already found, and a failure aborts the build. It is deliberately
standard-library-only so it needs no virtualenv, no network and no image
library: the build container has nothing else.

What it proves
--------------
For every Artwork named in `boards/shields/temper/art/manifest.json`:

* `display/art/<name>.c` exists and is the only Artwork data compiled in;
* every frame's image descriptor states the layout the graphics library
  requires — magic 0x19, colour format I1 (0x07), the panel's width and
  height, stride 16 bytes, data_size = 8 + 16 * height;
* every frame's data begins with the two-entry BGRA palette the format
  requires, and carries no stray bits beyond the last pixel of a row;
* the pixels, decoded the way the panel's flush path decodes them (row-major,
  most significant bit first), hash to the digest the generator recorded;
* no pixel inside the reserved corner is lit, and the manifest records the piece
  as clear of it. That corner belongs to the Peripheral half's own battery,
  percentage and Charging Indicator (`display/layout.h`), and the Artwork is not
  allowed to use it; the generator clears it out of every frame before packing,
  and this is the check that a committed or hand-edited file cannot put the
  overlap back;
* the corner the manifest records — the one the generator actually cleared — is
  still the corner `display/layout.h` declares, and so is the panel size. This
  is what makes a moved corner or a resized panel a build failure until the
  data is regenerated, instead of a build that re-verifies yesterday's
  rectangle and passes with Artwork back inside the region the panel now
  reserves;
* each frame's committed master PNG, decoded and cleared the way the generator
  cleared it, still hashes to the digest in the manifest. The digest above is
  taken over the *cleared* pixels, so on its own it cannot see a master that
  changed: it agrees with data generated from the old master. Decoding the
  master here is what makes "a master edited without a regenerate" a build
  failure rather than a change nothing notices until someone runs
  `scripts/artwork.sh`. The one edit this cannot see is one confined to the
  reserved corner, because the digest is over the region *after* the corner is
  cleared — and that edit cannot reach the panel either, since the generator
  clears the same rectangle out of the data whatever the master holds there.

So a byte changed in the committed data — a wrong stride, a shifted row, a
flipped pixel, a truncated array — is a build failure rather than a corrupted
picture on the panel, and so is a master changed without a regenerate, in every
region the panel draws. What it cannot see is whether the sprite is the picture
the owner wanted: that is the generator's summary, the masters themselves and,
in the end, the on-device inspection (spec S4).

It also checks the two numbers an animation is built from, because since ticket
08 a piece with more than one frame is drawn by a frame sequence whose *duration*
is `frame_count * frame_delay_ms` (display/status_peripheral.c): a multi-frame
piece declaring a delay of 0 would hand the graphics library a zero-length
animation, which it resolves by clamping to the last frame forever and
re-completing it on every tick — a still picture and a wasted wake-up per tick
instead of the animation the piece declares. The frame count is bounded by the
`uint8_t` that carries it in `struct temper_artwork`, and the delay by its
`uint16_t`.

Run by hand with:
    python3 scripts/artwork/check_generated.py
    scripts/artwork.sh --check      (same thing, from the repository root)
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import struct
import sys
import zlib
from pathlib import Path
from typing import TypedDict

REPO_ROOT = Path(__file__).resolve().parents[2]
ART_DIR = REPO_ROOT / "boards/shields/temper/art"
OUT_DIR = REPO_ROOT / "boards/shields/temper/display/art"
LAYOUT_H = REPO_ROOT / "boards/shields/temper/display/layout.h"

# The two numbers a descriptor has to state for an I1 image, from
# modules/lib/gui/lvgl/src/draw/lv_image_dsc.h and src/misc/lv_color.h. The
# firmware pins them independently with BUILD_ASSERT()s in display/artwork.h,
# so if the graphics library ever changes them the build says so instead of
# this check silently agreeing with stale data.
IMAGE_HEADER_MAGIC = 0x19
COLOR_FORMAT_I1 = 0x07

# The widths of the two fields of struct temper_artwork that carry an Artwork's
# timing (display/artwork.h, where BUILD_ASSERTs pin the two numbers above).
UINT8_MAX = 0xFF
UINT16_MAX = 0xFFFF

# The palette every frame begins with: index 0 opaque black (the unlit pixel),
# index 1 opaque white (the lit one), as lv_color32_t in B, G, R, A order.
PALETTE = bytes((0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF))

_DATA_RE = re.compile(
    r"static const(?:\s+LV_ATTRIBUTE_MEM_ALIGN)?\s+uint8_t\s+(\w+)\[(\d+)\]\s*=\s*\{(.*?)\};",
    re.S)
_DSC_RE = re.compile(r"const lv_image_dsc_t\s+(\w+)\s*=\s*\{(.*?)\};", re.S)
_FRAMES_RE = re.compile(
    r"const lv_image_dsc_t\s*\*\s*const\s+(\w+)\[(\d+)\]\s*=\s*\{(.*?)\};", re.S)
_SELECTED_RE = re.compile(r"const struct temper_artwork\s+temper_artwork\s*=\s*\{(.*?)\};", re.S)
_BYTE_RE = re.compile(r"0x([0-9a-fA-F]{2})")
_FIELD_RE = re.compile(r"\.([A-Za-z_]\w*(?:\.[A-Za-z_]\w*)*)\s*=\s*([^,]+?)\s*(?=,|\Z)", re.S)
# The form generate_artwork.read_panel() reads: an object-like #define with an
# integer value. Kept the same so the two cannot disagree about what a geometry
# declare looks like.
_DEFINE_RE = re.compile(r"^#define\s+(?P<name>TEMPER_[A-Z0-9_]+)\s+(?P<value>\d+)\s*$", re.M)

# The six numbers this check needs from display/layout.h: the panel's size and the
# reserved corner. That header is the authority for both — it is what the firmware
# draws from, and it is what generate_artwork.read_panel() parses when it writes
# the manifest — so a missing one is a failure rather than a default.
_GEOMETRY_DEFINES = (
    "TEMPER_PANEL_WIDTH",
    "TEMPER_PANEL_HEIGHT",
    "TEMPER_CORNER_X",
    "TEMPER_CORNER_Y",
    "TEMPER_CORNER_WIDTH",
    "TEMPER_CORNER_HEIGHT",
)


class GeometryError(Exception):
    """display/layout.h could not be read as the geometry declarations."""


# The geometry in the shapes both scripts pass it around in. TypedDict and not a
# NamedTuple or a dataclass because these two objects are also the manifest's
# `panel` and `reserved_corner`: a mapping is what json.dumps() writes and
# json.loads() returns, so naming the keys costs nothing at either end, while a
# tuple type would need marshalling on the way into the manifest and out of it
# and would no longer be the thing the committed file records.
class Corner(TypedDict):
    """The Peripheral half's reserved corner, in panel pixels (display/layout.h)."""

    x: int
    y: int
    width: int
    height: int


class Geometry(TypedDict):
    """A panel and the corner it reserves, as display/layout.h declares them."""

    width: int
    height: int
    corner: Corner


class Panel(Geometry):
    """A Geometry plus the two panel facts a frame cannot be packed without."""

    stride: int
    palette: list[int]


class Problem(list):
    """A list of human-readable failures, formatted for a build log."""

    def add(self, where: str, message: str) -> None:
        self.append(f"{where}: {message}")


def decode_pixels(pixels: bytes, width: int, height: int, stride: int) -> bytes:
    """Unpack I1 pixels, and complement them, giving the sprite the data was made from.

    zephyr/modules/lvgl/lvgl_display_mono.c reads bit `x` of row `y` as
    `(row[x / 8] >> (7 - (x % 8))) & 1`, so the leftmost pixel of a row is the
    most significant bit of its first byte. One output byte per pixel, 0 or 1,
    which is the representation the manifest hashes.

    The complement is the other half of what the generator does, and both halves
    exist for the same reason: the panel's pipeline shows a *set* source bit as a
    *dark* pixel (see `generate_artwork.pack_i1`, which cites the line in the glue
    that does it), so the committed bits are stored inverted and a lit sprite pixel
    is stored clear. Decoding therefore has to invert again to recover the sprite.

    Everything downstream — the digests, the lit bounding box, the reserved-corner
    check — is then in sprite space, which is the space the masters are drawn in, so
    none of it had to learn about the inversion.
    """
    out = bytearray(width * height)
    for y in range(height):
        row = pixels[y * stride:(y + 1) * stride]
        if len(row) < stride:
            raise ValueError(f"row {y} is {len(row)} bytes, stride is {stride}")
        for x in range(width):
            out[y * width + x] = 1 - ((row[x // 8] >> (7 - (x % 8))) & 1)
    return bytes(out)


def pixel_digest(pixels: bytes) -> str:
    return hashlib.sha256(pixels).hexdigest()


_PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
# What the masters are, and the only form this decoder reads: the one Pillow
# writes for a mode "1" image, which is the mode the generator accepts.
_MASTER_FORM = "1-bit greyscale, non-interlaced"


def _paeth(left: int, above: int, upper_left: int) -> int:
    estimate = left + above - upper_left
    to_left, to_above, to_upper_left = (abs(estimate - left), abs(estimate - above),
                                       abs(estimate - upper_left))
    if to_left <= to_above and to_left <= to_upper_left:
        return left
    if to_above <= to_upper_left:
        return above
    return upper_left


def decode_master_png(data: bytes) -> tuple[bytes, int, int]:
    """One committed master PNG as one byte per pixel, 0 or 1, row-major.

    The same representation `decode_pixels()` produces for the emitted data and the
    same one the manifest hashes, so a master and the C generated from it can be
    compared without going through an image library.

    Standard library only — `zlib` for the compressed image data, `struct` for the
    chunk headers — because this runs at configure time in a build container with
    nothing else. The masters are the simplest PNG that exists (bit depth 1,
    colour type 0, no interlace: 128 pixels in 16 bytes, 32 rows), so this is a
    chunk walk, PNG's five row filters and a bit unpack, not a general decoder.
    Anything else is refused rather than half-read, and the message says what the
    masters have to be.
    """
    if data[:len(_PNG_SIGNATURE)] != _PNG_SIGNATURE:
        raise ValueError("is not a PNG")
    offset = len(_PNG_SIGNATURE)
    header = None
    compressed = bytearray()
    while offset + 8 <= len(data):
        length, kind = struct.unpack(">I4s", data[offset:offset + 8])
        body = data[offset + 8:offset + 8 + length]
        if len(body) != length:
            raise ValueError(f"chunk {kind.decode('latin-1')} is truncated")
        offset += 12 + length
        if kind == b"IHDR":
            header = struct.unpack(">IIBBBBB", body)
        elif kind == b"IDAT":
            compressed += body
        elif kind == b"IEND":
            break
    if header is None:
        raise ValueError("has no IHDR")
    width, height, depth, colour, compression, filter_method, interlace = header
    if (depth, colour, interlace) != (1, 0, 0):
        raise ValueError(f"is {depth}-bit colour type {colour}, interlace {interlace}; "
                         f"the masters have to be {_MASTER_FORM}")
    if compression != 0 or filter_method != 0:
        raise ValueError(f"uses compression {compression} / filter method {filter_method}; "
                         f"PNG defines only 0 for both")
    if not compressed:
        raise ValueError("has no IDAT")

    try:
        raw = zlib.decompress(bytes(compressed))
    except zlib.error as exc:
        raise ValueError(f"has image data that does not decompress: {exc}") from None

    stride = (width + 7) // 8
    if len(raw) != (stride + 1) * height:
        raise ValueError(f"holds {len(raw)} bytes of image data, a {width}x{height} "
                         f"1-bit frame needs {(stride + 1) * height}")

    rows = bytearray(stride * height)
    for y in range(height):
        start = y * (stride + 1)
        filter_type = raw[start]
        line = raw[start + 1:start + 1 + stride]
        above = rows[(y - 1) * stride:y * stride] if y else bytes(stride)
        row = bytearray(stride)
        for index, value in enumerate(line):
            left = row[index - 1] if index else 0
            up = above[index]
            upper_left = above[index - 1] if index else 0
            if filter_type == 0:
                row[index] = value
            elif filter_type == 1:
                row[index] = (value + left) & 0xFF
            elif filter_type == 2:
                row[index] = (value + up) & 0xFF
            elif filter_type == 3:
                row[index] = (value + (left + up) // 2) & 0xFF
            elif filter_type == 4:
                row[index] = (value + _paeth(left, up, upper_left)) & 0xFF
            else:
                raise ValueError(f"row {y}: filter type {filter_type} is not a PNG filter")
        rows[y * stride:(y + 1) * stride] = row

    pixels = bytearray(width * height)
    for y in range(height):
        row = rows[y * stride:(y + 1) * stride]
        for x in range(width):
            pixels[y * width + x] = (row[x // 8] >> (7 - (x % 8))) & 1
    return bytes(pixels), width, height


def clear_corner(pixels: bytes | bytearray, width: int, corner: Corner) -> bytearray:
    """The pixels with the reserved corner zeroed — the picture the generator packs.

    The generator clears the frame *before* it measures anything, so the manifest's
    digest is a digest of this, not of the master as drawn.
    """
    cleared = bytearray(pixels)
    for y in range(corner["y"], corner["y"] + corner["height"]):
        start = y * width + corner["x"]
        cleared[start:start + corner["width"]] = bytes(corner["width"])
    return cleared


def verify_masters(problems: Problem, pieces: dict, art_dir: Path, panel: Panel,
                   corner: Corner) -> None:
    """Check every committed master against the digest the manifest recorded.

    Each frame's `master` names a PNG beside the manifest, and its `pixels_sha256`
    is the digest of that PNG's pixels after the corner is cleared. Decoding the
    masters here is the only thing in a build that reads them at all: without it a
    master edited without a regenerate leaves data that still verifies against
    itself, and the change surfaces as a picture on a panel that does not match the
    file the author edited.
    """
    width, height = panel["width"], panel["height"]
    for name in sorted(pieces):
        piece = pieces[name]
        if not isinstance(piece, dict):
            continue
        for index, frame in enumerate(piece.get("frames") or []):
            if not isinstance(frame, dict) or "master" not in frame:
                problems.add(f"{name}.c", f"frame {index}: the manifest names no master")
                continue
            master = art_dir / frame["master"]
            where = _display(master)
            try:
                pixels, got_width, got_height = decode_master_png(master.read_bytes())
            except FileNotFoundError:
                problems.add(where, "is named by the manifest but is not there")
                continue
            except OSError as exc:
                problems.add(where, f"cannot be read: {exc}")
                continue
            except ValueError as exc:
                problems.add(where, f"cannot be decoded: {exc}")
                continue

            if (got_width, got_height) != (width, height):
                problems.add(where, f"is {got_width}x{got_height}, the panel is "
                                    f"{width}x{height}")
                continue
            got = pixel_digest(bytes(clear_corner(pixels, width, corner)))
            want = frame.get("pixels_sha256")
            if got != want:
                problems.add(where, f"hashes to {got[:16]}... once the reserved corner is "
                                    f"cleared, but the manifest records "
                                    f"{str(want)[:16]}... for frame {index} of {name}: the "
                                    f"master changed after the data was generated, so the "
                                    f"picture on the panel would not be this file")


def lit_in_corner(pixels: bytes, width: int, corner: Corner) -> tuple[int, int] | None:
    """The first lit pixel inside the reserved corner, in panel coordinates.

    `pixels` is one byte per pixel, row-major — the same representation the digest
    is taken over, so this reads the picture the panel would draw rather than the
    bits of an encoded row.
    """
    for y in range(corner["y"], corner["y"] + corner["height"]):
        for x in range(corner["x"], corner["x"] + corner["width"]):
            if pixels[y * width + x]:
                return x, y
    return None


def read_geometry(layout: Path = LAYOUT_H) -> tuple[Geometry, Corner]:
    """The panel size and reserved corner exactly as display/layout.h declares them.

    `width`/`height` are the panel's, `corner` is the reserved corner's, in the
    same shape the manifest records — so the caller compares two dictionaries
    that came from two files and no arithmetic sits between them.

    This is the second reader of that header (generate_artwork.read_panel() is the
    first), and it exists because the two files are committed separately: the
    manifest records what the generator cleared the data with, and nothing else
    in a build reads `layout.h` for the corner. Without this comparison, moving
    TEMPER_CORNER_* and not regenerating would leave a build re-verifying the old
    rectangle and passing, with Artwork inside the region the panel now reserves.
    Standard library only, like the rest of this file: a regex over the object-like
    #defines, no C preprocessor and no compiler.
    """
    try:
        text = layout.read_text()
    except OSError as exc:
        raise GeometryError(f"cannot be read: {exc}") from None

    defines = {match.group("name"): int(match.group("value"))
               for match in _DEFINE_RE.finditer(text)}
    missing = [name for name in _GEOMETRY_DEFINES if name not in defines]
    if missing:
        raise GeometryError("does not declare " + ", ".join(missing))

    # The same six names _GEOMETRY_DEFINES lists, read into the shapes the rest of
    # this file annotates with.
    corner: Corner = {
        "x": defines["TEMPER_CORNER_X"],
        "y": defines["TEMPER_CORNER_Y"],
        "width": defines["TEMPER_CORNER_WIDTH"],
        "height": defines["TEMPER_CORNER_HEIGHT"],
    }
    panel: Geometry = {
        "width": defines["TEMPER_PANEL_WIDTH"],
        "height": defines["TEMPER_PANEL_HEIGHT"],
        "corner": corner,
    }
    return panel, corner


def describe_corner(corner: Corner) -> str:
    """A corner as one phrase, so a failure names the rectangle rather than four numbers."""
    return (f"x {corner['x']}..{corner['x'] + corner['width'] - 1}, "
            f"y {corner['y']}..{corner['y'] + corner['height'] - 1} "
            f"({corner['width']}x{corner['height']} at {corner['x']},{corner['y']})")


def verify_geometry(problems: Problem, manifest_panel: Panel,
                    manifest_corner: Corner, layout: Path) -> None:
    """Check that the committed data was cleared with today's corner, on today's panel."""
    try:
        panel, corner = read_geometry(layout)
    except GeometryError as exc:
        problems.add(_display(layout), str(exc))
        return

    if corner != manifest_corner:
        problems.add(_display(layout),
                     f"reserves the corner {describe_corner(corner)}, but the committed "
                     f"Artwork data was cleared with {describe_corner(manifest_corner)} "
                     f"as recorded in {ART_DIR.name}/manifest.json. The Artwork may be "
                     f"drawn over the region the panel now reserves, or cleared where it "
                     f"no longer is; regenerate the data so both describe the same rectangle")

    want = (manifest_panel.get("width"), manifest_panel.get("height"))
    got = (panel["width"], panel["height"])
    if got != want:
        problems.add(_display(layout),
                     f"declares a {got[0]}x{got[1]} panel, but the committed Artwork data "
                     f"is {want[0]}x{want[1]} as recorded in {ART_DIR.name}/manifest.json. "
                     f"Regenerate the data for the panel it is drawn on")


def _fields(body: str) -> dict[str, str]:
    return {name: value.strip() for name, value in _FIELD_RE.findall(body)}


def _number(value: str) -> int | None:
    value = value.strip()
    try:
        return int(value, 0)
    except ValueError:
        return None


def verify_timing(problems: Problem, name: str, piece: dict) -> None:
    """Check the two numbers the Status Screen builds an animation out of.

    `frame_count` is carried in a `uint8_t` and `frame_delay_ms` in a `uint16_t`
    (`display/artwork.h`), and `frame_count * frame_delay_ms` is the duration the
    Peripheral screen hands the graphics library for a multi-frame piece. A piece
    that broke either rule would draw something wrong in a way no per-pixel check
    can see — a still panel where a film should be — so the numbers are checked
    here, at the point every commit passes through.
    """
    where = f"{name}.c"
    if not isinstance(piece, dict):
        problems.add(where, "the manifest's entry is not an object")
        return

    count = piece.get("frame_count")
    delay = piece.get("frame_delay_ms")
    if isinstance(count, bool) or not isinstance(count, int):
        problems.add(where, f"frame_count is {count!r}, expected an integer")
        return
    if isinstance(delay, bool) or not isinstance(delay, int):
        problems.add(where, f"frame_delay_ms is {delay!r}, expected an integer")
        return
    if not 1 <= count <= UINT8_MAX:
        problems.add(where, f"frame_count is {count}, expected 1..{UINT8_MAX} "
                            f"(struct temper_artwork carries it in a uint8_t)")
    if not 0 <= delay <= UINT16_MAX:
        problems.add(where, f"frame_delay_ms is {delay}, expected 0..{UINT16_MAX} "
                            f"(struct temper_artwork carries it in a uint16_t)")
    if count > 1 and delay == 0:
        problems.add(where, f"frame_count is {count} but frame_delay_ms is 0: an animated "
                            f"piece has to declare a delay, and a zero-length animation "
                            f"is drawn as its last frame forever")


def verify_piece(
    problems: Problem,
    name: str,
    source: str,
    piece: dict,
    panel: Panel,
    corner: Corner,
    data_size: int,
    workdir: Path,
) -> None:
    """Check one Artwork's generated C against its manifest entry."""

    where = f"{name}.c"
    header = workdir / f"{name}.h"
    if not header.is_file():
        problems.add(where, f"missing {header.relative_to(REPO_ROOT)}")
    else:
        text = header.read_text()
        if "GENERATED" not in text:
            problems.add(where, "header does not say it is generated")
        if f"TEMPER_ART_{name.upper()}_FRAME_COUNT {piece['frame_count']}u" not in text:
            problems.add(where, "header's frame count disagrees with the manifest")
        if f"TEMPER_ART_{name.upper()}_FRAME_DELAY_MS {piece['frame_delay_ms']}u" not in text:
            problems.add(where, "header's frame delay disagrees with the manifest")

    arrays = {symbol: (int(count), bytes(int(v, 16) for v in _BYTE_RE.findall(body)))
              for symbol, count, body in _DATA_RE.findall(source)}
    descriptors = {symbol: _fields(body) for symbol, body in _DSC_RE.findall(source)}
    frame_arrays = {symbol: (int(count), [item.strip() for item in body.split(",") if item.strip()])
                    for symbol, count, body in _FRAMES_RE.findall(source)}

    expected_frames = piece["frame_count"]
    if len(piece["frames"]) != expected_frames:
        problems.add(where, "manifest's frame list disagrees with its frame count")

    width = panel["width"]
    height = panel["height"]
    stride = panel["stride"]
    palette = bytes(panel["palette"])

    if palette != PALETTE:
        problems.add(where, f"panel palette is {palette.hex()} in the manifest, "
                            f"expected {PALETTE.hex()}")

    for index, frame in enumerate(piece["frames"]):
        expected_symbol = f"temper_art_{name}_frame{index}"
        data_symbol = f"{expected_symbol}_data"

        if data_symbol not in arrays:
            problems.add(where, f"frame {index}: no {data_symbol} array")
            continue
        declared_size, data = arrays[data_symbol]
        if declared_size != data_size:
            problems.add(where, f"frame {index}: {data_symbol} declares {declared_size} bytes, "
                                f"the format needs {data_size}")
        if len(data) != data_size:
            problems.add(where, f"frame {index}: {data_symbol} holds {len(data)} bytes, "
                                f"the format needs {data_size}")
            continue

        if data[:len(PALETTE)] != palette:
            problems.add(where, f"frame {index}: palette is {data[:len(PALETTE)].hex()}, "
                                f"expected {palette.hex()}")
        pixels = data[len(PALETTE):]
        # Bits past the last pixel of a row are not drawn by the flush path, so a
        # non-zero one means the row was packed from the wrong offset.
        leftover = width % 8
        if leftover:
            mask = (1 << (8 - leftover)) - 1
            for y in range(height):
                row = pixels[y * stride:(y + 1) * stride]
                if row and (row[len(row) - 1] & mask):
                    problems.add(where, f"frame {index}: row {y} sets bits past the last pixel")
                    break

        if expected_symbol not in descriptors:
            problems.add(where, f"frame {index}: no {expected_symbol} descriptor")
            continue
        fields = descriptors[expected_symbol]
        expected = {
            "header.magic": IMAGE_HEADER_MAGIC,
            "header.cf": COLOR_FORMAT_I1,
            "header.flags": 0,
            "header.w": width,
            "header.h": height,
            "header.stride": stride,
            "header.reserved_2": 0,
            "data_size": data_size,
        }
        for field, want in expected.items():
            if field not in fields:
                problems.add(where, f"frame {index}: descriptor has no .{field}")
                continue
            got = _number(fields[field])
            if got != want:
                problems.add(where, f"frame {index}: descriptor .{field} is "
                                    f"{fields[field]}, expected {want}")
        if fields.get("data", "").strip() != data_symbol:
            problems.add(where, f"frame {index}: descriptor points at "
                                f"{fields.get('data', 'nothing')}, expected {data_symbol}")

        decoded = decode_pixels(pixels, width, height, stride)

        # The reserved corner belongs to the Peripheral half's own status strip.
        # The generator clears it out of every frame, so a lit pixel here means the
        # committed data is not what the generator produced — the overlap the
        # "Artwork never overlaps the reserved corner" criterion forbids.
        intruding = lit_in_corner(decoded, width, corner)
        if intruding is not None:
            problems.add(where, f"frame {index}: pixel {intruding} is lit inside the reserved "
                                f"corner {corner}; the Artwork must not use that region")

        got = pixel_digest(decoded)
        want = frame["pixels_sha256"]
        if got != want:
            problems.add(where, f"frame {index}: pixels hash to {got[:16]}..., but "
                                f"{frame['master']} hashes to {want[:16]}... "
                                f"(the committed data does not decode back to its source)")

    # The frame array, and the single selection object every piece file defines.
    array_symbol = f"temper_art_{name}_frames"
    if array_symbol not in frame_arrays:
        problems.add(where, f"no {array_symbol} pointer array")
    else:
        count, items = frame_arrays[array_symbol]
        if count != expected_frames:
            problems.add(where, f"{array_symbol} declares {count} frames, expected "
                                f"{expected_frames}")
        wanted = [f"&temper_art_{name}_frame{i}" for i in range(expected_frames)]
        if items != wanted:
            problems.add(where, f"{array_symbol} lists {items}, expected {wanted}")

    if piece.get("intrudes_reserved_corner") is not False:
        problems.add(where, f"intrudes_reserved_corner is "
                            f"{piece.get('intrudes_reserved_corner')!r}, expected False: the "
                            f"generator clears the corner before packing")

    match = _SELECTED_RE.search(source)
    if not match:
        problems.add(where, "does not define the selected `temper_artwork`")
    else:
        fields = _fields(match.group(1))
        if fields.get("frames", "").strip() != array_symbol:
            problems.add(where, f"temper_artwork.frames is {fields.get('frames')}, "
                                f"expected {array_symbol}")
        if _number(fields.get("frame_count", "")) != expected_frames:
            problems.add(where, f"temper_artwork.frame_count is "
                                f"{fields.get('frame_count')}, expected {expected_frames}")
        if _number(fields.get("frame_delay_ms", "")) != piece["frame_delay_ms"]:
            problems.add(where, f"temper_artwork.frame_delay_ms is "
                                f"{fields.get('frame_delay_ms')}, expected "
                                f"{piece['frame_delay_ms']}")


def _display(path: Path) -> str:
    """A path as short as possible: relative to the repository when it is inside it."""
    try:
        return str(path.resolve().relative_to(REPO_ROOT))
    except ValueError:
        return str(path)


def verify(manifest_path: Path = ART_DIR / "manifest.json",
           workdir: Path = OUT_DIR,
           layout_path: Path = LAYOUT_H) -> Problem:
    """Return every disagreement between the committed data and its manifest."""

    problems = Problem()

    try:
        manifest = json.loads(manifest_path.read_text())
    except FileNotFoundError:
        problems.add(_display(manifest_path), "missing")
        return problems
    except json.JSONDecodeError as exc:
        problems.add(_display(manifest_path), f"is not valid JSON: {exc}")
        return problems

    try:
        panel = manifest["panel"]
        palette = bytes(panel["palette"])
        corner = manifest["reserved_corner"]
        data_size = int(manifest["data_size"])
        pieces = manifest["pieces"]
    except (KeyError, TypeError, ValueError) as exc:
        problems.add(_display(manifest_path), f"does not describe the panel: {exc!r}")
        return problems

    # The corner and panel in the manifest are the ones the generator worked with.
    # What the panel reserves *now* is display/layout.h's business, and this is the
    # only place the two are compared.
    verify_geometry(problems, panel, corner, layout_path)

    expected_size = len(palette) + int(panel["stride"]) * int(panel["height"])
    if data_size != expected_size:
        problems.add(_display(manifest_path),
                     f"data_size is {data_size}, a {panel['width']}x{panel['height']} "
                     f"I1 frame is {expected_size} bytes")

    committed = sorted(path.stem for path in workdir.glob("*.c"))
    missing = sorted(set(pieces) - set(committed))
    stray = sorted(set(committed) - set(pieces))
    for name in missing:
        problems.add(f"{name}.c", "named by the manifest but not present")
    for name in stray:
        problems.add(f"{name}.c", "present but not described by the manifest "
                                  "(regenerate the Artwork data)")

    for name in sorted(pieces):
        verify_timing(problems, name, pieces[name])

    # The masters sit beside the manifest that names them, so the manifest's own
    # directory is the art directory — no third path to pass in and get wrong.
    verify_masters(problems, pieces, manifest_path.parent, panel, corner)

    for name in sorted(pieces):
        path = workdir / f"{name}.c"
        if not path.is_file():
            continue
        verify_piece(problems, name, path.read_text(), pieces[name], panel, corner, data_size,
                     workdir)

    return problems


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--manifest", type=Path, default=ART_DIR / "manifest.json",
                        help="the manifest describing the committed data")
    parser.add_argument("--out", type=Path, default=OUT_DIR,
                        help="the directory holding the committed Artwork data")
    parser.add_argument("--layout", type=Path, default=LAYOUT_H,
                        help="the header declaring the panel and the reserved corner")
    parser.add_argument("--quiet", action="store_true", help="print nothing on success")
    args = parser.parse_args(argv)

    problems = verify(args.manifest, args.out, args.layout)
    if problems:
        print(f"artwork: the committed Artwork data in {_display(args.out)} "
              f"does not match {args.manifest.name}:", file=sys.stderr)
        for problem in problems:
            print(f"  {problem}", file=sys.stderr)
        print("artwork: regenerate it with scripts/artwork.sh and commit the result.",
              file=sys.stderr)
        return 1

    if not args.quiet:
        try:
            count = len(json.loads(args.manifest.read_text())["pieces"])
        except (OSError, KeyError, json.JSONDecodeError):
            count = 0
        print(f"artwork: {count} Artwork(s) verified against {args.manifest.name}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
