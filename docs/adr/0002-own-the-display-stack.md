# 0002: Own the display stack

**Status:** Accepted
**Date:** 2026-11-29

## Context

The keyboard's 128x32 OLED is driven by a third-party widget module that provides an animation, a
words-per-minute graph, a speedometer and layer names, plus a shield module that declares the
panel.

The widget module only works with the older graphics library. That single incompatibility is why
the firmware has been pinned to an old ZMK release. A community port to the new library exists as
an unmerged pull request on a stranger's fork, and the upstream author's own newer branch carries
it but is itself unmerged.

Meanwhile the display requirement turned out to be small. The animation was inherited, not
chosen. The words-per-minute graph and speedometer were switched off. What the owner actually
wants is battery, charging indicator, connection mode and Bluetooth profile on the central half,
and a piece of their own artwork on the peripheral half.

Investigation also showed that the panel is declared **twice**: once in this repository's shield,
once in the third-party shield, which disables the local one before declaring its own with
identical properties. Two of the three dependencies exist to provide a duplicate declaration and
someone else's animation.

## Decision

Remove both third-party display modules and implement the status screen and widgets in this
repository, against the graphics library's public display API.

The panel declaration returns to this repository's own shield, where it already existed.

## Consequences

**Easier.** Dependencies fall from three modules to one. Nothing about the display can break
because an upstream stranger pushed to a branch. The screen shows what was chosen for this board
rather than what came bundled. Artwork becomes a build-time choice.

**Harder.** The display code is ours to write and maintain. Drawing and animation against a
one-bit panel are fiddly, and the failure mode — a screen that draws one frame and then stops —
is not obvious from a successful build. Memory must be budgeted by hand against the
microcontroller's RAM alongside the split stack, Bluetooth and the editor; the design avoids the
large rotating canvas that the previous module needed, but a panel drawn from ordinary objects
still has to be shown to fit.

**Committed to.** The graphics library's display API as the interface, which means the display is
tied to the base's library version. The third-party animation, graph, speedometer and layer-name
widgets are gone unless rebuilt. Artwork must be authored as one-bit images, and a photographic
reference cannot be converted — it must be redrawn.
