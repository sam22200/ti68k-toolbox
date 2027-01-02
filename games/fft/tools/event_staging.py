#!/usr/bin/env python3
"""How the original stages the talk before a battle: for each line of an event, the camera's view, who it is on, and
where everyone looks. Played from the event's own instructions, with two rules of its engine (sources/fft_decomp):

- FOCUS (battle_script_focus) rewrites the next CAMERA: it goes to the midpoint of two people, and its yaw is not the
  one written but the nearest quarter from which neither tile is hidden (battle_camera_pick_nearest_unblocked_yaw:
  the low nibble of each terrain record's last byte, a bit per view). Written yaws after a FOCUS mean nothing.
- ROTATE_UNIT, FACE_UNIT, FACE_TILE turn a person, or a group (0x100 + mode: 2, 3 the enemies, 4, 5 the others).

- a unit DRAWn after the first line was not there before it: it comes in (`come`), from the tile it was WARPed to if it
  then walks (WALK_TO), else it is there from that line on.

The player's people stand where they were deployed: here on the first tiles of their zone, Ramza first.

usage: event_staging.py EVENT...      # the story battles' events of manifest/encounters.json
"""
import json
import struct
import sys
from pathlib import Path

import battle
import chapter_census
import core_audit
import extract
import flow_assets
import story_encounter
import surface_data

HERE = Path(__file__).resolve().parents[1]
# Orbonne's fight is not one of manifest/encounters.json: nobody is deployed, its slots are its ENTD rows
ORBONNE = {'name': 'Orbonne Monastery', 'entd': 387, 'map': 56}
GARILAND = {'name': 'Gariland', 'entd': 388, 'map': 22}          # (nor Gariland's: its one line before the fight)
YAWS = 3584, 2560, 1536, 512                    # g_battle_camera_diagonal_yaws: the view each bit of a tile hides it from
KEEP = 10000


def view(yaw):
    """Our view of a PS1 yaw (studio/scenepilot.py)."""
    return round(1 - (yaw - 512) / 1024) % 4


