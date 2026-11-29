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

- [ ] Contributor documentation describes the new base, its pinning, and the procedure for bumping it.
- [ ] It names the board identifier and explains why the retired name fails.
- [ ] It states that the Reserved Layer slots are intentional and load-bearing.
- [ ] It documents what triggers a build and what does not.
- [ ] The README's feature list reflects the owned display and no longer names retired modules.
- [ ] The dependency table matches the dependencies actually fetched.
- [ ] The documentation explains how to recover a half after a bad or mismatched flash.
- [ ] The documentation states that both halves must be flashed together.
- [ ] A reader following the documentation alone can build and flash both halves.
- [ ] Nothing in the documentation contradicts the glossary's vocabulary.

**Tracker:** https://github.com/AdrianBonpin/temper-case-and-config/issues/11
**Tracker state:** in_progress
**Status:** in_progress
