# Temper firmware: owned display stack on the ZMK fork

**Baseline:** `3bf377ed24df7868821a6ef1c1fe6e3f72b695cf`
**Branch:** `feat/display-and-firmware-base`
**Date:** 2026-11-29

> **Superseded during implementation — two statements below, nothing else.** This is a planning
> record and its reasoning stands; two of its statements were disproven or outgrown while it was
> being built, and they are marked here rather than rewritten in place:
>
> - **Implementation Decisions → Base and build**, "this repository adds no entry for them — adding
>   one would conflict": **false.** A west entry of the same name in `config/west.yml` is an
>   *override*, not a conflict: this file's `projects:` are resolved before the `zmk` project's
>   import, and west silently drops the imported project of the same name. The repository now adds
>   two such entries — `zephyr` and `zmk-studio-messages`, the two the fork's manifest leaves on
>   branches — because a moving reference is not an acceptable pin. See `config/west.yml` and
>   "The two pins this repository applies itself" in `AGENTS.md`.
> - **Workflow**, pushes restricted to "the configuration directory, the shield directory, the build
>   matrix file, and the workflow itself": **extended.** The filter also carries `scripts/**`,
>   `assets/**` and `zephyr/**`, because the keymap-diagram drift check runs at the end of every
>   admitted run and compares the committed SVG byte for byte: without those three paths a push that
>   staled the picture, or changed the generator that draws it, started no run at all — which left
>   the check unable to fire for exactly the change it exists to catch. See "What starts a build, and
>   what does not" in `AGENTS.md`.

## Problem Statement

The Temper keyboard's firmware is stuck on an old ZMK release for one reason: its OLED
widgets come from a third-party module that only works with the older graphics library.
Every other part of the configuration has moved on, so the pin holds the whole firmware
back.

That pin has three costs. The keyboard cannot use the newer ZMK features that make
on-the-fly reconfiguration possible. The display shows an animation that was inherited from
someone else's module rather than anything chosen for this board, and at 128x32 it shows
almost nothing useful while you type. And the repository has accumulated duplicate files that
disagree with each other — two keymaps, a layout declared twice, two identical board
overlays — so it is genuinely unclear which file is in charge.

There is also no guard rail. Every push to any branch rebuilds firmware and stores it, PRs
build twice, and the README's keymap picture has already drifted out of date because nothing
regenerates it.

## Solution

Move the firmware to the newer ZMK base, and in doing so stop renting the display. The
keyboard gets a display stack written for this board: the central half shows a compact status
panel — battery with a percentage and a charging bolt, which connection is live and on which
Bluetooth profile, and the current layer — and the peripheral half shows a piece of art chosen
at build time, which may animate.

Three third-party display modules become zero. The panel that the adapter shield used to
declare was already declared identically in this repository; removing the adapter simply
brings that declaration back to life.

The inherited modules also hid two features worth having. They are adopted, the duplicates are
deleted, and the one file that must never be deleted — the reserved layer slots ZMK Studio
uses to add layers at runtime — is clearly identified as load-bearing.

Finally, the build policy becomes deliberate: firmware builds when firmware changes, on the
maintenance branch, on release tags, and on pull requests into it — never twice for the same
commit, and never because a case file was edited.

## User Stories

### Firmware base

1. As the keyboard's owner, I want the firmware to build against the newer ZMK base, so that I
   can use the on-the-fly combos and behaviour editing it enables.
2. As the owner, I want the base pinned to an exact commit, so that a build cannot silently
   change because a stranger pushed to a branch.
3. As the owner, I want a failed first build against the new base to be an obvious, early
   failure, so that I can fall back to the old base rather than discover problems at flash time.
4. As the owner, I want the undamaged behaviour I rely on today — split halves, Bluetooth
   profiles, sleep, debounce, the Studio unlock key — to keep working unchanged on the new base.
5. As a future maintainer, I want the board-specific leftovers of a feature this keyboard does
   not have to be gone rather than migrated, so that I am not maintaining code for hardware that
   is not present.

