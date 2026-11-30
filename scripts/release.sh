#!/usr/bin/env bash
# release.sh — publish a firmware release whose files carry the version.
#
# The CI artifacts are named for the build ("LEFT Temper Wireless nice_nano.uf2"),
# which is right for a workflow and wrong for a folder full of downloads: three
# releases later every file is called the same thing. This renames them on the way
# out, so what lands in Releases is:
#
#     temper-left-v1.3.0.uf2
#     temper-right-v1.3.0.uf2
#     temper-reset-v1.3.0.uf2
#
# Usage:
#   scripts/release.sh v1.3.0              # newest successful tag run for that tag
#   scripts/release.sh v1.3.0 <run-id>     # a specific run
#   scripts/release.sh v1.3.0 rc          # mark the release as a pre-release
#
# The version is the tag, so the files and the tag can never disagree.
set -euo pipefail

TAG=${1:?"usage: $0 <tag> [run-id] [rc]"}
RUN=${2:-}
CHANNEL=${3:-}

ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
cd "$ROOT"

if [ -z "$RUN" ]; then
    RUN=$(gh run list --workflow "Build ZMK firmware" --event push --limit 40 \
        --json databaseId,headBranch,conclusion \
        --jq "[.[] | select(.headBranch == \"$TAG\" and .conclusion == \"success\")][0].databaseId")
    [ -n "$RUN" ] && [ "$RUN" != "null" ] || {
        echo "release: no successful run for tag $TAG" >&2
        exit 1
    }
fi

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

echo "release: $TAG from run $RUN"
gh run download "$RUN" -D "$WORK" -q

# The artifacts carry the matrix entry's name; map each to a half.
declare -A HALF=(["LEFT"]="left" ["RIGHT"]="right" ["RESET"]="reset")
made=()
for f in "$WORK"/firmware/*.uf2; do
    base=$(basename "$f")
    for key in "${!HALF[@]}"; do
        case "$base" in
        "$key"*)
            out="$WORK/temper-${HALF[$key]}-${TAG}.uf2"
            cp "$f" "$out"
            made+=("$out")
            ;;
        esac
    done
done

[ ${#made[@]} -eq 3 ] || {
    echo "release: expected three firmware files, mapped ${#made[@]}" >&2
    ls -l "$WORK"/firmware >&2
    exit 1
}

ARGS=(--title "Temper firmware $TAG" --notes "See the tag message.")
[ "$CHANNEL" = "rc" ] && ARGS+=(--prerelease)
[ "$CHANNEL" = "latest" ] && ARGS+=(--latest)

gh release create "$TAG" "${ARGS[@]}" "${made[@]}"
gh release view "$TAG" --json assets --jq '.assets[].name'