class Staging:
    def __init__(self):
        cue = str(core_audit.DEFAULT_DISC)
        self.census, self.d = chapter_census.Census(cue), battle.Disc(cue)
        self.disc, self.files = extract.disc_files(cue)
        self.attack = self.disc.read(*self.files['EVENT/ATTACK.OUT'])

    def people(self, e):
        """{unit id: [x, z, face (the source's, 0 to 3), enemy]} at the start of encounter e."""
        out = {}
        for zone, k in enumerate([] if 'map' in e else story_encounter.squads(self.attack, e)):
            raw = self.attack[battle.SQUADS + 12 * k:][:12]
            _, c, face, _ = flow_assets.deploy_cells(raw)
            tiles = [(x, z) for on, x, z in zip(*[iter(c)] * 3) if on]
            ids = ([1] if not zone else []) + list(range(0x78 + 8 * zone, 0x80))
            for i, (x, z) in zip(ids, tiles):
                out[i] = [x, z, battle.FACE.index(face), False]
        for k in range(16):
            r = self.d.entd(e['entd'], k)
            if r[0]:
                x, z, face = e.get('placed', {}).get(str(k), (r[25], r[26], r[27] & 3))
                out[r[32]] = [x, z, face, (r[24] >> 4 & 3) == 1]
        return out

    def field(self, e):
        """Encounter e's terrain records and their width."""
        raw, meta, _ = surface_data.terrain(self.disc, self.files, e['map'] if 'map' in e else story_encounter.source_map(e))
        return raw, meta['width'] if 'width' in meta else meta['size'][0]

    def lines(self, e, events):
        """[{event, message, unit, view, on: the ids the camera is on, faces: {id: face}}] of those events, one after
        the other, and the line numbers a fade to black comes between."""
        raw, width = self.field(e)
        who, out, fades, box = self.people(e), [], [], {}
        yaw, on, focus, come, inside = 512, (), None, [], set()

        def group(u):
            return [u] if u in who else [i for i, p in who.items() if u in (0, 0x100, 0x101) or u in (0x102, 0x103) and p[3] or
                                         u in (0x104, 0x105) and not p[3]] if u == 0 or u >= 0x100 else []

        def towards(p, x, z):
            dx, dz = x - p[0], z - p[1]
            return (3 if dx > 0 else 1) if abs(dx) > abs(dz) else 2 if dz > 0 else 0

        def say(event, m, unit):
            out.append(dict(event=event, message=m, unit=unit, view=view(yaw), on=on, faces={i: p[2] for i, p in who.items()},
                            come=list(come), places={i: tuple(p[:2]) for i, p in who.items()}))
            come.clear()
        for event in events:
            for op, a in self.census.scripts[event]['ops']:
                u = a[0] | a[1] << 8 if len(a) > 1 else None
                if op == 0x1F and not a[4]:
                    focus = u, a[2] | a[3] << 8
                elif op == 0x19:
                    y = struct.unpack_from('<h', bytes(a[8:10]))[0]
                    if focus and all(i in who for i in focus):
                        hidden = 0
                        for i in focus:
                            hidden |= raw[8 * (who[i][1] * width + who[i][0]) + 7]
                        turn = [((t - yaw + 2048) % 4096 - 2048) for k, t in enumerate(YAWS) if not hidden >> k & 1]
                        yaw += min(turn, key=abs) if turn else 0
                        on = focus
                    elif y != KEEP:
                        yaw, on = y, ()
                    focus = None
                elif op == 0x3E and a[0] == 2:
                    fades.append(len(out))
                elif op == 0x2D:
                    for i in group(u):
                        if a[2] < 16:
                            who[i][2] = a[2] // 4
                elif op == 0x53 or op == 0x2C:      # the second turns to the first; each other: both do
                    to = a[2] | a[3] << 8
                    for i in group(to):
                        if u in who and i != u:
                            who[i][2] = towards(who[i], *who[u][:2])
                            if op == 0x2C:
                                who[u][2] = towards(who[u], *who[i][:2])
                elif op == 0x69:
                    for i in group(u):
                        who[i][2] = towards(who[i], a[2], a[3])
                elif op == 0x3B and a[6]:           # drawn off its tile: inside the door, to step out of it
                    inside.add(u)
                elif op == 0x44 and out:
                    come.append([u, tuple(who[u][:2]) if u in inside and u in who else None])
                elif op == 0x28 and u in [c[0] for c in come]:
                    c = next(c for c in come if c[0] == u)
                    c[1] = c[1] or tuple(who[u][:2])
                    who[u][:2] = a[2], a[3]
                elif op == 0x5F and u in who:
                    who[u][:3] = a[2], a[3], a[5] & 3
                elif op == chapter_census.MESSAGE:
                    m, unit = a[2] | a[3] << 8, a[4] | a[5] << 8
                    box[a[1] & 15] = unit
                    say(event, m - 1, unit)
                elif op == 0x51:
                    m = a[1] | a[2] << 8
                    if m != 0xFFFF and a[0] in box:
                        say(event, m - 1, box[a[0]])
        return out, [n for n in fades if 0 < n < len(out)]


    def staged(self, e):
        """{(sequence, message): (slot + 1 the camera is on or 0, [view | 4 * n, then n who turn: slot << 2 | the way])} of
        encounter e's lines before the battle (mapcold.inc line_staged); each answer goes on from what comes before both."""
        if 'script' not in e:
            return {}                               # (a field's random battles)
        out, start = {}, self.people(e)
        slots = [r[32] for r in (self.d.entd(e['entd'], k) for k in range(16) if k not in e.get('left', ())) if r[0]]
        slots = {**{i: k for k, i in enumerate(slots)}, 1: len(slots)}
        before = [(i, s) for i, s in enumerate(e['script']) if story_encounter.is_staged(s)]
        for answer in (None, 0, 1):
            own = [(i, s) for i, s in before if s.get('answer') in (None, answer)]
            last = {i: p[2] for i, p in start.items()}
            said = {(q['event'], q['message']): q for q in self.lines(e, list(dict.fromkeys(s['event'] for _, s in own)))[0]}
            for i, s in own:
                for m in s['messages'] + [s[k] for k in ('choice',) if k in s]:
                    q = said[s['event'], m]
                    turn = [(u, f) for u, f in q['faces'].items() if f != last[u] and u in slots]   # (not who has left)
                    last = q['faces']
                    out.setdefault((i, m), (slots[q['on'][0]] + 1 if q['on'] else 0, bytes(
                        [q['view'] | 4 * len(turn)] + [slots[u] << 2 | battle.FACE[f] for u, f in turn]) +
                        self.arrivals(e, q, slots)))
        return out

    def orbonne(self):
        """{(event, message): (slot + 1 of who speaks, the bytes behind the text)} of its two events before the fight."""
        slots = {self.d.entd(387, k)[32]: k for k in range(11)}
        last, out = {i: p[2] for i, p in self.people(ORBONNE).items()}, {}
        for q in self.lines(ORBONNE, [4, 5])[0]:
            turn = [(u, f) for u, f in q['faces'].items() if f != last[u] and u in slots]
            last = q['faces']
            out[q['event'], q['message']] = slots[q['unit']] + 1, bytes(
                [q['view'] | 4 * len(turn)] + [slots[u] << 2 | battle.FACE[f] for u, f in turn]) + self.arrivals(ORBONNE, q, slots)
        return out

    def arrivals(self, e, q, slots):
        """A line's `come` as its bytes (mapcold.inc line_arrivals)."""
        width = self.field(e)[1]
        party = 'map' not in e and any(u == 1 or 0x78 <= u < 0x80 for u, _ in q['come'])
        out = bytearray()
        for u, door in q['come']:
            if u in slots and (u != 1 or 'map' in e):
                x, z = q['places'][u]
                assert not door or door[0] == x or door[1] == z, (e['name'], 'not a straight walk', hex(u), door, (x, z))
                out += bytes((slots[u], door[1] * width + door[0] if door else 255))
        if party:
            out += bytes((slots[1], 254))
        return bytes((len(out) // 2,)) + out


def main():
    s = Staging()
    for e in story_encounter.encounters():
        seen = list(dict.fromkeys(q['event'] for q in e.get('script', ()) if q['when'] == 'before'))
        if not seen:
            continue
        print(f"== {e['name']}  " + ' '.join(f'{i:02X}:{p[0]},{p[1]}>{battle.FACE[p[2]]}{"e" * p[3]}' for i, p in s.people(e).items()))
        last = {}
        for q in s.lines(e, seen)[0]:
            f = {i: battle.FACE[v] for i, v in q['faces'].items()}
            print(f"  {q['event']:3d} line {q['message']:2d} by {q['unit']:02X} view {q['view']} on {' '.join('%02X' % i for i in q['on']) or '-'}  turns " +
                  ' '.join(f'{i:02X}>{v}' for i, v in f.items() if last and last[i] != v))
            last = f


if __name__ == '__main__':
    main()
