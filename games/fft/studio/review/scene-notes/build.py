"""scenes.json for the scene review (serve.py): chapter I's 17 cut-scenes and 10 battle dialogues, read-only
from the scene session's worktree. Per scene: its lines in time order, each with the PS1 picture
where it opens (track lines' i), the TI frame where it opens and where its key closes it (32 Hz),
and the battle stretches the TI cuts (from_i..to_i on the PS1 film, collapsed to one TI moment)."""
import json, subprocess, sys
from pathlib import Path
import numpy as np

SRC = Path(sys.argv[1])                     # games/fft of the scene worktree
# The films' commit names the results file: remarks on new films never join an older card's.
CARD = subprocess.check_output(['/usr/bin/git', '-C', str(SRC), 'rev-parse', '--short=7', 'HEAD'], text=True).strip()
OUT = Path(sys.argv[2]) if len(sys.argv) > 2 else Path(__file__).resolve().parents[3] / 'x/review/scene-notes'
OUT.mkdir(parents=True, exist_ok=True)
W = SRC / 'x/studio/scenes'
TI_HZ = 32
rows = {}
for n in range(1, 5):
    p = SRC / ('campaign/census/chapter-%02d.json' % n)
    if p.exists():
        c = json.loads(p.read_text())
        for kind, ss in (('scene', c['scenes']), ('battle', c['story_battles'])):
            for s in ss:
                rows[s['scenario'].lower()] = (n, kind, s['map_name'])
out = []
for sid in sorted(rows, key=lambda s: int(s, 16)):
    chapter, kind, name = rows[sid]
    d = W / sid
    if chapter != 1 or not (d / 'ti-real/compare.json').exists():
        continue
    tr = json.loads((d / 'ps1/track.json').read_text())
    cmp = json.loads((d / 'ti-real/compare.json').read_text())
    nti = np.load(d / 'ti-real/frames.npy', mmap_mode='r').shape[0]
    keys = sorted(json.loads((d / 'ti-real/keys.json').read_text()))
    timing = sorted(cmp['timing'], key=lambda t: t['ti'])        # the TI's boxes, closed in this order
    for k, t in enumerate(timing):
        t['close'] = keys[k] if k < len(keys) else None
    lines = []
    for l in sorted(tr['lines'], key=lambda l: l['i']):
        sec = l['f'] / 60.0                                       # timing[].ps1 is the PS1 clock
        m = [t for t in timing if abs(t['ps1'] - sec) < 0.06]
        t = min(m, key=lambda t: t['ti']) if m else None
        lines.append(dict(id=l['message'], speaker=l['speaker'], text=l['text'], ps1=l['i'], sec=sec,
                          ti=None if t is None else min(nti - 1, round(t['ti'] * TI_HZ)),
                          ti_close=None if t is None else t['close']))
    cuts = []
    for c in cmp.get('cuts') or []:
        # the TI moment of the cut, from the line just after it (the PS1 clock runs 1:1 there)
        nxt = next((l for l in lines if l['sec'] >= c['b'] and l['ti'] is not None), None)
        prv = next((l for l in reversed(lines) if l['sec'] <= c['a'] and l['ti'] is not None), None)
        if nxt is not None:
            t = round(nxt['ti'] - (nxt['sec'] - c['b']) * TI_HZ)
        elif prv is not None:                                     # a cut after the last line
            t = round(prv['ti'] + (c['a'] - prv['sec']) * TI_HZ)
        else:
            continue
        cuts.append(dict(from_i=c['from_i'], to_i=c['to_i'], ti=max(0, min(nti - 1, t)), seconds=round(c['b'] - c['a'], 1)))
    for l in lines:
        del l['sec']
    out.append(dict(id=sid, name=name, kind=kind, ps1_n=tr['n'], ps1_fps=tr['fps'], ti_n=nti, ti_fps=TI_HZ,
                    lines=lines, cuts=cuts))
json.dump(dict(card=CARD, src=str(W), scenes=out), open(OUT / 'scenes.json', 'w'), ensure_ascii=False, indent=1)
print(len(out), 'scènes', sum(len(s['lines']) for s in out), 'répliques',
      sum(1 for s in out for l in s['lines'] if l['ti'] is None), 'sans TI', sum(len(s['cuts']) for s in out), 'coupes')
for s in out:
    miss = [l['id'] for l in s['lines'] if l['ti'] is None]
    print(s['id'], s['kind'][:6], s['name'][:30].ljust(30), len(s['lines']), 'cuts', len(s['cuts']), 'missing', miss)
