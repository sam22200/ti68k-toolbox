#!/usr/bin/env python3
"""What the original's events say of a story battle's opening and of who speaks, against our records.

The user's rules (2027-01-01), each read from the disc, never by eye:
  view   a line before the battle is staged as the original's (event_staging.py: nothing by hand), face to face: its view
  fade   no fade to black between two lines, nor between the last line and BATTLE START, unless the event has one there
  stand  who does not move stands on both feet (UNIT_ANIM 2, the source's STAND), before a battle and in every scene
  name   two people the event calls by one name are numbered: no bubble points at who speaks on the TI
  face   whoever has a portrait in the original (a unit of the event) has one on the TI
  place  a scene the original opens on the map's name in white (SHOW_MAP_TITLE) has it too (scenes.py PLACES)

usage: story_faithful.py [--list]     # exit 1 and a line for each fault; --list: every speaker too
"""
import json
import sys
from pathlib import Path

import battle
import chapter_census
import common_portraits
import core_audit
import event_staging
import extract
import scene_stage
import scenes
import story_encounter
import story_text
import units as bodies

HERE = Path(__file__).resolve().parents[1]
MESSAGE, COLOR_SCREEN, CHANGE_DIALOG, SHOW_MAP_TITLE = 0x10, 0x3e, 0x51, 0x91
# Heard before they are seen: the original shows no face either (the lines of a voice)
VOICES = ('Voice of a young girl', "A man's voice", 'Voice of a guard', 'Meanwhile, at Igros,')   # (a caption)
# The source's stub event, then the scene's own
FLOW = {4: 'opening', 5: 'opening', 6: 'opening', 10: 'campaign', 11: 'campaign', 12: 'campaign'}
# a name a program writes its own way for its portrait (flow_assets.py)
SHOWN = {'campaign': {'Thief': 'Thief '}}


def lines(ops):
    """{message: unit id} of an event, and how many lines come before each of its fades that has lines on both sides."""
    said, box, fades = {}, {}, []
    for op, a in ops:
        if op == COLOR_SCREEN and a[0] == 2:
            fades.append(len(said))
        elif op == MESSAGE:
            m, unit = a[2] | a[3] << 8, a[4] | a[5] << 8
            box[a[1] & 15] = unit
            said[m - 1] = unit
        elif op == CHANGE_DIALOG:
            m = a[1] | a[2] << 8
            if m != 0xFFFF and a[0] in box:
                said[m - 1] = box[a[0]]
    return said, [n for n in fades if 0 < n < len(said)]


