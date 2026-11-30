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

- [x] A successful build produces the Keymap diagram from the live Keymap as a downloadable artifact.
- [x] Every layer is rendered, and the four Reserved Layer slots do not break generation.
- [x] The committed picture the README points at is replaced by the generated one, or clearly marked as
      generated.
- [x] Changing one Binding changes the next generated diagram with no other edit.
- [x] Generation fails loudly rather than publishing a partial diagram.

**Deferred:** criterion 1 was held open until a real GitHub run could settle "downloadable artifact",
which cannot happen on a feature branch; that run has since happened and the box is ticked (the run is
recorded at the end of this file). Everything else about it is measured. The new
`keymap-diagram` job is a second job, not a second workflow, so it inherits ticket 03's `on:` and
`concurrency:` blocks and runs inside the same run as the firmware. It renders at run time
(`./scripts/keymap-diagram.sh "$RUNNER_TEMP/temper_keymap.svg"`) from `config/temper.keymap` and the
`zmk,physical-layout` node in `boards/shields/temper/temper.dtsi`; it uploads
the `keymap-diagram` artifact with `if-no-files-found: error`, so a run whose render produced nothing
fails instead of publishing an empty artifact; and the job contains no `git` command at all, so it
commits nothing back and `assets/temper_keymap.svg` is only ever written by a human who reads the diff.

**Ruling on failing the run when the committed picture drifts:** endorsed. Making the drift check warn
instead of fail would leave the README able to lie while CI stayed green, which is the defect the
ticket exists to remove. The cost is that a keymap-only change is red until
`./scripts/keymap-diagram.sh` is run, and that is a single command with no toolchain beyond Python 3.12
(the script builds its own venv from pinned requirements). The failure is not a dead end: the artifact
is uploaded *before* the comparison, so the red run itself carries the correct picture, and the message
names the file, the command and the artifact. The interaction with ticket 03's trigger policy is
benign on the path that matters — a keymap or layout change matches `push.paths` (`config/**`,
`boards/**`) and a PR into `prod` runs regardless of paths, so the check always runs on the change that
can make the picture stale.

The residual tension, recorded rather than resolved: the ticket's own perspective paragraph says "no
second manual step", and for the artifact that is true, but the committed README copy still costs one
manual command. The alternative — a bot commit to `prod` — is worse than one command, and the ticket's
acceptance criteria only ask for the committed picture to *be* the generated one, which byte-comparison
now enforces.

**For the next mergers — two process facts, not fixed here:**

- The local gate (`.ci/build-temper.sh`) does **not** run the diagram job. It builds the three firmware
  entries and nothing else, so a stale `assets/temper_keymap.svg` passes locally and goes red only in
  CI. Run `./scripts/keymap-diagram.sh` yourself before trusting a green local gate on any ticket that
  touches the keymap.
- Any future ticket touching `config/temper.keymap` or `boards/shields/temper/temper.dtsi` must
  regenerate the committed SVG in the same commit. The comparison is byte-for-byte
  (`cmp -s assets/temper_keymap.svg "$RUNNER_TEMP/temper_keymap.svg"`), so a layout edit that only
  moves a key is enough to redden `prod`.
- Coverage hole in ticket 03's policy, same shape as O1: `push.paths` had no `scripts/**` or `assets/**`
  entry, so a push to `prod` that touched only the generator or only the committed SVG started no run
  and the drift check could not fire. PRs into `prod` are unaffected (no path filter), which is the
  normal route, so this bit only a direct push. **Closed in the review pass**: the workflow now lists
  both paths.

**Geometry audit (the crux):** no second geometry source. The generator hands the devicetree to
keymap-drawer — `draw <parsed> -d boards/shields/temper/temper.dtsi -l physical_layout0` — and this was
proven by moving one key's `x` in the dtsi alone and watching only that key's `translate()` change,
with every legend byte-identical. It reads the same two files for layer names, layer count and key
count only, to prove nothing was dropped; it never re-states a position, size or rotation.
`scripts/keymap-diagram-config.yml` holds two things, `parse_config.raw_binding_map`
(`"&studio_unlock": STUDIO`, a legend for a binding keymap-drawer does not know) and
`draw_config.footer_text`. Neither can drift against the firmware: a stale map entry is inert, and a
new behaviour without a legend fails generation rather than being drawn as devicetree text. The only
other file in the tree that mentions `key_physical_attrs` is `temper.dtsi` itself; there is no
`config/info.json`. `AGENTS.md`'s "Repository Structure" still claims one exists — stale documentation,
not a geometry source, and out of scope here.

**Tracker:** https://github.com/AdrianBonpin/temper-case-and-config/issues/6
**Tracker state:** done
**Status:** done

Verified by real CI after integration: workflow run 46275658884 (pull_request, integration head d691df6) passed
`Keymap diagram` in 16 s alongside all three firmware entries at `nice_nano//zmk`. `gh run download 46275658884
-n keymap-diagram` produced a 70 198-byte `temper_keymap.svg` byte-identical to `assets/temper_keymap.svg`
(`cmp` clean), so the artifact is downloadable from a successful run and is the same picture the README shows.