### Display

6. As the owner, I want the central half to show the battery percentage, so that I can decide
   whether to charge without reaching for a settings menu.
7. As the owner, I want the battery drawn as a proportional segmented icon as well as a number,
   so that I can read the level at a glance from across the desk.
8. As the owner, I want a charging indicator beside the percentage — not inside the battery icon
   — so that the battery level stays readable while the keyboard is plugged in.
9. As the owner, I want the indicator to mean "USB is powering the keyboard", so that I am not
   misled into thinking it reports charge current the hardware cannot measure.
10. As the owner, I want the screen to show whether the keyboard is on USB or Bluetooth, and
    which Bluetooth profile is active, so that I can tell where my keystrokes are going.
11. As the owner, I want the connection indicator to be text for USB and an icon for Bluetooth,
    so that both are legible rather than aspirational.
12. As the owner, I want the current layer name displayed prominently, so that I know which
    layer I am on before I type.
13. As the owner, I want the peripheral half to show its own battery plus artwork, so that both
    halves carry useful information.
14. As the owner, I want to choose which artwork a build ships by changing one setting, so that
    I can switch the look without editing drawing code.
15. As the owner, I want an artwork that has frames to animate by itself, so that an animated
    piece does not require extra configuration.
16. As the owner, I want several artworks available — a dog, a chocolate bar, a rose, and the
    night-sky splash from my previous keyboard — so that the display is mine rather than
    borrowed.
17. As the owner, I want the artwork to be monochrome and hand-adjusted rather than a shrunk
    photograph, so that it stays readable on a tiny one-bit panel.
18. As the owner, I want the display never to blank while the keyboard is idle, so that the
    status panel is there when I look at it.

### Keymap and layout

19. As the owner, I want the tri-layer to work — holding both the number and navigation layers
    reaching the function layer — so that I can reach function keys with two thumbs.
20. As the owner, I want the modified backspace behaviours that adapt to shift, so that deleting
    respects the modifier I am already holding.
21. As the owner, I want exactly one keymap file in the repository, so that I cannot edit the
    wrong one.
22. As the owner, I want my reserved layer slots kept, so that ZMK Studio can still add layers
    at runtime.
23. As the owner, I want the physical layout declared once, so that the editor and the drawing
    tool cannot disagree about where a key is.
24. As the owner, I want the keymap picture in the README regenerated automatically, so that it
    can never be out of date.
25. As the owner, I want an existing keyboard flashed with old firmware to be recoverable, so
    that a bad flash is an inconvenience rather than a brick.

### Builds and repository hygiene

26. As the owner, I want firmware to build on pushes to the maintenance branch, on release tags,
    on pull requests into that branch, and on demand, so that the artifact I need is always
    available.
27. As the owner, I want a push that touches only case models or documentation to skip the
    build, so that artifact storage is not filled with firmware identical to the last one.
28. As the owner, I want a pull request not to build twice, so that the run list means
    something.
29. As the owner, I want an in-progress build cancelled when a newer commit arrives, so that I
    am not waiting on a superseded result.
30. As the owner, I want every external dependency pinned to an immutable reference, so that a
    regression can be bisected.
31. As the owner, I want a single leftover dead file removed rather than documented, so that the
    next reader is not given a choice between two truths.
32. As the owner, I want the default branch named `prod`, matching the rest of my repositories,
    so that muscle memory and tooling do not fight me.

## Constraints & Non-Negotiables

- **The reserved layer slots must survive, and there must be four of them.** `EXTRA_1` through
  `EXTRA_4` carry
  `status = "reserved"`, which is the documented ZMK Studio mechanism for making extra layers
  available at runtime. Removing them removes Studio's ability to add layers at all.
- **No third-party display modules.** The display stack is owned in this repository. The
  dependency count must fall, not shift.
- **Every west project pinned to an immutable reference** — a tag or a commit SHA, never a
  branch name.
