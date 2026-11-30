# 10: The shield configuration applies

**What to build:** Every setting this shield records actually reaches the firmware. The file that
claims to configure the keyboard — `boards/shields/temper/temper.conf` — has never been read by any
build, on either base: Zephyr merges `<shield>.conf` for the shields in use (`temper_left`,
`temper_right`), never the directory-named file, and `temper_left.conf` / `temper_right.conf` are
empty. So the whole file is inert, and has been for the repository's life.

Measured on a Central build against the intent recorded in that file:

| Setting | Recorded intent | Delivered |
| --- | --- | --- |
| `ZMK_SLEEP` + 600 s idle-sleep timeout | on | absent — deep sleep disabled |
| `BT_MAX_CONN` / `BT_MAX_PAIRED` | 4 / 4 | 6 / 6 |
| `ZMK_KSCAN_DEBOUNCE_PRESS/RELEASE_MS` | 0 / 5 | −1 / −1 |
| `BT_BAS` | off | on |
| `ZMK_EXT_POWER_USB_ONLY` | on | not set |
| `BT_CTLR_TX_PWR_PLUS_8`, BLE passkey entry, BLE experimental, HID consumer-basic usages | on | absent |

From the owner's perspective: the settings written down are the settings running. A wireless
keyboard with a small battery should sleep, and a file that reads as authoritative must not be a
lie.

**Type:** bug

**Blocked by:** None (can start immediately)

**Seams:**
- **CI build matrix** — catches that the settings are delivered, by reading the generated
  `zephyr/.config` for each entry. Misses every runtime consequence: whether sleep happens, how long
  it takes, whether four Bluetooth profiles behave, whether the debounce feels right.
- **Physical typing test** — catches the runtime consequences: sleep and wake, Bluetooth pairing and
  profile switching with four connections, key feel against the debounce timing. Cannot be repeated
  identically and is entirely manual.

- [x] The settings reach each half's firmware: the generated `.config` for the Central and Peripheral entries shows the intended values, not the base defaults.
- [x] The values are stated as delivered rather than assumed — each one is read out of the built `.config`, not inferred from the file's contents.
- [x] `boards/shields/temper/temper.conf` is no longer a file that reads as authoritative while being unread: it is either deleted or genuinely read.
- [x] The settings-reset build is not affected by them; it still builds and still carries no keyboard behaviour.
- [x] Central-only settings are not applied to the Peripheral half, and nothing that only makes sense on the Central half is delivered to it.
- [x] `BT_MAX_CONN` and `BT_MAX_PAIRED` are consistent with each other.
- [x] Deep sleep is enabled with an idle-sleep timeout, and the timeout is the intended one.
- [x] Every remaining setting in the delivered configuration traces to a decision recorded somewhere in the repository, or is left at the base default deliberately and said so.
- [x] Nothing contradicts the glossary, and no retired display module is reintroduced while moving the lines.
- [ ] Both halves, flashed together, sleep, wake, pair and type as before, with the moved settings in force.

**Deferred:** the last criterion needs flashed hardware: whether the halves actually sleep, wake on
a keypress, keep four Bluetooth bonds and feel right at 0 ms press debounce cannot be settled by a
build. Everything the build can prove was measured on the merged tree, below.

## Delivered, read out of each built `zephyr/.config`

The merger rebuilt all three matrix entries at the merge commit (`.ci/build-temper.sh`: three
`zmk.uf2`, no `KCONFIG-INERT` line) and then re-ran the matrix keeping each entry's generated
`.config`. Every value below is that artifact's, not the `.conf` file's.

