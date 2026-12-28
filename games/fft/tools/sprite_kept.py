#!/usr/bin/env python3
"""S6 (studio/SPRITE_STUDIO.md): the poses the committed Sprite Studio records ship, for the
generators (rule 7: everything ripped is rebuilt from the disc by the ISO extractor). Only
the user's approved decisions count; a proposal of Claude's ships nothing.

A scene generator (the Scene Studio's M2b) asks, for each pose a scene plays:
  resolve(person, pid)  the pose drawn: itself when it ships (native30, or kept and
                        approved), its substitute when dropped with one, else None (the
                        scene cuts that gesture or holds its previous pose)
  record(person, pid)   its 208-byte TI frame record (fft-assets), made from the disc by the
                        Studio's own converter under the person's approved look
and kept(person) lists the approved kept poses beyond native30, the bytes a chapter adds.
Records: manifest/sprites/<person>.json (FFT_SPRITE_RECORDS: another folder, tests).

  sprite_kept.py [PERSON...]   each person's kept set, substitutions and measured bytes
"""
import json
import os
import sys
from pathlib import Path

FFT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(FFT / 'tools'))
sys.path.insert(0, str(FFT / 'studio'))
import decision_rule  # noqa: E402
import units  # noqa: E402


def folder():
    return Path(os.environ.get('FFT_SPRITE_RECORDS') or FFT / 'manifest/sprites')


def decisions(person):
    """{pose id: verdict} of the user's approved verdicts in a person's record ({} none)."""
    f = folder() / ('%s.json' % person)
    if not f.exists():
        return {}
    poses = json.loads(f.read_text()).get('poses', {})
    return {p: s['verdict'] for p, s in poses.items()
            if decision_rule.in_force(s.get('verdict'))[0]}


def _ss():
    import spritestudio
    return spritestudio


def native(person):
    ss = _ss()
    return {str(f) for f in units.native30(ss.sheet(ss.person(person)['canonical'])['shp'])}


def kept(person):
    """The approved kept poses that native30 does not already ship, in the Studio's order."""
    nat = native(person)
    return sorted((p for p, v in decisions(person).items() if v['value'] == 'kept' and p not in nat),
                  key=_ss()._order)


def resolve(person, pid):
    pid, nat, dec = str(pid), native(person), decisions(person)
    for _ in range(8):                              # a substitute of a substitute, never a loop
        if pid in nat or (dec.get(pid) or {}).get('value') == 'kept':
            return pid
        v = dec.get(pid) or {}
        if v.get('value') != 'dropped' or not v.get('substitute'):
            return None
        pid = str(v['substitute'])
    return None


def record(person, pid):
    ss = _ss()
    i = ss.person(person)['canonical']
    lk = dict(units.approved_look(ss.sheet(i)['name'], pid) or {})
    s, why = ss.ti_frame(i, str(pid), lk, shift=lk.pop('shift', (0, 0)), pixels=lk.pop('pixels', {}))   # the approved ones only
    if s is None:
        raise ValueError('%s %s: %s' % (person, pid, why))
    return units.frame_record(s)


def main(people):
    ss = _ss()
    for person in people or sorted(f.stem for f in folder().glob('*.json')):
        k, dec = kept(person), decisions(person)
        i = ss.person(person)['canonical']
        size = ss.set_cost(i, k, units.approved_look(ss.sheet(i)['name']) or {})   # mirrors pooled
        print('%-14s kept %3d beyond native30 (%d bytes), %d substituted, %d dropped' % (
            person, len(k), size, sum(v['value'] == 'dropped' and bool(v.get('substitute')) for v in dec.values()),
            sum(v['value'] == 'dropped' for v in dec.values())))


if __name__ == '__main__':
    main(sys.argv[1:])