- **The board identifier must be `nice_nano//zmk`.** The old `nice_nano_v2` name does not exist
  on the new base, and the build workflow fails hard rather than degrading.
- **The board-specific overlays are deleted, not migrated.** They exist solely to declare an
  addressable LED strip and the SPI bus it needs, and this keyboard has no such strip. Deleting
  them also removes the new base's most dangerous silent failure — hardware-model naming means a
  misnamed overlay is ignored without warning — because there is no overlay left to misname. The
  shield's own feature list must stop advertising underglow at the same time.
- **Runtime RAM must fit.** The nice!nano runs the split stack, Bluetooth, ZMK Studio and the
  display simultaneously. Every display buffer is costed against that budget.
- **Charging shown is USB power present.** The hardware has no charge-status pin. The indicator
  must not imply more than it measures.
- **The existing Studio unlock path stays.** The keymap keeps a `studio_unlock` binding on a
  reachable layer, or the editor cannot make secured requests.
- Public repository; no secrets, credentials, or personal data enter the firmware.

## Boundaries

### In scope

- Moving the ZMK base and absorbing the breaking changes it brings: board identifier, board
  overlay naming, board-specific directory layout.
- Replacing the OLED stack with an owned status screen and widgets on both halves.
- The central status panel: battery, charging indicator, connection mode and Bluetooth profile,
  layer name.
- The peripheral panel: artwork plus its own battery, with build-time artwork selection.
- Authoring the artwork as one-bit sprites, with a reproducible conversion into firmware data.
- Deleting the shadowed keymap, the always-disabled duplicate panel declaration, the duplicate
  board overlay, and the all-configuration lines that no longer correspond to anything.
- Adopting the tri-layer and the modified-backspace behaviours from the shadowed keymap into the
  live one.
- Making the physical layout the single source of geometry, and retiring the duplicate metadata
  file.
- Generating the keymap diagram in CI.
- Workflow trigger policy, path filtering, concurrency, and pinning.
- Renaming the default branch to `prod`.
- A glossary and two architecture decision records, committed alongside this spec.

### Out of scope

- Any change to keyboard hardware, the case, or the bill of materials.
- Redesigning the keymap's actual key assignments. The layer structure and bindings move across
  unchanged apart from the adopted tri-layer and modifier behaviours.
- Combos and runtime behaviours in the firmware's own keymap. The base enables them; defining
  any is a later, separate activity.
- The ZMK Studio desktop client in any form. That work is split out and recorded separately.
- Local toolchain provisioning. Builds happen in CI; local builds remain an advanced path.
- Any change to the Studio protocol or the fork itself. The fork is consumed as-is and pinned.

### Sequencing

Two of the four threads are independent and can land in either order: the build policy and the
repository hygiene. The other two are ordered, because the change of base is what forces the
display work — the graphics library on the new base cannot run the retired display modules.

So the base migration lands first, verified by a single successful build with the display
temporarily absent or minimal. The display stack follows once that build is green. A failed first
build stops the work rather than being worked around, since the fallback is a different decision
about the base.

## Implementation Decisions

### Base and build

The firmware builds against a pinned commit of the fork whose value is combos and runtime
behaviour editing, on the newer Zephyr and graphics library. The fork's own manifest pulls its
companion message definitions, so this repository adds no entry for them — adding one would
conflict.

Three build entries remain, one per artifact: the two halves and the settings reset. All three
change board identifier from the retired name to the hardware-model form. The central half keeps
the snippet that exposes the Studio endpoint over USB.

Two byte-identical board-specific overlays exist, both declaring nothing but an addressable LED
strip, an SPI bus and the chosen node that wires them together. The keyboard has no LED strip, so
both are deleted and the shield stops advertising the feature.

This is not merely tidy. The new base resolves board-specific overlays through a hardware-model
naming scheme, and an overlay named for the old board is ignored silently — so keeping them would
have meant either maintaining a renamed copy of dead code or losing a feature to an invisible
failure.

### Display

