---
name: ti-3ds-bugs
description: The bug reports the user files from the 3DS (FFT 68k QA) - where they are kept for good (~/workspace/ti-bugs, outside git and worktrees), how to collect the ones still on the console, read the REPORT.md index, triage them (open/fixed/test, severity), and reproduce one (load its state on the console or replay it on the PC). Use when the user asks about their bugs ("récupère mes bugs", "les bugs que j'ai reportés", "la session de bugs", "quels bugs sont ouverts"), before fixing an FFT bug reported from the 3DS, and after fixing one (mark it fixed).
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
| `report.json` | title `<archive>_<DD-MM>_<SESSION>_<NN>`, description (often dictated, French), mode (snapshot / timeline), build, emulator |
| `screenshot.png` (+ `screenshot-raw.png`) | the screen at the bug, red pen strokes when annotated |
| `pre.t3s` + `pre-inputs.log` | snapshot: the machine 10-20 s before and the keys since |
| `state.t3s` | snapshot: the machine at the bug, rebuilt on the PC by replaying the pre-roll |
| `start.t3s` + `inputs.log` | timeline: the recording's start and its keys |
| `replay.json`, `preroll.gif` / `timeline.gif` | the PC replay: exact (same RAM hash) or not, and its film |
| `triage.json` | ours: `status` open / fixed / test, `severity` urgent / important / moyen / mineur, `notes` |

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
tools/ti3ds/build/ti3ds-pc IMG --load <root>/ID/pre.t3s --replay <root>/ID/pre-inputs.log --png-dir /tmp/f --every 2
```

## Working through them

1. `ti-3ds bugs collect` if the console is reachable (reports may still be pending on its SD,
   e.g. sent while the PC was off), then open `REPORT.md`: open bugs first, by severity.
2. Read each report's description and screenshot; the severity comes from the tester's own words
   ("bug urgent", "bug moyen") until set in `triage.json`.
3. Reproduce on the PC first (the replay above, frames read as PNGs only when needed), or on the
   console with `bugs load`. For FFT internals use `fftmem.py` (`TI_TARGET=3ds` on the console).
4. After a fix: `ti-3ds bugs mark ID fixed <commit and one line>` and `ti-3ds bugs report`.

Never edit `report.json` (it is the console's record and the dedupe key); triage goes in
`triage.json`.
