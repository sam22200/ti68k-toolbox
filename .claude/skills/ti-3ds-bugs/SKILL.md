---
name: ti-3ds-bugs
description: The bug reports the user files from the 3DS (FFT 68k QA) - where they are kept for good (~/workspace/ti-bugs, outside git and worktrees), how to collect the ones still on the console, read the REPORT.md index, triage them (open/fixed/test, severity), reproduce one (load its state on the console or replay it on the PC), and hand fixed ones back for checking (a verification set of states on the fixed build, judged OK/KO in the console's menu). Use when the user asks about their bugs ("récupère mes bugs", "les bugs que j'ai reportés", "la session de bugs", "quels bugs sont ouverts"), before fixing an FFT bug reported from the 3DS, and after fixing one (mark it fixed, push it for verification, read the verdicts).
---

# ti-3ds-bugs: the bugs reported from the 3DS

The user plays FFT 68k on the 3DS and files reports with circle pad up (`ti-3ds` skill). Each
report is written to the console's SD first, then sent to the PC gateway. On the PC they are kept
in the **bugs root**, outside git and outside any worktree, so that no branch, worktree removal or
`git clean` deletes them:

- `~/workspace/ti-bugs/` (= `ti-bugs/` next to the main checkout), or `$TI3DS_BUGS`;
- the gateway (`ti-3ds gateway --start-whisper`) and `ti-3ds bugs ...` both use it.

Never commit it (FFT screenshots and states derive from the disc) and never delete a report:
mark it instead.

## One report: `<root>/<report_id>/`

| File | What |
|---|---|
| `report.json` | title `<archive>_<DD-MM>_<SESSION>_<NN>`, description (often dictated, French), mode (snapshot / timeline), build, emulator; `journal`: the last 60 game events before it (turns, actions, HP, screens, AMS errors), read it first |
| `screenshot.png` (+ `screenshot-raw.png`) | the screen at the bug, red pen strokes when annotated |
| `pre.t3s` + `pre-inputs.log` | snapshot: the machine 10-20 s before and the keys since |
| `state.t3s` | snapshot: the machine at the bug, rebuilt on the PC by replaying the pre-roll |
| `start.t3s` + `inputs.log` | timeline: the recording's start and its keys |
| `replay.json`, `preroll.gif` / `timeline.gif` | the PC replay: exact (same RAM hash) or not, and its film |
| `triage.json` | ours: `status` open / fixed / test, `severity` urgent / important / moyen / mineur, `notes`; after a verification push `verified` pending / ok / ko, `verified_note`, `verified_at`, `verified_build`, `verifications` (every verdict) |
| `verify.t3s` | ours: the state on the FIXED build just before the bug, for `bugs verify-push` |

States leave the console as T3SD deltas against the pushed build; the gateway stores them whole
(the build it needed is cached in `<root>/.bases/`).

## Commands

```sh
ti-3ds bugs collect          # pull what the console has and the root lacks (console on, ti3ds running)
ti-3ds bugs report           # regenerate <root>/REPORT.md: index table + one section per report
ti-3ds bugs                  # list: date, id, mode, title, description
ti-3ds bugs mark ID fixed severity=moyen fixed in abc1234, Ramza's turn order
ti-3ds bugs mark ID test     # not a bug (a tester's or a development check): listed apart
ti-3ds bugs load ID [--pre]  # the console back at the bug (or 10-20 s before)
ti-3ds bugs replay ID        # replay on the PC again: verdict + GIF
ti-3ds bugs verify-push ID[=STATE.t3s]... [--replace]   # fixed bugs to the console's Correctifs menu
ti-3ds bugs verify-pull      # the console's OK / KO verdicts -> triage.json (the gateway gets them live)
ti-3ds bugs verify-clear [ID... | --all]
tools/ti3ds/build/ti3ds-pc IMG --load <root>/ID/pre.t3s --replay <root>/ID/pre-inputs.log --png-dir /tmp/f --every 2
```

## Working through them

1. `ti-3ds bugs collect` if the console is reachable (reports may still be pending on its SD,
   e.g. sent while the PC was off), then open `REPORT.md`: open bugs first, by severity.
2. Read each report's description and screenshot; the severity comes from the tester's own words
   ("bug urgent", "bug moyen") until set in `triage.json`.
3. Reproduce on the PC first (the replay above, frames read as PNGs only when needed), or on the
   console with `bugs load`. For FFT internals use `fftmem.py` (`TI_TARGET=3ds` on the console).
4. After a fix: `ti-3ds bugs mark ID fixed <commit and one line>` (that line is shown to the
   tester as "Corrigé :", write it for them) and `ti-3ds bugs report`.
5. Hand the fixes back for checking (the tester's verdict, not ours, closes a bug):
   - push the fixed build: `ti-3ds push fft-core.89g chapter-01.89g --name fix-<topic>` (the
     console then runs it: it is the base the states are sent against);
   - per fixed bug, a T3S1 made **on that build** just before the bug's moment, in
     `<root>/<id>/verify.t3s`: on the PC host from the pushed build's state
     (`ti-3ds push` prints nothing of it: the latest `tools/ti3ds/build/cache/*.t3s`), e.g.
     `ti3ds-pc IMG --load BUILD.t3s --keys ... --frames N --save <root>/<id>/verify.t3s`, or a
     scenario/injection door of the game; check it shows the moment (`--shot`) before pushing;
     FFT: `make -C games/fft/campaign story-check STATES=DIR` walks chapter 1 on the shipped
     packages and keeps orbonne, ramza-menu, b3-charging, ramza-move, academy-save, deployment,
     gariland and worldmap as .t3s (~30 s), each asserted in RAM on the way;
   - **saves taken from a report go back ARCHIVED**: set the `.89y`'s attribute byte (offset
     0x49) to 2 before `--send`, then check `ti-mem heap` lists no `ffsave*` block. Orbonne
     starts with ~290 bytes of RAM free: a 4.7 KB slot sent as a RAM variable (attribute 0)
     made the tester's next battle stop at "Not enough RAM" (e0365ca8, 2026-12-05), a bug of
     our state, not of the game;
   - `ti-3ds bugs verify-push ID... [--replace]`: the console opens Commandes > Correctifs;
     each verdict comes back to `triage.json` (`verified` ok / ko and the tester's note) and to
     REPORT.md's "3DS check" column. A KO stays `fixed` in `status`: reopen it by hand after
     reading the note. Re-pushing an ID resets it to `pending`.

Never edit `report.json` (it is the console's record and the dedupe key); triage goes in
`triage.json`.