The panel declaration returns to the shield's own description, where it already existed with
identical properties, and the shield that used to shadow it is no longer used.

The display stack is two different status screens, because the halves have different jobs.
Rather than one screen branching on role, each half's screen composes the widgets it needs:

- **Central**: a horizontal status strip. Battery icon with proportional segmented fill,
  percentage, and a charging bolt immediately to the right of the percentage. To the right, the
  connection indicator: a Bluetooth rune with the profile number, or the text `USB`. Below,
  centred and large, the layer name.
- **Peripheral**: artwork filling the panel, with the battery, percentage and charging bolt in a
  reserved bottom-right corner that artwork must not use.

Battery fill is segmented rather than solid, because a solid fill at high charge merges with the
outline and the icon stops reading as an icon. The charging bolt lives outside the battery for
the same reason: putting it inside obscures the level.

Connection uses text for USB and an icon for Bluetooth. This asymmetry is deliberate: the
Bluetooth rune survives at this size, the USB trident does not, and an illegible mark is worse
than a legible word.

Artwork is selected by a build-time setting, one choice per build. Selection is static; the
chosen piece may animate. Animated pieces declare their own frame count and frame delay as part
of their definition, so adding an animated piece requires no display-code change.

The set is four pieces:

| Piece | Frames | Frame delay | Notes |
| --- | --- | --- | --- |
| Dog | 8 | 125 ms | breathing plus a blink run |
| Chocolate bar | 4 | 180 ms | wrapper shimmer |
| Rose | 8 | 150 ms | slow sway, bloom anchored so only stem and leaf tips move |
| Night-sky splash | 1 | — | already pixel art; carried over from the previous keyboard |

Every frame is a fixed-size one-bit image, so the animated pieces cost a few kilobytes of flash
each and no runtime memory beyond the frame pointer being displayed.

The panel is composed from ordinary drawable objects for text and lines, with artwork supplied
as image descriptors pointing at constant data in flash. This deliberately avoids the square
canvas buffer that a rotated-canvas design requires, which at this panel size would cost sixteen
kilobytes of RAM — roughly a sixth of what is available, spent to rotate a picture that is already
drawn the right way up.

Artwork is stored as one-bit image data with a two-entry palette. Dimensions, stride and palette
follow the graphics library's own layout rules, and the generation step verifies that the
emitted data decodes back to the source sprite.

### Keymap and layout

The shadowed keymap is deleted. The live keymap gains the conditional-layer definition that
makes number and navigation together reach the function layer, and the modifier-adaptive
backspace behaviours.

The reserved layers are kept, and the reason is worth stating because they look like dead code.
A layer declared with a reserved status and no bindings is invisible to builds that do not
support runtime keymap editing — the layer-count macro walks only enabled nodes in that case. A
build with the editor enabled selects two options that change this: layer reordering, which makes
the macro walk every child including reserved ones, and keymap settings storage, which moves the
keymap into RAM so it can be written. So the same node costs nothing when the editor is off and
becomes a real, empty layer when it is on. There is no other supported mechanism, and this one is
already the cheapest possible: one line per slot.

Each reserved slot costs one layer of bindings in RAM when the editor is enabled — thirty-six
bindings, twelve bytes each. The keymap carries four slots — enough that someone else flashing
this firmware can add a symbols layer, a navigation variant, a game layer and one spare without
touching firmware — for about 1.7 kilobytes, well under one percent of the microcontroller's RAM.
A fifth slot would be one line and a few hundred more bytes, so the number is a default rather
than a constraint.

The physical layout declared in the shield is the single source of geometry. The standalone
metadata file that duplicates it is retired, because two descriptions of the same geometry is
how they drift.

The keymap diagram is produced in CI by keymap-drawer from the live keymap plus a small layout
configuration, so the README's picture is always the keymap's picture. keymap-drawer is chosen
because the current diagram was already produced by it, so the existing visual style is preserved
and the switch is invisible to a reader of the README.

### Configuration

