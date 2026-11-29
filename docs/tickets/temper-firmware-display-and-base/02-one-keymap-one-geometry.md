# 02: One keymap and one geometry source

**What to build:** The editor reports exactly one Keymap and one Physical Layout, and both match the
real board. The Shadowed Keymap is gone, the tri-layer and the modifier-adaptive behaviours actually
work when typed, four Reserved Layer slots exist for the editor to fill, and the duplicate geometry
metadata file is retired.

From the owner's perspective: opening the editor shows one honest picture of the keyboard, and typing
reaches the layers that were previously defined only in a file that never built.

**Type:** refactor

**Blocked by:** None (can start immediately)

**Seams:**
- **Studio device contract** — catches a Keymap and Physical Layout disagreeing, a wrong key count, a
  missing or unreachable unlock binding, and a wrong layer count. Misses the display entirely and does
  not prove the layers behave.
- **Physical typing test** — catches whether the tri-layer and modifier-adaptive behaviours actually
  work. Misses everything automatic and cannot be repeated identically.

- [ ] Exactly one keymap description exists in the tree; the Shadowed Keymap is deleted.
- [ ] Holding the number and navigation layers together reaches the function layer.
- [ ] The modifier-adaptive backspace behaviours behave as their names imply.
- [ ] Four Reserved Layer slots exist and the editor can create a layer in any of them.
- [ ] The Reserved Layer slots are still declared as reserved layers — not deleted, not converted into
      empty ordinary layers.
- [ ] The editor reports exactly one Physical Layout matching the real board, with the expected key
      count and rotations.
- [ ] The duplicate geometry metadata file is deleted and nothing consumed it.
- [ ] The Studio unlock binding remains present and reachable, and a secured request succeeds once
      unlocked and is refused before unlocking.
- [ ] Both halves, flashed together, type correctly on every layer.

**Tracker:** https://github.com/AdrianBonpin/temper-case-and-config/issues/4
**Tracker state:** in_progress
**Status:** in_progress
