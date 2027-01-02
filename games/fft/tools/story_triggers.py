#!/usr/bin/env python3
"""Every scene and story battle of FFT, in order, with what starts it on the original: the table
.claude/skills/fft-scenes/references/story-triggers.md (numbers and place names only).

usage: story_triggers.py DISC.cue [--check]

OBSERVED (sources/fft_decomp). The world map starts an event by itself in two places only, both
through wldcore_script_process_conditional_set(location, LOAD_EVENT):
- wldcore_location_process_entry: a destination was confirmed. The script of the place the party
  is LEAVING runs first; a scene waiting there plays instead of the journey.
- wldcore_map_step_route_travel: the party ARRIVES at a place, a stop on the way included.
A Choice (action 0x1a) is a line of the place's own menu instead: the player picks it.
A story step is told apart by whether the party already stands there (event variable 0x31, or the
last place a step started at) when variable 0x6e reaches the step's value.
"""
import json
import sys
from collections import defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(HERE / 'tools'))
import chapter_census as cc  # noqa: E402

OUT = HERE.parents[1] / '.claude/skills/fft-scenes/references/story-triggers.md'
LOCATION, HAS_UNIT = 0x31, 4
RUMORS = range(0x2d1, 0x311)                    # the bar's (rumor_rules.py)
# What the TI plays today, by hand: update it when a scene or a battle enters a package.
TI = {'001': 'in the game', '003': 'in the game', '007': 'in the game (fixed picture)', '009': 'in the game',
      '00F': 'in the game', '00D': 'in the game: on leaving Gariland',
      '018': 'in the game', '01A': 'in the game: on arriving at Igros',
      '01C': 'in the game', '01E': 'in the game', '021': "in the game, Wiegraf's scene (022) between the deployment and the battle",
      '025': 'in the game', '027': 'in the game: on arriving at Zeklaus Desert', '02A': 'in the game', '02C': 'in the game: on arriving at Igros after the cellar', '02E': 'in the game', '033': 'in the game', '035': 'in the game', '037': 'in the game: on arriving at Igros after the residence', '039': 'in the game', '03B': 'in the game: on arriving at Mandalia Plains', '03D': 'in the game: on arriving at Lenalia Plateau', '044': 'in the game: on arriving at Fovoham Plains', '046': 'in the game',
      '04C': 'in the game', '04E': 'in the game: on arriving at Fort Zeakden, its scene 04F first', '059': "in the game: the chapter's last scene, then the Save screen"}


PLACE_SEEN, ROAD_SEEN = 0x200, 0x22c               # script variables: the place shows, the road is drawn
MAP_OPS = {0x20: 'road %s - %s', 0x21: 'road %s - %s closed', 0x22: '%s', 0x23: '%s gone'}


def unveils(c, place, last):
    """Per chapter, what the map draws by itself once the story counter is there, in the disc's order."""
    steps = defaultdict(list)
    for loc, conds, op, a in c.world_entries():
        p = [v for o, (x, v) in [(o, v) for o, v in conds if o == 1] if x == cc.STORY]
        if op in MAP_OPS and p:
            steps[p[0], 'at ' + place[loc]].append(MAP_OPS[op] % tuple(place[x] for x in a))
    for ev, s in c.scripts.items():                # an event opens or closes some itself, without a drawing
        for v, x in sorted((s or {'writes': {}})['writes'].items()):
            r = v - ROAD_SEEN
            w = '**road %s - %s**' % tuple(place[n] for n in c.routes()[r]) if 0 <= r < 48 else '**%s**' % place[v - PLACE_SEEN] if 0 <= v - PLACE_SEEN < 43 else ''
            if w and cc.STORY in s['writes']:
                steps[s['writes'][cc.STORY], 'event %03X, with no drawing' % ev].append(w + ('' if x else ' closed'))
    text = defaultdict(list)
    for (p, where), what in sorted(steps.items()):
        k = next(k for k, top in last if p <= top)
        text[k].append('| %d | %s | %s |' % (p, where, ', then '.join(what)))
    return text