Configuration lines referring to the retired display modules are removed. Graphics library
settings are expressed in the symbols that exist in the current library version; two settings
carried over from the previous version silently do nothing and are replaced. Display buffer
sizing is declared explicitly and checked against the RAM budget, since the default is not
self-evidently safe beside the split stack, Bluetooth and the editor.

### Workflow

A build runs on pushes to the maintenance branch restricted to the paths that affect firmware —
the configuration directory, the shield directory, the build matrix file, and the workflow itself
— and on tags matching a version pattern, so a release tag always produces an artifact. Pull
requests build only when their target is the maintenance branch, which removes the current
double-build of any branch that has one open. Manual dispatch remains available.

A concurrency group keyed on workflow and ref cancels a superseded run, so a force-push or a
rapid follow-up commit does not leave two builds racing. Both firmware and the generated diagram
are artifacts of a successful build.

### Repository

The default branch is renamed to `prod`. A glossary records the vocabulary this repository uses,
including the terms that must not be used. Two decision records capture the choices that are
hard to reverse: building on the fork, and owning the display stack.

## Testing Decisions

There is no test framework here and there will not be one: the repository is devicetree and
configuration. Verification therefore happens at observable seams — build artifacts and device
interfaces.

**E2E: NOT APPLICABLE.** This repository has no browser-facing interface. The end-to-end
candidate in this workspace is the Studio client, which is a separate effort.

### S1 — CI build matrix

The public interface is the set of firmware artifacts a successful build produces.

- **Catches**: devicetree syntax errors, invalid or misspelled configuration symbols, shield and
  module resolution failures, an invalid board identifier, RAM or flash overflow, and the
  underlying base not compiling at all.
- **Misses**: every runtime behaviour, all display output, and anything electrical.

### S2 — Keymap diagram render

The public interface is the diagram artifact generated from the live keymap.

- **Catches**: the README picture drifting from the keymap, malformed bindings the drawing tool
  cannot parse, and layer-count regressions.
- **Misses**: anything about execution. A diagram can be perfect while the firmware misbehaves.

### S3 — Studio device contract

The public interface is what the flashed device reports over USB: physical layout geometry,
keymap layers and bindings, and the behaviour list.

- **Catches**: layout and keymap disagreeing, a wrong key count, a missing or unreachable unlock
  binding, and a base that fails to register the protocol subsystems.
- **Misses**: the display entirely, key feel, and battery accuracy.

### S4 — On-device display inspection

The public interface is the panel as rendered on real hardware.

- **Catches**: status-panel layout regressions, artwork corruption, wrong stride or palette in
  generated image data, the wrong screen on the wrong half, and the panel failing to initialise.
- **Misses**: anything not visible, and battery-percentage accuracy.

### S5 — Physical typing test

The public interface is the assembled keyboard.

- **Catches**: layer and tri-layer behaviour, the modifier-adaptive behaviours, Bluetooth profile
  switching and pairing, split connectivity, sleep and wake, the Studio unlock binding, and
  battery drain.
- **Misses**: nothing that is visible only, but it is entirely manual and cannot be repeated
  identically.

### What makes a good check here

Judge behaviour from the artifact or the device, never from the repository's own claims about
itself. A passing build says the firmware compiles; it says nothing about whether the display
shows the right thing. A generated diagram says the keymap parses; it says nothing about whether
the layer reaches the key.

The first build against the new base is a **gate, not a formality** — the base has no successful
build recorded on the branch being consumed.

## Migration & Rollback

### Migration

Nothing persists across the base change that needs a data migration except the keyboard's own
Bluetooth bonds and saved Studio edits. Both live in the settings partition, which a normal
firmware flash does not erase.

Changing the board model changes the device identity the build is produced under, not the
keyboard's Bluetooth name, which is set explicitly in configuration and stays `RanTemper`.

### Rollback

Three independent levels:

1. **Firmware**: flash the previous `v1.0.0` artifact from the existing tag. The release is
   immutable and remains available.
