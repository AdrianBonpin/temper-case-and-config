#!/usr/bin/env python3
"""Turn the owner's glyph sheets into firmware sprites and their metrics.

    python3 scripts/marks/build_marks.py            # writes display/marks/marks.{c,h}

Every glyph is sliced from the owner's own pixels, trimmed to its ink, stored rotated
90 degrees clockwise (the panel is mounted on its side) and complemented (the panel
shows a set source bit as a dark pixel). The row comments in the output show each
glyph the way it reads on the panel, so a byte and its comment are always two views of
the same shape.

Two thresholds, deliberately, because they answer different questions:

  PIXEL_THRESHOLD   decides which pixels are part of the glyph, and is low so an
                    antialiased edge survives.
  STRONG_THRESHOLD  decides where the glyph's ink really ends, and is high so a single
                    faint row cannot move it. Aligning by the crop box instead is what
                    made '0' float a pixel above its neighbours.

Slicing refuses to run when a band is too tall to be one glyph. A merged band does not
crash, it produces a plausible-looking wrong glyph — an 'S' that is really 'ST' — so
the check is a hard error rather than a warning.
"""
from PIL import Image, ImageDraw, ImageFont
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
DL = pathlib.Path("/Users/adrianbonpin/Downloads")     # where the owner's sheets live
OUT_C = ROOT / "boards/shields/temper/display/marks/marks.c"
OUT_H = ROOT / "boards/shields/temper/display/marks/marks.h"

PIXEL_THRESHOLD = 45
STRONG_THRESHOLD = 110
SHEET_THRESHOLD = 45

# sheet -> the letters it carries, once each, touching nothing
LETTER_SHEETS = [("a-h.jpg", "ABCDEFGH"), ("i-q.jpg", "IJKLMNOPQ")]
# letters whose sheet could not be split, exported one file per letter
LETTER_FILES = "rstuvwxyz"
# Digits: one sheet per weight, each a single column of ten bands.
DIGIT_SHEETS = [("numbers-v2.png", "bold"), ("numbers.png", "regular")]
# The connection marks, one file per mark, each alone in frame.
MARKS = [
    ("ble-icon.png", "temper_mark_bt", "Bluetooth: a live link."),
    ("ble-pair-icon.png", "temper_mark_bt_pair", "Bluetooth: advertising for a pair."),
    ("ble-split-icon.png", "temper_mark_bt_split", "Searching for the other half."),
    ("usb-icon.png", "temper_mark_usb", "USB is the endpoint, trident only."),
    ("charging-icon.png", "temper_mark_charge", "USB is supplying power."),
    ("caps-icon.png", "temper_mark_caps", "Caps Lock is on."),
]

# The Charging Indicator, sliced from the owner's own mockup. It is the one mark that
# IS separable: it is alone at the right end of that sheet's value row, with clear
# space either side, unlike the connection marks which share their band.
CHARGE_SHEET = "ble-connecting-split.jpg"
CHARGE_BAND = (26, 45)


def load(name):
    return Image.open(DL / name).convert("L")


def ink_box(im, thr):
    xs, ys = [], []
    for x in range(im.width):
        for y in range(im.height):
            if im.getpixel((x, y)) > thr:
                xs.append(x)
                ys.append(y)
    if not xs:
        return None
    return (min(xs), min(ys), max(xs), max(ys))


def trim(im, thr):
    bb = ink_box(im, thr)
    return im.crop((bb[0], bb[1], bb[2] + 1, bb[3] + 1))


def bands_of(im, thr):
    """Contiguous runs of rows that contain ink."""
    rows = [y for y in range(im.height)
            if any(im.getpixel((x, y)) > thr for x in range(im.width))]
    out, cur = [], None
    for y in rows:
        if cur is None:
            cur = [y, y]
        elif y <= cur[1] + 1:
            cur[1] = y
        else:
            out.append(tuple(cur))
            cur = [y, y]
    if cur:
        out.append(tuple(cur))
    return out


