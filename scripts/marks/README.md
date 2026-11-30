# The connection states

What the panel shows for each connection state, and — which matters more — **which half
is able to know it**. Written down because two of these look symmetric and are not.

| State | Mark | Beside it | Condition | Half that can drive it |
| --- | --- | --- | --- | --- |
| USB | trident, no pin | — | endpoint is USB | Central |
| BLE connected | rune | profile digit | active profile is connected | Central |
| BLE pairing | rune + searching arc | profile digit | active profile is open (advertising) | Central |
| BLE idle | rune + searching arc | profile digit | bonded, not connected | Central |
| Split searching | rune + dashes | — | this half has no link to the other yet | **Peripheral only** |
| Split connected | plain rune | **no profile digit** | link to the other is up | **Peripheral only** |

## Why the split state is peripheral-only

`zmk_split_bt_peripheral_is_connected()` answers "is this half talking to its master",
and `zmk_split_peripheral_status_changed` is raised on the half that asks. Both exist
only on the **Peripheral** half (app/include/zmk/split/bluetooth/peripheral.h).

There is no counterpart on the Central: nothing in the fork's `zmk/split/central.h`
reports whether a peripheral is attached, and the per-peripheral connection state is
private to `app/src/split/bluetooth/central.c`. So on the Central half a split-searching
mark would have to be invented from something else — the peripheral's battery arriving
(`CONFIG_ZMK_SPLIT_BLE_CENTRAL_BATTERY_LEVEL_FETCHING`, currently off) is the only
signal available, and "no battery yet" is not the same fact as "not connected".

**Until that is settled, the split mark belongs on the Peripheral half's screen**, where
it is a fact rather than an inference.

## The Peripheral half's two states

The Peripheral half draws no profile digit at all — a profile is a Central-side concept, and
this half has none of its own. Its screen therefore uses the rune twice and nothing else:

- **searching** — rune + dashes, while it has not found its master;
- **connected** — the plain rune, with nothing beside it.

That is the whole of its connection display: two states, same 11 px slot, and the mark is
the only thing that changes.

## The profile digit

Shown for both BLE states, not just the connected one: while pairing, the digit is how
you know *which* profile you are pairing into. Regular weight (the value uses bold), the
same 7x9 glyphs from the owner's sheet.

## Idle has no mark of its own

The owner's set is four marks: trident, rune, rune + arc, rune + dashes. Two BLE states
(connected, pairing) and one split state use three of them, which leaves the
bonded-but-disconnected case sharing the searching mark — it is the honest choice, since
"not connected" is what both states have in common, but it does mean the panel cannot
distinguish "advertising for a pair" from "bonded and idle" unless a fifth mark is drawn.

## Asset status

| Asset | State |
| --- | --- |
| Digits 0-9, bold and regular | **done** — sliced, trimmed, metrics in `marks.c` |
| Letters A-Z | **done** — A-Q from `a-h`/`i-q`, R-Z from the individual files |
| Connection marks (4) | **blocked** — see below |
| Portrait rose 32x128 | **not supplied** |

`scripts/marks/build_marks.py` turns the owner's sheets into
`display/marks/marks.{c,h}`: one I1 sprite per glyph, plus `advance`, `foot` and
`height` tables. Run it from the repository root after any sheet changes.

Two things it enforces rather than hopes for: a band more than 1.5x the median height is
refused (that is two letters touching, and slicing it yields a plausible wrong glyph —
an `S` that is really `ST`), and letter cap heights must agree within a pixel.

Note the asymmetry in the metric tables, which is real and not an oversight: digits run
*across* the panel, so a digit's advance is its slice **width**; letters run *down* the
panel, so a letter's advance is its slice **height**, and its cap height is the width.

## Marks

The marks must come from sheets with **one mark per band, clear gutters, PNG**. Sheets
that carry a mark plus anything else (the rune plus its profile digit, the trident plus
its pin) cannot be split reliably: the JPEG ringing between them defeats both an empty
column and the widest-blank-run heuristic. The digits sheet worked because every glyph
had a clean gutter.
