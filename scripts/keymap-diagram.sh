#!/usr/bin/env bash
# keymap-diagram.sh — render the Keymap diagram from the live Keymap and Physical Layout.
#
# The picture the README shows is not edited by hand and is not allowed to drift:
# the Bindings come from config/temper.keymap and the geometry comes from the
# zmk,physical-layout node inside boards/shields/temper/temper.dtsi. Both are read at
# run time, so there is exactly one description of each. Nothing in this directory
# re-states a key position.
#
# Usage:
#   scripts/keymap-diagram.sh                # rewrite assets/temper_keymap.svg
#   scripts/keymap-diagram.sh /tmp/out.svg   # write elsewhere (what CI does, so it can
#                                            # diff against the committed copy)
#
# Exit status is non-zero, with no file written, when the diagram cannot be trusted:
# a source that will not parse, a layer whose Bindings and the layout's keys disagree,
# a Reserved Layer slot missing, a layer that disappears from the output, or an SVG
# that is empty or incomplete. See scripts/keymap_diagram.py for each check.
#
# Python needs to be >= 3.12 (keymap-drawer 0.23.0's floor). The dependency set is
# pinned in scripts/keymap-diagram-requirements.txt; a throwaway virtualenv is created
# unless KEYMAP_DIAGRAM_VENV points at a reusable one.
set -euo pipefail

ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
OUT=${1:-$ROOT/assets/temper_keymap.svg}

KEYMAP=$ROOT/config/temper.keymap
DTS=$ROOT/boards/shields/temper/temper.dtsi
CONFIG=$ROOT/scripts/keymap-diagram-config.yml
REQUIREMENTS=$ROOT/scripts/keymap-diagram-requirements.txt
GENERATOR=$ROOT/scripts/keymap_diagram.py

die() {
    printf 'keymap-diagram: %s\n' "$*" >&2
    exit 1
}

for path in "$KEYMAP" "$DTS" "$CONFIG" "$REQUIREMENTS" "$GENERATOR"; do
    [ -f "$path" ] || die "missing $path"
done

python3 -c 'import sys; sys.exit(0 if sys.version_info >= (3, 12) else 1)' ||
    die "python3 is $(python3 -V 2>&1), but keymap-drawer needs >= 3.12"

VENV=${KEYMAP_DIAGRAM_VENV:-}
if [ -z "$VENV" ]; then
    VENV=$(mktemp -d "${TMPDIR:-/tmp}/keymap-diagram-venv.XXXXXX")
    trap 'rm -rf "$VENV"' EXIT
fi

if [ ! -x "$VENV/bin/python" ]; then
    python3 -m venv "$VENV"
fi
if [ ! -x "$VENV/bin/keymap" ]; then
    "$VENV/bin/python" -m pip install --quiet --disable-pip-version-check -r "$REQUIREMENTS" ||
        die "could not install the pinned keymap-drawer set from $REQUIREMENTS"
fi

exec "$VENV/bin/python" "$GENERATOR" generate \
    --keymap "$KEYMAP" \
    --dts "$DTS" \
    --config "$CONFIG" \
    --out "$OUT"