def main():
    c = chapter_census.Census(str(core_audit.DEFAULT_DISC))
    disc, files = extract.disc_files(str(core_audit.DEFAULT_DISC))
    evt, d = disc.read(*files['EVENT/TEST.EVT']), battle.Disc(str(core_audit.DEFAULT_DISC))
    faces = {n for n, *_ in common_portraits.PORTRAITS} | set(common_portraits.ALIASES) | set(common_portraits.EVENT_ALIASES) | {
        n for n, *_ in common_portraits.SCENE_PORTRAITS} | {n for n, _ in common_portraits.EVENT_FACES}
    drawn = {n: {spr, } for n, spr, *_ in common_portraits.SCENE_PORTRAITS}
    sheet = {n: spr for n, spr, _ in bodies.CHARS + bodies.EXTRAS}
    faults, shown = [], {}                          # shown: event -> {message: name on the TI}
    staging = event_staging.Staging()
    for e in story_encounter.encounters():
        for s in e.get('script', ()):
            said, fades = lines(c.scripts[s['event']]['ops'])
            own = shown.setdefault(s['event'], {})
            own.update({int(m): n for m, n in s.get('speakers', {}).items()})
            if s['when'] != 'before':
                continue
            at = f"{e['name']}, event {s['event']:03X}"
            if story_encounter.is_staged(s):
                if 'view' in s:
                    faults.append(f'view   {at}: "view" is the disc\'s (event_staging.py), not to be written')
            else:
                want = {q['view'] for q in staging.lines(e, [s['event']])[0] if q['message'] in s['messages']}
                if want != {s.get('view', e['view'])}:
                    faults.append(f"view   {at}: lines {s['messages']} from view {s.get('view', e['view'])}, the original's {want}")
            if fades:
                faults.append(f'fade   {at}: the original fades to black after {fades} lines, we never do (mapbeats.inc)')
    for f in sorted((HERE / 'manifest/scenes/stages').glob('*.json')):
        r = json.loads(f.read_text())
        ev = int(r['scene'].split('@')[1].split('.')[0]) if r['scene'] == '003@6' else int(r['scene'][:3], 16) + 1
        ev = 6 if r['scene'].startswith('003@') else ev
        if any(op == SHOW_MAP_TITLE for op, _ in c.scripts[ev]['ops']) and r['scene'] not in scenes.PLACES:
            faults.append(f"place  scene {r['scene']}: the original writes the place's name in white (scenes.py PLACES)")
        own = shown.setdefault(ev, {})
        w = scene_stage.walking(r)
        steps = {w['poses'][a[4]][1] for b in w['beats'] for a in b[4] if not a[4] & (scene_stage.WALK | scene_stage.STROLL)
                 and not w['poses'][a[4]][3:] and str(w['poses'][a[4]][1]).isdigit()}
        if any(scene_stage.STAND.get(int(p), int(p)) != int(p) for p in steps):
            faults.append(f"stand  scene {r['scene']}: someone stands on a step of the walk {sorted(steps)}")
        for b in r['beats']:
            if b[5]:
                name = story_text.message(evt, ev, b[5][0])[0]
                own[b[5][0]] = r.get('speakers', {}).get(str(b[5][0]), r.get('speakers', {}).get(name, name))
    for ev in sorted(set(shown) | set(FLOW)):
        said, _ = lines(c.scripts[ev]['ops'])
        entd = (c.rows.get(ev) or {}).get('entd')
        units = {r[32]: r for r in (d.entd(entd, k) for k in range(16)) if r[0]} if entd else {}
        who = {}
        for m, unit in sorted(said.items()):
            name = story_text.message(evt, ev, m)[0]
            name = shown.get(ev, {}).get(m, SHOWN.get(FLOW.get(ev), {}).get(name, name))
            if '--list' in sys.argv:
                r = units.get(unit)
                print(f"{ev:03X} line {m:2d} unit {unit:02X} {name!r}" + (f' job {r[10]:02X}' if r else ''))
            if not name or unit not in units:       # a caption, a shout with no name
                continue
            who.setdefault(name.strip(), set()).add(unit)
            if name not in faces and name not in VOICES:
                faults.append(f'face   event {ev:03X}, line {m}: {name!r} has no portrait (common_portraits.py)')
            r = units[unit]
            if r[0] in (128, 129) and 74 <= r[10] < 94 and name in drawn:      # no one's own sheet: his job's face
                spr = sheet[bodies.job_body(r[10] - 74, 'MF'[r[0] - 128])]
                if spr not in drawn[name]:
                    faults.append(f'face   event {ev:03X}, line {m}: {name!r} is drawn as {drawn[name]}, his body is {spr}')
        for name, ids in who.items():
            if len(ids) > 1:
                faults.append(f"name   event {ev:03X}: {len(ids)} people are called {name!r}: number them (`speakers`)")
    code = (HERE / 'mapbeats.inc').read_text()
    if 'if (!pose && !map_cued()) pose = 2;' not in code:
        faults.append('stand  mapbeats.inc map_cue_units: people before the battle take the idle march, not pose 2')
    print('\n'.join(faults) or 'story_faithful: views, fades, names and faces as the original')
    return bool(faults)


if __name__ == '__main__':
    sys.exit(main())
