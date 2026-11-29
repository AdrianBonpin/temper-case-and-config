# 07: The peripheral half shows artwork

**What to build:** The Peripheral half draws a one-bit picture filling the panel, with its own battery,
percentage and Charging Indicator in a reserved corner the Artwork does not occupy. Which Artwork ships
is chosen by an argument in the build matrix, so changing the picture needs no source edit.

The generation step that turns a drawing into firmware image data verifies that the emitted data
decodes back to its source, so a corrupted sprite cannot ship silently. That is the check that would
have caught a wrong row stride back when it was only a suspicion.

**Type:** feature

**Blocked by:** 06

**Seams:**
- **On-device display inspection** — catches sprite corruption, wrong stride or palette, the Artwork
  covering the battery corner, and a blank peripheral panel. Misses whether the numbers are truthful.
- **CI build matrix** — catches whether generated image data compiles and whether the declared Artwork
  name resolves. Misses whether it looks right.

- [ ] The Peripheral half draws a one-bit Artwork filling the panel.
- [ ] It shows its own battery, percentage and Charging Indicator in a reserved corner.
- [ ] The Artwork never overlaps the reserved corner.
- [ ] Which Artwork ships is chosen by a per-entry argument in the build matrix, with no source edit.
- [ ] The generation step verifies the emitted data decodes back to its source sprite.
- [ ] A deliberately corrupted sprite fails verification instead of shipping.
- [ ] The Central half's panel is unchanged by this work.

**Tracker:** https://github.com/AdrianBonpin/temper-case-and-config/issues/9
**Tracker state:** in_progress
**Status:** in_progress
