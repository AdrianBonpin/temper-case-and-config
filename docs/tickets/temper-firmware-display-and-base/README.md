# Temper firmware: owned display stack on the ZMK fork

**Spec:** docs/superpowers/specs/2026-11-29-temper-firmware-display-and-base.md
**Baseline:** 3bf377ed24df7868821a6ef1c1fe6e3f72b695cf
**Branch:** feat/display-and-firmware-base
**Spec issue:** https://github.com/AdrianBonpin/temper-case-and-config/issues/2

## Graph

| Ticket | Blocked by | Delivers |
| --- | --- | --- |
| 01 Build on the new base | — | The keyboard compiles and flashes against the pinned newer base, with the retired display modules and dead LED-strip overlays gone. Panel stays dark. |
| 02 One keymap and one geometry source | — | The editor reports one honest Keymap and one Physical Layout; the tri-layer and modifier-adaptive behaviours work; four Reserved Layer slots exist. |
| 03 Builds happen when firmware changes | — | Only worthwhile builds start: path-filtered pushes, tags, single-building pull requests, superseded runs cancelled. |
| 04 Diagram cannot go stale | 02, 03 | The published Keymap diagram is generated from the live Keymap during the build. |
| 05 Panel shows something of ours | 01 | The Central half draws its own layer name — the smallest complete path through the display stack. |
| 06 Central status panel | 05 | Battery with Segmented Fill and percentage, Charging Indicator, connection mode and profile, layer name — live. |
| 07 Peripheral artwork | 06 | The Peripheral half draws a chosen Artwork with its own battery in a reserved corner, with generation verified by decode. |
| 08 All four artworks | 07 | Dog, chocolate bar, rose and night-sky splash selectable; animated pieces loop on their own timing. |
| 09 Repository describes itself | 04, 08, 10 | Docs and README describe the new base, board identifier, trigger policy, and the load-bearing Reserved Layer slots. |
| 10 Shield configuration applies | — | The settings the shield records actually reach the firmware: sleep, Bluetooth limits, debounce and power behaviour are delivered instead of sitting in a file no build reads. |

## Notes

- **Initial frontier:** 01, 02, 03.
- **Serialising edge:** 07 waits for 06 not for a functional reason but because both compose the same
  Status Screen set and add files to the same widget area; running them concurrently in separate
  worktrees would collide at merge.
- Ticket 01 is the gate. The pinned base has never been built on the branch being consumed, so a
  failure there stops the work rather than being worked around.
- **User story 32** (default branch renamed to `prod`) was satisfied during planning, before these
  tickets existed. The default branch is already `prod` and this branch already descends from it, so
  no ticket owns it.
