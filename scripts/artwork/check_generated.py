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
  overlap back.

So a byte changed in the committed data — a wrong stride, a shifted row, a
flipped pixel, a truncated array — is a build failure rather than a corrupted
picture on the panel. What it cannot see is whether the *source* sprite is the
picture the owner wanted: that is the generator's round trip and, in the end,
the on-device inspection (spec S4).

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
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
ART_DIR = REPO_ROOT / "boards/shields/temper/art"
OUT_DIR = REPO_ROOT / "boards/shields/temper/display/art"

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


class Problem(list):
    """A list of human-readable failures, formatted for a build log."""

    def add(self, where: str, message: str) -> None:
        self.append(f"{where}: {message}")


def decode_pixels(pixels: bytes, width: int, height: int, stride: int) -> bytes:
    """Unpack I1 pixels the way the panel's flush path does.

    zephyr/modules/lvgl/lvgl_display_mono.c reads bit `x` of row `y` as
    `(row[x / 8] >> (7 - (x % 8))) & 1`, so the leftmost pixel of a row is the
    most significant bit of its first byte. One output byte per pixel, 0 or 1,
    which is the representation the manifest hashes.
    """
    out = bytearray(width * height)
    for y in range(height):
        row = pixels[y * stride:(y + 1) * stride]
        if len(row) < stride:
            raise ValueError(f"row {y} is {len(row)} bytes, stride is {stride}")
        for x in range(width):
            out[y * width + x] = (row[x // 8] >> (7 - (x % 8))) & 1
    return bytes(out)


def pixel_digest(pixels: bytes) -> str:
    return hashlib.sha256(pixels).hexdigest()


def lit_in_corner(pixels: bytes, width: int, corner: dict) -> tuple[int, int] | None:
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
    panel: dict,
    corner: dict,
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
           workdir: Path = OUT_DIR) -> Problem:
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
    parser.add_argument("--quiet", action="store_true", help="print nothing on success")
    args = parser.parse_args(argv)

    problems = verify(args.manifest, args.out)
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
