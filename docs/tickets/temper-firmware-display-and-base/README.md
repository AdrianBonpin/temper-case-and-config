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

## Criteria left open

**30 of the criteria across these ten tickets are unticked, and every one of them is an observation**:
what a panel draws, what a cable does, what a key does under a fingertip, or what a reader concludes.
The rule applied is the spec's own — a passing build says the firmware compiles; it says nothing about
whether the display shows the right thing — and it was applied to findings rather than case by case,
which is why fourteen criteria ticked at integration are unticked now: six behavioural ones in tickets
02, 05 and 06, two layer-name ones in 05 and 06, and six panel observations in 06, 07 and 08.

| Ticket | 01 | 02 | 03 | 04 | 05 | 06 | 07 | 08 | 09 | 10 | Total |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| unticked | 1 | 4 | 0 | 0 | 3 | 7 | 7 | 6 | 1 | 1 | **30** |

Nothing machine-checkable is in that column. Each ticket records the mechanism evidence that does
exist beside its unticked criteria — the decoded subscription structs and status-screen symbol, the
unset `ZMK_DISPLAY_BLANK_ON_IDLE`, the animation duration read out of the disassembly, the corner
cleared in the emitted data — so what is open is the part a build cannot answer, not the part nobody
checked. The tri-layer that used to head that list is gone: ticket 02 records why its
`if-layers`/`then-layer` pairing could not work beside the function layer's own key, and what stands
in its place.
