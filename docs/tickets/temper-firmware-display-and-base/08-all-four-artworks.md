# 08: All four artworks ship

**What to build:** The complete Artwork set is selectable — dog, chocolate bar, rose and the night-sky
splash carried over from the previous keyboard. Animated pieces loop at their own declared frame counts
and delays; the static piece simply sits there. Adding a piece means adding its data, not changing
display code.

**Type:** feature

**Blocked by:** 07

**Seams:**
- **On-device display inspection** — catches a piece that does not render, wrong frame order, wrong
  timing, and the static piece animating when it should not. Misses whether the owner likes it.
- **CI build matrix** — catches an unknown Artwork name failing to resolve, and whether the full
  animated set fits the application partition.

- [ ] All four Artworks are individually selectable through the build matrix.
- [ ] Each animated piece loops at its own declared frame count and delay.
- [ ] The static piece renders without animating.
- [ ] Selecting an unknown Artwork name fails the build rather than shipping a blank panel.
- [ ] Every Artwork is monochrome one-bit, and none carries a watermark or third-party mark.
- [ ] The full animated set fits the application partition, confirmed by the build's report.

**Tracker:** https://github.com/AdrianBonpin/temper-case-and-config/issues/10
**Tracker state:** in_progress
**Status:** in_progress
