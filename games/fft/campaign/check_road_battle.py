#!/usr/bin/env python3
"""The random battles of the fields, drawn 200 times a door on the PC (check_road_battle.c), against
the disc: the tiles, who stands there and how often, levels, sides, and the gear of the people among the
monsters; then the weather, by season, against the source's draw. Each field's files stand in for route g's."""
import collections
import struct
import subprocess
import sys
import tempfile
from pathlib import Path
from check_flow import HERE, ROOT, data_links, run
sys.path.insert(0, str(HERE.parent / 'tools'))
import battle
import chapter_resources
import core_audit
import extract
import story_encounter

DRAWS = 200
out = HERE / 'x/check'; out.mkdir(parents=True, exist_ok=True)
run(['cc', '-std=gnu99', '-O1', '-w', '-DFFT_CAMPAIGN_FLOW', '-DFFT_SHARED_SERIF', '-o', out / 'road_battle', HERE / 'check_road_battle.c',
     ROOT / 'runtime/core/rt_core.c', ROOT / 'runtime/platform-sw/rt_sw.c'])
d = battle.Disc(str(core_audit.DEFAULT_DISC))


def check(door, entd, text):
    tiles = collections.defaultdict(list)
    for s in range(16):
        r = d.entd(entd, s)
        if r[0] and r[24] & 0xC0:
            tiles[r[25], r[26]].append(r)
    seen, people, levels, second = collections.Counter(), collections.Counter(), set(), 0
    for line in text.splitlines():
        if line[0] != 'U':
            continue
        t, x, z, job, team, level, female, *eq, gfx, set2, reaction, support = map(int, line.split()[1:])
        r = next(r for r in tiles[x, z] if r[10] == job)
        assert team == (battle.TEAM_ENEMY if (r[24] >> 4 & 3) == 1 else battle.TEAM_GUEST), line
        seen[x, z, job] += 1; levels.add(level)
        if job < 94:                            # each slot one of the source's items at that level
            people[job] += 1; second += set2 > 0
            assert gfx < 255 and female == (not r[1] & 0x80), line
            for k, cat in enumerate((0x20, 0x10, 8, 0x80, 0x40)):
                may = d.candidates(job, level, cat)
                if k == 4 and eq[3] != 255 and d.at(battle.WEAPONS + 8 * eq[3] + 1, 1)[0] & 1:
                    may = []
                assert eq[k] in (may or [255]), (line, k, may)
    for (x, z), rs in tiles.items():
        left = 1                                # the source draws each record; the first there stands
        odds = collections.Counter()
        for r in rs:
            p = left * (1 if r[24] & 0x80 else .5)
            odds[r[10]] += p; left -= p
        for job, p in odds.items():
            assert abs(seen[x, z, job] - DRAWS * p) <= DRAWS / 7, (door, x, z, job, seen[x, z, job], DRAWS * p)
    assert levels == {21, 22, 23, 24} and sum(seen.values()) == text.count('U ')
    print(f"door {door}: {len(tiles)} tiles, {sum(seen.values())} units, people {dict(people)}, {second} with a second command")


# battle_weather_randomize_from_calendar: a date, the weather before, the season's ten moves
SEASONS = [((1, 5), [-1, 0] + [1] * 8), ((2, 18), [-1, 0] + [1] * 8), ((2, 19), [-1] * 6 + [0] * 3 + [1]),
           ((5, 21), [-1, 0, 0, 0] + [1] * 6), ((7, 22), [-1, 0, 0, 0] + [1] * 6), ((7, 23), [-1] * 8 + [0, 1]),
           ((11, 22), [-1] * 8 + [0, 1]), ((11, 23), [-1, 0] + [1] * 8)]


def play(data, door, month=3, day=1, before=0):
    (data / 'ffsave.sav').unlink(missing_ok=True); (data / 'ffsave.sav').write_bytes(save)
    r = subprocess.run([out / 'road_battle', *map(str, (door, DRAWS, month, day, before))], cwd=data, capture_output=True, text=True)
    if r.returncode:
        sys.exit(r.stdout[-400:] + r.stderr[-1500:] + f"door {door}: failed")
    return r.stdout


def weather(data, door):
    for (month, day), moves in SEASONS:
        for before in (0, 2, 4):
            want = collections.Counter(min(max(before + m, 0), 4) for m in moves)
            got = collections.Counter()
            for line in play(data, door, month, day, before).splitlines():
                if line[0] == 'W':
                    w, sky = map(int, line.split()[1:])
                    got[w] += 1
                    assert sky == (w if w > 1 else 9)
            assert set(got) <= set(want) and all(abs(got[w] - DRAWS * n / 10) <= DRAWS / 7 for w, n in want.items()), (month, day, before, got)
    print(f"weather: {len(SEASONS)} dates x 3 starts, the source's moves")


with tempfile.TemporaryDirectory(prefix='fft-road-') as name:
    data = Path(name); data_links(data)
    _, tail = chapter_resources.contour_tail((HERE / 'data/ffgv0.bin').read_bytes())
    save = (HERE / 'x/check/ffsave_won.sav').read_bytes()
    for f in story_encounter.fields(*extract.disc_files(str(core_audit.DEFAULT_DISC))):
        views = [v for v in ('v0', 'v1', 'v2', 'v3') if (HERE / f"data/ff{f['route']}{v}.bin").exists()]
        for part in ('v0', 'v1', 'v2', 'v3', 'a', 'd', 'i'):
            have = part if part[0] != 'v' or part in views else views[0]
            raw = (HERE / f"data/ff{f['route']}{have}.bin").read_bytes()
            if part == 'v0':                       # the shared contour art, on the PC in view 0
                at = len(raw) + 1 & ~1
                raw += bytes(at - len(raw)) + tail + b'FC02' + struct.pack('>3H', len(raw), at, len(tail))
            (data / f'ffg{part}.bin').unlink(missing_ok=True); (data / f'ffg{part}.bin').write_bytes(raw)
        for e in f['formations']:
            check(e['door'], e['entd'], play(data, e['door']))
    weather(data, e['door'])