def main():
    c = cc.Census(sys.argv[1])
    who, place = cc.identity_names(), c.loc_names
    rows, wrote = [], defaultdict(list)
    for g in c.groups():
        for var in g['writes']:
            wrote[var].append('%03X' % g['head'])
    starts = defaultdict(list)                      # event -> [(place, conditions, action)]
    for loc, conds, op, a in c.world_entries():
        for e in a[:1] if op == cc.LOAD_EVENT else a[1::2] if op == cc.CHOICE else []:
            if e:
                starts[e].append((loc, conds, op))

    def extra(conds):
        out = []
        for op, x in conds:
            if op == HAS_UNIT:
                out.append('%s in the party' % who.get(x[0], 'unit 0x%02x' % x[0]).replace('_', ' '))
            elif op == 1 and x[0] != cc.STORY:
                by = [s for s in wrote.get(x[0], [])]
                out.append('flag 0x%x = %d%s' % (x[0], x[1], ' (set by %s)' % ', '.join(by) if by and x[1] else ''))
            elif op != 1:
                out.append('condition 0x%x %s' % (op, x))
        return out

    for n in range(1, 5):
        j = json.loads((HERE / ('campaign/census/chapter-0%d.json' % n)).read_text())
        for kind in ('story_battles', 'scenes', 'optional'):
            for s in j[kind]:
                rows.append(dict(s, chapter=n, side=kind == 'optional',
                                 battle=kind == 'story_battles' or bool(s.get('battle'))))
    main_line = sorted((r for r in rows if not r['side']), key=lambda r: (r['progress'], int(r['scenario'], 16)))
    # a chained scene comes right after the one it follows, before the map opens again
    at, text = None, {1: [], 2: [], 3: [], 4: [], 'side': []}
    count = defaultdict(int)
    for r in main_line + sorted((r for r in rows if r['side']), key=lambda r: int(r['scenario'], 16)):
        e, t = int(r['scenario'], 16), r['trigger']
        found = starts.get(e, [])
        if not r['side']:
            found = [f for f in found if any(op == 1 and x == [cc.STORY, r['progress']] for op, x in f[1])] or found
        if t['kind'] == 'chained':
            how = 'follows %s at once' % t['source'].split()[-1]
        elif found:
            loc, conds, op = found[0]
            if op == cc.CHOICE:
                how = 'picked in the menu of %s' % place[loc]
            elif r['side']:
                how = 'arriving at (or leaving) %s' % place[loc]
            elif loc == at:
                how = '**leaving** %s: any destination starts it' % place[loc]
            else:
                how = 'arriving at %s' % place[loc]
            how += ''.join('; ' + x for x in extra(conds))
            at = loc
        elif t['kind'] == 'new game':
            how = 'New Game'
        elif t.get('location') is not None:
            how = '%s, %s' % (place[t['location']], t['source'])
        else:
            how = 'right after the previous one'
        count[how.split()[0]] += 1
        opens = []                                  # what the towns get once it is over
        for ev in (int(x, 16) for x in r.get('events', [])):
            w = c.scripts[ev]['writes']
            at = w.get(LOCATION, at)
            opens += ['shops: tier %d' % w[v] for v in w if v == cc.SHOP] + ['bar: rumours'] * any(v in RUMORS for v in w)
        text['side' if r['side'] else r['chapter']].append('| %s | %s | %s | %s | %s | %s | %s |' % (
            r['scenario'], 'battle' if r['battle'] else 'scene', r['map_name'], r.get('progress', ''),
            how, ', '.join(opens), TI.get(r['scenario'], '')))
    head = '| Event | What | Map | 0x6e | What starts it | Opens in the towns | TI |\n|---|---|---|---|---|---|---|\n'
    out = ['# When every scene and story battle starts, chapters I to IV', '',
           'Written by `games/fft/tools/story_triggers.py DISC.cue` from the disc; do not edit by hand (the TI column is',
           'its `TI` table). Numbers are hexadecimal event ids; 0x6e is the story counter the step waits for.', '',
           '**The rule** (`wldcore_location_process_entry`, `wldcore_map_step_route_travel`): the map starts an event by',
           'itself at two moments only. **Leaving**: the player confirms a destination, the place they stand on is looked at',
           'first, its scene plays instead of the journey and the map comes back where it was. **Arriving**: the party',
           'reaches a place, a stop on the way included. A menu line is the only other way in.', '',
           'So a scene waiting where the party already stands is easy to miss: nothing on the map says it is there.',
           'On the TI both are one `from_map` step of the chapter package (`worldmap.c` `story_door`).', '',
           '**Opens in the towns**: what the event writes for the shops (0x6f, the stock tier) and the bar. The step that',
           'ships the event ships it too: `TIER_FLAG` in `tools/shop_assets.py`, `rumor_events` in the chapter file.', '']
    roads = unveils(c, place, ((1, 13), (2, 29), (3, 40), (4, 99)))
    for k, title in ((1, 'Chapter I'), (2, 'Chapter II'), (3, 'Chapter III'), (4, 'Chapter IV'), ('side', 'Side content (no story step waits for it)')):
        out += ['## ' + title, '', head + '\n'.join(text[k]), '']
        if roads[k]:
            out += ['**The map unveils**, one after the other, the first time it is seen with that count (`world_assets.py` `reveals`):', '',
                    '| 0x6e | Where the party stands | What is drawn |\n|---|---|---|\n' + '\n'.join(roads[k]), '']
    body = '\n'.join(out)
    if '--check' in sys.argv:
        sys.exit(0 if OUT.read_text() == body else 'story-triggers.md is stale: run story_triggers.py')
    OUT.parent.mkdir(exist_ok=True)
    OUT.write_text(body)
    print('%s: %d rows, %d lines' % (OUT.name, len(rows), body.count('\n')))


if __name__ == '__main__':
    main()