| Symbol | Central entry | Peripheral entry | Intended |
| --- | --- | --- | --- |
| `BT_MAX_CONN` / `BT_MAX_PAIRED` | 4 / 4 | 1 / 1 | 4/4 Central only |
| `ZMK_SPLIT_BLE_CENTRAL_PERIPHERALS` | 1 | absent | 1, so 4 − 1 = 3 host profiles |
| `ZMK_SLEEP` | y | y | on, both halves |
| `ZMK_IDLE_SLEEP_TIMEOUT` | 600000 | 600000 | 600 s |
| `ZMK_KSCAN_DEBOUNCE_PRESS_MS` / `_RELEASE_MS` | 0 / 5 | 0 / 5 | 0 / 5 |
| `BT_BAS` | not set | y | off on the Central, base default on the Peripheral |
| `ZMK_BLE_PASSKEY_ENTRY` | y | not set | Central only |
| `BT_CTLR_TX_PWR_PLUS_8` / `BT_CTLR_TX_PWR_DBM` | y / 8 | not set / 0 | +8 dBm on the host link only |
| `ZMK_BLE_EXPERIMENTAL_FEATURES` / `_CONN` | y / y | y / y | on, both halves |
| `ZMK_HID_CONSUMER_REPORT_USAGES_BASIC` | y | not set (`_FULL` y) | Central only |
| `ZMK_DISPLAY_BLANK_ON_IDLE` | y | y | untouched by this ticket |
| `ZMK_KEYBOARD_NAME` | `"RanTemper"` | `""` | untouched: `Kconfig.defconfig` sets it on the Central only |
| `ZMK_USB` | y | not set | Central only; the Peripheral's explicit `n` also removes the board-defconfig warning |
| `ZMK_EXT_POWER` | y | y | base default, recorded |

Zero `attempt to assign the value … to the undefined symbol` lines in all three logs — the
mechanical test for the defect this ticket fixes.

The same probe on the pre-merge tree read `BT_MAX_CONN`/`PAIRED` 6/6, `ZMK_SLEEP` unset, debounce
−1/−1 (which the matrix driver resolves to the devicetree default of 5/5, so press debounce moves
from 5 ms to 0 ms), `BT_BAS` y, `BT_CTLR_TX_PWR_DBM` 0, passkey / experimental / basic-usages unset:
the ticket's problem table, reproduced independently.

**Why the old file could never be read.** `zephyr/cmake/modules/shields.cmake:96-100` merges
`${SHIELD_DIR_<shield>}/<shield>.conf` — `temper_left.conf` / `temper_right.conf` for the shields in
use. A directory-named `temper.conf` matches no shield. The Configure log names every fragment it
merges, and `boards/shields/temper/temper.conf` appears in no entry's list on either tree, while
`Merged configuration '/repo/config/temper.conf'` appears twice on entries 0 and 1 and not at all on
entry 2.

**`config/temper.conf` does not reach `settings_reset`.** `app/boards/post_boards_shields.cmake`
adds `${ZMK_CONFIG}/<shield_dir_name>.conf` to the candidates only when the shield's directory name
differs from the shield name; for `settings_reset` they are the same, so the only candidates are
`config/settings_reset*.conf`, which do not exist. Entry 2's log has no `ZMK Config Kconfig` line at
all and merges only `app/prj.conf` and the shield's own `settings_reset.conf`; its generated `.config`
is byte-identical before and after this merge (`diff` clean) and its `zmk.uf2` is the same 114 688
bytes.

**Not delivered, and recorded rather than silent.** The old file's `CONFIG_ZMK_EXT_POWER_USB_ONLY`
has no firmware expression on this base: zero occurrences anywhere in `app/` or `zephyr/`, and no
`usb-only` property on `zmk,ext-power-generic`. The intent is dropped, and the paragraph at the end
of `config/temper.conf` is the record of that.

**One comment correction during integration.** That paragraph ended by pointing at a "deliberately
not delivered" note that exists in no ticket; the merger replaced the pointer with a statement that
the paragraph itself is the record. No delivered value or behaviour changed.

**Carried forward:** `AGENTS.md:172` still says to edit `boards/shields/temper/temper.conf`, which
this ticket deletes. That file is already stale about the base and the retired OLED modules, so it is
ticket 09's to rewrite rather than a reason to keep the dead file.

**Tracker:** https://github.com/AdrianBonpin/temper-case-and-config/issues/13
**Tracker state:** done
**Status:** done
