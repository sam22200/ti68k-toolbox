#!/usr/bin/env python3
"""What each story battle of Chapters II to IV still needs, from the disc's census and the manifests:
its map's rip, the units against the core's thirteen, an upper floor, the weather, the techniques the
core cannot play (ability_gaps.py); then the named characters without an approved look.

    chapter_gaps.py            writes .claude/skills/fft-next-chapters/references/battles.md
    chapter_gaps.py --check    that file is today's"""
import argparse
import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parents[1]
ROOT = HERE.parents[1]
sys.path[:0] = [str(HERE / 'tools'), str(HERE / 'studio')]
import ability_gaps
import battle
import common_tables
import core_audit
import extract

OUT = ROOT / '.claude/skills/fft-next-chapters/references/battles.md'
UNIT_MAX = 13                       # FFT_CORE_UNIT_MAX


def text():
    cue = str(core_audit.DEFAULT_DISC)
    d = battle.Disc(cue)
    disc, files = extract.disc_files(cue)
    attack = disc.read(*files['EVENT/ATTACK.OUT'])
    records = common_tables.battle_records(d)
    catalog = {m['map']: m for m in json.loads((HERE / 'manifest/maps/catalog.json').read_text())['maps']}
    rips = json.loads((HERE / 'manifest/maps/progress.json').read_text())['maps']
    looks = {p.stem: json.loads(p.read_text()).get('look', {}).get('state') for p in (HERE / 'manifest/sprites').glob('*.json')}
    out = ['# Chapters II to IV, battle by battle', '',
           'Written by `games/fft/tools/chapter_gaps.py`, not by hand.', '',
           '- **Units**: on the field at the start, plus the squad deployed, and those an event brings in later; the core holds thirteen (**bold**: too many if all are there).',
           '- **Upper**: units standing on an upper floor. - **Techniques**: those the core cannot play yet, by ability id.', '']
    seen = set()
    for n, name in ((2, 'II'), (3, 'III'), (4, 'IV')):
        c = json.loads((HERE / f'campaign/census/chapter-{n:02d}.json').read_text())
        out += [f'## Chapter {name}', '', '| Event | Map | Rip | Units | Upper | Weather | Techniques |', '|---|---|---|---|---|---|---|']
        for b in c['story_battles']:
            rs = [d.entd(int(b['entd'], 16), s) for s in range(16)]
            rs = [r for r in rs if r[0]]
            late = sum(not r[24] & 0xC0 for r in rs)        # an event brings them in
            squad = sum(attack[battle.SQUADS + 12 * s + 8] for s in b['squads'] if s)
            total = f'{len(rs) - late} + {squad}' + (f' ({late} later)' if late else '')
            gaps = sorted({a for r in rs if r[10] < 160 for a in ability_gaps.actions(d, d.job(r[10])['set']) if a and records[12 * a] == 255})
            w = b['weather']
            weather = '-' if not w else ('changes' if w['changes'] else {1: 'mild', 2: 'rain'}.get(w['strength'], 'storm'))
            m = catalog[b['map']]
            rip = rips.get(str(b['map']), {}).get('state', 'todo') + ('' if m['fits'] else ', does not fit')
            upper = sum(r[27] >> 7 for r in rs)
            out.append(f"| {b['scenario']} | {b['map']} {b['map_name']} | {rip} | {'**' + total + '**' if len(rs) + squad > UNIT_MAX else total} "
                       f"| {upper or '-'} | {weather} | {', '.join(f'0x{a:03x}' for a in gaps) or '-'} |")
        people = []
        for x in c['cast']:
            who = re.sub(r'_(chapter.*|guest|enemy|join|events|battle|zombie|[0-9][0-9a-f])$', '', x['label'] or '')
            if x['named'] and who not in seen and looks.get(who) not in ('approved', 'locked'):
                seen.add(who); people.append(who + (' (proposed)' if looks.get(who) else ''))
        out += ['', f"Named characters first met here without an approved look: {', '.join(people) or 'none'}.", '']
        r, k = c['random_fields'], c['counts']
        todo = [f"{f['map']} {f['name']}" for f in r if rips.get(str(f['map']), {}).get('state') != 'shipped']
        out += [f"Random fields not ripped: {', '.join(todo) or 'none'}. {k['events']} events, {k['scene_rooms']} scene rooms ({k['new_scene_rooms']} new), "
                f"{k['new_speaker_portraits']} new portraits, {k['evtchr_banks']} banks of scene poses.", '']
    return '\n'.join(out)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__); p.add_argument('--check', action='store_true')
    args = p.parse_args(); s = text()
    if args.check:
        sys.exit(0 if OUT.exists() and OUT.read_text() == s else f'{OUT} is stale: run {sys.argv[0]}')
    OUT.parent.mkdir(parents=True, exist_ok=True); OUT.write_text(s); print(s)
