#!/usr/bin/env bash
# artwork.sh — turn the Artwork masters into firmware image data, and verify it.
#
# The masters are the one-bit PNGs in boards/shields/temper/art/. The firmware
# form is the graphics library's I1 layout, one C file per Artwork, in
# boards/shields/temper/display/art/. This script is the only supported way to
# produce it, because the producing step is also the checking step: it re-reads
# the C it wrote, decodes the bytes the way the panel's flush path decodes them,
# and compares the result with the source sprite. A wrong stride, a shifted row
# or a flipped bit fails here, so the data cannot be committed as if it were
# fine.
#
# Usage:
#   scripts/artwork.sh            regenerate the committed data and manifest, then verify
#   scripts/artwork.sh --check    verify the committed data only (no image library,
#                                 no virtualenv; this is what the firmware build runs)
#
# Exit status is non-zero, with no manifest written, when the masters are not a
# usable Artwork set (a frame off the panel grid, a gap in the frame numbering, a
# piece with no entry in artwork.json), or when the emitted data does not decode
# back to its source.
#
# The generator's only dependency is Pillow, pinned in
# scripts/artwork/requirements.txt; a throwaway virtualenv is created unless
# ARTWORK_VENV points at a reusable one. That preamble is shared with
# scripts/keymap-diagram.sh and lives in scripts/python-env.sh.
set -euo pipefail

ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
ART=$ROOT/boards/shields/temper/art
OUT=$ROOT/boards/shields/temper/display/art
LAYOUT=$ROOT/boards/shields/temper/display/layout.h
CHECKER=$ROOT/scripts/artwork/check_generated.py
GENERATOR=$ROOT/scripts/artwork/generate_artwork.py
REQUIREMENTS=$ROOT/scripts/artwork/requirements.txt

TEMPER_LABEL=artwork
. "$ROOT/scripts/python-env.sh"

[ -f "$CHECKER" ] || die "missing $CHECKER"

# The verification half needs nothing but Python, so it runs either way, before
# and after a regenerate.
verify() {
    python3 "$CHECKER" --manifest "$ART/manifest.json" --out "$OUT" --layout "$LAYOUT"
}

case "${1:-}" in
    --check)
        [ -f "$ART/manifest.json" ] || die "missing $ART/manifest.json (run scripts/artwork.sh)"
        verify
        exit 0
        ;;
    '')
        ;;
    *)
        die "usage: scripts/artwork.sh [--check]"
        ;;
esac

for path in "$ART/artwork.json" "$LAYOUT" "$GENERATOR"; do
    [ -f "$path" ] || die "missing $path"
done

temper_venv "$REQUIREMENTS" "${ARTWORK_VENV:-}"

"$TEMPER_VENV/bin/python" "$GENERATOR" --art-dir "$ART" --out "$OUT" --layout "$LAYOUT"
verify
