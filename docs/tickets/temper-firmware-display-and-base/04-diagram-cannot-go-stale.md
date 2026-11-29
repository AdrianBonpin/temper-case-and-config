# 04: The README's keymap picture cannot go stale

**What to build:** The diagram published alongside the firmware is generated from the live Keymap
during the build, so it always shows what the firmware actually does. Replacing the hand-dated picture
that has already drifted means the README stops being able to lie about the keymap.

From the owner's perspective: change a Binding, and the next successful build publishes a picture that
matches it, with no second manual step.

**Type:** feature

**Blocked by:** 02, 03

**Seams:**
- **Keymap diagram render** — catches the published picture drifting from the Keymap, malformed
  bindings the drawing tool cannot parse, and layer-count regressions. Misses everything about
  execution: a perfect diagram and broken firmware are entirely compatible.

- [ ] A successful build produces the Keymap diagram from the live Keymap as a downloadable artifact.
- [ ] Every layer is rendered, and the four Reserved Layer slots do not break generation.
- [ ] The committed picture the README points at is replaced by the generated one, or clearly marked as
      generated.
- [ ] Changing one Binding changes the next generated diagram with no other edit.
- [ ] Generation fails loudly rather than publishing a partial diagram.

**Tracker:** https://github.com/AdrianBonpin/temper-case-and-config/issues/6
**Tracker state:** in_progress
**Status:** in_progress
