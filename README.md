# Custom temper Config
![banner](assets/banner.jpg)

A custom config for the [temper](https://github.com/raeedcho/temper) by raeedcho: a 36-key split
wireless keyboard built on a nice!nano. This repository holds the firmware configuration, the custom
case, and the display stack the keyboard draws with.

The panel is a 128×32 SSD1306 held **portrait** — 32 px across, 128 down — and each half draws its
own screen: the **Central** half a status block, the **Peripheral** half a picture.

## The display

Both screens are written here, not taken from a module. Nothing is text: the panel cannot rotate a
glyph, so every character is a sprite sliced from the owner's own artwork and laid out by metre —
`scripts/marks/build_marks.py` produces them from the sheets, with each glyph's advance, ink extent
and baseline distance measured rather than guessed.

**Central half** — top to bottom: the connection mark (a Bluetooth rune when linked, the pairing mark
otherwise) with the profile number beside it; the battery percentage in bold digits; a bolt when USB
is supplying power; Caps Lock when the host turns it on; and the active layer's name, four letters
maximum, anchored at the bottom.

**Peripheral half** — the same status block at the top (this half's link to its master, its own
battery, the bolt), and the Artwork below. There is no profile number and no USB mark here: a
peripheral has neither.

A **Charging Indicator** means **USB is supplying power and nothing more**. The hardware has no
charge-status pin, so it cannot report charge current or completion, and nothing here claims it does.

### The Artwork

Five pieces ship. Which one a build carries is a build argument (`-DTEMPER_ARTWORK=<name>`), and
`chocolate` is the default. Every release also ships a second right-half image carrying **night_sky**,
the animated piece, so trying it is a download and a flash rather than a rebuild.

| rose | cat | chocolate | onigiri |
| :-: | :-: | :-: | :-: |
| ![rose](assets/oled/rose.png) | ![cat](assets/oled/cat.png) | ![chocolate](assets/oled/chocolate.png) | ![onigiri](assets/oled/onigiri.png) |
| static | static | static | static |

**night_sky** is the one animated piece — eight frames at 160 ms, with three stars twinkling and the
waves rippling along the shore while the craft, tree and horizon stay still:

![night_sky](assets/oled/night_sky.png)

Every piece is a one-bit PNG in [`boards/shields/temper/art/`](boards/shields/temper/art), and the
firmware data is generated from those masters — never hand-written. `scripts/artwork.sh` emits it and
verifies that every frame decodes back to the master it came from, so a wrong stride or a flipped bit
fails the build instead of reaching the panel. The picture owns the panel below the status block
(panel y 40–127); anything drawn above that is cropped, and the build says how much it removed.

## Features

- **Split, wireless, 36 keys.** Both halves run ZMK and talk over Bluetooth; the Central half owns
  USB and the host links.
- **ZMK Studio** on the Central half, including runtime layer and binding editing. Four **Reserved
  Layers** stay in the Keymap so Studio can add layers without a reflash — they are load-bearing, and
  deleting them removes that ability.
- **An owned display stack** — no third-party display modules. See above, and
  [ADR 0002](docs/adr/0002-own-the-display-stack.md) for why.
- **A dedicated function layer on one key** — hold the right thumb's outer key for F1-F12,
  PRINTSCREEN, SLCK and PAUSE_BREAK under the left hand — and modifier-adaptive backspace
  behaviours.
- **Sleep after ten minutes idle**, waking on a keypress, with the panel deliberately not blanking
  during short idle so the status is there when you look at it.
- **A generated Keymap picture.** `assets/temper_keymap.svg` is rendered from the live Keymap and the
  Physical Layout by CI, and the build fails if the committed picture disagrees.
- **A custom case** (below).

## Firmware dependencies

Every project a build fetches is pinned to a commit; none follows a branch. Three are declared in
[`config/west.yml`](config/west.yml), and the rest arrive through the first one's imported manifest —
and, beneath that, through Zephyr's own.

| Project | Pinned to | Provides |
| --- | --- | --- |
| [`danielsvane/zmk`](https://github.com/danielsvane/zmk), branch `customkeyboards` | commit `504adc5b46bec5c2387ebd6277e3b6c26ea11890` | The firmware base: ZMK with combos and runtime behaviour editing, on Zephyr 4.1 and LVGL 9.3 |
| `zephyr` (`zmkfirmware/zephyr`) | commit `10ba6d0cb38bc3d258775d27982f707599320085` | The RTOS |
| `zmk-studio-messages` (`danielsvane/zmk-studio-messages`) | commit `d06625ce4a13e72d949f987b765145acafd9e15b` | The ZMK Studio protocol messages |

The first is the base. Its own `app/west.yml` supplies `lvgl` and `hal_stm32` by commit plus whatever
`zephyr`'s manifest pulls in, but leaves `zephyr` and `zmk-studio-messages` on branches —
`v4.1.0+zmk-fixes`, which looks like a version and is in fact the default branch of
`zmkfirmware/zephyr`, and `customkeyboards` — so `config/west.yml` names both and pins them to
commits. [`AGENTS.md`](AGENTS.md) explains why those entries repeat the fork's `clone-depth` and
module blocklist, and what to check when the base moves.

The **display stack is not a dependency**: it lives in
[`boards/shields/temper/display/`](boards/shields/temper/display). The fork itself is
[ADR 0001](docs/adr/0001-build-firmware-on-the-zmk-fork.md).

## Flashing: flash both halves together

**Both halves must be flashed together, from the same build.** A split running mismatched firmware
misbehaves in ways that look like hardware faults — dropped keys, a half that will not connect, the
wrong layer showing — and re-pairing does not fix it.

### Where the firmware comes from

Take it from a [release](https://github.com/AdrianBonpin/temper-case-and-config/releases). Each
publishes four images named for the version:

| File | Goes on |
| --- | --- |
| `temper-left-vX.Y.Z.uf2` | The left half — the **Central** half, which owns USB and the host link |
| `temper-right-vX.Y.Z.uf2` | The right half — the **Peripheral** half, carrying the default `chocolate` Artwork |
| `temper-right-night-sky-vX.Y.Z.uf2` | The right half again, carrying the animated `night_sky` Artwork instead |
| `temper-reset-vX.Y.Z.uf2` | Either half, only to clear stored settings |

Take **one** of the two right-half images, never both: they are the same firmware with a different
picture, and the panel has one. `v1.5.2` is the current release. Unreleased builds are available as the `firmware` artifact of the
newest successful *Build ZMK firmware* run; those keep the workflow's own names
(`LEFT Temper Wireless nice_nano.uf2` and so on).

### The procedure

1. Download the images for the version you want: the left half, **one** right-half image, and the
   reset if you need it. Keep them together — a left and right from
   different versions are mismatched firmware.
2. Put the **left** half into bootloader mode: double-click its reset button. It appears as a USB
   storage device.
3. Copy `temper-left-vX.Y.Z.uf2` to the root of that device. The half unmounts, restarts and runs the
   new firmware.
4. Repeat with the **right** half and `temper-right-vX.Y.Z.uf2`.
5. Test over USB first — plug the left half in and type. Only the Central half sends keystrokes over
   USB or advertises over Bluetooth; the Peripheral's keys reach the host through it, so the right
   half only shows up once the two halves have paired.
6. To pair over Bluetooth, hold `Esc` (the `CTL` layer): `BT_SEL 0`, `BT_SEL 1` or `BT_SEL 2` picks a
   host profile, `BT_CLR` clears the bond stored on the selected profile. Then pair from the host.
7. For Studio, hold `Esc` and press `studio_unlock` (first key of `CTL`, also on `NAV`); Studio cannot
   make secured requests without it.

The halves do not have to be flashed at the same moment — only *from the same build*.

### What survives a flash

A normal flash does not touch the settings partition. Bluetooth bonds and saved Studio edits live
there and survive, so a reflash does not mean re-pairing. The keyboard's Bluetooth name is set in
configuration and stays `RanTemper`.

## When a flash goes wrong

A bad flash is an inconvenience, not a brick: the bootloader is reachable over USB whatever is on the
chip — **double-click reset and copy a good `.uf2`**. Nothing in firmware can lock that out. Three
levels of recovery, cheapest first.

1. **Reflash the same release.** Both halves. Fixes a mismatched pair, an interrupted flash, and a
   half flashed with the wrong file.
2. **Fall back to `v1.0.0`.** If the current firmware is the problem, flash both halves from
   [`v1.0.0`](https://github.com/AdrianBonpin/temper-case-and-config/releases/tag/v1.0.0) —
   **both**, because a `v1.0.0` half beside a current one is mismatched firmware. Do not mix the
   sets. Rolling forward again is the same operation backwards.
3. **Clear stored settings.** If it boots but will not pair, or behaves as though it holds settings
   the firmware cannot interpret, flash the `reset` image to **both** halves, then the normal images
   to both halves, then forget the keyboard on the host and pair again. This erases bonds, output
   selection and saved Studio edits — the only step here that does. The reset image has Bluetooth
   disabled on purpose, so the halves will not pair until the normal images are back.

## Custom Case (not finalized)
My [custom designed case](case/readme.md) built to fit my 350mah batteries along with a built-in tilt. If you wan't to know if your batteries can fit, I built mine for a `40mm x 20mm x 6mm +-2mm` [battery](https://shopee.ph/602040-Rechargeable-Battery-3.7v-Li-Ion-Po-Lithium-Polymer-Batteries-For-Voice-Recorder-speaker-i.561651.24615851427?xptdk=ac1c8929-03fb-49db-abe4-c38d420622f7).

It also comes with 2 versions for the top plate, one with a dedicated switch, and one with a cutout on the type-c port for any clearance issues.

I haven't tested the one with a switch yet since I don't have a printer ready, but I'll update this repo once I do.

![close](assets/close-up.jpg)

![left-close](assets/left.jpg)

![hero-left](assets/hero.jpg)

## Keymap

The picture below is generated, not drawn and not dated by hand. It is rendered from
[`config/temper.keymap`](config/temper.keymap) — the only keymap in this repository — against the
Physical Layout declared in [`boards/shields/temper/temper.dtsi`](boards/shields/temper/temper.dtsi),
using **caksoylar's** [keymap-drawer](https://github.com/caksoylar/keymap-drawer).

![keymap](assets/temper_keymap.svg)

Every layer is in the picture, `EXTRA_1` to `EXTRA_4` included. Those four are **Reserved Layers**:
they hold no bindings and exist so ZMK Studio can add layers at runtime without reflashing, so their
keys are drawn blank because they are blank. The [glossary](GLOSSARY.md) defines the vocabulary.

Every build re-renders this diagram from the keymap as it stands at that commit and publishes it as
the run's `keymap-diagram` artifact, so the artifact always matches the firmware built beside it. The
committed copy is held to the same standard: the build fails if it disagrees with the keymap. To
regenerate it yourself:

```sh
./scripts/keymap-diagram.sh
```

## Working on this repository

[`AGENTS.md`](AGENTS.md) is the contributor guide: the firmware base and how to move its pin, the
board identifier and why the old one fails, what does and does not start a build, which configuration
file to edit, the display and Artwork pipelines, and the rules that keep the Reserved Layers and the
generated picture intact. [`GLOSSARY.md`](GLOSSARY.md) is the vocabulary, and it is normative.
