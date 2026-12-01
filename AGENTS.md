# AGENTS.md — working in temper-case-and-config

This repository is a **ZMK user configuration** for Temper: a 36-key split wireless keyboard
(a Chocofi-derived design on a nice!nano), its custom case, and the whole display stack the
keyboard draws with. It holds devicetree, Kconfig, YAML, the Keymap, one-bit artwork data and a
little C for the display. It has no build entry point of its own — the shield's `CMakeLists.txt`
is compiled by ZMK's build when a temper shield is selected — and no test suite. Firmware is built
by GitHub Actions and published as `.uf2` artifacts.

There are no unit tests and no linter. The build is the gate: four matrix entries must compile,
produce a `.uf2` each, and the Keymap diagram must match the committed picture. What a build
cannot say — whether a half sleeps, pairs, types or lights its panel — is checked on hardware.

Two documents are part of the design, not decoration:

- [`GLOSSARY.md`](GLOSSARY.md) — the vocabulary this project uses and the words it has retired.
  It is normative. **Central**/**Peripheral**, **Keymap**, **Reserved Layer**, **Segmented Fill**,
  **Charging Indicator**, **Artwork**, **Status Screen**, **Widget**, **Physical Layout**,
  **Binding**, **Keycode** all mean exactly what it says there.
- [`docs/adr/`](docs/adr) — why the firmware is built on a fork (`0001`) and why the display stack
  is owned here rather than rented from a module (`0002`). Read those instead of re-deriving the
  reasoning; this file only describes what follows from them.

## Facts at a glance

| Item | Value | Where it is recorded |
| --- | --- | --- |
| Firmware base | `danielsvane/zmk`, branch `customkeyboards`, pinned to commit `504adc5b46bec5c2387ebd6277e3b6c26ea11890` | `config/west.yml` |
| That base's Zephyr / graphics library | commit `10ba6d0cb38bc3d258775d27982f707599320085` (the fork's `v4.1.0+zmk-fixes` branch) / LVGL 9.3 | `config/west.yml`, which overrides the fork's branch pin |
| Build harness | `build-user-config.yml` from the **same** fork commit | `.github/workflows/build.yml` |
| Board identifier | `nice_nano//zmk` | `build.yaml` and every local build |
| Shields | `temper_left` (Central) and `temper_right` (Peripheral) here; `settings_reset` comes from the base | `boards/shields/temper/`, and `app/boards/shields/settings_reset` in the fork |
| Matrix entries | four: the Central half, the Peripheral half twice (default `chocolate` and the animated `night_sky`), and settings reset | `build.yaml` |
| Default branch | `prod` | the remote |
| Previous release | tag `v1.0.0`, three `.uf2` assets, published and still available | GitHub releases |
| Display | owned: two Status Screens, Widgets, I1 icon descriptors, Artwork data | `boards/shields/temper/display/` |
| Keymap diagram | generated, checked in CI, committed at `assets/temper_keymap.svg` | `scripts/keymap-diagram.sh` |

## The firmware base, and how to move the pin

The firmware builds against a pinned commit of a personal ZMK fork rather than an upstream
release, because the fork carries the combos subsystem and the runtime behaviour pool that make
on-the-fly configuration possible ([ADR 0001](docs/adr/0001-build-firmware-on-the-zmk-fork.md)).
The fork runs Zephyr 4.1 and LVGL 9.3, which is also what forced the display work: the retired
third-party display modules do not run on that graphics library.

`config/west.yml` declares **three** projects. One is `zmk`, the fork, at a commit; its own
`app/west.yml` is imported and is what supplies `lvgl` and `hal_stm32` (both by commit). The other
two are `zephyr` and `zmk-studio-messages`, which `config/west.yml` pins itself because the fork's
manifest leaves those two on **branches** — so no project this workspace resolves follows a moving
reference. Why those two entries look the way they do is under "The two pins this repository
applies itself" below.

An entry of the same name added to `config/west.yml` would **not** be rejected as a duplicate:
west resolves this file's `projects:` before the fork's import and silently drops the imported
project of the same name (`west/manifest.py`: `_add_project` adds nothing when the name is already
known; a duplicate name *within one file* is reported as a malformed manifest — `project name p
used twice in …`, against `west/manifest-schema.yml`). So an entry here is an *override*, and it
has to repeat the fork's `remote` and `path` exactly — change the `revision`, not the location.
Note that a `remote:` name has to be declared in the same file it is used in: west answers
`project … remote … is not defined` otherwise, which is why `config/west.yml` declares the
`zmkfirmware` remote beside the `danielsvane` one that only the `zephyr` entry uses.

### The pin lives in two places, and they must stay equal

1. `config/west.yml` → the `zmk` project's `revision`.
2. `.github/workflows/build.yml` → the `uses:` SHA of the reusable build workflow.

The harness ships in the same commit as the base, so keeping them equal is what stops the
workflow from drifting away from the firmware it builds. Check both in one command:

```sh
grep -n 'revision:' config/west.yml          # 504adc5b46bec5c2387ebd6277e3b6c26ea11890
grep -n 'uses:' .github/workflows/build.yml  # ...build-user-config.yml@504adc5b46bec5c2387ebd6277e3b6c26ea11890
```

### Bumping the pin

1. Pick a commit on the fork's `customkeyboards` branch and name it by its **full 40-character
   SHA**. Never a branch name: the branch has no CI of its own, so a branch pin means the
   firmware can change under a commit that did not.
2. Change `revision:` in `config/west.yml`.
3. Change the `uses:` SHA in `.github/workflows/build.yml` to the same commit.
4. Prove they are equal with the two `grep`s above, on the tree you are about to push.
5. **Re-read the new base's `app/west.yml`.** It is the authority for what this workspace fetches,
   and two of its entries are overridden here. If the new commit moved either branch
   (`v4.1.0+zmk-fixes`, `customkeyboards`), or changed the `zephyr` entry's `clone-depth` or the
   `name-blocklist`, the override in `config/west.yml` silently keeps the *old* tree: those pins
   win over the import by design, so a bump that does not update them pins Zephyr to the previous
   commit while the firmware moves. Carry the three revisions across in the same commit.
6. Build all four matrix entries — a pull request into `prod`, or a dispatch on your branch.
   Expect four `zmk.uf2` and **zero** `attempt to assign the value … to the undefined symbol`
   lines in the logs. An inert line is how a symbol that was renamed or removed on the new base
   shows up, and it is silent unless you look.
7. If the new base moved Zephyr or the graphics library, treat it as a migration rather than a
   bump. The panel sizing symbols in `boards/shields/temper/Kconfig.defconfig`
   (`LV_Z_VDB_SIZE`, `LV_Z_BITS_PER_PIXEL`, `LV_COLOR_DEPTH`, `LV_Z_MEM_POOL_SIZE`), the render
   settings in each half's `.conf`, and the display code are all written against one library
   version ([ADR 0002](docs/adr/0002-own-the-display-stack.md)). The `Memory region` and
   partition lines of the build log are where RAM and flash get checked.
8. Commit both files together — `config/west.yml` (three revisions), the workflow's `uses:`
   SHA, and nothing else — on a feature branch, then open a pull request into `prod`.

### The two pins this repository applies itself

The fork's imported manifest is what pins everything other than `zmk`, and **two** of its four
projects are pinned to a moving reference there:

| Project | The fork pins it to | What `config/west.yml` pins it to |
| --- | --- | --- |
| `zephyr` | `v4.1.0+zmk-fixes` — **not immutable.** That looks like a version and is a **branch**: the default branch of `zmkfirmware/zephyr`, with no tag of that name | `10ba6d0cb38bc3d258775d27982f707599320085` |
| `lvgl` | `f1db87ee98f1810328a8419572fa42a3b5f352ae` | not overridden: already a commit |
| `hal_stm32` | `4fcc3a3f32abe1c4cb76d9d1cef967728dd03908` | not overridden: already a commit |
| `zmk-studio-messages` | `customkeyboards` — **not immutable** | `d06625ce4a13e72d949f987b765145acafd9e15b` |

Those two commits are what each branch pointed at when the pin was taken. Without the entries a
later `west update` could have moved either of them — the RTOS included — without this repository
changing; with them, the importing manifest wins over the import, so such a move is a commit here.
The entries themselves, and the same reasoning beside them, are in `config/west.yml`.

> **An override replaces the whole project definition, not just its revision.** Every field the
> fork's entry carries has to be repeated. For `zephyr` that includes `clone-depth: 1` and the
> `import:` block that pulls in Zephyr's own module manifests; leave the block out and those
> projects are never resolved at all — verified on the same scratch workspace, where the module
> project that `zephyr`'s manifest declares disappeared from `west manifest --resolve` until the
> block was repeated.

The shape of the override — the blocklist abbreviated here because it has to match the fork's own
name for name, and duplicating seventeen names in two files is how the two drift apart:

```yaml
  remotes:
    # A `remote:` must be declared in the file that uses it, so the zephyr entry
    # below brings this one with it.
    - name: zmkfirmware
      url-base: https://github.com/zmkfirmware
  projects:
    - name: zephyr
      remote: zmkfirmware
      revision: 10ba6d0cb38bc3d258775d27982f707599320085   # a commit, not the branch
      path: zephyr
      clone-depth: 1
      import:
        name-blocklist: [ … the fork's 17 names, in its order … ]
    # No import in the fork's entry either, so the override needs none.
    - name: zmk-studio-messages
      remote: danielsvane
      revision: d06625ce4a13e72d949f987b765145acafd9e15b   # a commit, not the branch
      path: modules/msgs/zmk-studio-messages
```

Verified on this tree, in a manifest-only scratch workspace shaped like CI's `west init -l config`
(a wrapper manifest importing the fork's `app/west.yml`):

- `west manifest --validate` exits **0** — no duplicate-name error, no warning.
- `west manifest --resolve` yields **68** projects, one entry per name — and so does the same
  wrapper with the two override entries removed: the same 67 imported from the fork's manifest plus
  `zmk` itself, either way. The only difference between the two resolutions is the two revisions
  above (`v4.1.0+zmk-fixes` → commit, `customkeyboards` → commit); `clone-depth: 1`, the
  `zephyr` path and the blocklist's effect are unchanged, and none of the 17 excluded names appears
  in either resolution.
- `west update --narrow -o=--depth=1 zmk-studio-messages` fetches `d06625ce…` from GitHub and checks
  it out — the same fetch-by-revision path the `zephyr` entry takes.

**68 resolved is not 56 fetched, and both numbers are right.** A CI run reports 56 projects in its
West Update step, which reads like a contradiction of the 68 above and is not one. Twelve of the 68
resolve into Zephyr's `babblesim` group, and Zephyr's own `west.yml` carries
`group-filter: [-babblesim, -optional]`, so west does not fetch them unless they are asked for. The
`-optional` half of that line does nothing here: the fork's `app/west.yml` carries
`group-filter: [+optional]`, and west gives an importing manifest precedence over the manifest it
imports, so the optional modules stay active and the twelve that drop out are exactly the babblesim
ones. Measured on the same CI-shaped workspace, in one run: `west manifest --resolve` =
**68** projects, `west update` = **56** `=== updating` lines, and the twelve absent names are exactly
`babblesim_base`, the ten `babblesim_ext_*` projects and `bsim`. So the resolve count describes the
manifest and the fetch count describes the workspace; the build uses the second and neither is stale.

The local build helper cannot confirm any of that: it builds against a workspace whose manifest is
the fork's own `app/west.yml`, so `config/west.yml` is read by CI and by `west` on a fresh clone,
not by a local build. A real CI run is what proves this file.

## The board identifier: `nice_nano//zmk`

Zephyr 4.1's hardware model names a board, its revision and its ZMK variant. For this keyboard the
full form is `nice_nano@2.0.0//zmk` and the short form — taking the default revision — is
`nice_nano//zmk`. The base itself declares exactly that:

```yaml
# app/boards/nicekeyboards/nice_nano/nice_nano.zmk.yml
id: nice_nano//zmk
revisions:
  - "1.0.0"
  - "2.0.0"
default_revision: "2.0.0"
```

and `board.yml` alongside it declares the `zmk` variant with the `nrf52840` qualifier. So the two
slashes are not decoration: without the variant the build does not select ZMK's board
configuration.

The retired name `nice_nano_v2` **does not exist on this base**. It was a separate board
definition before the hardware-model change and it is neither aliased nor deprecated; Zephyr
simply cannot find it, so the build fails at configure time with

```
No board named 'nice_nano_v2' found.
```

and then `CMake Error … Invalid BOARD`, exit status 1 — before anything is compiled. There is no
fallback, no partial firmware and no silent degradation, which is the right failure: a wrong board
name must never produce an image. Reproduced on 2026-11-30 with:

```sh
west build -s app -d /tmp/probe -b nice_nano_v2 -p always -- \
  -DSHIELD=temper_left -DZMK_CONFIG=<repo>/config -DZMK_EXTRA_MODULES=<repo>
```

Apart from this explanation, the retired name must not appear anywhere — not in `build.yaml`,
not in a build command, not in another document.

## What starts a build, and what does not

`.github/workflows/build.yml` is the authority; this table is a reading of it. Each admitted run
builds all four matrix entries and stores a merged artifact, so a run is only admitted when it is
worth the storage.

| Event | Build? | Why |
| --- | --- | --- |
| Push to `prod` touching `config/**`, `boards/**`, `build.yaml`, `scripts/**`, `assets/**`, `zephyr/**` or `.github/workflows/build.yml` | Yes, once | `branches` and `paths` are ANDed; those are the paths that can reach the firmware or the diagram |
| Push to `prod` touching only `AGENTS.md`, `README.md`, `GLOSSARY.md`, `docs/**` or `case/**` | No | Not in `paths`: a document or a case model cannot change firmware or the picture |
| Push of any `v*` tag | Yes | A release must produce an artifact; `paths` is not evaluated for tag pushes |
| Push to any branch other than `prod` | No | `push.branches` is `prod` only, and `paths` cannot admit another branch |
| Pull request into `prod` | Yes, once | `pull_request.branches` matches the **base** branch, so the head branch's own push is filtered out and the commit is built exactly once |
| Pull request into any other branch | No | The target must be `prod` |
| A second push while a run is in flight on the same ref | Yes, and it **cancels** the older run | `concurrency` group `workflow + ref`, `cancel-in-progress: true` |
| Manual dispatch (`workflow_dispatch`) on any ref | Yes | The escape hatch when a change needs a run the filter would not admit |

A successful run publishes two artifacts:

- `firmware` — the merged archive, containing `LEFT Temper Wireless nice_nano.uf2`,
  `RIGHT Temper Wireless nice_nano.uf2` and `RESET Temper Wireless nice_nano.uf2`. The names come
  from `artifact-name` in `build.yaml`, so rename there if you need to.
- `keymap-diagram` — `temper_keymap.svg` rendered from the Keymap at that commit.

The same run also fails if the committed `assets/temper_keymap.svg` disagrees with the render.

The `paths` filter is the list of things that can change either artifact, and it is meant to stay
that way: `config/` (the Keymap and both halves' settings), `boards/` (the shield, its
`CMakeLists.txt` and every display source), `build.yaml`, `scripts/` (the diagram generator and the
Artwork generator), `assets/` (the committed picture the drift check compares against), `zephyr/`
(the module file that makes the shield part of the build) and the workflow itself. `scripts/` and
`assets/` are in the list for a reason that is easy to drop again by accident: the diagram check
runs at the end of every admitted run and compares the committed SVG byte for byte, so a filter
that excluded either would leave the check unable to fire for exactly the change that stales the
picture.

What is deliberately outside the filter is documentation and the case: `AGENTS.md`, `README.md`,
`GLOSSARY.md`, `docs/**` and `case/**`. A run costs storage for three firmware artifacts and a
diagram, and none of those files can change either. Adding a path to the filter is the right move
when something new becomes build-relevant; `workflow_dispatch` on any ref remains the escape hatch
when a change needs a run the filter would not admit.

## Local builds (advanced)

CI is the primary path and needs nothing installed: push a branch and open a pull request into
`prod`, or dispatch the workflow, then download the `firmware` artifact. A local build is the
advanced path, and the documented way to do it without a host toolchain is the official build
container.

Firmware work in this repository was done in a workspace that provides a `.ci/` helper that runs
the whole matrix; it is not part of this repository. The commands it runs are what follow.

Create the container and a west workspace inside it, pinned to the same fork commit as
`config/west.yml` (this is also how the workspace used for this repository's own builds was
created — CI instead runs `west init -l config` against `config/west.yml`, which resolves the same
tree).

One thing to know before running this: `west init -l <dir>` puts the workspace root at the
**parent of `<dir>`**, not at your current directory. The manifest here lives in `zmk/app`, so the
workspace root is `/ws/zmk` and every `west` command below runs from there — `west init` prints
exactly that, and `west update` from anywhere outside the workspace fails with
`FATAL ERROR: no west workspace found`.

```sh
docker run --rm -it -v "$PWD":/repo -w /ws zmkfirmware/zmk-build-arm:stable bash
# inside the container. /repo is this checkout; /ws starts empty and the workspace is built in
# /ws/zmk, which is where the remaining commands run.
git clone https://github.com/danielsvane/zmk.git zmk
cd zmk && git checkout 504adc5b46bec5c2387ebd6277e3b6c26ea11890
west init -l app      # prints: Initialized. Now run "west update" inside /ws/zmk
west update --narrow -o=--depth=1
```

Then build from the workspace root, `/ws/zmk`. These are the four entries of `build.yaml`, with
this checkout mounted at `/repo` — run against the pinned base, all four exit 0 and produce a
`zmk.uf2`:

```sh
cd /ws/zmk

# Central half — the Studio endpoint over USB, so the snippet is required
west build -s app -d build/left -b nice_nano//zmk -p always -S studio-rpc-usb-uart -- \
  -DZMK_CONFIG=/repo/config -DZMK_EXTRA_MODULES=/repo -DSHIELD=temper_left

# Peripheral half — the Artwork is a build argument; `chocolate` is the default piece
west build -s app -d build/right -b nice_nano//zmk -p always -- \
  -DZMK_CONFIG=/repo/config -DZMK_EXTRA_MODULES=/repo -DSHIELD=temper_right -DTEMPER_ARTWORK=chocolate

# Peripheral half again — the animated piece, shipped beside the default so the panel
# can be switched by flashing one file
west build -s app -d build/right-night-sky -b nice_nano//zmk -p always -- \
  -DZMK_CONFIG=/repo/config -DZMK_EXTRA_MODULES=/repo -DSHIELD=temper_right -DTEMPER_ARTWORK=night_sky

# Settings reset — no snippet, no display, no keyboard behaviour
west build -s app -d build/reset -b nice_nano//zmk -p always -- \
  -DZMK_CONFIG=/repo/config -DZMK_EXTRA_MODULES=/repo -DSHIELD=settings_reset
```

Each build writes `/ws/zmk/build/<name>/zephyr/zmk.uf2`. Four notes on why the arguments look
like this:

- `-DZMK_EXTRA_MODULES=/repo` is **not optional** here. This repository has a
  `zephyr/module.yml` (which sets `board_root: .`), so the shield and the display sources are only
  found when the repository is passed as an extra module — exactly what CI does.
- Everything after `--` goes to CMake. Anything before it belongs to `west build`; putting
  `-DSHIELD=` on the wrong side of the `--` fails with
  `FATAL ERROR: source directory specified twice`.
- `-s app` is the application source inside the workspace (`/ws/zmk/app`). In CI's workspace
  arrangement the manifest repository is this repository's `config/` directory and the fork is
  checked out alongside it as `zmk/`, so the same build reads `-s zmk/app`.
- `-DTEMPER_ARTWORK=<name>` is a CMake cache variable, not a Kconfig symbol, because the reusable
  workflow word-splits `cmake-args` and a quoted Kconfig string cannot survive that. The shield's
  `CMakeLists.txt` validates it and fails the build on a name it does not know.

## Flashing

The full procedure — both halves, recovery after a bad flash, rolling back to `v1.0.0`, and the
settings reset — is in [README.md](README.md#flashing-flash-both-halves-together). It has one
home so it cannot drift; the invariants worth repeating for a contributor are:

- **Both halves must be flashed together, from the same build.** A split with mismatched firmware
  is not supported and misbehaves in ways that look like hardware faults.
- A bad flash is recoverable: the nice!nano's bootloader is reachable over USB (double-click reset)
  whatever is on the chip.
- `v1.0.0` is the previous published release and the firmware-level fallback. Its assets are still
  there, but GitHub does not enforce immutability for this repository, so treat them as published
  rather than guaranteed: keep a local copy of the three `.uf2` files if a rollback matters.
- A normal firmware flash leaves the settings partition alone, so Bluetooth bonds and saved Studio
  edits survive it; the `RESET` artifact is the way to clear them.

## The Keymap and the Physical Layout

- `config/temper.keymap` is the **only** Keymap. The layer order is written in its header comment;
  the four nodes after the functional layers are Reserved Layers (below).
- The Physical Layout — where every key sits, its size and rotation — is declared once, as the
  `zmk,physical-layout` node in `boards/shields/temper/temper.dtsi`. There is no second copy and
  no metadata file to keep in step; the diagram is drawn from that node.
- `display-name` is the layer name the Central half's Status Screen draws. The seven layers that
  carry one use exactly three characters (`KEY`, `CTL`, `NAV`, `NUM`, `FUN`, `FPS`, `FRG`), because
  that is what reads well at this size; the four Reserved Layers carry none, since a layer with no
  bindings has nothing to name. A longer name is clipped, not wrapped, so keep it short.

### A change to the Keymap or the Physical Layout must regenerate the picture

`assets/temper_keymap.svg` is compared byte for byte against a fresh render in CI. If you edit
`config/temper.keymap` or the `zmk,physical-layout` node in `temper.dtsi` and do not regenerate
it, the local build still passes (the local helper does not run the diagram job) and CI goes red
afterwards. Regenerate in the same commit:

```sh
./scripts/keymap-diagram.sh       # rewrites assets/temper_keymap.svg
git diff --stat assets/temper_keymap.svg
```

Needs Python ≥ 3.12; the keymap-drawer dependency closure is pinned in
`scripts/keymap-diagram-requirements.txt` and installed into a throwaway virtualenv.

### The Reserved Layers are load-bearing — do not delete them

`config/temper.keymap` ends with four nodes that look like dead code and are not:

```c
        EXTRA_1 {
            status = "reserved";
        };
        /* … EXTRA_2, EXTRA_3, EXTRA_4 — four in total … */
