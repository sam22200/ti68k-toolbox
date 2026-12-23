# Review tools: the user's look duels and scene remarks

Two small local web pages the user reviews FFT rips with, by mouse, keyboard and voice. Each is a
page plus a tiny server on 127.0.0.1 built on `reviewkit.py`: the page comes from here, every
picture, list and result from a data folder that git ignores (`games/fft/x/review/<tool>` by
default; the user's own copies live in `~/workspace/ti-review/<tool>`, outside every worktree).
Voice goes through SamWhispers' whisper-server on 127.0.0.1:8178 (`ti-3ds gateway
--start-whisper` starts it) with a French vocabulary prompt per tool.

Results are posted as the user works. A post holding fewer entries than the file on disk first
keeps a dated copy (`result-<key>-HHMMSS.json`): a page opened empty in another tab once wiped a
review. Test a page with `window.send = () => Promise.resolve()` set first, and on a copy of the
data folder.

## Look duel (port 8293)

    tools/pyenv/bin/python games/fft/studio/review/look-duel/fetch.py b004 [DATA]   # map Studio 8091 up
    tools/pyenv/bin/python games/fft/studio/review/look-duel/serve.py 8293 [DATA]

Per map of a Studio batch: four duel steps (one per view), then an overview with a global pick
and a dictated note; a final global note. Blind: which side is the proposed look flips per map
and is revealed only in `result-<batch>.json` (`flips`). The seven views on top (three of each
proposition around the PS1 reconstruction) and the two big ones below are canvases drawn at a
whole factor of SCREEN pixels (`devicePixelRatio` includes the browser zoom), never scaled by
CSS: a CSS-scaled image measured about 7 % wrong pixels at ×2. A ×3 lens over the small views
and the PS1 mirrors the same spot on the other proposition. Keys: Space = mic, Enter = stop the
mic (never validates while recording or transcribing), 1 / 2 = pick, ← = back. A dictation that
starts with « proposition 1/2 » (or « prop », « la 2 ») picks; a later mention does not.

## Scene remarks (port 8294)

    tools/pyenv/bin/python games/fft/studio/review/scene-notes/build.py SCENE_WORKTREE/games/fft [DATA]
    tools/pyenv/bin/python games/fft/studio/review/scene-notes/serve.py 8294 [DATA]

Chapter I's cut-scenes and story-battle dialogues, PS1 reconstruction and real TI player film side
by side, read in place from the scene worktree's `x/studio/scenes/<sid>/` (`ps1/track.json`,
`ps1/frames/`, `ti-real/{compare,keys}.json`, `ti-real/frames.npy`): rebuild after a refilm.
Lines are matched on the PS1 clock (`timing[].ps1` = `lines[].f / 60`; `timing[].line` counts
the TI's boxes, not the track's lines). The TI picture of a line is taken just before the key
that closes it. Battle stretches the TI cuts (`compare.json` `cuts`, `from_i`..`to_i`) are
skipped on the PS1 side and hatched on the bar. Keys: Space = play to the next line, ← → =
lines, M = mic (M or Enter stops it). Dictation only appends to the line's remark; 🗑 or ✕
deletes one.
