# The merge gate: one keeper, a queue, three lanes, a nightly from-iso

Every merge into `main` passes `make -C games/fft/campaign ship-gate` (skill `ti-commit`,
step 10); there is no CI. Until 2026-12-21 each session ran it on its own merge under
`flock ~/workspace/.fft-ship-gate.lock`: ~6 min of checks became 15-30 min of wall clock
(a cold tree's inputs 535 s instead of 33 s warm, `golden-refresh` 10-12 min beside it), up to
1 h 10 of waiting on the lock with five sessions queued, and a rerun whenever main moved.
The user approved four changes ("go 1+2+3+4", 2026-12-21):

1. **One keeper, a merge queue** (`tools/bin/fft-gate`). A session pushes its branch, gets the
   person's OK on its ti-card, then `fft-gate submit BRANCH --card HASH`. One keeper, on a
   persistent warm worktree (`~/workspace/.fft-gate/tree`, detached, the main checkout's
   local tools linked), fetches main, merges every queued branch in submit order, runs ONE
   gate on the batch, pushes `HEAD:main` and deletes the merged branches on origin. A red
   batch is bisected (prefixes of the batch as merged) to the first branch that turns it
   red: the green prefix is pushed, the culprit reported `red` with its log, the rest stays
   queued. It holds the same lock for each batch, so a manual ship-gate still serializes.
   The card and the person's OK stay per branch: `submit` refuses a branch without a card,
   or whose card is stamped "à revoir"; a branch that moves after `submit` is refused (its
   card covered the submitted commit).
2. **No rerun when main moved by non-shipping files.** A green gate stays valid if every
   file of the commits that landed meanwhile is in the light class below or anywhere under
   `games/fft/studio/` (`gate_classify.MAIN_MOVED_OK`: the rule the sessions applied by hand
   on 2026-12-21 -- `games/fft/studio/`, `tools/bin/fft-studio`, `fft-effects`, `*.md` --
   widened to the light class, never narrower): the keeper merges main in, checks the doc
   index, and pushes.
3. **A fast lane for content rips** (`games/fft/tools/ship_gate.py`).
4. **`make from-iso` + golden nightly** instead of per merge (`fft-gate nightly`, a systemd
   user timer).

## The lanes (`games/fft/tools/gate_classify.py`; unsure = full)

| Lane | The diff touches only | The gate runs |
|---|---|---|
| light | Markdown; `studio/web/`; the Studios' servers and 3DS bridges (`hub items server sprite_server sceneserver fxserver tds sprite_tds scenetds sync3ds todo reports`.py); `check_*`/`test_*` files; `checks_outside.txt`; `tools/bin/fft-studio`, `fft-effects`, `fft-sprites`, `fft-scenes`; `tools/ti3ds/src/studio_*.inc`, `host_3ds.c` | the doc index; each touched `.py` compiled, `.json` parsed; `studio-test` (+ `sprite-studio-test`, `lookkit-test`, ti3ds `test` when theirs moved); each touched check's own make target |
| fast | besides those: the Studios' records (`manifest/maps/NNN.json`, `scenes/`, `sprites/`, `effects/`), what `fft-studio ship` writes (`shipped.mk`, `packages/shipped.json`, `packages/chapter-NN.json`, `maps/progress.json`), `golden.json`; the Studios' own code (`studio/*.py`: the old Studio-only rule skipped the gate, but it feeds the rips); **a story scene** (kind `story`: `scenes/stages/`, `scene_poses.json`, the scene tools `scenes scene_pack scene_stage scene_picture scene_film igros_scene common_portraits story_triggers`.py) | light's checks; the suites' inputs rebuilt serially (make remakes what is stale); the rebuilt files against `golden.json`; then at once `effect-pool-test packages-check packages-routing-check core-banks-check ram-check`, `real-check` when a bank other than a shipped map's or the shop's moved, and for each shipped map touched its kept views' depth against `FFT_CORE_DEPTH_MAX` plus the Studio's trial (record untouched: the merged record's banks on the shipped core, 6 v 6 started and played on ti3ds-pc: RAM, rotations, AI); every shipped map's when the trial's own tools moved (`studio/trial.py`, `tools/ti3ds_fft.py`, `ti3ds_ram.py`, `ti3ds_check.py`). A story scene adds `STORY_CHECKS` (each scene of the chapter played to its end, its packing, its dialogue, water and rain, no pose stored twice). No fluidity: no engine code moved. No check sees a wrong but valid pose or line: the card's film does |
| full | anything else (game C/asm, Makefiles, the generators in `games/fft/tools/`, `runtime/`, `lib/`, ti3ds-pc...) | the doc index; the inputs; `golden.json` as above; `run_checks.py test guard` (71 checks) beside every shipped map's depth + trial; `fluidity-check` |

`GATE_LANE=full` (`fft-gate submit --full`) forces the full gate; a lane weaker than the diff
needs is refused. The full lane checks what the gate checked before the lanes, plus every
shipped map's trial: the lanes never weaken it for engine, C, asm or flag changes.
`GATE_TRIALS=all` (`fft-gate submit --trials`) trials every shipped map whatever moved (a light
diff then runs the fast lane). Why the full lane trials every map: 8e9f3921 (an AI unit that
only walks turns the camera) broke map 34's trial through a full gate that ran none, and the
fast lanes after it trialled only the maps whose banks moved (2026-12-22). This full lane
replayed on 22939659 (8e9f3921 merged, its own trial) is red on map 34 alone, rot
[0, 0, 1, 2, 3], in 437 s; the six other maps and `test guard` green.

**Golden per merge.** The generated files the inputs rebuilt, in this run or in a red one
before it (`x/ship-gate/owed.json`), or whose golden entry the merge changed, are compared with `golden.json`; one the build moved is re-recorded and the
keeper commits it on the merge (`chore(fft): golden.json after BRANCH`); the moved list is in
`x/ship-gate/result.json`. A file the build makes for the
first time enters `golden.json` the same way, and from-iso in its empty tree is red on a file
without an entry (2027-01-02: 137 had none; `ffac.bin`, which no check reads, had gone stale and
turned two nights red: the inputs build it now). A golden entry the merge changed for a file the build did not
remake is red: a missing make dependency or a stale tree, which from-iso would not reproduce.

## Using it

```sh
git push -u origin BRANCH                     # then ti-card and the person's OK
tools/bin/fft-gate submit BRANCH --card HASH  # queued; starts the keeper if idle
tools/bin/fft-gate status BRANCH --wait       # until merged (exit 0) or red/conflict (exit 1)
tools/bin/fft-gate status                     # the queue, the keeper, the last night, the last results
tools/bin/fft-gate cancel BRANCH
tools/bin/fft-gate replay MERGE               # a past merge gated again in the keeper's tree, never pushed
tools/bin/fft-gate snapshot [--dry-run]       # the Studio server's live records onto main (below)
tools/bin/fft-gate snapshot --hold KIND --until COMMIT   # a kind waits for a fix to reach main
```

The keeper runs under `systemd-run --user -p MemoryMax=12G` (`fft-gate-keeper-*` units) from a
stable copy, `~/workspace/.fft-gate/bin/` (fft-gate and the gate tools): never from its own tree,
which it resets to main + a batch. That copy is written from `origin/main` only, freshly fetched
(when `submit` starts the keeper, when the keeper starts, after each push, by `install-nightly`),
never from the checkout a `submit` runs in: a branch cut before a gate fix would put its older
fft-gate back (`test_fft_gate.py`, `test_stable_ignores_old_submit`). Logs
in `~/workspace/.fft-gate/log/`, one line per gate in `batches.jsonl`, a status per branch in
`status/BRANCH.json`: `queued running merged red conflict refused cancelled`. A `conflict`
branch is merged with origin/main on its own branch, pushed and submitted again.

A manual `make -C games/fft/campaign ship-gate` still works on any merge (same lanes, same
lock); `GATE_BASE=REF` names what the diff is taken against (default `origin/main`).

## Records snapshots

The 8091 Studio server writes the user's live records in its own tree
(`.claude/worktrees/fft-studio-server`), where they were untracked: 51 scene records were lost
on 2026-12-19. `fft-gate snapshot` (timer `fft-records-snapshot.timer`, every 30 min, installed
by `fft-gate install-snapshot`) copies them onto main, from a tree of its own
(`~/workspace/.fft-gate/records`), never writing into the server's: `manifest/maps/NNN.json` and
`progress.json`, `scenes/`, `sprites/`, `effects/`, `batches/`, `ledger.jsonl` (a union: main's lines stay).
One branch per kind, `records/YYYYMMDD-HHMM-KIND`, submitted with `--records`: no card (the
user's standing OK, 2026-12-22) and never gated with code: card branches go first, records
only once no card branch is queued (`next_batch`), so a bisection stays in one family; a red
kind does not hold back the others. The keeper runs the tools installed when it started
(`~/workspace/.fft-gate/bin`): a change to these rules applies from its next start. Nothing changed: nothing is committed. Left out and said: a record being
written (next run), invalid JSON, a scene staged 'face' (it changes ffgd/ffflow). **A snapshot
never changes the game**: `submit --records` refuses a branch with anything but records, and a
gate that moves `golden.json` turns it red, never re-records it; those records ship with a card.
The same records again after a red, a refusal or a cancellation (`fft-gate cancel`) are not
resubmitted. `snapshot --hold KIND --until COMMIT` (`all`: every kind) keeps a kind out until
COMMIT is in origin/main (a test fix its records need), then the next run drops the hold
(`hold.json`). State in
`~/workspace/.fft-gate/snapshot/` (`last.json` per kind, `log.jsonl`). Updating the server's tree
to main, 8091 stopped: `fft-gate server-tree-update` (refused while 8091 listens) sets the
records aside in `~/workspace/.fft-gate/aside/DATE`, checks out origin/main and copies them back
over it (live wins, the ledger as a union; a record untouched on the server and the built
`maps/catalog.json` are main's), and takes the
generated data (`campaign/data`, `opening/data`) from the gate's tree: nothing builds the
server's, and the effect films crashed on data five days older than the code; a plain
checkout refuses or loses them.

## Nightly

`fft-gate nightly` (timer `fft-gate-nightly.timer`, 03:15, installed by `fft-gate
install-nightly`; `MemoryMax=12G`): main in an empty worktree, `make -C games/fft from-iso`
(disc hash, the pinned decompilation and PS1 core, every data file, `golden.py check`), then
the full gate there. Green: the tree is removed, `nightly/last-green.json` moves. Red: the tree
is kept, the empty tree's own golden is written beside it (`nightly/DATE/golden.json`, to commit
if the change was meant), and `~/workspace/.fft-gate/ALERT` names the step, its log and the
commits since the last green night; every `fft-gate status` prints it first. The timer runs
while the user's session is logged in (no linger).

## Measured

All on 2026-12-21, in the keeper's warm tree, on today's `main` (measured under the gate lock,
`systemd-run -p MemoryMax=12G`).

| Change | Before: old `ship-gate` | After: new gate |
|---|---|---|
| engine/tools (full lane) | 586 s (inputs 174, 71 checks 157, fluidity ~255) + golden-refresh `from-iso` 1059 s beside it: ~18 min wall | 212-271 s (inputs 33-40, `test` + `guard` 143-193, fluidity 36-38); golden from the rebuilt files, no `from-iso` |
| full lane + every shipped map's trial (2026-12-22, main 7f7e9ef5, back to back under the lock, load 9-16) | 305 s (inputs 34, `test` + `guard` 231, fluidity 40) | 370 s (inputs 33, 7 trials 101-116 s beside `test` + `guard` 297, fluidity 39): +65 s |
| map re-ship, Thieves Fort 91 (fast lane) | the full gate: ~18 min | 154 s (inputs 47, then studio-test 107 beside map 91 depth + trial 20 and 6 content checks 28); 196 s before studio-test ran in parallel |
| Studio code, `feat/fft-sprite-studio-triage` (fast lane) | the full gate: ~18 min | 362 s (inputs 225: its own banks rebuilt, studio-test 109, ti3ds test 29, sprite-studio-test 11, checks 27) |
| a story scene alone, a trial on 025 (fast lane, 2026-12-27) | full lane 827 s, and ~21 min of guard, fluidity and golden-refresh by hand before it | 228 s (inputs 127, checks beside studio-test 101); streams already packed are kept in `~/.cache/ti-zx0` (`TI_PACK_CACHE=0`: the nightly packs all) |
| docs, `docs/fft-ledger-scene-poses` (light lane) | 0 s (docs-only skip, by hand) | 0 s (doc index + syntax), automatic |
| cold tree | inputs 535 s | `from-iso` once, 1449 s (golden 294/294) |
| queue | up to 1 h 10 on the lock, a rerun on any main move | one gate per batch; no rerun when main moved only in `MAIN_MOVED_OK` paths |
