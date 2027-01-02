#!/usr/bin/env python3
"""Which pack meets which monsters, and so which pack needs which technique's effect.

Counts, per content pack, the monsters of the story battles and of the random formations of the
fields that pack carries (PACKS, campaign/CHAPTER_WEIGHTS.md), from chapter_census.py's JSON
(make it first) and the disc's ENTD. A job counts for every technique of its set: the fourth,
which needs Monster Skill beside it, is marked '*' and not counted. A monster the player recruited is not counted: it
can carry its technique into any later pack.

usage: monster_census.py CENSUS_DIR [--json OUT]
"""
import argparse
import json
import sys
from collections import Counter, defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import battle                                                      # noqa: E402
import core_audit                                                  # noqa: E402
import management_data                                             # noqa: E402
from chapter_audit import MONSTER                                  # noqa: E402

# pack: (chapter, first and last story progress, its random fields)
PACKS = {
    'I': (1, 0, 999, ('Mandalia', 'Sweegy', 'Zeklaus', 'Lenalia', 'Fovoham')),
    'II': (2, 0, 999, ('Araguay', 'Zirekile', 'Bariaus Hill', 'Zigolis', 'Bariaus Valley', 'Sweegy', 'Zeklaus', 'Mandalia')),
    'III': (3, 0, 999, ('Grog', 'Yuguo', 'Araguay', 'Zeklaus', 'Fovoham', 'Sweegy')),
    'IV-A': (4, 0, 49, ('Doguola', 'Bed', 'Finath', 'Germinas', 'Poeskas', 'Yuguo', 'Grog', 'Zirekile')),
    'IV-B': (4, 50, 999, ('Germinas', 'Poeskas', 'Bed', 'Mandalia')),
}
JOB0, JOB1 = 94, 141


def monster_set(d, k):
    """The four places of a monster set, 0 an empty one: only the fourth needs Monster Skill, and a
    family's first monster has it behind an empty third (the Bomb's Small Bomb)."""
    b = d.at(MONSTER + 5 * (k - 0xB0), 5)
    return [b[1 + i] | (0x100 if b[0] & 0x80 >> i else 0) if b[1 + i] else 0 for i in range(4)]


def census(folder):
    d = battle.Disc(str(core_audit.DEFAULT_DISC))
    chapters = {c['chapter']: c for c in (json.loads(p.read_text()) for p in sorted(Path(folder).glob('*.json')))
                if 'random_fields' in c}
    def monsters(entd):
        return [b[10] for b in (d.entd(entd, s) for s in range(16)) if b[0] and JOB0 <= b[10] <= JOB1]
    out = {}
    for pack, (ch, first, last, names) in PACKS.items():
        c = chapters[ch]
        story, field = Counter(), Counter()
        for b in c['story_battles']:
            if first <= b['progress'] <= last and b.get('entd'):
                story.update(monsters(int(b['entd'], 16)))
        fields = [f for f in c['random_fields'] if any(f['name'].startswith(n) for n in names)]
        if len(fields) != len(names):
            raise ValueError('%s: %s' % (pack, [f['name'] for f in c['random_fields']]))
        forms = {x if isinstance(x, int) else int(x, 16) for f in fields for x in f['formations_entd']}
        for x in forms:
            field.update(monsters(x))
        out[pack] = dict(story=story, field=field, formations=len(forms))
    return d, out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('census', type=Path)
    ap.add_argument('--json', type=Path)
    args = ap.parse_args()
    d, packs = census(args.census)
    abil = management_data.names(d.bat, management_data.ABILITY_NAMES, 512)
    jobn = management_data.names(d.bat, management_data.JOB_NAMES, 160)
    print('%-16s' % 'job', *('%11s' % p for p in packs), ' (story+field)')
    for j in range(JOB0, JOB1+1):
        print('%-16s' % jobn[j], *('%11s' % ('%d+%d' % (v['story'][j], v['field'][j]) if v['story'][j]+v['field'][j] else '-')
                                  for v in packs.values()))
    uses, who = defaultdict(lambda: dict.fromkeys(packs, 0)), defaultdict(list)
    for j in range(JOB0, JOB1+1):
        for k, a in enumerate(monster_set(d, d.job(j)['set'])):
            if not a:                      # an empty place: the fourth keeps its number
                continue
            who[a].append(jobn[j]+('*' if k == 3 else ''))
            for p, v in packs.items():
                uses[a][p] += v['story'][j]+v['field'][j] if k < 3 else 0
    print('\n%-5s %-5s %-16s' % ('id', 'E', 'technique'), *('%5s' % p for p in packs), ' carried by')
    for a in sorted(uses):
        print('0x%03x E%-4d %-16s' % (a, a+51, abil[a]), *('%5s' % (n or '-') for n in uses[a].values()), ' '+', '.join(who[a]))
    print('formations:', {p: v['formations'] for p, v in packs.items()})
    if args.json:
        args.json.write_text(json.dumps({hex(a): dict(name=abil[a], packs=u, jobs=who[a]) for a, u in sorted(uses.items())}, indent=1)+'\n')


if __name__ == '__main__':
    main()
