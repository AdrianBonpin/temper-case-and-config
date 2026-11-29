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

- [ ] The settings reach each half's firmware: the generated `.config` for the Central and Peripheral entries shows the intended values, not the base defaults.
- [ ] The values are stated as delivered rather than assumed — each one is read out of the built `.config`, not inferred from the file's contents.
- [ ] `boards/shields/temper/temper.conf` is no longer a file that reads as authoritative while being unread: it is either deleted or genuinely read.
- [ ] The settings-reset build is not affected by them; it still builds and still carries no keyboard behaviour.
- [ ] Central-only settings are not applied to the Peripheral half, and nothing that only makes sense on the Central half is delivered to it.
- [ ] `BT_MAX_CONN` and `BT_MAX_PAIRED` are consistent with each other.
- [ ] Deep sleep is enabled with an idle-sleep timeout, and the timeout is the intended one.
- [ ] Every remaining setting in the delivered configuration traces to a decision recorded somewhere in the repository, or is left at the base default deliberately and said so.
- [ ] Nothing contradicts the glossary, and no retired display module is reintroduced while moving the lines.
- [ ] Both halves, flashed together, sleep, wake, pair and type as before, with the moved settings in force.

**Tracker:** https://github.com/AdrianBonpin/temper-case-and-config/issues/13
**Tracker state:** in_progress
**Status:** in_progress
