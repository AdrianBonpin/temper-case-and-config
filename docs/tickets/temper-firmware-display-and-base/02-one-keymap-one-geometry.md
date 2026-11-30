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

- [x] Exactly one keymap description exists in the tree; the Shadowed Keymap is deleted.
- [ ] Holding the number and navigation layers together reaches the function layer.
- [ ] The modifier-adaptive backspace behaviours behave as their names imply.
- [ ] Four Reserved Layer slots exist and the editor can create a layer in any of them.
- [x] The Reserved Layer slots are still declared as reserved layers — not deleted, not converted into
      empty ordinary layers.
- [x] The editor reports exactly one Physical Layout matching the real board, with the expected key
      count and rotations.
- [x] The duplicate geometry metadata file is deleted and nothing consumed it.
- [ ] The Studio unlock binding remains present and reachable, and a secured request succeeds once
      unlocked and is refused before unlocking.
- [ ] Both halves, flashed together, type correctly on every layer.

**Deferred:** five criteria remain unticked. Each is a statement about what happens when a key is
pressed or the editor is attached, and no build can settle one of those; the mechanism each rests on
is recorded below, and on-device confirmation is the owner's (spec S4/S5).

- *Holding the number and navigation layers together reaches the function layer.* The mechanism is
  in the built devicetree: `conditional_layers` declares `if-layers <2 3>` / `then-layer <4>`, i.e.
  the navigation and number layers held together activate layer 4, which is `FUNC`. Whether a hand
  pressing both thumb keys reaches it is the physical typing test.
- *The modifier-adaptive backspace behaviours behave as their names imply.* Both morphs survive into
  the generated devicetree: `bspc_del` binds `&kp BACKSPACE` / `&kp DELETE` under
  `MOD_LSFT|MOD_RSFT`, and `super_bspc` binds `&kp BACKSPACE` / `&kp LG(BACKSPACE)` under the same
  mods, with `LG` encoding `MOD_LGUI` — the Decision D1 value. Each is bound on the NAV layer and
  reachable from BASE through `&lt 2`, so the behaviour is wired; that the keystroke it sends does
  what its name claims is a typing test against a real host.
- *Four Reserved Layer slots, editor can create a layer in any of them.* The ticket-controlled half is
  substantiated mechanically: four `status = "reserved"` nodes survive into the built devicetree, and
  the Central artifact's generated config has `CONFIG_ZMK_STUDIO=y` and
  `CONFIG_ZMK_KEYMAP_LAYER_REORDERING=y`, so `ZMK_KEYMAP_LAYERS_FOREACH` in `app/include/zmk/keymap.h`
  walks every child including reserved ones instead of only `status`-okay children. Runtime layer
  creation through the editor is not claimed.
- *Studio unlock, secured request succeeds once unlocked and is refused before unlocking.* Only the
  first half is verified: `&studio_unlock` is still bound at the `RC(0,0)` position of the MISC and NAV
  layers, both reachable from BASE by holding the `&lt 1` and `&lt 2` thumb keys. The secured-request
  half is hardware.
- *Both halves type correctly on every layer.* Hardware.

Criterion 6 was ticked on the built devicetree — one `zmk,physical-layout` node, 36
`key_physical_attrs`, the four thumb-key rotations intact, and `temper.dtsi` byte-identical to the
pre-merge tree. What the editor renders from that node belongs to the same device check as the two
items above.

**Decision D1 applied:** `super_bspc` generates `LG(BACKSPACE)` (`0x807002a`, implicit modifier
`0x08` = `MOD_LGUI`), not the Shadowed Keymap's `LA(BACKSPACE)`. This is the one deliberate deviation
from the shadowed file; `bspc_del` was adopted unchanged. Node names kept as-is.

**Tracker:** https://github.com/AdrianBonpin/temper-case-and-config/issues/4
**Tracker state:** done
**Status:** done
