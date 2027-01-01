#!/usr/bin/env python3
"""The techniques the core does not play yet: every action of a job's or a monster's set on the disc
whose record in the core's ability table is still disabled (common_tables.battle_records, kind 255),
with its formula, who has it, the first chapter that fights them, and whether its effect is ripped.

    ability_gaps.py            the table, in .claude/skills/fft-abilities/references/missing.md
    ability_gaps.py --check    that file is today's"""
import argparse
import collections
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parents[1]
ROOT = HERE.parents[1]
sys.path[:0] = [str(HERE / 'tools'), str(HERE / 'studio')]
import battle
import common_tables
import core_audit
import fxstudio

OUT = ROOT / '.claude/skills/fft-abilities/references/missing.md'
CHAPTERS = ('I', 'II', 'III', 'IV')


def actions(d, k):
    """The actions of set k: a human's sixteen, a monster's three and the one Monster Skill opens."""
    if 0xB0 <= k < 0xE0:
        b = d.at(fxstudio.MONSTER_SETS + 5 * (k - 0xB0), 5)
        return [b[1 + i] | (0x100 if b[0] & 0x80 >> i else 0) for i in range(4)]
    return d.skillset(k) if 0 < k < 0xB0 else []


def first_fight(d):
    """Each job's and each set's first chapter: the story's battles, then the random fields'."""
    job, sets = {}, {}
    for n, name in enumerate(CHAPTERS, 1):
        c = json.loads((HERE / f'campaign/census/chapter-{n:02d}.json').read_text())
        entds = [int(b['entd'], 16) for b in c['story_battles'] if b.get('entd')]
        entds += [e for f in c['random_fields'] for e in f['formations_entd']]
        for e in entds:
            for s in range(16):
                r = d.entd(e, s)
                if r[0]:
                    job.setdefault(r[10], name); sets.setdefault(d.job(r[10])['set'] if r[10] < 160 else 0, name)
                    if r[11] < 0xE0:
                        sets.setdefault(r[11], name)
    return job, sets


def table():
    d = battle.Disc(str(core_audit.DEFAULT_DISC))
    t = fxstudio.disc_tables()
    records = common_tables.battle_records(d)
    job_at, set_at = first_fight(d)
    who = collections.defaultdict(list)
    for j in range(1, 0xA0):
        for a in actions(d, d.job(j)['set']):
            if a and t['jobs'].get(str(a)):
                who[a].append(j)
    names = {j: n for j, n in enumerate(common_names(d))}
    live = {int(e['ability'], 16) for e in json.loads((HERE / 'campaign/effects.json').read_text())['effects'] if e.get('ability')}
    rows, done, played = [], 0, set()
    for a in sorted(who):
        f = d.at(battle.ABILITY_RANGE + 14 * a, 14)[8] if a < 0x170 else 0
        if records[12 * a] != 255:
            done += 1; played.add(f)
            continue
        when = [CHAPTERS.index(x) for j in who[a] for x in (job_at.get(j), set_at.get(d.job(j)['set'])) if x]
        e = t['effect'][a] if a < len(t['effect']) else -1
        rows.append((min(when) if when else 9, f, a, names_of(names, who[a]), t['names'][a],
                     'none' if e < 0 else f'E{e:03d}' + (' ripped' if (HERE / f'manifest/effects/E{e:03d}.json').exists() else ' not ripped')
                     + (', on the TI' if a in live else '')))
    return rows, done, played


def common_names(d):
    import management_data as md
    return md.names(d.bat, md.JOB_NAMES, 0xA0)


def names_of(names, jobs):
    return ', '.join(dict.fromkeys(names[j] or f'job 0x{j:02x}' for j in jobs))


def text():
    rows, done, played = table()
    out = ['# Techniques the core does not play yet', '',
           'Written by `games/fft/tools/ability_gaps.py`, not by hand. "First fought": the first chapter with a battle',
           'or a random field that has the job or its set; "-": none found in the census (a guest, a unique, a recruit).', '',
           f'{done + len(rows)} actions belong to a job or a monster; {done} are played, {len(rows)} are not.', '']
    by = collections.defaultdict(list)
    for r in rows:
        by[r[1]].append(r)
    out += ['## By formula: one family of rules each', '',
            '"Known": the core already plays other techniques of that formula, often only the shape (area, line, several',
            'hits) or the record is missing. "New": nothing of it is written.', '',
            '| Formula | Techniques | In the core | First fought |', '|---|---|---|---|']
    for f, rs in sorted(by.items(), key=lambda x: -len(x[1])):
        out.append(f"| 0x{f:02x} | {len(rs)} | {'known' if f in played else 'new'} | {CHAPTERS[min(r[0] for r in rs)] if min(r[0] for r in rs) < 4 else '-'} |")
    out.append('')
    for c in sorted({r[0] for r in rows}):
        these = [r for r in rows if r[0] == c]
        out += [f'## {"Chapter " + CHAPTERS[c] if c < 4 else "Not placed in a chapter"}: {len(these)}', '',
                '| Ability | Name | Formula | Who | Effect |', '|---|---|---|---|---|']
        out += [f'| 0x{a:03x} | {n} | 0x{f:02x} | {w} | {e} |' for _, f, a, w, n, e in these] + ['']
    return '\n'.join(out)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__); p.add_argument('--check', action='store_true')
    args = p.parse_args(); s = text()
    if args.check:
        sys.exit(0 if OUT.exists() and OUT.read_text() == s else f'{OUT} is stale: run {sys.argv[0]}')
    OUT.parent.mkdir(parents=True, exist_ok=True); OUT.write_text(s); print(s)
