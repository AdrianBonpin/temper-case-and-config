# Custom temper Config
![banner](assets/banner.jpg)

A custom config for the [temper](https://github.com/raeedcho/temper) by raeedcho: a 36-key split
wireless keyboard, built on a nice!nano. This repository holds the firmware configuration, the
custom case, and the display stack the keyboard draws with — the panel shows a status strip on the
**Central** half and a piece of Artwork on the **Peripheral** half, both written here rather than
taken from a module.

## Features

- **Split, wireless, 36 keys.** Both halves run ZMK and talk to each other over Bluetooth; the
  Central half owns USB and the Bluetooth links to the host.
- **ZMK Studio** on the Central half, including runtime layer and Binding editing. Four
  **Reserved Layers** are kept in the Keymap so Studio can add layers at runtime without a
  reflash: they are load-bearing, and deleting them removes that ability altogether.
- **An owned display stack.** No third-party display modules:
  - Central half — a status strip: battery as a **Segmented Fill** plus the percentage, a
    **Charging Indicator** beside it, the live connection (`USB`, or the Bluetooth rune with the
    profile number), and the active layer's name centred below.
  - Peripheral half — an **Artwork** filling the panel, with this half's own battery percentage and
    Charging Indicator in a cleared corner. Four pieces are available (`dog`, `chocolate`, `rose`,
    `night_sky`); which one a build carries is a build argument, and a piece with several frames
    steps them on its own timing.
  - The Charging Indicator means **USB is powering the keyboard**. The hardware has no charge-status
    pin, so it does not report charge current or completion.
- **A tri-layer** (navigation + numbers reaches the function layer) and modifier-adaptive
  backspace behaviours.
- **Sleep after ten minutes idle**, waking on a keypress, with the panel deliberately not blanking
  during short idle so the status strip is there when you look at it.
- **A generated Keymap picture.** `assets/temper_keymap.svg` is rendered from the live Keymap and
  the Physical Layout by CI, and the build fails if the committed picture disagrees.
- **A custom case** (below).

## Firmware dependencies

Every project a build fetches is pinned to a commit; none follows a branch. Three are declared in
[`config/west.yml`](config/west.yml), and the rest arrive through the first one's imported manifest
— and, beneath that, through Zephyr's own.

| Project | Pinned to | Provides |
| --- | --- | --- |
| [`danielsvane/zmk`](https://github.com/danielsvane/zmk), branch `customkeyboards` | commit `504adc5b46bec5c2387ebd6277e3b6c26ea11890` | The firmware base: ZMK with combos and runtime behaviour editing, on Zephyr 4.1 and LVGL 9.3 |
| `zephyr` (`zmkfirmware/zephyr`) | commit `10ba6d0cb38bc3d258775d27982f707599320085` | The RTOS |
| `zmk-studio-messages` (`danielsvane/zmk-studio-messages`) | commit `d06625ce4a13e72d949f987b765145acafd9e15b` | The ZMK Studio protocol messages |

The first is the base. Its own `app/west.yml` is imported and supplies `lvgl` and `hal_stm32` (both
by commit there) plus whatever `zephyr`'s manifest pulls in. It leaves `zephyr` and
`zmk-studio-messages` on branches — `v4.1.0+zmk-fixes`, which looks like a version and is in fact
the default branch of `zmkfirmware/zephyr`, and `customkeyboards` — so `config/west.yml` names both
and pins them to commits: a project named in the importing manifest overrides the imported one.
[`AGENTS.md`](AGENTS.md) explains why those two entries repeat the fork's `clone-depth` and module
blocklist, and what to check when the base moves.

The **display stack is not a dependency**: it lives in
[`boards/shields/temper/display/`](boards/shields/temper/display). The two display modules this
repository used to depend on are gone, and the reason is recorded in
[ADR 0002](docs/adr/0002-own-the-display-stack.md); the reason for the fork itself is in
[ADR 0001](docs/adr/0001-build-firmware-on-the-zmk-fork.md).

## Flashing: flash both halves together

**Both halves must be flashed together, from the same build.** A split whose halves run different
firmware is not supported: it misbehaves in ways that look like hardware faults — dropped keys,
one half not connecting, the wrong layer showing — and re-pairing does not fix it. Flash both,
every time.

### Where the firmware comes from

- **Current build:** open the newest successful run of the *Build ZMK firmware* workflow and
  download the `firmware` artifact. It holds three files:

  | File | Goes on |
  | --- | --- |
  | `LEFT Temper Wireless nice_nano.uf2` | The left half — the **Central** half, which owns USB and the host link |
  | `RIGHT Temper Wireless nice_nano.uf2` | The right half — the **Peripheral** half |
  | `RESET Temper Wireless nice_nano.uf2` | Either half, only to clear stored settings (below) |

- **Previous release:** tag [`v1.0.0`](https://github.com/AdrianBonpin/temper-case-and-config/releases/tag/v1.0.0)
  carries the same three images built on the older firmware base, named
  `LEFT.Temper.Wireless.NNv2.uf2`, `RIGHT.Temper.Wireless.NNv2.uf2` and
  `RESET.Temper.Wireless.NNv2.uf2`. That release is published and still downloadable. It is not
  protected against its assets being replaced — GitHub reports immutability as off for this
  repository — so if rolling back matters to you, keep your own copy of the three files.

### The procedure

1. Download and unzip the `firmware` artifact (or the release assets).
2. Put the **left** half into bootloader mode: double-click its reset button. It appears to your
   computer as a USB storage device.
3. Copy `LEFT Temper Wireless nice_nano.uf2` to the root of that device. The half unmounts itself,
   restarts and runs the new firmware.
4. Repeat with the **right** half and `RIGHT Temper Wireless nice_nano.uf2`.
5. Test over USB first — plug the left half in and type. Only the Central half sends keystrokes
   over USB or advertises over Bluetooth; the Peripheral half's keys reach the host through it, so
   the right half only shows up once the two halves have paired.
6. To pair over Bluetooth, hold the `Esc` key (the `CTL` layer) and use its Bluetooth keys:
   `BT_SEL 0`, `BT_SEL 1` or `BT_SEL 2` to pick a host profile, `BT_CLR` to clear the bond stored
   on the selected profile. Then pair from the host.
7. For Studio, hold `Esc` and press the `studio_unlock` key (first key of the `CTL` layer, also
   present on `NAV`); Studio cannot make secured requests without it.

Flashing one half takes a few seconds, and the halves do not have to be flashed at the same moment
— only *from the same build*.

### What survives a flash

A normal firmware flash does not touch the settings partition. Bluetooth bonds and any Studio edits
you have saved live there and survive, so a reflash does not mean re-pairing. The keyboard's
Bluetooth name is set in configuration and stays `RanTemper`; changing the firmware base changes the
device identity the image is built for, not that name.

## When a flash goes wrong

A bad flash is an inconvenience, not a brick. The microcontroller's bootloader is reachable over USB
whatever is on the chip: **double-click the reset button and copy a good `.uf2`**. Nothing in
firmware can lock that out. There are three levels of recovery, cheapest first.

1. **Reflash the current firmware.** Download the `firmware` artifact from the last good run and
   flash both halves. This fixes a mismatched pair, an interrupted flash, and a half flashed with
   the wrong file.
2. **Fall back to `v1.0.0`.** If the current firmware is the problem, flash
   `LEFT.Temper.Wireless.NNv2.uf2` and `RIGHT.Temper.Wireless.NNv2.uf2` from the `v1.0.0` release —
   **both halves**, because a `v1.0.0` half and a current half are mismatched firmware. Do not mix
   the two sets. Rolling forward again is the same operation with the current artifact.
3. **Clear stored settings.** If the keyboard boots but will not pair, or behaves as though it
   holds settings the firmware cannot interpret, flash `RESET Temper Wireless nice_nano.uf2` to
   **both** halves, then flash the normal images to both halves. Finally, forget the keyboard on
   the host and pair it again. This erases Bluetooth bonds, output selection and any saved Studio
   edits — it is the only step here that does. The reset image has Bluetooth disabled on purpose,
   so the halves will not pair with anything until the normal images are back.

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
the run's `keymap-diagram` artifact, so the artifact always matches the firmware built beside it.
The committed copy here is held to the same standard: the build fails if it disagrees with the
keymap, which is what stops this picture from going stale again. To regenerate it yourself:

```sh
./scripts/keymap-diagram.sh
```

## Working on this repository

[`AGENTS.md`](AGENTS.md) is the contributor guide: the firmware base and how to move its pin, the
board identifier and why the old one fails, what does and does not start a build, which
configuration file to edit, the Artwork pipeline, and the rules that keep the Reserved Layers and
the generated picture intact. [`GLOSSARY.md`](GLOSSARY.md) is the vocabulary, and it is normative.
