# 05: The panel shows something of ours

**What to build:** The Central half's panel lights up with text drawn by this repository instead of a
third-party module: the name of the active layer, updating as layers change.

This is the smallest complete path through the whole display stack — the panel declared, the shield's
build file picked up, a Status Screen supplied, and a Widget subscribed to firmware events. Everything
after it composes more widgets into the same structure.

**Type:** feature

**Blocked by:** 01

**Seams:**
- **On-device display inspection** — catches a panel that fails to initialise, a Status Screen that is
  never supplied, a Widget that never receives events, and the wrong screen on the wrong half. Misses
  anything not visible and says nothing about battery accuracy.
- **CI build matrix** — catches whether the shield's own build file is actually picked up and the
  display code compiles. Misses whether anything appears on the panel.

- [ ] The Central half's panel shows text drawn by this repository, with no third-party display module
      present.
- [ ] The text shows the active layer name and changes when the layer changes.
- [ ] The display does not blank while the keyboard is idle.
- [ ] The shield's own build file is demonstrably compiled in — removing the screen makes the build
      report no status screen at runtime.
- [ ] Both halves build, and the Peripheral half builds without the Central half's screen.
- [ ] The build's memory report shows headroom remaining for further display work.

**Tracker:** https://github.com/AdrianBonpin/temper-case-and-config/issues/7
**Tracker state:** in_progress
**Status:** in_progress
