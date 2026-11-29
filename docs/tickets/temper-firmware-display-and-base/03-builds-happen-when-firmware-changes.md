# 03: Builds happen when firmware changes

**What to build:** The run list tells the truth. A push to the maintenance branch that touches only
case models or documentation starts no build. A version tag always produces artifacts. A pull request
into the maintenance branch builds once instead of twice. A rapid follow-up push cancels the run it
superseded.

From the owner's perspective: the builds that exist are the builds that were worth running, and the
newest commit is never waiting behind a stale one.

**Type:** infra

**Blocked by:** None (can start immediately)

**Seams:**
- **CI build matrix** — catches whether the trigger rules admit and exclude the intended events, by
  observing which runs start. Misses nothing about firmware correctness; a wrongly-triggered build
  still produces correct firmware.

- [ ] A push to the maintenance branch touching only case or documentation files starts no build.
- [ ] A push to the maintenance branch touching firmware-relevant paths starts exactly one build.
- [ ] A version tag produces firmware artifacts.
- [ ] A pull request targeting the maintenance branch builds once, not a second time alongside its push.
- [ ] A second push to the same ref cancels the in-flight run for the first.
- [ ] Manual dispatch from the maintenance branch still produces artifacts.
- [ ] A push to a feature branch outside these rules starts no build.
- [ ] Firmware artifacts remain downloadable from a successful run.

**Tracker:** https://github.com/AdrianBonpin/temper-case-and-config/issues/5
**Tracker state:** in_progress
**Status:** in_progress
