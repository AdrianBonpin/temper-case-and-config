# 06: The central half is a usable status panel

**What to build:** Looking at the Central half tells you everything you need without reaching for
anything else — battery level as both a Segmented Fill icon and a number, whether the Charging
Indicator is on, whether you are on USB or Bluetooth and on which profile, and which layer you are on.
All of it live as you use the keyboard.

**Type:** feature

**Blocked by:** 05

**Seams:**
- **On-device display inspection** — catches status panel layout regressions, elements drawn in the
  wrong place, and updates that never arrive. Misses whether the numbers are truthful and says nothing
  about anything non-visible.
- **Physical typing test** — catches whether the Charging Indicator and connection indicator track
  reality, and whether the layer name follows the layer you are actually on. Misses rendering faults.

- [ ] Battery level is shown as both a Segmented Fill icon and a percentage.
- [ ] The Segmented Fill keeps the battery outline legible at high charge.
- [ ] The Charging Indicator appears beside the percentage, not inside the battery icon.
- [ ] The Charging Indicator means USB power present and does not imply charge current or completion.
- [ ] The connection indicator shows Bluetooth with its profile number when on Bluetooth.
- [ ] The connection indicator shows the word for USB when on USB.
- [ ] The connection indicator changes when the connection changes, without a reboot.
- [ ] The active layer name is displayed prominently and updates when the layer changes.
- [ ] Unplugging and replugging the cable changes the Charging Indicator.
- [ ] The panel is legible at the real panel size, judged on hardware rather than on a scaled preview.

**Tracker:** https://github.com/AdrianBonpin/temper-case-and-config/issues/8
**Tracker state:** in_progress
**Status:** in_progress
