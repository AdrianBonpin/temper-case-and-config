# 01: Firmware builds on the new base

**What to build:** The keyboard compiles and flashes against the pinned newer base. Three artifacts — a
Central half, a Peripheral half and a settings reset — build from a clean machine, the board resolves
under the new hardware-model identifier, and the retired display modules and dead LED-strip overlays
are gone from both the manifest and the configuration. The panel stays dark; that is expected until 05.

This is the gate the rest of the work stands on. The pinned base has never been built successfully on
the branch being consumed, so a failure here is a legitimate outcome that stops the work rather than
something to work around.

**Type:** feature

**Blocked by:** None (can start immediately)

**Seams:**
- **CI build matrix** — catches devicetree syntax errors, invalid configuration symbols, shield and
  module resolution failures, an invalid board identifier, and RAM or flash overflow. Misses every
  runtime behaviour, all display output, and anything electrical.

- [x] A clean build produces three artifacts: Central, Peripheral and settings reset.
- [x] The board resolves under the new hardware-model identifier on all three build entries.
- [x] No build entry, shield or manifest reference uses the retired board name.
- [x] Every external dependency is pinned to an immutable reference; no branch name appears as a revision.
- [x] The two dead LED-strip overlays are deleted and the shield no longer advertises underglow.
- [x] No configuration line refers to a retired display module, and neither retired module is fetched.
- [x] Display sizing is expressed in symbols that exist in the current graphics library; no setting is
      silently inert.
- [x] The Central artifact still exposes the editor endpoint over USB.
- [ ] Both halves, flashed with these artifacts, boot, pair over Bluetooth and type.
- [x] If the pinned base does not build, the work stops and the failure is reported rather than worked
      around by changing the base decision.

**Deferred:** the one unticked criterion above needs flashed hardware and cannot be settled by a
build. Everything the build can prove was verified against the merged tree.

**Tracker:** https://github.com/AdrianBonpin/temper-case-and-config/issues/3
**Tracker state:** in_progress
**Status:** done
