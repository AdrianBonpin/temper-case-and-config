# 0001: Build the firmware against the ZMK fork

**Status:** Accepted
**Date:** 2026-11-29

## Context

The keyboard needs on-the-fly combo and behaviour editing. Upstream ZMK exposes layout, keymap
and behaviour *selection* over its editor protocol, but not combo creation or runtime behaviour
configuration.

A personal fork adds both: a combos subsystem, a runtime behaviour pool (hold-tap and sticky-key
kinds, twelve slots), and transport fixes. It exists only on a side branch, is roughly three
months old, is behind upstream by some twenty commits, and has **no recorded successful build**
on the branch in question.

Taking it means constraining the firmware to a fork maintained by one person. Not taking it means
giving up the feature that motivated the move.

Separately, the fork runs the newer Zephyr and graphics library, which the third-party display
module the keyboard currently uses does not support. So this decision also forces the display
work rather than merely permitting it.

## Decision

Build against a pinned commit of the fork's side branch, and pin every other dependency to an
immutable reference as well.

The fork's own manifest pulls its companion protocol definitions, so this repository adds no
entry for them.

Because the branch is unverified, the first build against it is treated as a gate rather than a
formality, and falling back to the previous upstream release is an accepted outcome.

## Consequences

**Easier.** Combo and runtime-behaviour editing become possible. Two of the three display
dependencies disappear. The firmware sits on a current Zephyr and graphics library, so the next
upstream release is a routine bump rather than a migration.

**Harder.** Upstream fixes reach this repository only when someone merges the fork forward, so
the pin is a maintenance debt with an owner of one. A regression in the fork is ours to diagnose.
The protocol extensions are fork-only, so any client that wants them must be built to match —
there is no upstream implementation to fall back on.

**Committed to.** The new board identifier scheme and the new board-overlay naming, permanently.
The display stack must be owned in this repository, because the module that currently provides it
cannot work on this base. Any future move back to upstream is a larger change than the move
forward was.