```

A layer declared `status = "reserved"` with no bindings is **invisible** to a build that does not
support runtime keymap editing: ZMK's layer-count macro walks only enabled children in that case.
A build with the editor enabled selects two options that change it —
`ZMK_KEYMAP_LAYER_REORDERING`, which makes the macro walk every child including reserved ones, and
`ZMK_KEYMAP_SETTINGS_STORAGE`, which moves the Keymap into RAM so it can be written. Both are
pulled in by `ZMK_STUDIO_RPC`, so the same node costs nothing on a build without Studio and becomes
a real layer on one with it. This is the mechanism ZMK Studio uses to add a layer at runtime, and
there is no other supported one.

Measured on this tree: the Central half's generated `zephyr/.config` carries
`CONFIG_ZMK_STUDIO_RPC=y`, `CONFIG_ZMK_KEYMAP_LAYER_REORDERING=y` and
`CONFIG_ZMK_KEYMAP_SETTINGS_STORAGE=y`; the Peripheral half carries neither of the last two (it has
no Studio), so the slots cost it nothing.

Each slot costs one layer of bindings in RAM on the Central half, and on that half a binding is
**sixteen** bytes: `struct zmk_behavior_binding` carries a `uint16_t local_id` (plus two bytes of
padding), a `const char *` and two `uint32_t`s whenever `CONFIG_ZMK_BEHAVIOR_LOCAL_IDS_IN_BINDINGS`
is on, and the Studio path reaches it — `ZMK_STUDIO_RPC` selects `ZMK_BEHAVIOR_LOCAL_IDS`, and the
local-id type this build gets, `ZMK_BEHAVIOR_LOCAL_ID_TYPE_SETTINGS_TABLE`, selects
`ZMK_BEHAVIOR_LOCAL_IDS_IN_BINDINGS`; all three read `=y` in that half's `.config`.

Measured on that half's own image: the struct is 16 bytes in the ELF's debug information,
`zmk_keymap` is `0x18c0` = 6336 B in `zephyr_final.map`, and 6336 = 11 layers × 36 keys × 16 B. So
one slot is 36 × 16 = 576 B, the four slots are 2304 B — 0.88 % of the 256 KB the part has — and a
fifth slot is one node and another 576 B. (The same struct measures 12 bytes on the Peripheral half,
which has no Studio and so no local ids; a 12-byte figure belongs to that build, not to this one.)
**Deleting them removes Studio's ability to add layers at all.**

## Which configuration file to edit, and the trap

| File | Merged into | For |
| --- | --- | --- |
| `config/temper.conf` | Both `temper_left` and `temper_right`; **not** `settings_reset` | Settings both halves run with: Bluetooth link, debounce, sleep, external power |
| `boards/shields/temper/temper_left.conf` | `temper_left` only | Central-only: host-facing Bluetooth, connection and bond counts, the panel's text and image features |
| `boards/shields/temper/temper_right.conf` | `temper_right` only | Peripheral-only: passkey entry cancelled, `ZMK_USB=n`, the Artwork frame-sequence features |
| `boards/shields/temper/Kconfig.defconfig` | Any build of either temper shield | Defaults: keyboard name, the Central role, Studio, the display and its panel sizing |

Two mechanisms produce that table, and they differ:

- **`<shield>.conf`** is collected per selected shield by Zephyr
  (`zephyr/cmake/modules/shields.cmake`), so `temper_left.conf` is read by construction when
  `temper_left` is built and by nothing else.
- **`config/temper.conf`** is read because of the shield **directory** name. ZMK also matches
  `${ZMK_CONFIG}/<shield_dir_name>.conf`, and the directory here is `boards/shields/temper`, so a
  `config/temper.conf` applies to every shield in that directory — both halves — and to no other
  shield. `settings_reset` lives in a different directory, which is why these settings cannot leak
  into the reset image.

**The trap:** a `.conf` named after the shield *directory* placed *inside* the shield directory —
`boards/shields/temper/temper.conf` — is read by **no build at all**, on any base. It matches no
selected shield and no config directory. Such a file existed for the repository's whole life and
read as authoritative while being completely inert;
[`docs/tickets/…/10-shield-configuration-applies.md`](docs/tickets/temper-firmware-display-and-base/10-shield-configuration-applies.md)
is the record of finding that out. It is deleted: do not recreate it. Put a setting for both
halves in `config/temper.conf`, and one for a single half in that half's `.conf`.

Prove a setting landed by reading it out of the build, never out of the file:

```sh
grep -E '^CONFIG_BT_MAX_CONN=|^CONFIG_ZMK_SLEEP=' build/left/zephyr/.config
```

## The display stack

The display is owned in this repository ([ADR 0002](docs/adr/0002-own-the-display-stack.md)). There
are no display modules, and the panel is declared in this repository's own shield
(`temper.dtsi`'s `&oled` node, selected through the `zephyr,display` chooser).

```
boards/shields/temper/
├── CMakeLists.txt              # which half compiles which screen, the Artwork check,
│                               # and the exactly-one-Status-Screen check
├── display/
│   ├── status_central.c        # the Central half's Status Screen
│   ├── status_peripheral.c     # the Peripheral half's Status Screen
│   ├── icons.c                 # I1 icon descriptors: the bolt and the three Bluetooth marks
│   ├── layout.h                # panel geometry, shared by both screens
│   ├── mono_objects.c          # the shapes both halves draw with, in the lit colour
│   ├── widgets/                # battery_level, connection, layer_name, reserved_corner,
│   │                           #   peripheral_link
│   └── art/                    # generated Artwork data, one .c/.h per piece
└── art/                        # Artwork masters: one-bit PNGs, artwork.json, manifest.json
```

Each half supplies exactly one Status Screen, and which one is chosen in `CMakeLists.txt` from the
role, not branched on at runtime — the two halves are two separate firmware images, so a half
cannot compile the other's screen. That file then *checks* the result: it reads the sources
registered on its own library and fails the configure step unless exactly one Status Screen is among
them and that file really defines `zmk_display_status_screen()`. The failure this closes is the
silent one — ZMK declares that symbol weak returning NULL, so an image with no strong definition
links cleanly and ships a panel that never lights — while the opposite mistake is already a
duplicate-definition link error.

- **Central** (`temper_left`): a horizontal status strip — battery icon with its **Segmented
  Fill**, the percentage in **Montserrat 16**, the **Charging Indicator** immediately to its right,
  the connection indicator at the far right — and the active layer's name centred, large, below.
  The number is deliberately the largest thing in the strip: at Montserrat 8 it was 5 px of ink and
  unreadable at 0.91 in, and Montserrat 16 gives it 12 px without moving the layer name, because the
  strip's *ink* band (rows 0..14) and the layer name's (rows 17..28) do not overlap even though their
  label boxes do. `layout.h` carries the arithmetic; `status_central.c` asserts the ink, not the
  boxes.
- **Peripheral** (`temper_right`): one **Artwork** filling the panel, with this half's own battery,
  percentage, Charging Indicator and link mark in a reserved bottom-right corner. The corner is
  cleared *in the Artwork data* before it is packed (so the committed picture has nothing there) and
  the Widget draws its own content on an opaque box over the same rectangle.

The connection indicator on the Central has **four states**, and they are the four the owner can be
in: `USB` as text, and the Bluetooth rune drawn three ways — filled for a live link, filled with a
square at the lower right for a stored profile with nothing connected, hollow for a profile that is
not bonded yet and is advertising for a pair. The state comes from
`zmk_ble_active_profile_is_connected()` and `zmk_ble_active_profile_is_open()`; `zmk_endpoint_changed`
and `zmk_ble_active_profile_changed` are both subscribed, because ZMK raises the second when the
active profile connects or disconnects (app/src/ble.c) and the first only when the endpoint switches.

The Peripheral half reports **its own** link to the Central (`widgets/peripheral_link.c`, from
`zmk_split_bt_peripheral_is_connected()` and `zmk_split_peripheral_status_changed`). It is the only
direction that exists: there is no API a Central can call to ask how many of its peripherals are
connected, so the Central half must not be written as if there were. The corner was widened from 46
to 56 px to hold that 9x11 mark, which narrows every Artwork by the same 10 px — the generator reads
the rectangle out of `layout.h`, so the regeneration and the clearing moved together.

### Polarity: light background, dark ink — and why that is the way round it looks

**Every screen states a WHITE background and every Widget draws in BLACK. Do not "fix" that.** It is
what makes the panel show a dark background with lit ink, and reversing it is what produced two
inverted hardware builds.

The pipeline maps a *set* source bit to a *dark* pixel. `lvgl_transform_buffer()` in
zephyr/modules/lvgl/lvgl_display_mono.c starts the destination at `0xFF` for `PIXEL_FORMAT_MONO01` and
calls `set_px_at_pos()` — which *clears* the bit — for every **lit** source pixel, so a lit pixel
reaches the SSD1306 as a `0`, and that controller shows a `0` as off. The other format is no escape:
the ssd1306 driver's `set_pixel_format()` sends `SSD1306_SET_REVERSE_DISPLAY` along with `MONO10`, so
both settings invert exactly once and cancel out. That is why `inversion-on` in the panel node changes
nothing observable, and it is coupled — `inversion_on` is what selects `MONO10` — so the devicetree
cannot express "reverse the data but not the panel".

Two consequences, and both are load-bearing:

1. **The screens and Widgets draw black ink on white.** Naming those colours "lit" and "unlit" is the
   mistake to avoid; they are ink and paper.
2. **The committed Artwork data is stored inverted** — a sprite pixel that must appear lit is stored
   clear. `generate_artwork.pack_i1()` complements on emit and `check_generated.decode_pixels()`
   complements on decode, so the manifest, the digests, the lit bounding box and the reserved-corner
   check all stay in sprite space, which is the space the masters are drawn in.

The `inversion-on` property is not in the `ssd1306` node, and adding it back without inverting both of
the above is a no-op; adding it back *and* inverting the drawing inverts everything again.

The Charging Indicator means **USB is supplying power and nothing more**: the hardware has no
charge-status pin, so it cannot report charge current or completion, and no wording here may imply
that it does.

A **Widget** is code that subscribes to firmware events and redraws on ZMK's display work queue; it
is not a devicetree node, and the panel is not a widget. Adding one means a new file under
`display/widgets/`, a line in `CMakeLists.txt`, and — because `ZMK_DISPLAY` implies
`LV_CONF_MINIMAL` on this base — whatever graphics-library symbol it draws with, enabled in that
half's `.conf` with a measured flash cost in the comment. It should not bring its own copy of a lit
rectangle, an outline, a lit label or the battery reading: those are the shared shapes in
`display/mono_objects.c`, which exists because the Central half's battery Widget and the Peripheral
half's reserved-corner Widget had byte-identical copies of them.

Nothing here allocates a frame buffer: the picture and the icons are I1 descriptors pointing at
constant data in flash, drawn straight onto the panel's one-bit render buffer. That is deliberate —
the rotating-canvas design the retired module needed requires a square 128×128 buffer, and at one
byte per pixel that buffer alone is 16 384 B: 16 KB, 6.25 % of the 256 KB the part has. One byte per
pixel is the cheapest this can be, not a choice made here: the graphics library's software
transform has cases for `A8`, `L8`, `RGB565`, `RGB565A8`, `RGB888` and `ARGB8888` and none for the
panel's one-bit format (`lv_draw_sw_transform.c`), so a rotating design cannot stay at 1 bit per
pixel. An
`L8` canvas also materialises its rotated 128×128 result as `AL88` at two bytes per pixel, so
sixteen kilobytes is the floor rather than the peak.

### Artwork

Four pieces are available: `dog`, `chocolate`, `rose` and `night_sky`; one of them goes into a
given build. Which one is a build argument, `-DTEMPER_ARTWORK=<name>`, set per matrix entry in
`build.yaml`; omitting it builds `rose`. The valid names are the committed data files in
`display/art/`, so a fifth piece needs no change to `CMakeLists.txt` or to the display code — it
is data.

Frame counts and frame delays live with the piece, in `boards/shields/temper/art/artwork.json`, and
travel into the generated data: `dog` 8 frames at 125 ms, `chocolate` 4 at 180 ms, `rose` 8 at
150 ms, `night_sky` 1 static. A piece with more than one frame is stepped by the Peripheral Status
Screen on its own timing; a single-frame piece is drawn by a plain image and never touches that
mechanism. One qualifier worth knowing before chasing a perceived cadence bug: the frames advance
on a display tick, so a step lands on a tick boundary rather than exactly on the declared delay,
while the loop's own period stays exact because elapsed milliseconds accumulate.

Never hand-edit `display/art/*.c` or `art/manifest.json`. They are generated, and the firmware
build re-verifies the committed data against the manifest before compiling it — corrupted or
hand-edited image data fails the build instead of reaching a panel. That check also decodes each
master PNG with the standard library and compares it with the digest the manifest recorded, and
compares the manifest's corner and panel with `display/layout.h`, so editing a master or moving the
reserved corner without regenerating fails the build rather than passing against the previous
geometry. To add or change a piece: drop its one-bit PNG frames in `boards/shields/temper/art/`,
declare it in `artwork.json`, then

```sh
./scripts/artwork.sh           # regenerate display/art/ and manifest.json, then verify
./scripts/artwork.sh --check   # verify only; no image library needed (what the build runs)
```

Pillow is the generator's only dependency and is pinned in `scripts/artwork/requirements.txt`. The
masters and the rules for them are described in `boards/shields/temper/art/README.md`.

## Code style

Devicetree (`.dtsi`, `.overlay`): SPDX header, C block comments, 4-space indentation, lowercase
node names with underscores, `&label` references, properties aligned inside related blocks.

Kconfig (`.conf`): one setting per line, `y`/`n` rather than `true`/`false`, grouped under `#`
comments. Comments are where this repository keeps its reasoning — a delivered value with a
non-obvious reason gets a sentence saying why, and so does a value that was deliberately left at
the base default. There is no separate commented-out-code convention; deleted means deleted.

Keymap: UPPERCASE keycodes as binding parameters, binding matrices aligned by column, layer node
names descriptive (`BASE`, `NAV`, `NUM`, `FUNC`…), `display-name` three characters.

YAML: 2-space indentation, everything this repository declares pinned to a commit or a tag —
never a branch. That rule is what the two override entries in `config/west.yml` exist for: the fork
pins `zephyr` and `zmk-studio-messages` to branches, and this repository does not (see "The two pins
this repository applies itself").

C (the display stack): SPDX header, and a comment that records what the code cannot say on its own
— a geometry derivation, a measured flash or RAM cost, a library behaviour being relied on.

## Dependencies, as actually fetched

Three projects are declared in this repository; two more arrive through the first one's import.
Every one of the five named below is a commit — nothing here follows a branch.

| Project | Pinned to | Declared in | Provides | Why |
| --- | --- | --- | --- | --- |
| `zmk` (`danielsvane/zmk`, branch `customkeyboards`) | commit `504adc5b46bec5c2387ebd6277e3b6c26ea11890` | `config/west.yml` | ZMK with the combos subsystem, the runtime behaviour pool, the new board naming, Zephyr 4.1 and LVGL 9.3 | [ADR 0001](docs/adr/0001-build-firmware-on-the-zmk-fork.md) |
| `zephyr` | commit `10ba6d0cb38bc3d258775d27982f707599320085` | `config/west.yml` (override) | The RTOS, and through its own manifest the HAL modules ZMK does not exclude | the fork pins it to the branch `v4.1.0+zmk-fixes` |
| `zmk-studio-messages` | commit `d06625ce4a13e72d949f987b765145acafd9e15b` | `config/west.yml` (override) | The Studio protocol messages | the fork pins it to the branch `customkeyboards` |
| `lvgl` | `f1db87ee98f1810328a8419572fa42a3b5f352ae` | the fork's `app/west.yml` | The graphics library the display stack is written against, 9.3 | [ADR 0002](docs/adr/0002-own-the-display-stack.md) |
| `hal_stm32` | `4fcc3a3f32abe1c4cb76d9d1cef967728dd03908` | the fork's `app/west.yml` | Modules Zephyr's manifest expects on disk | already a commit there |
| Zephyr's own modules | as `zephyr/west.yml` declares them | `zephyr/west.yml` | Anything Zephyr's manifest imports, minus the 17 the fork blocklists | already commits there |

Two of those rows are overrides rather than imports, and the reason is the whole of "The two pins
this repository applies itself": the fork's manifest leaves `zephyr` and `zmk-studio-messages` on
branches, so a build that trusted it could move the RTOS without this repository changing.

There are **no third-party display modules**, which is the point of
[ADR 0002](docs/adr/0002-own-the-display-stack.md): the count fell from three to one rather than
shifting sideways.

## Troubleshooting

| Symptom | Cause | Fix |
| --- | --- | --- |
| `No board named 'nice_nano_v2' found` | Retired board identifier | Use `nice_nano//zmk` |
| A push produced no run | Pushed a branch other than `prod`, or touched only paths outside the filter | Open a pull request into `prod`, or dispatch the workflow |
| `Keymap diagram` job red, `assets/temper_keymap.svg does not match the live Keymap` | The Keymap or the Physical Layout changed without regenerating | `./scripts/keymap-diagram.sh`, commit the result |
| `attempt to assign the value … to the undefined symbol` in a build log | A Kconfig symbol was renamed or removed on this base; the line is inert | Check the symbol in the base's `app/Kconfig`; the base's own docs name the replacement |
| `The committed Artwork data failed verification` | `display/art/*.c` or `manifest.json` hand-edited, or a master changed without a regenerate | `./scripts/artwork.sh` |
| `TEMPER_ARTWORK='…' is not a known Artwork` | A name with no committed data file | Pick a name from `display/art/`, or add the piece first |
| `multiple definition of 'zmk_display_status_screen'` | Both Status Screens compiled — the role Kconfig that selects one changed | Fix `CMakeLists.txt` / `Kconfig.defconfig`, not the Status Screens |
| `This image must contain exactly one Status Screen, but 0 were registered` | A `zephyr_library_sources()` line for the half's screen was removed or renamed | Put it back. Without one, ZMK's weak NULL stub links cleanly and the panel never lights — the check exists because that failure is otherwise silent |
| A half's panel never lights but the build is green | Something below the build: the panel's own initialisation, a Widget that never receives an event, or a screen that draws nothing visible | This is the on-device inspection (spec S4); the build-side causes are now refused at configure time |
| Weird input, dropped keys, one half not connecting | The halves are running different firmware | Flash both halves from the same build |

## Notes for agents

1. **Never delete `EXTRA_1`…`EXTRA_4`.** They are load-bearing; see above.
2. **A west entry here overrides the imported one, silently.** West resolves `config/west.yml`'s
   `projects:` before the fork's import and drops the duplicate, so an entry for `zephyr`,
   `lvgl`, `hal_stm32` or `zmk-studio-messages` wins rather than erroring. Do it deliberately,
   repeat the fork's `remote`, `path` and (for `zephyr`) `clone-depth` and `name-blocklist`, and
   change only the `revision`. `config/west.yml` already does this for `zephyr` and
   `zmk-studio-messages`, which the fork pins to branches; a `remote:` name must be declared in the
   same file, so that file also declares `zmkfirmware`.
3. **Bumping the pin means two files** — `config/west.yml` and `.github/workflows/build.yml` — and
   the two SHAs must be equal. Re-read the new base's `app/west.yml` while you are there: the two
   overrides above win over it, so a base that moved `v4.1.0+zmk-fixes` or `customkeyboards` will
   keep this repository on the older Zephyr unless the entries are updated too.
4. **A Keymap or Physical Layout change means regenerating `assets/temper_keymap.svg` in the same
   commit**, or CI goes red after a locally green build.
5. **Do not recreate `boards/shields/temper/temper.conf`.** It would be read by nothing. Edit
   `config/temper.conf` or the half's own `.conf`.
6. **Do not hand-edit generated Artwork data.** Run `scripts/artwork.sh`.
7. **`case/**` is not firmware.** A change there should need no build; leave the case documentation
   and models alone when working on firmware.
8. **`prod` is trunk.** Work on a feature branch, open a pull request into `prod`, squash-merge.
9. **The build is the only automated gate.** Run all four matrix entries before claiming a
   firmware change works, and read the log for inert Kconfig lines rather than assuming a green
   build means the settings landed.
10. **Keep the vocabulary.** `GLOSSARY.md` is normative. It defines each term this project uses
    and, under each entry, the words it retires — read that line before naming something in a
    comment, a document or a commit message. The short version: the two halves are **Central** and
    **Peripheral**, a layer kept for the editor is a **Reserved Layer**, the battery icon's fill is
    a **Segmented Fill**, the bolt is a **Charging Indicator**, and one of the two halves' roots is
    a **Status Screen**, never "the display".

## References

- [ZMK documentation](https://zmk.dev/docs)
- [ZMK keycodes](https://zmk.dev/docs/keymaps/list-of-keycodes)
- [ZMK 4.1 board variant and revision naming](https://zmk.dev/blog/2025/12/09/zephyr-4-1)
- [Devicetree specification](https://www.devicetree.org/)
- [keymap-drawer](https://github.com/caksoylar/keymap-drawer)
- [Original Temper design](https://github.com/raeedcho/temper)
