# 09: The repository describes what it now is

**What to build:** Someone who has never seen this repository can read it and flash both halves
correctly. The contributor documentation describes the new base and how to bump its pin, names the board
identifier and explains why the retired one no longer works, documents what does and does not trigger a
build, and states plainly that the Reserved Layer slots are load-bearing so the next person does not
delete them as dead code.

The README's feature list describes the owned display and stops naming modules that are no longer used,
and the dependency table matches what is actually fetched.

**Type:** chore

**Blocked by:** 04, 08, 10

**Seams:**
- **None automatic.** This ticket is verified by a reader following the documentation and producing a
  working flashed keyboard, which is the physical typing test performed from the docs alone.

- [x] Contributor documentation describes the new base, its pinning, and the procedure for bumping it.
- [x] It names the board identifier and explains why the retired name fails.
- [x] It states that the Reserved Layer slots are intentional and load-bearing.
- [x] It documents what triggers a build and what does not.
- [x] The README's feature list reflects the owned display and no longer names retired modules.
- [x] The dependency table matches the dependencies actually fetched.
- [x] The documentation explains how to recover a half after a bad or mismatched flash.
- [x] The documentation states that both halves must be flashed together.
- [ ] A reader following the documentation alone can build and flash both halves.
- [x] Nothing in the documentation contradicts the glossary's vocabulary.

**Deferred:** the unticked criterion is the one seam this ticket names — a reader building and flashing
from the documents alone, which needs hardware. Its machine-checkable half was run: the three build
commands in `AGENTS.md` were executed as printed against the pinned base and each exited 0 producing a
`zmk.uf2` (845 824 / 629 248 / 114 688 B), and the recovery and both-halves procedures were read against
the artifacts that exist. What remains is flashing the two images and typing on them.

**How the documented claims were checked.** Every number and quotation in `AGENTS.md`, `README.md` and
`boards/shields/temper/art/README.md` was re-derived from a build rather than copied: `zmk_keymap` is
`0x18c0` = 6336 B in `.bss` of a Central image, 6336 = 11 × 36 × 16, and `sizeof(struct
zmk_behavior_binding)` is 16 B in that image's DWARF against 12 B in the Peripheral's, matching the
documented `local_id` explanation and its config switches; the canvas figures and the graphics-library
claims they rest on were read out of the pinned LVGL source (`lv_draw_sw_transform.c` has no `I1` case and `L8` rotates through
`AL88`); the board-identifier failure, the `west init -l` workspace root, the `paths` trigger table, the
`config/temper.conf` boundary and the Reserved-Layer mechanism were each reproduced with the command the
document prints.

**Tracker:** https://github.com/AdrianBonpin/temper-case-and-config/issues/11
**Tracker state:** done
**Status:** done