def pad_to_cell(g, cell):
    """Centre a trimmed glyph in a fixed-width cell.

    The owner drew every digit in a 4 px cell; trimming to ink made "1" three pixels wide,
    so a reading containing a 1 was laid out against a different width than one without.
    The cell is the design, the ink is what happens to be lit.
    """
    if g["w"] >= cell:
        return g
    pad_left = (cell - g["w"]) // 2
    out = Image.new("L", (cell, g["img"].height), 0)
    out.paste(g["img"], (pad_left, 0))
    g["img"] = out
    g["w"] = cell
    return g


def glyph_entry(panel_img):
    """A trimmed panel-oriented glyph plus the two numbers the layout needs."""
    core = trim(panel_img, PIXEL_THRESHOLD)
    strong = ink_box(core, STRONG_THRESHOLD)
    return {
        "img": core,                       # as it reads on the panel
        "w": core.width,                   # advance along the string
        "h": core.height,
        "foot": strong[3] if strong else core.height - 1,   # baseline distance
    }


# --------------------------------------------------------------------- digits
DIGITS = {"bold": {}, "regular": {}}
for _fname, _weight in DIGIT_SHEETS:
    _im = load(_fname)
    _bands = bands_of(_im, SHEET_THRESHOLD)
    if len(_bands) != 10:
        sys.exit(f"{_fname}: {len(_bands)} bands, want 10")
    for _i, (_y0, _y1) in enumerate(_bands):
        DIGITS[_weight][str(_i)] = pad_to_cell(
            glyph_entry(_im.crop((0, _y0, _im.width, _y1 + 1))), 4)