2. **Branch**: revert this branch's commits as a unit, which restores the base pin, the display
   modules, the board identifier and the board overlays together. Reverting only the base pin is
   not a coherent state: the owned display stack targets the newer graphics library and the
   retired display modules are no longer referenced, so the two cannot be separated.
3. **Settings**: flash the settings-reset artifact, then re-pair. Required if a flash leaves
   stored edits the running firmware cannot interpret.

A bad flash is recoverable: the microcontroller accepts firmware over USB in bootloader mode
regardless of what is on it.

### Compatibility guarantee

Both halves must be flashed together. A split with mismatched firmware is not supported and will
misbehave in ways that look like hardware faults.

## Docs & Communication

| Document | Change | Consumer |
| --- | --- | --- |
| Repository guide for agents and contributors | Build workflow, trigger policy, dependency table, board identifier, and the display stack replace their current descriptions | Anyone contributing |
| README | Feature list reflects the owned display rather than the retired modules; keymap picture becomes a generated artifact | The public, and future me |
| Case documentation | Untouched | Builders |
| Glossary | New | Contributors and agents |
| Decision records | Two new files | Future readers asking "why is it like this" |
| Firmware release tag | A new tag after the first verified build | Anyone flashing |

No user-facing documentation exists outside this repository, so nothing else needs to change.

## Domain Model

### Glossary

`GLOSSARY.md` is created at the repository root. Terms established:

- **Keymap** — the single authoritative keymap description. _Avoid_: "keymap file" when meaning
  a copy.
- **Shadowed Keymap** — a keymap present in the tree but never built, because the build gives the
  configuration directory precedence. Scheduled for deletion. _Avoid_: "the shield keymap".
- **Reserved Layer** — a layer declared with no bindings and a reserved status, which makes a
  slot available for the editor to populate at runtime. Load-bearing. _Avoid_: "empty layer",
  "spare layer", "placeholder".
- **Binding** — a behaviour plus up to two parameters, which is what the editor edits. _Avoid_:
  "keycode" for a binding.
- **Keycode** — a single usage value; in this project it is only ever a parameter of a binding.
- **Physical Layout** — the geometry a keymap is rendered against, declared once in the shield.
- **Central** / **Peripheral** — the two halves. The central owns the USB and Bluetooth endpoints
  and the editor connection. _Avoid_: "master"/"slave", "main half".
- **Status Screen** — the single root the firmware draws, supplied per half.
- **Widget** — a self-contained drawable registered against firmware events. Code, not a device
  tree node. _Avoid_: calling it a devicetree widget; the panel is declared with a display
  binding, widgets are not.
- **Artwork** — the one-bit image set a build ships on the peripheral half.

### Flagged ambiguities

- **"Keymap generation"** — the phrase implies the keymap is generated. It is not. Resolved into
  two separate things: the *diagram* is generated in CI, and the *layout* is declared once. The
  keymap stays hand-written.
- **"Display widget"** — the graphics library has no such binding. The panel is selected through
  a display chosen node; widgets are plain code subscribed to events.

### Decision records

- `docs/adr/0001-build-firmware-on-the-zmk-fork.md`
- `docs/adr/0002-own-the-display-stack.md`

## Open Questions

| Question | Owner | Resolve by |
| --- | --- | --- |
| Does the pinned fork commit build the shield as expected? | Whoever runs the first CI build | Before any other firmware work merges |
| Does composing the panel from drawable objects fit within RAM alongside Studio and Bluetooth, given artwork lives in flash? | Implementation, verified by the first build's memory report | Before the display work merges |
| Does the full animated set — twenty-one frames across three pieces — fit the application partition alongside the firmware itself? | Implementation, confirmed by the first build's partition report | Before the display work merges |
| Does the dog artwork read as intended on the physical panel, at 0.91 inches? | Owner | After the first flash |
| Should the peripheral half fetch the central's battery, now that the base supports it? | Owner | Deliberately deferred — currently each half shows only its own |
| Which artwork ships by default? | Owner | At release tagging |
