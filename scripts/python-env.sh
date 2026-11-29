#!/usr/bin/env bash
# python-env.sh — the virtualenv preamble the two generator scripts share.
#
# Sourced, never executed. `scripts/artwork.sh` and `scripts/keymap-diagram.sh` each
# run a generator against a pinned requirements file inside a throwaway virtualenv,
# and the eight steps of that (a Python floor, a temp directory, venv creation, the
# pinned install, the cleanup trap, and labelled failures) were copied between them.
# This is the one copy, so the two scripts differ only in the generator they run.
#
# The sourcing script sets TEMPER_LABEL to its own name first, so a failure still
# reads `artwork: …` or `keymap-diagram: …`:
#
#     TEMPER_LABEL=artwork
#     . "$ROOT/scripts/python-env.sh"
#     temper_venv "$REQUIREMENTS" "${ARTWORK_VENV:-}"
#     "$TEMPER_VENV/bin/python" "$GENERATOR" …
#
# `temper_venv` sets two variables rather than echoing a path, because it has to
# register a cleanup trap in the caller's shell: a command substitution would run it
# in a subshell and the temporary environment would outlive the script.

# Failures are the caller's, so they are prefixed with the caller's name.
die() {
    printf '%s: %s\n' "${TEMPER_LABEL:-python-env}" "$*" >&2
    exit 1
}

# temper_venv <requirements-file> [<reusable-dir>]
#
# Sets TEMPER_VENV to a virtualenv holding exactly <requirements-file>. With no
# <reusable-dir>, a temporary one is created and removed when the script exits; with
# one (ARTWORK_VENV, KEYMAP_DIAGRAM_VENV), it is reused across runs and reinstalled
# only when the pin moves — the requirements file's digest is the identity of the
# environment, so a moved pin cannot silently keep the old wheels.
temper_venv() {
    local requirements=${1:?usage: temper_venv <requirements-file> [<reusable-dir>]}
    local venv=${2:-}
    local stamp want

    [ -f "$requirements" ] || die "missing $requirements"

    # Both generators need 3.12: keymap-drawer 0.23.0 declares that floor, and the
    # Artwork generator is written to the same one so there is a single answer to
    # "which Python builds the committed data".
    python3 -c 'import sys; sys.exit(0 if sys.version_info >= (3, 12) else 1)' ||
        die "python3 is $(python3 -V 2>&1), but the generators need >= 3.12"

    if [ -z "$venv" ]; then
        venv=$(mktemp -d "${TMPDIR:-/tmp}/${TEMPER_LABEL:-python}-venv.XXXXXX") ||
            die "could not create a temporary directory for the virtualenv"
        # shellcheck disable=SC2064  # $venv is expanded now, on purpose
        trap "rm -rf '$venv'" EXIT
    fi

    if [ ! -x "$venv/bin/python" ]; then
        python3 -m venv "$venv" || die "could not create a virtualenv in $venv"
    fi

    want=$(python3 -c 'import hashlib, sys
print(hashlib.sha256(open(sys.argv[1], "rb").read()).hexdigest())' "$requirements") ||
        die "could not read $requirements"
    stamp=$venv/.temper-requirements
    if [ "$(cat "$stamp" 2>/dev/null)" != "$want" ]; then
        "$venv/bin/python" -m pip install --quiet --disable-pip-version-check -r "$requirements" ||
            die "could not install the pinned dependencies from $requirements"
        printf '%s\n' "$want" >"$stamp"
    fi

    TEMPER_VENV=$venv
}
