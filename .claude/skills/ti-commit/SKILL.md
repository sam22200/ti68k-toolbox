---
name: ti-commit
description: "Commit and push this TI-89 project's changes to its GitHub repository (sam22200/ti68k-toolbox) on a branch per task (merged into main once its tests pass), with Conventional / Semantic Commit Messages, split into small review-friendly commits (one per concern), updating the project's docs (README.md files, CLAUDE.md, SKILL.md files, the knowledge base) first when the change makes them stale. Use whenever the user asks to commit, \"commite\", \"fais un commit\", push, or wants the work saved to GitHub."
---

# ti-commit (Conventional Commits, a branch per task, docs kept in sync, push)

Commits follow the Semantic Commit Messages convention
(https://gist.github.com/joshbuchea/6f47e86d2510bce28f8e7f42ae84c716). Default to **several small
commits, one per concern**; a single big commit is the fallback, not the target. Work happens on
**a branch per task** (never commit on `main` directly), pushed, then merged into `main` when the
task is done and its tests pass.

## Message format

```
<type>(<optional scope>): <subject>

<optional body: what & why, one bullet per logical change>

Co-Authored-By: <model trailer required by the environment, if any>
```

Example: `feat(runtime): add TileMap engine to the TI backend`

- **subject**: imperative, present tense ("add", not "added"), no trailing period, ≤ ~70 chars,
  in English (project files are in English).
- **scope** (optional): the top-level area: `runtime`, `campfire`, `lib`, `experiments`, `tools`,
  `skills`, `kb` (knowledge base), a game name.
- **body**: bullets, not prose, one line each; nest a sub-bullet for the detail (file, flag,
  measured value); backtick identifiers; skip the body when the subject says it all. Measured
  results (cycles, sizes, checksums) and "verified on the Titanium" belong in the body.

| type | when |
|------|------|
| `feat` | a new feature, game, runtime capability |
| `fix` | a bug fix |
| `perf` | faster or smaller with the same behaviour (measured) |
| `docs` | documentation / knowledge base only |
| `style` | formatting only |
| `refactor` | restructuring, no behaviour change |
| `test` | tests, cross-checks, benchmarks only |
| `chore` | build, tooling, `.gitignore`, deps |

## Workflow

1. **Repository check.** `git status`, `git remote -v`, `git branch --show-current`. The remote is
   `https://github.com/sam22200/ti68k-toolbox` (default branch `main`). If the repo or remote is
   missing, stop and tell the user rather than creating one silently.
   Identity: this repo commits as the personal address, set locally
   (`git config user.email` must print `coz.samuel@gmail.com`, not the global work address); if it
   does not, run `git config user.email coz.samuel@gmail.com` before committing.

2. **FFT: the battle guard before any commit that changes what the calculator runs in
   `games/fft`** (C, asm, generated banks, build flags; skip it, and the card's test-states,
   for docs, plans and PC-only tools, and for a content rip --
   `games/fft/tools/gate_classify.py origin/main` says `light` or `fast`: the queue's
   lanes run the checks that content reaches, `campaign/MERGE_GATE.md`) —
   `make -C games/fft/campaign test-guard-j` (both suites, 52 checks, after a code change:
   inputs serially ~2 min, then every check at once ~2-4 min on a machine loaded by other
   sessions, the longest being `chapter1-monster-battle-check` and `fft-studio-test`; the
   battle checks link the battle compiled once per flag set, skill `fft-combat-checks`;
   `guard-j` alone, or the serial `guard`, ~4 min) must end with
   `run_checks: checks in N s, all passed` (`guard`: `guard: every battle rule holds`). It replays
   the rules a player notices on the SHIPPING effect flags: every effect fits the pool and
   draws on every cast, the Move reach is right after any effect, an area cast ends, every
   unit on screen is drawn on every frame, the battle keys, the water glints while the
   camera pans, and whole battles (AI on both sides, AI area casts marking the tiles they
   hit) that end with no stalled turn at the original's walking pace; then `real-check`
   builds the packages and runs them on the real AMS headless (ti3ds-pc): no AMS error, the
   Move rings and the cursor's unit plate (portrait included) on screen in the first frames
   (`RING_MAX`, `PLATE_MAX`), the pace no slower than `campaign/ti3ds_baseline.json` (5 % fewer fps, 10 % more
   dropped frames at most; the build of 22fa453)
   and `ram-check` walks every battle of the chapter and plays it: each must start and keep
   its heap margin (`campaign/ram_baseline.json`, a deliberate change: `ti3ds_ram.py ... --save-baseline`)
   (the parallel run is the one to use). A
   deliberate pace change rewrites the baseline: `ti3ds_check.py ... --save-baseline`. A failure blocks the commit: fix it, or tell the user which rule fails and why.
   Then, on the packages the guard built, the speed guard: `make -C games/fft/campaign
   fluidity-check` (~3 min) must end with `no more than 10 % slower than the target build`.
   It plays Gariland on ti3ds-pc without a surface layer and with the costliest one, held
   to `fluidity_baseline.json`: the speed of the committed code (the user, 2026-12-14:
   that speed is the guard, "pas une baisse de plus de 5 ou 10 %"; saved again 2026-12-15 on
   fix/fft-fluidity-check). A deliberate change of pace, approved by the user, rewrites it:
   `check_fluidity.py ... --save-baseline fluidity_baseline.json`, **from packages built on
   committed code only**: 22fa453's target was played on a worktree's uncommitted changes, and
   no committed build reproduced its plates, menu and rings (2 frames early). A failure blocks
   the commit like the guard's. A re-record of any of the three targets that drifts from the
   anchor (`campaign/baseline_history.py`, 7af9610) beyond the check's tolerance is refused
   unless the user accepts it: `--accept-drift "their words"`. Commit the new lines of
   `campaign/baseline_history.jsonl` (runs and re-records) with the change, the ship-gate's
   with the merge's chore commit.
   A bug found by hand that no rule caught gets a new rule there (skill `fft-combat-checks`).

3. **Branch: one per task** (a task = what the user asked for: a feature, a fix, a port step, a
   room; not one per commit).
   - Name: `<type>/<scope>-<short-desc>`, lowercase, hyphens: `feat/ffa-equip-lists`,
     `fix/tools-ti-cycles-strlen`, `docs/skills-art-refs`.
   - On `main`: create it before the first commit, `git switch -c <branch>` (uncommitted changes
     follow). Start from an up-to-date `main` (`git pull --ff-only` first when the tree is clean).
   - Already on the task's branch: keep committing there. On another task's branch with
     unrelated changes: ask which branch they belong to.

4. **Files to commit: only this session's work.**
   - Stage by **explicit path** (`git add <path> ...`); never `git add -A`, `git add .` or `-u`.
   - Leave the user's own unrelated modifications alone (do not stage, do not unstage).
   - **Never commit what `.gitignore` keeps out**, even with `-f`: TI OS images and TiEmu
     profiles (`tools/rom`, `tools/tiemu`), third-party tools and sources (`tools/gcc4ti*`,
     `tools/extgraph`, `sources/`, `ffa_en/`), `runtime/platform-sw/amsfont.h` (TI font data),
     build outputs (`*.89z`, `*_pc`, `*_test`). Check `git status --short` before each commit.
   - If unsure whether a file is yours, list the candidates and ask.

5. **Docs delta check** (skip silently for trivial changes: typos, formatting, test-only).
   Look at the diff and ask whether it makes any of these stale, then fix the **minimal delta**
   (only the sections the diff invalidates, same structure and tone, no rewrites):
   - `README.md` (root: layout table, quick start, "not in the repository") and the `README.md`
     of every touched directory (`runtime/README.md`, `games/<game>/README.md`);
   - `CLAUDE.md` (workflow, hard-won rules, layout);
   - `SKILL.md` files under `.claude/skills/` (`ti89-c-dev`, `ti89-emulator`, this one);
   - the knowledge base `.claude/skills/ti89-c-dev/reference/*.md`: a new **verified** platform fact
     (bug, cost, pitfall) goes to `ti68k-c-patterns.md` or `ti68k-performance.md`, marked
     **verified** only if it ran in the emulator;
   - FFT: `games/fft/CLAUDE.md`, the index of every FFT document and skill. When a `.md` under
     `games/fft` or an `fft-*` skill is added, removed, renamed or retitled, run
     `games/fft/tools/doc_index.py` and commit `games/fft/CLAUDE.md` with it. Before every FFT
     commit, `games/fft/tools/doc_index.py --check` must print `is current` (0.2 s).
   Typical triggers: new directory or game, new/changed `make` target or tool option, new runtime
   API, changed build command or size, a measured cost, a platform bug found.
   Doc edits are their own `docs:` commit, last, unless a one-liner belongs with its change.
   Never write project facts into the user-global `~/.claude/CLAUDE.md`.

6. **Split into commits** (below), in dependency order. Each commit must build on its own.

7. **Messages from context.** Use what was done and measured in the conversation. If your
   confidence in the type or the subject is below 80 %, ask the user.

8. **Commit group by group**: stage that group's explicit paths, commit, next group. Append the
   `Co-Authored-By:` trailer the environment mandates, if any.

9. **Push the branch**: `git push -u origin <branch>` (later pushes: `git push`). Never
   force-push. If the push is rejected, stop and report; do not rebase or overwrite without the
   user.

10. **Merge into `main`** when the task is done: its tests pass (`make test`, and `make xcheck`
   for a runtime game) and the user has not asked to keep it open.
   **A change to FFT's battle core also needs `make -C games/fft/campaign packages`**: the
   checks build test programs, which have no packer, so only that build sees the resident's
   hard limit. It fails with `Program size of N bytes exceeds maximum by M`; the answer is to
   move cold code into a module image, not to shrink the feature. Otherwise leave the branch
   pushed and say it is not merged yet.
   **The merge gate goes through the queue** (`tools/bin/fft-gate`, `games/fft/campaign/MERGE_GATE.md`;
   the user's "go 1+2+3+4", 2026-12-21) for every merge that touches `games/fft` or the code
   it builds on (`runtime/`, `lib/`, `tools/`): sessions no longer merge into main nor run the
   gate themselves. Push the branch, make its card (step 11) and get the person's OK, then:
   ```sh
   tools/bin/fft-gate submit <branch> --card <card hash>   # refused without a card, or stamped "à revoir"
   tools/bin/fft-gate status <branch> --wait               # run in the background: exit 0 merged, 1 red/conflict
   ```
   One keeper, on a warm worktree (`~/workspace/.fft-gate/tree`), merges every queued branch
   onto main (`merge: <branch>`, `--no-ff`), runs ONE `make -C games/fft/campaign ship-gate`
   on the batch under `~/workspace/.fft-ship-gate.lock`, pushes `HEAD:main` and deletes the
   merged branches on origin; a red batch is bisected to the first branch that turns it red,
   the green prefix is pushed, the rest stays queued. Do not push after `submit`: a branch
   that moves is refused (its card covered the submitted commit); fix, push, card, submit again.
   **A red: read the step's own log**, in the keeper's tree: `~/workspace/.fft-gate/tree/games/fft/campaign/x/ship-gate/*.log`
   (grep `make\[1\]: \*\*\*`); the batch's log is cut short. A check that is green in the branch's worktree and red there
   points at what git does not carry: on 2027-01-01 the keeper's tree used the main checkout's older `tools/bin/ti-cycles`.
   The gate's lane comes from the batch's diff (`games/fft/tools/gate_classify.py`; unsure = full):
   - **light** (seconds): only docs (Markdown), the Studios' web clients and servers
     (`games/fft/studio/web/`, `hub items server sprite_server sceneserver fxserver tds
     sprite_tds scenetds sync3ds todo reports`.py), checks and their tests (`check_*`,
     `test_*`, `checks_outside.txt`), `tools/bin/fft-studio`, `fft-effects`, `fft-sprites`,
     `fft-scenes`, the 3DS app's Studio pages
     (`tools/ti3ds/src/studio_*.inc`, `host_3ds.c`): the doc index, each touched `.py`
     compiled and `.json` parsed, `studio-test` (and the touched Studio's own test, ti3ds
     `test`), each touched check's own make target. The old docs-only, test-flow-only and
     web/server Studio-only rules; run `tools/ti3ds/build-3ds.sh` yourself when the 3DS app
     changes (the keeper has no devkit);
   - **fast** (2-4 min warm): besides those, only content rips -- the Studios' records
     (`manifest/maps|scenes|sprites|effects/*.json`), what `fft-studio ship` writes
     (`shipped.mk`, `packages/*.json`, `maps/progress.json`), `golden.json`, and the Studios'
     own code (`games/fft/studio/*.py`, the old Studio-only rule): the inputs
     rebuilt, the rebuilt files against golden, then effect-pool, packages, routing, core
     banks, `ram-check`, `real-check` when a core bank moved, and per shipped map touched its
     depth budget and the Studio's 6 v 6 trial on the merged record (every shipped map's
     when `studio/trial.py` or `tools/ti3ds_fft|ram|check.py` moved). No fluidity. **A story
     scene** (its record, `scene_poses.json`, the scene tools: kind `story`) is in this lane too,
     with the scene checks (`STORY_CHECKS` in `ship_gate.py`): run no guard, fluidity or
     golden-refresh by hand for it;
   - **full** (~6 min warm): anything else -- game C/asm, Makefiles, build flags, generators
     (`games/fft/tools/`), `runtime/`, `lib/`, `ti3ds-pc`:
     the doc index, the inputs, golden, `run_checks.py test guard` beside every shipped
     map's depth + trial, `fluidity-check`: the checks of the gate before the lanes, plus the
     trials. `fft-gate submit --full` forces it; `--trials` (`GATE_TRIALS=all`) trials every
     shipped map in any lane.
   **Golden.** `make from-iso` no longer runs per merge: the files the gate's build moved are
   re-recorded in `games/fft/manifest/golden.json` and the keeper commits it on the batch
   (`chore(fft): golden.json after <branch>`); `fft-gate nightly` rebuilds main from the disc
   in an empty worktree every night and red-flags it in `~/workspace/.fft-gate/ALERT` (printed
   by every `fft-gate status`) with the commits since the last green night. A red night is
   fixed first, on its own branch, through this same queue.
   **Main moved.** If the commits that landed during the gate touch only light-class files or
   `games/fft/studio/` (`gate_classify.MAIN_MOVED_OK`), the keeper merges main in and pushes
   without a rerun; anything else reruns the gate. A manual merge applies the same rule:
   `python3 games/fft/tools/gate_classify.py <gated base> origin/main` lists the moved files.
   **Red refuses the push**, whatever turned it red: read the log `fft-gate status` names,
   fix it on the branch, push, card, submit again. Never call a red "already broken on main"
   (2026-12-15: two merges did, studio-test stayed red): if `origin/main` itself is red, say so
   to the user and fix main first on its own branch, through the queue. `conflict`: merge
   origin/main into the branch, push, submit again.
   A manual gate still works for a merge done by hand (same lanes, same lock):
   `flock ~/workspace/.fft-ship-gate.lock make -C games/fft/campaign ship-gate` on the merge
   result, then `git push origin HEAD:main`; prefer the queue. A merge of another game's
   docs only needs no gate.

11. **The card: the person's review step** (after the last commit, before step 10's
    `fft-gate submit`: the queue takes only a branch whose card exists and is not stamped
    "à revoir"). `tools/bin/ti-card <merge or commit>` writes a card for ti-view's
    Commits page (`http://<PC IP>:8000/`), where the person stamps it OK or À revoir:
    - `--title`: the change in a few words, in French (the person reads French);
    - `--summary`: two or three sentences, French: what changed and why, for a player;
    - the four parts, each repeatable, French, one short line each:
      `--win` the victories (what now works, what got better, with the number);
      `--risk` the doubts: where it can break, what is not verified, what got worse -- be
      honest, this is where the person looks first;
      `--concession` the trade-offs accepted and what they cost (a skipped frame, RAM, a
      shortcut kept as minor);
      `--check` what the person should try by hand to see what tests cannot (on the
      calculator: a key sequence, a screen, a feeling of pace);
    - FFT: `--metrics games/fft/campaign/x/ti3ds-check/result.json --film` (real-check wrote
      it in the guard): the shipped build's numbers before/after and the same Orbonne moment
      on the previous card's build and this one, side by side (~30 s);
    - `--media FILE=CAPTION` for any review picture or GIF made during the task.
    - FFT: `make -C games/fft/campaign test-states` too, so the person can ask "pousse le
      build à tester" and get TiEmu on the right moment at once (`ti-push NAME`); name the
      states worth trying in `--check` (e.g. "ti-push ramza-move : marche jusqu'au toit").
    Give the person the card's link in the report.