# -------------------------------------------------------------------- letters
LETTERS = {}
for sheet, letters in LETTER_SHEETS:
    im = load(sheet)
    bands = bands_of(im, SHEET_THRESHOLD)
    if len(bands) != len(letters):
        sys.exit(f"{sheet}: {len(bands)} bands for {len(letters)} letters")
    median = sorted(b[1] - b[0] + 1 for b in bands)[len(bands) // 2]
    for letter, (y0, y1) in zip(letters, reversed(bands)):   # reads bottom-to-top
        h = y1 - y0 + 1
        if h > median * 1.5:
            sys.exit(f"{sheet}: band {y0}..{y1} is {h} px against a median of {median}; "
                     f"that is two letters touching, not one")
        LETTERS[letter] = glyph_entry(im.crop((0, y0, im.width, y1 + 1)))

for ch in LETTER_FILES:
    LETTERS[ch.upper()] = glyph_entry(load(f"{ch}.png"))

# ------------------------------------------------------- charging indicator
def x_runs(im, y0, y1):
    cols = [x for x in range(im.width)
            if any(im.getpixel((x, y)) > PIXEL_THRESHOLD for y in range(y0, y1 + 1))]
    out, cur = [], None
    for x in cols:
        if cur is None:
            cur = [x, x]
        elif x <= cur[1] + 1:
            cur[1] = x
        else:
            out.append(tuple(cur))
            cur = [x, x]
    if cur:
        out.append(tuple(cur))
    return out


MARK_GLYPHS = []
for fname, symbol, doc in MARKS:
    g = glyph_entry(load(fname))
    g["symbol"] = symbol
    g["doc"] = doc
    MARK_GLYPHS.append(g)

# The dash that stands in for a reading the firmware cannot give: one pixel tall, as
# wide as the value face's '0', so it reads as a missing number rather than a zero.
# The dash is an 8-row cell like every digit, with the line three rows down, so it sits
# on the same baseline and reads as a missing digit rather than a floating mark.
DASH_W, DASH_H, DASH_ROW = 4, 8, 4
_dash = Image.new("L", (DASH_W, DASH_H), 0)
for _x in range(DASH_W):
    _dash.putpixel((_x, DASH_ROW), 255)
DASH = {"img": _dash, "w": DASH_W, "h": DASH_H}

missing = [c for c in "ABCDEFGHIJKLMNOPQRSTUVWXYZ" if c not in LETTERS]
if missing:
    sys.exit(f"missing letters: {''.join(missing)}")

# In panel orientation a letter is rotated, so its CAP HEIGHT runs across the slice
# (the slice's width) and its width runs along it (the slice's height). The layer name
# runs down the panel, so a letter's advance is the slice's HEIGHT and the cap height is
# the slice's WIDTH. Digits run across the panel, so theirs is the other way round -
# hence the two different table below. Getting this backwards is what the guard below
# is here to catch.
# One pixel of spread is the owner's antialiasing, and baseline alignment absorbs it;
# more than that means a glyph came from a different size and would sit wrong.
CAPS = {g["w"] for g in LETTERS.values()}
if max(CAPS) - min(CAPS) > 1:
    sys.exit(f"letter cap heights differ by more than a pixel: {sorted(CAPS)}")
for g in LETTERS.values():
    g["adv"] = g["h"]
for w_ in ("bold", "regular"):
    for g in DIGITS[w_].values():
        g["adv"] = g["w"]


# ----------------------------------------------------------------------- emit
def to_fb(rows):
    """Panel orientation -> framebuffer: the panel is the framebuffer turned 90 CCW."""
    return ["".join(rows[len(rows) - 1 - y][x] for y in range(len(rows)))
            for x in range(len(rows[0]))]


def sprite(symbol, panel_img, doc):
    px = panel_img.load()
    rows = ["".join("#" if px[x, y] > PIXEL_THRESHOLD else "."
                    for x in range(panel_img.width)) for y in range(panel_img.height)]
    rows = to_fb(rows)
    h, w = len(rows), len(rows[0])
    stride = (w + 7) // 8
    body = ["    0x00, 0x00, 0x00, 0xff,", "    0xff, 0xff, 0xff, 0xff,", ""]
    for r in rows:
        vals = []
        for b in range(stride):
            v = 0
            for i in range(8):
                x = b * 8 + i
                if x < w and r[x] == '#':
                    v |= 1 << (7 - i)
            vals.append(f"0x{(~v) & 0xFF:02x}")
        body.append(f"    {', '.join(vals)}, /* {r} */")
    return (f"/* {doc} */\nstatic const uint8_t {symbol}_data[] = {{\n" + "\n".join(body) + "\n};\n\n"
            f"const lv_image_dsc_t {symbol} = {{\n"
            f"    .header.magic = LV_IMAGE_HEADER_MAGIC,\n"
            f"    .header.cf = LV_COLOR_FORMAT_I1,\n    .header.flags = 0,\n"
            f"    .header.w = {w},\n    .header.h = {h},\n    .header.stride = {stride},\n"
            f"    .header.reserved_2 = 0,\n    .data_size = 8 + {stride} * {h},\n"
            f"    .data = {symbol}_data,\n    .reserved = NULL,\n}};\n")


c_parts = ['/*\n * SPDX-License-Identifier: MIT\n *\n'
           ' * GENERATED by scripts/marks/build_marks.py from the owner\'s sheets.\n'
           ' * Do not edit.\n *\n'
           ' * Glyphs are stored rotated 90 degrees clockwise and complemented, so each\n'
           ' * row comment shows the glyph as it reads on the panel and the bytes beside\n'
           ' * it are that shape turned and inverted.\n */\n\n#include "marks.h"\n']
h_parts = ['/*\n * SPDX-License-Identifier: MIT\n *\n'
           ' * GENERATED by scripts/marks/build_marks.py. Do not edit.\n */\n\n'
           '#pragma once\n\n#include <lvgl.h>\n\n']

for weight in ("bold", "regular"):
    for i in range(10):
        sym = f"temper_digit_{weight}_{i}"
        g = DIGITS[weight][str(i)]
        c_parts.append(sprite(sym, g["img"], f"Digit {i}, {weight}."))
        h_parts.append(f"LV_IMAGE_DECLARE({sym});\n")
    h_parts.append("\n")
    syms = ", ".join(f"&temper_digit_{weight}_{i}" for i in range(10))
    c_parts.append(f"const lv_image_dsc_t *const temper_digit_{weight}[10] = {{ {syms} }};\n")
    c_parts.append(f"const uint8_t temper_digit_{weight}_advance[10] = {{ "
                   + ", ".join(str(DIGITS[weight][str(i)]["adv"]) for i in range(10)) + " };\n")
    c_parts.append(f"const uint8_t temper_digit_{weight}_foot[10] = {{ "
                   + ", ".join(str(DIGITS[weight][str(i)]["foot"]) for i in range(10)) + " };\n")
    c_parts.append(f"const uint8_t temper_digit_{weight}_ink[10] = {{ "
                   + ", ".join(str(DIGITS[weight][str(i)]["w"]) for i in range(10)) + " };\n")
    h_parts.append(f"extern const uint8_t temper_digit_{weight}_ink[10];\n")
    c_parts.append(f"const uint8_t temper_digit_{weight}_height[10] = {{ "
                   + ", ".join(str(DIGITS[weight][str(i)]["h"]) for i in range(10)) + " };\n\n")
    if weight == "regular":
        h_parts.append(
            "/* The value and the profile number are drawn in the same face, by the\n"
            " * owner's call. The alias names the intent at the call site. */\n"
            "#define temper_digit_value temper_digit_regular\n"
            "#define temper_digit_value_advance temper_digit_regular_advance\n"
            "#define temper_digit_value_foot temper_digit_regular_foot\n"
            "#define temper_digit_value_height temper_digit_regular_height\n"
            "#define temper_digit_value_ink temper_digit_regular_ink\n")
    h_parts.append(f"extern const lv_image_dsc_t *const temper_digit_{weight}[10];\n"
                   f"extern const uint8_t temper_digit_{weight}_advance[10];\n"
                   f"extern const uint8_t temper_digit_{weight}_foot[10];\n"
                   f"extern const uint8_t temper_digit_{weight}_height[10];\n\n")

for letter in "ABCDEFGHIJKLMNOPQRSTUVWXYZ":
    sym = f"temper_letter_{letter.lower()}"
    c_parts.append(sprite(sym, LETTERS[letter]["img"], f"Letter {letter}."))
    h_parts.append(f"LV_IMAGE_DECLARE({sym});\n")
h_parts.append("\n")
syms = ", ".join(f"&temper_letter_{c.lower()}" for c in "ABCDEFGHIJKLMNOPQRSTUVWXYZ")
c_parts.append(f"const lv_image_dsc_t *const temper_letter[26] = {{ {syms} }};\n")
c_parts.append("const uint8_t temper_letter_advance[26] = { "
               + ", ".join(str(LETTERS[c]["adv"]) for c in "ABCDEFGHIJKLMNOPQRSTUVWXYZ") + " };\n")
c_parts.append("const uint8_t temper_letter_foot[26] = { "
               + ", ".join(str(LETTERS[c]["foot"]) for c in "ABCDEFGHIJKLMNOPQRSTUVWXYZ") + " };\n")
h_parts.append("extern const lv_image_dsc_t *const temper_letter[26];\n"
               "extern const uint8_t temper_letter_advance[26];\n"
               "extern const uint8_t temper_letter_foot[26];\n")

for g in MARK_GLYPHS:
    c_parts.append(sprite(g["symbol"], g["img"], g["doc"]))
    h_parts.append(f"LV_IMAGE_DECLARE({g['symbol']});\n")

c_parts.append(sprite("temper_mark_dash", DASH["img"],
                      "No reading: an 8-row cell with a 1 px line three rows down."))
h_parts.append("LV_IMAGE_DECLARE(temper_mark_dash);\n")
c_parts.append(f"const uint8_t temper_mark_dash_advance = {DASH_W};\n")
h_parts.append("extern const uint8_t temper_mark_dash_advance;\n")


OUT_C.parent.mkdir(parents=True, exist_ok=True)
OUT_C.write_text("\n".join(c_parts))
OUT_H.write_text("".join(h_parts))

print(f"wrote {OUT_C.relative_to(ROOT)} and {OUT_H.relative_to(ROOT)}")
print(f"  digits bold   advance {[DIGITS['bold'][str(i)]['w'] for i in range(10)]}")
print(f"  digits reg    advance {[DIGITS['regular'][str(i)]['w'] for i in range(10)]}")
print(f"  marks " + ", ".join(f"{g['symbol'].split('_')[-1]} {g['w']}x{g['h']}"
                              for g in MARK_GLYPHS))
print(f"  letters {len(LETTERS)}, cap {sorted(CAPS)}, advances "
      f"{[LETTERS[c]['adv'] for c in 'ABCDEFGHIJKLMNOPQRSTUVWXYZ']}")