12. **Report** the branch, each commit (short hash, subject, files), whether it was merged into
    `main` (`fft-gate status <branch>`: `merged` and main's sha, or why not), and the repo URL.

## Splitting into commits

**Size target: ~300 changed lines per commit** (`git diff --numstat -- <paths>`; for new files
their line count). A review-ergonomics target, not a limit.

Group by concern, in this order when present:
1. tooling / build — `tools/bin/*`, `rt.mk`, Makefiles, `.gitignore` (`chore`)
2. runtime core and backends — `runtime/core`, `runtime/platform-*` (`feat`, `fix`, `perf`)
3. shared code — `lib/` (`feat`, `perf`)
4. games — one game per commit (`feat(<game>)`, `fix(<game>)`)
5. experiments and benchmarks (`test`, `perf`)
6. tests (`test`) — with the code they cover when that stays near the target
7. docs, skills, knowledge base (`docs`)

Rules:
- A file belongs entirely to one commit: no `git add -p`, no partial hunks.
- Every commit stands on its own (builds; references nothing that lands later). If a split would
  break that, keep the files together even over the target.
- Don't split for the metric's sake: one generated file, one new game or one mechanical rename
  stays in one commit. A single commit with a bulleted body is a normal outcome; say so.
- A first import of existing work may be several commits by area (runtime, games, lib, tools,
  experiments, docs), each a coherent snapshot.
