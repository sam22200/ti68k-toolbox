#!/usr/bin/env python3
"""fft-studio's record and verdict rules, on scratch copies of the records (no disc, no
render): who may change a decision, what a rejection restores, how a note moves between the
user and Claude, what turns the light orange or red. The shipped banks are decoded for real
(the verdict reads them), so a bank that no longer decodes fails here too.

The 3DS bridge runs against a console held in a dict (tds.req replaced): what a push
writes, what a second push leaves out, what a pull applies and deletes, a map asked for.

usage: test_mapstudio.py        (make -C games/fft studio-test)
"""
import json
import re
import sys
import struct
import tempfile
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import catalog as cat    # noqa: E402
import mapstudio as ms   # noqa: E402
import look   # noqa: E402
import ledger             # noqa: E402
import tds               # noqa: E402


class Console:
    """The ti3ds API's /fs and /studio, in memory."""
    def __init__(self):
        self.fs, self.puts, self.opens = {}, [], 0

    def __call__(self, host, token, method, path, body=None, timeout=60):
        if path.startswith('/fs/studio/out') and method == 'GET' and path == '/fs/studio/out':
            names = [k.split('/')[-1] for k in self.fs if k.startswith('studio/out/')]
            return 200, json.dumps(dict(ok=True, entries=[dict(name=n, dir=False, size=1) for n in names])).encode()
        if path.startswith('/fs/'):
            k = path[4:]
            if method == 'PUT':
                self.fs[k] = body
                self.puts.append(k)
                return 200, b'{"ok": true}'
            if method == 'DELETE':
                return (200, b'{}') if self.fs.pop(k, None) is not None else (404, b'{}')
            return (200, self.fs[k]) if k in self.fs else (404, b'{}')
        if path.startswith('/studio'):
            if 'act=open' in path:
                self.opens += 1
            m = int(self.fs['studio/map.txt'].split(b'\n')[0][4:]) if 'studio/map.txt' in self.fs else -1
            return 200, json.dumps(dict(ok=True, open=self.opens > 0, map=m)).encode()
        return 404, b'{}'

    def write(self, name, obj):
        self.fs['studio/out/' + name] = json.dumps(obj).encode()


def main():
    with tempfile.TemporaryDirectory() as tmp:
        ms.RECORDS = Path(tmp) / 'maps'
        ms.WORK = Path(tmp) / 'work'
        ms.EVENTS = ms.WORK / 'events.jsonl'
        ms.extract.RECORDS = str(ms.RECORDS)
        # nothing read from the tree's local state: the depth census (campaign/x/depth-budget,
        # not in git) gives the lights of the maps not open, the rip states are progress.json's;
        # with them a worktree and the main checkout pushed different maps.txt
        ms._census = lambda: {}
        cat.PROGRESS = Path(tmp) / 'progress.json'
        # a note's context needs the map rendered (seconds): its checks are fft-studio check's
        ms.context = lambda m, view, x, y: dict(palette=3, tile=(4, 5), grey=1)
        m = 56

        seed = ms.record(m)
        assert seed['schema'] == ms.SCHEMA and len(seed['units']) == 11
        assert sum(u['team'] for u in seed['units']) == 5, 'Orbonne: five enemies'
        assert ms.seed(22)['units'][6]['name'] == 'Ramza'
        assert seed['decisions']['underside']['value'] == ('keep' if m in ms.extract.KEEP_UNDERSIDE else 'drop')

        # a forced weather is the record's default, from the disc (user 2026-12-19): its coded
        # effect in the Météo menu, snow from the GNS's SET_SNOW record (weather.md), the badge;
        # pure functions here (a seed or a verdict of another map costs seconds)
        for w_map, w, i, pic in ((56, 'rain', '77', 'W'), (40, 'rain', '77', 'W'), (78, 'storm', '66b', 'O'),
                                 (87, 'strong-storm', '66b', 'O'), (49, 'snow', '48', 'N'), (22, 'none', None, '')):
            assert ms.forced_weather(w_map) == w, (w_map, ms.forced_weather(w_map))
            assert ms.forced_fx(w_map) == ([dict(id=i, zone='all')] if i else []), w_map
            assert ms.FORCED_PICTO.get(w, '') == pic
        assert ms.gns_snow(27) and not ms.gns_snow(40), 'Goland snows (its strength is 0), Goug does not'
        assert ms.forced_weather(27) == 'none', 'snow needs a strength of 2 or more'
        d = seed['decisions']
        assert d['weather']['value'] == 'rain' and d['fx_weather']['value'] == [dict(id='77', zone='all')]
        assert d['fx_weather']['author'] == 'disc', 'the seed follows the disc until the user picks'
        ms.decide(m, 'fx_weather', [], 'user')     # the user takes the rain out (and the rest of the
        assert ms.decision(m, 'fx_weather') == []  # test prices no effect: seconds per verdict)

        # Claude proposes; the light goes orange with Approve / Reject; a rejection restores
        # the decision exactly as it was, applied flag included
        before = dict(ms.record(m)['decisions']['water'])
        d = ms.decide(m, 'water', 'static', 'claude')
        assert d['state'] == 'proposed' and not d['applied']
        v = ms.verdict(m)
        assert any(p['code'] == 'proposed' and p['key'] == 'water' for p in v['problems'])
        ms.set_state(m, 'water', 'rejected')
        after = ms.record(m)['decisions']['water']
        assert {k: after[k] for k in before} == before, (after, before)

        # the user's change is approved at once but not applied yet (v0): said so
        ms.decide(m, 'orientations', [0, 1, 3], 'user')
        v = ms.verdict(m)
        assert any(p['code'] == 'not-applied' and p['key'] == 'orientations' for p in v['problems'])
        # a locked decision refuses Claude's proposals
        ms.set_state(m, 'orientations', 'locked')
        try:
            ms.decide(m, 'orientations', [0, 1, 2, 3], 'claude')
            raise AssertionError('a locked decision took a proposal')
        except ValueError:
            pass
        try:
            ms.decide(m, 'underside', 'maybe', 'user')
            raise AssertionError('an unknown value was accepted')
        except ValueError:
            pass

        # a note: open (Claude's turn) -> answered (the user's) -> open again -> done
        a = ms.annotate(m, 'ti:0', 160, 90, 'test', 'fix', 'user')
        assert a['state'] == 'open'
        assert ms.reply(m, a['id'], 'vu', 'claude')['state'] == 'answered'
        assert ms.reply(m, a['id'], 'encore', 'user')['state'] == 'open'
        assert ms.reply(m, a['id'], '', 'user', 'done')['state'] == 'done'
        # a button's request to the open Claude session (ms.ask): one per thing while it
        # waits, closed by Claude's reply (its note; 'notes' once none is open)
        b = ms.annotate(m, 'ti:0', 10, 10, 'arbre', 'fix', 'user')
        x = ms.ask(m, 'note', b['id'])
        assert ms.ask(m, 'note', b['id'])['id'] == x['id'], 'the same request twice is one'
        ms.ask(m, 'notes')
        assert sorted(y['what'] for mm, y in ms.asks() if mm == m) == ['note', 'notes']
        ms.reply(m, b['id'], 'fait', 'claude')
        assert not [y for mm, y in ms.asks() if mm == m], "Claude's reply closed both"
        for bad in (('note', 999), ('tout', None)):
            try:
                ms.ask(m, *bad)
                raise AssertionError('ask %r accepted' % (bad,))
            except ValueError:
                pass

        # the Eau / Météo effects (effects.py): the menus' values, the cost on the map's
        # screen (stubbed: no render), the WARNING, the five proposals within the budget
        import effects as fx
        g = 22                                   # Gariland: a town with water
        fx.screen = lambda m: dict(water=fx.REF['water'], ground=fx.REF['ground'], low=5000, high=7559)
        assert ms.decision(g, 'fx_water') == [] and ms.decision(g, 'fx_weather') == []
        assert not ms.verdict(g)['fx'], 'no effect chosen: no cost computed'
        assert fx.valid('fx_water', ['24d', '1', '1']) == ['1', '24d'], 'catalogue order, once each'
        assert fx.valid('fx_weather', ['49']) == [dict(id='49', zone='all')], 'a zone defaults to all'
        for key, bad in (('fx_water', ['99']), ('fx_weather', [dict(id='49', zone='sky')]),
                         ('fx_weather', [dict(id='52')]), ('fx_weather', [dict(id='52', tiles=[[40, 0]])])):
            try:
                ms.decide(g, key, bad, 'user')
                raise AssertionError('%s %r accepted' % (key, bad))
            except ValueError:
                pass
        c = fx.cost(g, ['1'], [dict(id='49', zone='high'), dict(id='52b', tiles=[[1, 13], [3, 2]])])
        assert [x['cycles'] for x in c['lines']] == [66400, 47358, 22074], 'a placed effect whole, smoke per chimney'
        assert fx.cost(g, ['1'], [], animated=False)['total'] == 0, 'still water: water effects cost nothing'
        ms.decide(g, 'fx_water', ['1'], 'user')  # a water effect on a map with no water decided (076,
        real_cost, fx.cost = fx.cost, lambda *a, **k: dict(real_cost(*a, **k), lines=[], total=0, mean=0, level='ok')
        try:                                     # 2026-12-18): no line to cut, the verdict still made
            assert ms.verdict(g)['fx']['lines'] == []
        finally:
            fx.cost = real_cost
        ms.decide(g, 'fx_water', [], 'user')
        rec = ms.record(g)                       # an approved set naming a removed effect (the wind 45; 072 on 2026-12-18 named 29, back since)
        rec['decisions']['fx_water'] = dict(value=['45', '15'], state='approved', author='user')
        ms.save(rec)
        assert ms.decision(g, 'fx_water') == ['15'] and ms.verdict(g)['fx'], 'a removed effect: the rest of its set'
        ms.decide(g, 'fx_water', ['15', '24d'], 'user')                       # 30k + 31k (TI-measured)
        v = ms.verdict(g)
        assert v['light'] != 'red' and any(p['code'] == 'fx-cost' for p in v['problems']) and v['fx']['level'] == 'ok'
        ms.decide(g, 'fx_weather', [dict(id='63', zone='all'), dict(id='66b', zone='all')], 'user')  # 78k + 82k + the water's 61k: over the mean's
        v = ms.verdict(g)
        assert v['light'] == 'red' and v['fx']['level'] == 'over'
        ms.decide(g, 'fx_weather', [dict(id='62', zone='all')], 'user')          # 23k + the water's: fits the mean, not the peak
        ms.decide(g, 'fx_water', ['1', '24d'], 'user')
        p = next(p for p in ms.verdict(g)['problems'] if p['code'] == 'fx-warning')
        assert p['level'] == 'orange' and 'WARNING' in p['text']
        assert p['actions'][0]['key'] == 'fx_water' and p['actions'][0]['value'] == ['24d'], 'the dearest one out'
        assert not any(p['code'] == 'not-applied' and p['key'] in ms.FX for p in ms.verdict(g)['problems'])
        sets = fx.auto(g)
        assert len(sets) == 5 and len({json.dumps([s['water'], s['weather']]) for s in sets}) == 5
        assert all((s['water'] or s['weather']) and s['cycles'] <= fx.LIMIT for s in sets), 'each fits ti-cycles'
        assert not any(x['id'] in fx.DRAW_OFF for s in sets for x in s['weather']) and '52b' in fx.DRAW_OFF, \
            'no chimney smoke in a town\'s proposals (user 2026-12-16: out of the draw)'
        duos = [sorted(ids) for _, ids, _ in fx.WATER_SETS]
        assert any(sorted(s['water']) in duos for s in sets), 'a duo or trio of water effects, whole'
        assert all(len(s['water']) < 2 or sorted(s['water']) in duos + [['2', '24d']] for s in sets), 'never split'
        # the effects' categories (user 2026-12-12: "reste assez permissif"): a hint, never a filter
        assert fx.indoor_guess('Hall of St. Murond Temple') and fx.indoor_guess('Pub') and not fx.indoor_guess('Public Cemetery')
        assert ms.decision(3, 'indoor') and '48' in fx.advice(3)['fx_weather'], 'no sky indoors'
        assert not fx.unsuited(g) & {i for s in sets for i in s['water'] + [x['id'] for x in s['weather']]}, \
            'the proposals suit the map'
        assert fx.conditions(88)['flow'] and '24d' not in fx.unsuited(88), 'a river: its current, fish only marked'
        # the slanted rain and the dead leaves cover the map by design (effects.auto's own 'all';
        # Gariland proposes the leaves since the mirrors' sets left, 2026-12-18)
        assert all(x.get('zone') != 'all' or x['id'] in fx.WHOLE + ('66b', '71') for s in sets for x in s['weather']), \
            'weather placed in a zone, not everywhere'
        cm = {e['id']: e['mask'] for lst in fx.catalogue()['menus'].values() for e in lst}
        assert [cm[i] for i in ('1', '11')] == ['water', 'water'] and 'zone' not in cm.values(), \
            'water effects need the water mask; no zone effect left (2026-12-18)'
        assert [cm[i] for i in ('2', '15', '24d', '44', '48', '52b')] == [False] * 6, 'baked, particles, rows: none'
        ch = {e['id']: e['held'] for lst in fx.catalogue()['menus'].values() for e in lst}
        assert not any(ch.values()), 'every effect keeps drawing on a scroll (user 2026-12-18: none hidden on a pan)'
        assert [ch[i] for i in ('2', '4', '8', '30', '52b')] == [False] * 5, 'baked water and chimneys keep going'
        wl = {e['id']: e for e in fx.catalogue()['menus']['fx_water']}
        assert not any(ch[i] for i in fx.PAN_LIVE + fx.PAN_LIGHT) and all(wl[i]['pan_live'] for i in fx.PAN_LIVE) \
            and all(wl[i]['pan_light'] for i in fx.PAN_LIGHT), 'the tile-cut effects go on, whole or lightened'
        wt = {e['id']: e for e in fx.catalogue()['menus']['fx_weather']}
        assert all(wt[i]['pan_light'] and not wt[i]['held'] for i in fx.WEATHER_LIGHT), 'snow and storm lightened'
        ms.ask(g, 'effects')
        fx.propose(g, sets)
        assert not [y for mm, y in ms.asks() if mm == g], 'the proposals close the request'
        try:
            fx.propose(g, [dict(name='trop', water=['27', '36'])])
            raise AssertionError('a proposal over the budget was kept')
        except ValueError:
            pass
        fx.pick(g, 2)
        assert ms.decision(g, 'fx_water') == sets[2]['water'] and ms.decision(g, 'fx_weather') == sets[2]['weather']

        # a record written before a decision existed gets its seeded value; the result names
        # the concessions the map ships with
        ms.decide(m, 'water_tone', 'scales-light', 'user')
        assert ms.decision(m, 'water_tone') == 'scales-light', 'the scales: a choice again (2026-12-27)'
        rec = ms.record(m)
        del rec['decisions']['water_tone']
        ms.save(rec)
        assert ms.record(m)['decisions']['water_tone']['value'] == 'light', 'one flat grey under the effects (2026-12-18)'
        ms.decide(m, 'water', 'rapid', 'user')
        assert not ms.record(m)['decisions']['water']['applied']
        v = ms.verdict(m)
        assert v['result']['light'] == v['light'] and v['result']['headline']
        assert any(i.startswith('Concession') for i in v['result']['items']), v['result']

        # the depth gate: the light follows the margin
        v = ms.verdict(m)
        assert v['spare'] == ms.DEPTH_MAX - max(v['depth'])
        assert v['light'] in ('orange', 'red') if v['spare'] < ms.TIGHT else True
        assert ms.stamp() > 0 and ms.EVENTS.read_text().count('\n') >= 8

        # the rip catalogue: every map has Claude's note with known tags, the packs follow the
        # story, a state change is kept and logged for that map only, Pack I comes first
        built, notes = cat.built(), cat.notes()
        assert len(built['maps']) >= 100 and all(str(e['map']) in notes for e in built['maps'])
        assert all(t in cat.TAGS for n in notes.values() for t in n['tags'])
        assert [p['pack'] for p in built['packs']] == [p for p, _ in cat.PACKS]
        v = cat.catalog()
        by = {r['map']: r for r in v['maps']}
        assert by[22]['state'] == by[56]['state'] == 'shipped' and by[22]['pack'] == 'I'
        assert 'cascade' in by[83]['tags'] and by[83]['effort']['level'] == 'long'
        todo = [p for p, _ in cat.PACKS if any(r['pack'] == p and r['kind'] in cat.CAMPAIGN and r['state'] == 'todo' for r in v['maps'])]
        assert by[v['next']]['pack'] == todo[0] and by[v['next']]['state'] == 'todo'
        assert by[62]['kind'] == 'scene' and not by[62]['ripper'] and by[74]['ripper'] and by[28]['ripper']
        assert v['total']['maps'] == sum(r['kind'] in cat.CAMPAIGN and bool(r['pack']) for r in v['maps'])
        cat.set_progress(83, 'wip', 'claude', 'test')
        assert cat.catalog()['next'] == 83, 'a map in progress comes before the next new one'
        assert [e['state'] for e in cat.history(83)] == ['wip'] and not cat.history(84)
        try:
            cat.set_progress(83, 'finished')
            raise AssertionError('an unknown rip state was accepted')
        except ValueError:
            pass
        # P1.1: the extractor reads the record: an approved decision wins over the constants,
        # a proposal does not (the value before it), OVERRIDE wins over both
        legacy = ms.extract.legacy(22, 'underside')
        other = 'keep' if legacy == 'drop' else 'drop'
        assert ms.extract.decision(22, 'underside') == legacy
        ms.decide(22, 'underside', other, 'user')
        assert ms.extract.decision(22, 'underside') == other
        ms.decide(22, 'underside', legacy, 'claude')
        assert ms.extract.decision(22, 'underside') == other, 'a proposal is not in force'
        # one rule (tools/decision_rule.py, STUDIO_CORE S1): a second proposal leaves the
        # approved value in force too, in the Studio as in the extractor, and a rejection
        # brings it back, not the first proposal
        ms.decide(22, 'underside', legacy, 'claude', note='again')
        assert ms.decision(22, 'underside') == other == ms.extract.decision(22, 'underside')
        ms.set_state(22, 'underside', 'rejected')
        assert ms.record(22)['decisions']['underside']['value'] == other
        assert ms.record(22)['decisions']['underside']['state'] == 'approved'
        ms.decide(22, 'underside', legacy, 'claude')
        ms.extract.OVERRIDE[(22, 'underside')] = legacy
        assert ms.extract.decision(22, 'underside') == legacy
        ms.extract.OVERRIDE.clear()
        ms.extract.USE_RECORDS = False
        assert ms.extract.decision(22, 'underside') == legacy
        ms.extract.USE_RECORDS = True
        ms.set_state(22, 'underside', 'rejected')

        # undo / redo walk the decision history, both ways
        ms.decide(22, 'water', 'falls', 'user')
        ms.decide(22, 'water', 'rapid', 'user')
        ms.undo(22, 'user')
        assert ms.record(22)['decisions']['water']['value'] == 'falls'
        ms.redo(22, 'user')
        assert ms.record(22)['decisions']['water']['value'] == 'rapid'
        assert ms.verdict(22)['undo'] >= 3 and ms.verdict(22)['redo'] == 0

        # the look decision: checked knobs; the shipped bank only for a shipped map
        for bad in ({'style': 'neon'}, {'contrast': 5}, {'percentiles': [50, 20, 90]}, {'zoom': 1}):
            try:
                ms.decide(22, 'look', bad, 'user')
                raise AssertionError('look %r accepted' % bad)
            except ValueError:
                pass
        try:
            ms.decide(74, 'look', {'style': 'bank'}, 'user')
            raise AssertionError('an unshipped map took the bank style')
        except ValueError:
            pass

        # a "darker" note moves its material one grey step at once, and says so; the words
        # of a console note choose its kind
        a = ms.annotate(22, 'ti:1', 100, 50, 'pierre trop blanche', 'darker', 'user')
        assert ms.record(22)['decisions']['look']['value']['offsets'] == {'3': 1}
        assert a['state'] == 'answered' and 'Palette 3' in a['replies'][0]['text']
        ms.annotate(22, 'ti:1', 100, 50, 'non, plus clair', 'lighter', 'user')
        assert 'offsets' not in ms.record(22)['decisions']['look']['value'], 'back to no offset'
        g = ms.annotate(22, 'ti:1', None, None, 'tout est trop sombre', 'lighter', 'user')
        assert g['x'] is None and g['context'] == {'general': True} and g['state'] == 'answered'
        assert ms.record(22)['decisions']['look']['value']['brightness'] == 1.0, 'a general note: the whole map'
        assert [ms.note_kind(t) for t in ('la pierre est trop blanche', 'trop sombre ici', 'plus foncé',
                                          'éclaircir le toit', 'le mur est coupé')] \
            == ['darker', 'lighter', 'darker', 'lighter', 'fix']

        # the 3DS bridge: a push writes the pictures as RGB565 thumbs and the texts, map.txt
        # last; a second push writes nothing new; the console's notes, decisions and rip
        # states come back as the user's and are deleted; a map asked for is pushed and opened
        assert tds.t3th(np.zeros((2, 320, 3), np.uint8))[:8] == b'T3TH' + bytes([64, 1, 2, 0])
        con = Console()
        tds.req, tds.target = con, lambda host=None: ('console', '')
        ms.picture = lambda m, kind, rot, units=True, params=None: np.full((180, 320, 3), 128, np.uint8)
        import fxtiles                         # the effects' animations: once, before the map
        fxd = Path(tmp) / "fxa"
        fxd.mkdir()
        (fxd / '1.fxa').write_bytes(b'FXA1one')
        (fxd / '5.fxa').write_bytes(b'FXA1two')
        fxtiles.OUT, fxtiles.build = fxd, lambda ids=None: []
        r = tds.push(56)
        assert len(r['files']) == 25 and r['files'][0] == 'fx/' and r['files'][-1] == 'map.txt' and con.opens == 1
        assert con.fs['studio/fx/5.fxa'] == b'FXA1two' and con.fs['studio/fx/index.txt'].count(b'\n') == 2
        tds.INDEX.clear()
        n_puts = len(con.puts)
        assert tds.push_fx('console', '') == 0 and len(con.puts) == n_puts, 'the console holds them: nothing again'
        assert len(con.fs['studio/ti-0.bin']) == 8 + 320 * 180 * 2
        # the look kits and the look in force: the console computes a Look tap itself
        assert all(con.fs['studio/lk-%d.bin' % r_][:4] == b'T3LK' for r_ in range(4))
        assert b'\nlookp=3;' in con.fs['studio/map.txt'] and b'\nlookseed=3;' in con.fs['studio/map.txt'], \
            'Orbonne: its bank style'
        assert look.wire(dict(contrast=.55, offsets={'3': -1, '1': 2})) == '0;0.55;0.0;0.0;0.0;-1;-1;0.0;0.0;0.0;3;0;1;1:2,3:-1;;2;3;0.5;-1;;3;0;0.0;0;0;0'
        # a view's own lighting (user 2026-12-11): only that view moves, the wire carries it,
        # a step starts it from the look's, "common" gives it back
        vw = look.normal(dict(views={'2': dict(relight=1, relight_view=3)}))
        assert look.from_wire(look.wire(vw)) == vw and look.wire(vw).endswith(';2:1.0:3;3;0;0.0;0;0;0')
        k0, k2 = look.kit(22, 0), look.kit(22, 2)
        assert (look.render(k0, vw)[0] == look.render(k0, {})[0]).all()
        assert (look.render(k2, vw)[0] == look.render(k2, dict(relight=1, relight_view=3))[0]).all()
        # the seams: the water and half the others by default (user 2026-12-10), everywhere, none; a step each
        assert look.normal({})['seams'] == 3 and look.normal(dict(seams=0))['seams'] == 0
        try:
            look.normal(dict(seams=4)); raise AssertionError('seams 4 accepted')
        except ValueError:
            pass
        # the wall elements: a treatment each by name, in the wire as name=0|1|2, ordered P F C
        assert look.wire(dict(features=1, elements={'C2': 'fill', 'P10': 'off', 'P3': 'contour'})).endswith(';1;1;;P3=1,P10=0,C2=2;2;3;0.5;-1;;3;0;0.0;0;0;0')
        assert look.wire(dict(elements={'P': 'dark', 'C': 'off'})).endswith(';;P=3,C=0;2;3;0.5;-1;;3;0;0.0;0;0;0')
        # the volumes and a fold's line: the wire's last fields, a value outside 0..2 / 1..3 refused
        assert look.wire(dict(volumes=2)).endswith(';;2;3;0.5;-1;;3;0;0.0;0;0;0') and look.normal(dict(volumes=1))['volumes'] == 1
        assert look.wire(dict(volumes=2, fold=1)).endswith(';2;1;0.5;-1;;3;0;0.0;0;0;0')
        assert look.wire(dict(relight=0)).endswith(';2;3;0.0;-1;;3;0;0.0;0;0;0') and look.normal(dict(relight=.75))['relight'] == .75
        assert look.wire(dict(relight_view=2)).endswith(";0.5;2;;3;0;0.0;0;0;0") and look.normal(dict(relight_view="0"))["relight_view"] == 0
        # the console's snapshot (lookset): wire read back whole
        for lp in (dict(contrast=.55, offsets={'3': -1, '1': 2}), dict(elements={'P': 'dark', 'C2': 'fill'}, features=1),
                   dict(rim=0, outline=1, volumes=1, fold=2, relight=1, relight_view=3, style='flat', light=-1.5)):
            assert look.from_wire(look.wire(lp)) == look.normal(lp), lp
        # the underside's grey (user 2026-12-11: always black): the wire's 21st field, 20 still read
        assert look.wire(dict(under=1)).endswith(';;1;0;0.0;0;0;0') and look.from_wire(look.wire(dict(under=0)))['under'] == 0
        assert look.from_wire(look.wire({}).rsplit(';', 6)[0])['under'] == 3
        assert look.from_wire(look.wire(dict(thresholds=1)).rsplit(';', 5)[0])['thresholds'] == 0, 'a 21-field wire: the whole geometry'
        # the rules of 2026-12-22 (unify, blocks, trees): the 23rd-25th fields, a 22-field wire still read
        ru = dict(unify=.75, blocks=2, trees=1)
        assert look.wire(ru).endswith(';3;0;0.75;2;1;0') and look.from_wire(look.wire(ru)) == look.normal(ru)
        assert look.from_wire(look.wire(ru).rsplit(';', 4)[0])['blocks'] == 0
        # the outer edge (2026-12-27): the 26th field, a 25-field wire still read
        assert look.from_wire(look.wire(dict(edge=1)))['edge'] == 1 and look.from_wire(look.wire(dict(edge=1)).rsplit(';', 1)[0])['edge'] == 0
        for bad in (dict(unify=1.5), dict(blocks=4), dict(edge=2)):
            try:
                look.normal(bad); raise AssertionError('%r accepted' % bad)
            except ValueError:
                pass
        k0 = look.kit(22, 0)                  # its underside dropped here: the walls stand in for one
        su = k0['wall'] & ~k0['ledge'] & ~k0['outline']
        ku = dict(k0, drawn=dict(k0['drawn'], under=su))
        assert su.sum() > 1000 and all((look.render(ku, dict(under=u, volumes=0))[0][su] == u).all() for u in (3, 1))
        try:
            look.normal(dict(relight_view=4)); raise AssertionError("relight_view 4 accepted")
        except ValueError:
            pass
        assert look.relit(np.array([-1., 1., 1.5, 2., 5.]), np.array([1., 1., 2.]), np.array([10., 20., 30.])).tolist() == [10., 10., 25., 30., 30.]
        for bad in (dict(features=6), dict(elements={'X1': 'fill'}), dict(elements={'P1': 'bold'}), dict(elements={'P0': 'dark'}), dict(volumes=3), dict(fold=0), dict(fold=4)):
            try:
                look.normal(bad)
                raise AssertionError('look accepted %r' % bad)
            except ValueError:
                pass
        assert tds.sync_once()['pushed'] is None, 'nothing changed: nothing re-sent'
        # a view's own lighting as a step (after the sync above: it changes 56's look)
        base = look.normal(ms.decision(56, 'look'))
        got = look.step(56, 'relight@1+,master@1=2')
        assert got['views']['1'] == dict(relight=min(1.0, base['relight'] + .25), relight_view=2), got['views']
        assert (got['relight'], got['relight_view']) == (base['relight'], base['relight_view'])
        assert '1' not in look.step(56, 'common@1')['views']
        # auto's lighting per view: a view keeps its own pair only when its fit to the user's
        # greys gains VIEW_GAIN (2026-12-22; it was black-wall points)
        c = lambda rv, rl, f: dict(relight_view=rv, relight=rl, views={}, black=[0] * 4, mean=0.0, fit=f,
                                   cost=round(sum(f) / 4, 4))
        lv = look.per_view([c(-1, .5, [.21, .30, .25, .40]), c(0, 1.0, [.22, .20, .24, .41]),
                            c(-1, 1.0, [.21, .31, .26, .30])])
        assert lv[0]['views'] == {'3': dict(relight=1.0, relight_view=-1)} and lv[0]['relight_view'] == 0, lv[0]
        assert lv[0]['fit'] == [.22, .20, .24, .30] and lv[1]['views'] == {}, 'view 2 gains .01: not its own'
        assert look.per_view([c(-1, .5, [.2] * 4)])[0]['views'] == {}
        # the user's recipe fitted to their greys (look.calibrate), on a one-point grid and one view:
        # one lighting for every view (rule 1 of 2026-12-22: one tone per material), never a view's own
        cal = look.calibrate(56, {}, contrasts=(.65,), brightness=(0,), shadows=(0,), volumes=(2,), views=(0,),
                             unify=(1,), blocks=(0,))
        assert (cal['look']['seams'], cal['look']['fold'], cal['look']['unify']) == (3, 3, 1), cal['look']
        assert cal['look']['thresholds'] == (1 if cal['by_thresholds'][1] <= cal['by_thresholds'][0] else 0), cal
        assert abs(cal['cost'] - min(cal['by_thresholds'].values())) < 1e-4
        assert cal['look']['views'] == {} and cal['spread'] == 0
        assert abs(cal['cost'] - look.assess(56, cal['look'], ledger.look_target(), (0,))['cost']) < 1e-9
        assert look.normal(look.from_wire(look.wire(cal['look']))) == cal['look'], 'the knob rides the wire'
        ml = tds.maps_list(99, dict(light='red', name='Sans record')).decode().splitlines()
        combat = [r['map'] for r in cat.catalog()['maps'] if r['ripper']]
        assert '99\tred\tSans record\tà faire\t-\t' in ml and len(ml) == len(combat) + 1, \
            'every combat map, the one shown too'
        assert not [x for x in ml if x.split('\t')[0] in ('1', '62')], 'scene maps: another studio'
        assert ml[0].startswith('56\t') or ml[0].split('\t')[4] == 'I', 'campaign order first'
        assert '! ORANGE' in tds.info(56).decode() or '! VERT' in tds.info(56).decode()
        n0 = len(ms.record(56)['annotations'])
        con.write('056-1-0.json', dict(studio='maps', type='note', map=56, kind='fix', side='ti', rot=2, x=10, y=20,
                                       text='le toit est trop blanc', **{'from': '3ds'}))
        con.write('056-1-3.json', dict(type='note', map=56, kind='fix', view='ps1:0', x=-1, y=-1,
                                       text='manque de contraste partout', **{'from': '3ds'}))
        con.write('056-1-1.json', dict(type='progress', map=56, state='wip'))
        con.write('056-1-2.json', dict(type='open', map=56, want=22))
        con.write('056-1-4.json', dict(type='ask', map=56, what='notes', **{'from': '3ds'}))
        con.write('056-1-7.json', dict(type='views', map=56, value='3,1', **{'from': '3ds'}))
        con.write('056-1-5.json', dict(type='lookset', map=56, value=look.wire(dict(ms.decision(56, 'look'), contrast=.45)),
                                       taps='3', **{'from': '3ds'}))
        con.write('056-1-6.json', dict(type='lookset', map=56, value=look.wire(dict(ms.decision(56, 'look'), contrast=.45)),
                                       taps='1', **{'from': '3ds'}))
        r = tds.sync_once()
        notes = ms.record(56)['annotations']
        assert len(notes) == n0 + 2 and notes[-2]['kind'] == 'darker' and notes[-2]['author'] == 'user'
        assert (notes[-2]['view'], notes[-2]['x'], notes[-2]['y']) == ('ti:2', 10, 20), 'the reporter shape: side + rot'
        assert notes[-1]['view'] == 'ps1:0', 'an older app: view'
        assert notes[-1]['x'] is None and notes[-1]['context'] == {'general': True}, 'x = -1: the whole map'
        assert cat.progress()['56']['state'] == 'wip'
        assert [y['what'] for mm, y in ms.asks() if mm == 56] == ['notes'] and \
            tds.payload(56, pictures=False)['asks.txt'] == b'notes\t\n', "the console's ask, and asks.txt back"
        assert ms.decision(56, 'orientations') == [1, 3] and b'\nkeep=1,3\n' in tds.payload(56, pictures=False)['map.txt'], \
            "Décis.' kept views, and map.txt keep= back"
        assert look.normal(ms.decision(56, 'look'))['contrast'] == .45 and ms.record(56)['decisions']['look']['note'] == '3DS : 3 réglages', \
            'a snapshot is one decision, the same state again none'
        assert not [k for k in con.fs if k.startswith('studio/out/')], 'applied files are deleted'
        # the Effets page (user 2026-12-12): fx.txt prices every effect on the map with its
        # scroll state; the console's choice and a set of Claude's come back as the user's
        fxt = tds.fx_text(56).decode().splitlines()
        E = [x.split('\t') for x in fxt if x[0] == 'E']
        base = tds.base_shown(56)           # the map's glints, a choice of their own (BASE_FX)
        assert fxt[0].startswith('B\t') and len(E) == len(fx.WATER) + len(fx.WEATHER) + base - len(fx.BAKED), 'every effect but the baked patterns, on their own tab'
        if base:
            assert E[0][2] == 'base' and E[0][14] == '2' and E[0][10] == str(tds.base_on(56, tds.ms.decision(56, 'fx_water') or [])), \
                'the glints first, on exactly when no water layer is chosen'
        assert {e[2]: e[14] for e in E}['5b'] == '1' and {e[2]: e[14] for e in E}['24d'] == '0', 'a layer, a point'
        sc = {e[2]: e[4] for e in E}
        assert [sc[i] for i in ('1', '15', '44')] == list('LVV'), 'scroll states'
        why = {e[2]: e[11] for e in E}
        assert why['25'] == fx.advice(56)['fx_water']['25'] and why['5'] == '', 'why an effect does not suit the map'
        assert why['1'].startswith('EXCLU : ') and why['1'][8:] == fx.excluded(56)['fx_water']['1'][:38], 'an excluded effect says so'
        assert {i for d in fx.excluded(22).values() for i in d} == fx.unsuited(22, True) \
            and {'1', '4'} <= {i for d in fx.excluded(22).values() for i in d}, \
            'the selector marks exactly what the draw leaves out (Gariland: scales, slabs)'
        C = [x.split('\t') for x in fxt if x[0] == 'C']
        assert [c[1] for c in C] == [x['name'] for x in fx.catalogue()['combos'] if not set(x['ids']) & set(fx.BAKED)], \
            'a tile per duo or trio, water and weather, without a baked pattern'
        etang = [c for c in C if c[1] == 'Eau vivante'][0]
        assert etang[3:5] == ['L', '15b-9c-24d'] and len(etang[5]) == len(E), 'one of three drawn on a scroll, its animation'
        assert [E[k][2] for k, d in enumerate(etang[5]) if d == '1'] == ['9c', '24d', '15b'] \
            and etang[5].count('x') == len(fx.WEATHER) and (not base or etang[5][0] == '0'), \
            'its water set, the weather left alone; plain-water 15b/9c take the glints off'
        con.write('056-2-0.json', dict(type='fx', map=56, water='1,24d', weather='49:high,52b,48', **{'from': '3ds'}))
        tds.pull()
        w = {x['id']: x for x in ms.decision(56, 'fx_weather')}
        assert ms.decision(56, 'fx_water') == ['1', '24d'] and list(w) == ['48', '49', '52b'] \
            and w['49']['zone'] == 'high' and w['48']['zone'] == 'all' and w['52b']['tiles'], 'the page\'s choice'
        sel = {e[2]: e[10] for e in (x.split('\t') for x in tds.fx_text(56).decode().splitlines() if x[0] == 'E')}
        assert [sel[i] for i in ('1', '24d', '49', '48', '52b', '11')] == list('113110'), 'and back in fx.txt'
        if base:   # Vider takes the glints off too (user 2026-12-16): fx_base, and back
            con.write('056-2-9.json', dict(type='fx', map=56, water='', weather='', **{'from': '3ds'}))
            tds.pull()
            assert ms.decision(56, 'fx_base') is False and tds.base_on(56, []) == 0, 'Vider: no glints'
            E9 = {e[2]: e[10] for e in (x.split('\t') for x in tds.fx_text(56).decode().splitlines() if x[0] == 'E')}
            assert E9['base'] == '0', 'and fx.txt says so'
            ms.decide(56, 'water_tone', 'scales-light', 'user')   # the scales always keep theirs (user 2026-12-27)
            assert ms.decision(56, 'fx_base') is True and tds.base_on(56, []) == 1, 'the scales without glints'
            import fxpick
            assert not [e for e in fxpick.pool(56) if fx.glintless(e['id'])], 'a draw takes them off'
            con.write('056-2-12.json', dict(type='fx', map=56, water='', weather='', **{'from': '3ds'}))
            tds.pull()
            ms.decide(56, 'water_tone', 'light', 'user')
            assert ms.decision(56, 'fx_base') is False, 'a grey water: the choice made before, again'
            con.write('056-2-10.json', dict(type='fx', map=56, water='base', weather='', **{'from': '3ds'}))
            tds.pull()
            assert ms.decision(56, 'fx_base') is True and tds.base_on(56, []) == 1, 'the glints back'
            con.write('056-2-11.json', dict(type='fx', map=56, water='1,24d', weather='49:high,52b,48', **{'from': '3ds'}))
            tds.pull()
        fx.propose(56, [dict(name='Sobre', water=['15b'], weather=[])], 'claude')
        P = [x.split('\t') for x in tds.fx_text(56).decode().splitlines() if x[0] == 'P']
        assert P[0][1] == 'Sobre' and P[0][4][[e[2] for e in E].index('15b')] == '1' and P[0][4].count('1') == 1   # (15b is plain water: no glints)
        con.write('056-2-1.json', dict(type='fxpick', map=56, i='0', **{'from': '3ds'}))
        tds.pull()
        assert ms.decision(56, 'fx_water') == ['15b'] and ms.decision(56, 'fx_weather') == [], 'a set, whole'
        sky = [c for c in C if c[1] == 'Ciel de beau temps'][0]
        assert sky[5].count('x') == len(fx.WATER) - len(fx.BAKED) + base and [E[k][2] for k, d in enumerate(sky[5]) if d == '1'] == ['62b', '63'], \
            'a weather set leaves the water alone'
        # the categories and the random draws (user 2026-12-12): every effect categorised, a
        # pool by weather and place, draws that change the weather or the design, scroll only
        assert set(fx.CAT) == {i for lst in fx.MENUS.values() for i, *_ in lst}, 'every effect has its categories'
        assert all(set(c[0]) <= set(fx.ENVS) and (c[1] == ('any',) or set(c[1]) <= set(fx.WEATHERS)) for c in fx.CAT.values())
        names = [x['name'] for x in fx.combos()]      # the sets the TI cannot run are never offered
        assert 'Château aux torches' in names and not {'Nuit de marais', 'Cimetière aux corbeaux', 'Automne'} & set(names)
        assert all(x['scroll'] in ('baked', 'live', 'light', 'held') for x in fx.combos())
        assert '66b' in fx.pool(56, 'storm')['fx_weather'] and '66b' not in fx.pool(56, 'sun')['fx_weather']
        assert '67' not in fx.pool(56)['fx_weather'] and '48' not in fx.pool(3)['fx_weather'], 'by place: a window indoors, no snow under a roof'
        ok = fx.draw(56, 5, None, 1, 'ok')
        assert ok and all(x['scroll'] in ('live', 'baked') and x['cycles'] <= fx.LIMIT for x in ok), 'scroll OK only'
        assert all(fx.scroll_level(fx.BY_ID[k][i], k) != 'held' for k, ids in fx.pool(56, None, 'degraded').items() for i in ids)
        con.write('056-2-2.json', dict(type='fxdraw', map=56, what='weather', scroll='', **{'from': '3ds'}))
        tds.pull()
        d1 = ms.record(56)['fx_draw']
        r2 = fx.redraw(56, 'weather')
        assert d1['weather'] in fx.WEATHERS and r2['weather'] != d1['weather'] and r2['seed'] == d1['seed'] + 1, 'another weather'
        assert all(any(r2['weather'] in fx.CAT[i][1] for i in x['water'] + [y['id'] for y in x['weather']]) for x in r2['sets'])
        assert [x['name'] for x in ms.record(56)['fx_proposals']] == [x['name'] for x in r2['sets']], 'proposed'
        D = [x.split('\t') for x in tds.fx_text(56).decode().splitlines() if x[0] == 'D']
        assert D and D[0][1] == fx.WEATHER_FR[r2['weather']], 'the draw\'s weather on the 3DS'
        assert r['pushed']['map'] == 22 and b'map=22' in con.fs['studio/map.txt'] and con.opens == 2
        # the canvas holds every view whole: Mandalia (low and wide) used to lose its front
        # corner below fft.h's SC_H; a shipped map keeps its framing (its bank's window)
        g = ms.geometry(85)
        b = ms.map_budget.bounds(ms.extract.polygons(g['mesh']), g['nx'], g['nz'])
        assert max(y1 for *_, y1 in b) + g['oy'] - ms.extract.SC_OY < g['sc_h'] and g['sc_h'] > 200
        assert min(y0 for _, _, y0, _ in b) + g['oy'] - ms.extract.SC_OY >= 0
        assert ms.geometry(22)['oy'] == ms.extract.SC_OY == 64
        # water: every wet surface starts as still water (the slow glints), marshes included
        # (Sweegy's swamp, Zigolis' poisoned marsh); Poeskas' lake is salt, Mandalia is dry;
        # the disc's cycled palettes count only on wet tiles (the Chapel's glass is not water)
        assert ms.record(74)['decisions']['water']['value'] == 'still' and ms.water_palettes(74) == [9]
        assert ms.record(78)['decisions']['water']['value'] == 'still'
        assert ms.record(85)['decisions']['water']['value'] == 'none' == ms.record(89)['decisions']['water']['value']
        assert ms.water_palettes(52) == [] and 'falls' in ms.record(83)['decisions']['water']['note']
        assert ms.decide(74, 'water', 'rapid', 'user')['value'] == 'rapid'
        assert ms.record(74)['decisions']['water']['value'] == 'rapid', 'a user choice is not re-seeded'
        # the rim: 2 px by default only where the underside is dropped, the terrain's outline
        # alone (a prop standing on the background gets none), an explicit 0 removes it
        assert look.rim_px(74, look.normal({})) == 2 and look.rim_px(74, look.normal({'rim': 0})) == 0
        ms.extract.OVERRIDE[(74, 'underside')] = 'keep'
        assert look.rim_px(74, look.normal({})) == 0 and look.rim_px(74, look.normal({'rim': 3})) == 3
        del ms.extract.OVERRIDE[(74, 'underside')]
        ground = np.zeros((9, 9), bool); ground[4:6, 1:4] = True
        tree = np.zeros((9, 9), bool); tree[1:6, 6] = True         # a prop: drawn, not terrain
        r = look.rim(ground, ~(ground | tree), 2)
        assert r[4, 0] and r[2, 2] and not r[1, 7] and not (r & (ground | tree)).any()
        b0 = look.normal(ms.decision(22, 'look'))['brightness']
        con.write('022-2-0.json', dict(type='look', map=22, what='brightness+'))
        con.write('022-2-1.json', dict(type='look', map=22, what='contrast+'))
        con.write('022-2-2.json', dict(type='undo', map=22))
        con.write('022-2-3.json', dict(type='look', map=22, what='shadow+'))
        con.write('022-2-4.json', dict(type='look', map=22, what='colour+'))
        tds.pull()
        lk = look.normal(ms.decision(22, 'look'))
        assert lk['brightness'] == b0 + 1 and lk['contrast'] == .65, 'the d-pad steps a knob, undo takes one back'
        assert lk['shadow'] == 1 and 'ombres +1' in look.describe(lk), 'the walls\' shadow knob'
        assert lk['colour'] == 1 and 'couleurs +1' in look.describe(lk), 'the saturation knob'
        try:
            look.normal({'colour': 3})
            raise AssertionError('colour 3 accepted')
        except ValueError:
            pass
        con.write('022-2-5.json', dict(type='look', map=22, what='reset'))
        tds.pull()
        assert look.normal(ms.decision(22, 'look')) == look.normal({}), 'Défaut: every knob back'
        ms.undo(22)
        assert look.normal(ms.decision(22, 'look'))['colour'] == 1, 'the reset is undoable'
        n_undo = len(ms.record(22).get('undo', []))
        con.write('022-2-6.json', dict(type='look', map=22, what='contrast+,contrast+,brightness-'))
        tds.pull()
        lk2 = look.normal(ms.decision(22, 'look'))
        assert abs(lk2['contrast'] - (lk['contrast'] - .2)) < 1e-9 and lk2['brightness'] == lk['brightness'] - 1
        assert len(ms.record(22).get('undo', [])) == n_undo + 1, 'grouped taps: one decision, one undo'
        assert 'luminosité' in con.fs['studio/map.txt'].decode() or tds.sync_once()['pushed']
        ms.reply(22, 1, '', 'user', 'done')          # the web client closes a note: its pin turns green
        r = tds.sync_once()
        assert r['pushed'] and set(r['pushed']['files']) <= {'notes.txt', 'info.txt', 'map.txt', 'maps.txt'} \
            and 'notes.txt' in r['pushed']['files'], r['pushed']['files']        # texts only, no picture
        cat.set_progress(22, 'approved', 'user', 'depuis la 3DS')      # Validée on the console:
        r = tds.sync_once()                                           # the sheet comes back updated
        assert r['pushed'] and 'info.txt' in r['pushed']['files'] and 'ti-0.bin' not in r['pushed']['files']

        # the list's lights: kept on the disk, taken as last known while a map waits, made again
        # by a process beside the server (only the server's), never twice at once
        rows = ms.maps()
        real, ms.verdict = ms.verdict, lambda m_: 1 // 0
        started, popen = [], ms.subprocess.Popen
        ms.subprocess.Popen = lambda cmd: started.append(cmd) or type('P', (), {'poll': lambda s: None})()
        try:
            assert ms.maps() == rows and ms.lights() == {r_['map']: r_['light'] for r_ in rows}, 'no verdict made again'
            ms.WARM[0] = True
            ms.lights()
            assert not started, 'nothing changed: no process'
            ms.annotate(22, 'ti:1', None, None, 'une question', 'question', 'user')
            assert ms.lights()[22] == [r_ for r_ in rows if r_['map'] == 22][0]['light'], 'its last light'
            ms.lights()
            assert len(started) == 1 and started[0][-1].endswith('studio/warm.py') and Path(started[0][-1]).exists()
        finally:
            ms.verdict, ms.subprocess.Popen, ms.WARM[:] = real, popen, [False, None]
        assert [r_ for r_ in ms.maps() if r_['map'] == 22][0]['open_notes'] == \
            [r_ for r_ in rows if r_['map'] == 22][0]['open_notes'] + 1, 'the changed one is made again'

        # a map asked for on the console while the link cuts (2026-12-27: Windmill Shed read, its
        # file deleted, the push timed out, never sent): sent once the console answers again
        shown_, state_ = con.fs['studio/map.txt'], tds.state
        other = 56 if shown_.startswith(b'map=22') else 22
        con.write('022-9-0.json', dict(type='open', map=22, want=other))

        def cut(*a, **k):
            raise tds.Unreachable('timed out')
        tds.state = cut
        for _ in '12':
            try:
                tds.sync_once(); raise AssertionError('the cut was not said')
            except tds.Unreachable:
                pass
        assert con.fs['studio/map.txt'] == shown_ and not [k for k in con.fs if k.startswith('studio/out/')]
        tds.state = state_
        r = tds.sync_once()
        assert r['pushed'] and r['pushed']['map'] == other and tds.sync_once()['pushed'] is None, 'the ask kept, sent once'
        # one that cannot be made is dropped, not tried every round
        payload_, tds.payload = tds.payload, lambda *a, **k: 1 // 0
        con.write('022-9-1.json', dict(type='open', map=22, want=74))
        try:
            tds.sync_once(); raise AssertionError('the failure was not said')
        except ZeroDivisionError:
            pass
        tds.payload = payload_
        assert not tds.WANT
        tds.sync_once('console', 22)             # back on the map the checks below follow

        # a map the web client asks for while a sync round is running (seconds on the real
        # console) is shown in the next round, not dropped with the round's own request
        class Stop(BaseException):
            pass
        follows, once, sleep = [], tds.sync_once, tds.time.sleep

        def round_(host=None, follow=None):
            follows.append(follow)
            if len(follows) == 1:
                tds.FOLLOW['console'] = 74
            return dict(pulled=dict(applied=0, done=[]), pushed=None)

        def stop(_):
            if len(follows) >= 2:
                raise Stop
        tds.sync_once, tds.time.sleep = round_, stop
        try:
            tds.sync('console', log=lambda t: None)
        except Stop:
            pass
        finally:
            tds.sync_once, tds.time.sleep = once, sleep
        assert follows == [None, 74], follows
        # the looks proposed side by side: in the record, on the console (looks.txt, a look.wire
        # each), taken whole by a pick (the user's look decision)
        ms.ask(56, 'looks')
        look.propose(56, [dict(name='Matières', params=dict(style='c2', volumes=2, fold=1), note='toits sombres')])
        assert not [y for mm, y in ms.asks() if mm == 56 and y['what'] == 'looks'], "Claude's looks close the request"
        tds.push(56)
        assert con.fs['studio/looks.txt'].startswith('Matières\t0;'.encode()) and b'toits sombres' in con.fs['studio/looks.txt']
        cur = look.step(56, 'pick=0')
        assert cur['volumes'] == 2 and cur['fold'] == 1 and ms.record(56)['decisions']['look']['state'] == 'approved'
        # the plain C2 is always the last choice: three of Claude's looks at most, then it
        many = look.propose(56, [dict(name='L%d' % i, params=dict(contrast=1 + i / 10)) for i in range(1, 5)])
        assert [x['name'] for x in many] == ['L1', 'L2', 'L3', 'C2 de base'] and look.normal(many[3]['params']) == look.normal({})
        assert [x['name'] for x in look.propose(56, [dict(name='Base', params={}), dict(name='L1', params=dict(contrast=1.1))])] == ['L1', 'Base']
        # the blind duel: the looks proposed (C2 de base among them), every pair as often, names
        # hidden from a round's view; a console vote for a stale round is dropped; the last
        # vote adopts the winner
        import duel
        look.propose(56, [dict(name='Matières', params=dict(style='c2', volumes=2, fold=1)),
                          dict(name='Plat', params=dict(style='flat'))])
        d = duel.start(56, seed=3)
        assert [c['name'] for c in d['cands']] == ['Matières', 'Plat', 'C2 de base'] and len(d['rounds']) == 12
        assert sorted({(r['a'], r['b']) for r in d['rounds']}) == [(0, 1), (0, 2), (1, 2)]
        assert all(sum((r['a'], r['b']) == p for r in d['rounds']) == 4 for p in [(0, 1), (0, 2), (1, 2)])
        v = duel.view(56)
        assert 'cands' not in v and v['voted'] == 0 and 'left' in v
        tds.push(56)
        assert con.fs['studio/duel.txt'].count(b'\nR\t') == 12 and con.fs['studio/duel.txt'].startswith(b'C\tMati')
        con.write('d1.json', dict(type='duel', map=56, vote='0:L'))
        con.write('d2.json', dict(type='duel', map=56, vote='0:R'))     # the same round again: dropped
        con.write('d3.json', dict(type='duel', map=56, vote='%d/1:R' % (d['id'] + 1)))   # an earlier draw: dropped
        tds.pull()
        assert ms.record(56)['duel']['votes'] == ['L']
        fav = 0                                       # always vote for "Matières"
        for r in ms.record(56)['duel']['rounds'][1:]:
            duel.vote(56, '=' if fav not in (r['a'], r['b']) else 'L' if r['left'] == fav else 'R')
        v = duel.view(56)
        assert v['done'] and v['ranking'][0] == 0 and v['winner'] == 'Matières'
        assert ms.decision(56, 'look')['fold'] == 1 and 'duel' in ms.record(56)['decisions']['look']['note']
        assert look.propose(56, []) == []
        duel.clear(56)
        # a proposal answering notes: the console gets its look's wire (avant | après), the
        # pictures move only on the approval, which closes the notes and drops their lassos
        n1 = ms.annotate(56, 'ti:1', 100, 80, 'détourer', 'fix', 'user', region=[[90, 70], [110, 70], [110, 90]])
        tds.push(56)
        sig = tds.signature(56)[0]
        ms.decide(56, 'look', dict(look.normal(ms.decision(56, 'look')), outline=1), 'claude', answers=[n1['id']])
        assert tds.signature(56)[0] == sig, 'a proposal changes no picture'
        tds.push(56)
        prop = [l.split('\t') for l in con.fs['studio/props.txt'].decode().splitlines() if l.startswith('look\t')]
        assert prop and prop[0][4] == look.wire(ms.record(56)['decisions']['look']['value'])
        assert ('\n%d\t' % n1['id']).encode() in b'\n' + con.fs['studio/notes.txt']
        ms.set_state(56, 'look', 'approved')
        assert tds.signature(56)[0] != sig, 'the approval re-sends the pictures'
        assert next(a for a in ms.record(56)['annotations'] if a['id'] == n1['id'])['state'] == 'done'
        tds.push(56)
        assert ('\n%d\t' % n1['id']).encode() not in b'\n' + con.fs['studio/notes.txt'], 'a closed note keeps no lasso'
        # Rip + test asked on the console: the pull runs the trial (stubbed: the real one plays
        # 20 s on ti3ds-pc) and its headline reaches the console's Décisions page
        import trial
        res = dict(at='t', author='user', fails=[], passed=True, seconds=16, ti3ds=dict(rotations=dict(rot=[0, 1, 2, 3, 0])),
                   sizes=dict(real=dict(total=49386), estimate=dict(total=47409), delta_pct=4.2))
        assert trial.headline(res) == '✓ 16 s · 48.2 Ko (+4 %) · 4 orientations'
        res2 = dict(res, sizes=dict(real=dict(total=60441, ti=55359), estimate=dict(total=43789), delta_pct=38.0))
        assert trial.headline(res2) == '✓ 16 s · 54.1 Ko sur la TI (+26 % / PACK1) · 4 orientations', 'the map\'s own bytes'
        assert trial.headline(dict(res, fails=['tas : 12 octets'], passed=False)) == '✗ tas : 12 octets'
        # a tall map's window starts above the engine's frame (Zirekile 83: SC_TOP -24): the
        # descriptor stores it as a u16 the engine reads back as s16 (chapter_files.inc)
        import chapter_desc
        body, _ = trial.descriptor(bytes(8 * 16), 4, 4, dict(sc_top=-24, sc_h=120), 0, b'')
        assert struct.unpack_from('>h', body, 4 + 2 * chapter_desc.FIELDS.index('SC_TOP'))[0] == -24
        # ...and its own tiles' coordinates, not Gariland's (a 9-wide map's cursor looped)
        body, _ = trial.descriptor(bytes(8 * 27), 3, 9, dict(sc_top=0, sc_h=120), 0, b'')
        at = struct.unpack_from('>H', body, 4 + 2 * chapter_desc.FIELDS.index('NODE_XZ'))[0]
        assert body[at:at + 54] == bytes(i % 3 for i in range(27)) + bytes(i // 3 for i in range(27))
        # ...and its own surface block (the draw's candidates on ITS tiles), not Gariland's
        import surface_fx
        raw, nx, nz = trial.terrain(88)
        body, _ = trial.descriptor(raw, nx, nz, dict(sc_top=0, sc_h=120), 0, b'', 88)
        at = struct.unpack_from('>H', body, 4 + 2 * chapter_desc.FIELDS.index('SURF_FX'))[0]
        blk = surface_fx.block(88, nx, nz)
        assert at and body[at:at + len(blk)] == blk and blk[1] & 0x80, 'the trial map\'s own SURF_FX'
        # ...and the engine's whole unit table on demand (check_fx_limits.py: seven enemies)
        body, roster = trial.descriptor(raw, nx, nz, dict(sc_top=0, sc_h=120), 0, b'', 88, 13)
        n = struct.unpack_from('>H', body, 4 + 2 * chapter_desc.FIELDS.index('UNIT_COUNT'))[0]
        at = struct.unpack_from('>H', body, 4 + 2 * chapter_desc.FIELDS.index('UNIT_DEFS'))[0]
        tiles = {tuple(body[at + 28 * i + 8:at + 28 * i + 10]) for i in range(n)}
        assert n == 13 and len(tiles) == 13, (n, len(tiles))
        import threading
        ran = threading.Event()
        real, trial.trial = trial.trial, lambda m, who: ran.set() or dict(headline='✓ essai')
        try:
            sig = tds.signature(56)[1]
            con.write('t1.json', dict(type='trial', map=56))
            assert tds.pull()['done'] == ['trial on 056 started'], 'the sync never waits for a trial'
            assert ran.wait(10), 'the trial runs in the background'
        finally:
            trial.trial = real
        with ms._lock:
            rec = ms.record(56); rec['trial'] = dict(at='t', headline='✓ essai'); ms.save(rec)
        assert tds.signature(56)[1] != sig, 'a new trial result is re-sent'
        tds.push(56)
        assert con.fs['studio/trial.txt'] == '✓ essai\nt\ninfo\tVerdict\trippée, pas jouée\n'.encode()
        # the Résultat page's rows, the list's pictos, the proposed look in force by name
        rows = trial.report(dict(passed=True, fails=[], seconds=19, author='user', at='2026-12-10T10:29',
                                 sizes=dict(codec='RC', real=dict(views=41620, map_data=7766, total=49386),
                                            estimate=dict(views=39338, map_data=8071, total=47409),
                                            delta=dict(total=1977), delta_pct=4.2)))
        assert [(x['level'], x['label']) for x in rows][:3] == [('ok', 'Verdict'), ('info', 'Taille réelle'), ('ok', 'Estimation PACK1')]
        assert rows[2]['value'] == '47 409 o, écart +1 977 o (+4,2 %)' and rows[-1]['value'] == '19 s · toi · 2026-12-10 10:29'
        # a trial from before the views went by columns: its views scaled, both sides, and said so
        old = dict(passed=True, sizes=dict(real=dict(views=448281, map_data=1000, total=449281, ti=449181),
                                           estimate=dict(views=448281, map_data=1000, total=449281), delta=dict(total=0), delta_pct=0.0))
        now = trial.scaled(old)['sizes']
        assert (now['real']['views'], now['real']['total'], now['real']['ti'], now['delta_pct']) == (327146, 328146, 328046, 0.0)
        assert old['sizes']['real']['views'] == 448281 and trial.scaled(dict(sizes=now)) != old, 'the record is not touched'
        new = dict(sizes=dict(old['sizes'], codec='RC'))
        assert trial.scaled(new) is new and trial.scaled({}) == {}
        f = cat.flags(56)
        assert f['trial'] is None and f['looks'] == len(ms.record(56).get('looks', []))
        look.propose(56, [dict(name='Plus clair', params=dict(brightness=1))])
        ms.decide(56, 'look', dict(brightness=1), 'user')
        assert look.current_name(56) == 'Plus clair' and cat.flags(56)['look_name'] == 'Plus clair'
        ms.decide(56, 'look', dict(brightness=2), 'user')
        assert look.current_name(56) is None
        assert 'L' in next(x for x in tds.maps_list().decode().splitlines() if x.startswith('56\t')).split('\t')[5], 'L: looks proposed'
        con.write('r1.json', dict(type='progress', map=56, state='rejected'))
        tds.pull()
        assert cat.progress()['56']['state'] == 'rejected' and cat.STATE_FR['rejected'] == 'à revoir'
        con.write('s1.json', dict(type='refresh', map=56))
        assert tds.pull()['refresh'], 'Recevoir du PC: the map re-sent whole'
        # the water's surface one flat grey (light 1, dark 2) whatever the look gives it, the
        # texture kept on the shipped water, glints white on every tone; a unit pixel never moves
        bits = np.full((4, 8), 4, np.uint8); unit = np.zeros((4, 8), np.uint8); unit[3, 7] = 1
        g = np.array([[0, 1, 2, 3] * 2] * 4, np.uint8)
        lit, dark, tex = (look.water_frame(bits, unit, 0, g, 0, 'still', t) for t in ('light', 'dark', 'texture'))
        free = unit == 0
        assert set(np.unique(lit[free])) == {0, 1} and set(np.unique(dark[free])) == {0, 2}
        assert (tex[free & (tex != 0)] == g[free & (tex != 0)]).all() and lit[3, 7] == dark[3, 7] == g[3, 7]
        # the scales: Lenalia's constant tile on every map (user 2026-12-11: Gariland's looked flat)
        sc = look.water_scale(0, 4, 8)
        assert sc.tolist() == [[(look.SCALES[y] >> x) & 1 == 1 for x in range(8)] for y in range(4)]
        assert look.water_scale(12, 1, 24).tolist() == look.water_scale(0, 1, 24).tolist() and 0.25 < np.mean(look.water_scale(0, 12, 24)) < 0.4
        sl, sd = (look.water_frame(bits, unit, 0, g, 0, 'still', t) for t in ('scales-light', 'scales-dark'))
        assert (sl[free & sc & (sl != 0)] == 1).all() and (sl[free & ~sc] == 0).all()
        assert (sd[free & sc & (sd != 0)] == 2).all() and set(np.unique(sd[free & ~sc])) <= {0, 1}
        assert look.DEFAULT['volumes'] == 2 and look.outline_on(22, look.normal({}))
        # the stones and sand inside a water tile stay the look's (user 2026-12-18, Fovoham): a far
        # hue in a patch of 4 or more; a lone pixel and the greys stay water
        wm, mm = np.ones((6, 8), bool), np.full((6, 8), 3 * 16 + 6, np.int16)
        mm[1:3, 1:3] = 3 * 16 + 2; mm[4, 6] = 3 * 16 + 2; mm[5, 0] = 3 * 16
        assert look.water_stones(wm, mm).sum() == 4 and look.water_stones(wm, mm)[1:3, 1:3].all()
        # ...but not the blue between a marsh's green: open water (user 2026-12-27, Sweegy 74)
        mm[:] = 3 * 16 + 3; mm[1:3, 1:3] = 3 * 16 + 6
        assert not look.water_stones(wm, mm).any()
        # the baked bottoms (bottoms.py): on the water only, from the canvas, none without its pattern
        import bottoms
        import effects
        assert [effects.pattern_of(w) for w in ([], ['1'], ['29c', '9c'], ['2'], ['8'], ['30'])] == \
            ['none', 'none', 'mirror', 'pebbles', 'depth', 'depth-pebbles'], 'a record from before water_pattern'
        assert effects.suits('29c', 'mirror-dark') and effects.suits('29c', 'mirror-light') and not effects.suits('29c', 'pebbles') and effects.suits('1', 'none')
        # « Motif cuit » (the user, 2027-01-01): an effect bakes the pattern it plays over, a pattern
        # takes off the effects that do not play over it
        for (key, value, old, own), want in {
                ('fx_water', ('29c',), (), 'none'): (['29c'], 'mirror'),
                ('fx_water', ('29c',), (), 'mirror-light'): (['29c'], 'mirror-light'),
                ('fx_water', ('24d',), ('24d', '29c'), 'mirror'): (['24d'], 'mirror'),
                ('fx_water', ('30',), (), 'none'): (['30'], 'depth-pebbles'),
                ('water_pattern', 'pebbles', ('29c', '24d'), 'mirror'): (['24d'], 'pebbles'),
                ('water_pattern', 'mirror-light', ('29c',), 'mirror'): (['29c'], 'mirror-light')}.items():
            assert effects.paired(key, list(value) if key == 'fx_water' else value, list(old), own) == want, (key, value)
        wb = np.zeros((40, 60), bool); wb[4:36, 6:54] = True
        base = np.full(wb.shape, 3, np.uint8); peb, dep, no = base.copy(), base.copy(), base.copy()
        bottoms.paint(peb, wb, 'pebbles', 100); bottoms.paint(dep, wb, 'depth', 100); bottoms.paint(no, wb, 'none', 100)
        assert (no == 3).all() and all((b[~wb] == 3).all() for b in (peb, dep))
        assert set(np.unique(peb[wb])) == {0, 1, 2} and set(np.unique(dep[wb])) == {1, 2}
        low = base[8:].copy(); bottoms.paint(low, np.ones(low.shape, bool), 'pebbles', 108)
        assert (low[wb[8:]] == peb[8:][wb[8:]]).all()
        # the Look page's water setting: one of four, both decisions at once
        assert b'\nwtiles=%d\n' % ms.water_tiles(56) in con.fs['studio/map.txt'] and ms.water_tiles(56) > 0
        con.write('w1.json', dict(type='water', map=56, value='light/rapid'))
        tds.pull()
        assert (ms.decision(56, 'water'), ms.decision(56, 'water_tone')) == ('rapid', 'light')
        tds.push(56)
        assert b'\nwater=rapid\nwatertone=light\n' in con.fs['studio/map.txt']
        def fxkey():                       # the state the console's water film must be of (user
            return re.search(rb'\nfxkey=(\w+)\n', con.fs['studio/map.txt'])[1]   # 2026-12-27: grey after the scales)
        was = fxkey()
        con.write('w2.json', dict(type='water', map=56, value='scales-light/rapid'))
        tds.pull(); tds.push(56)
        assert fxkey() != was, 'another water: the films of the old one are dropped'

        # Livrer (studio/ship.py): a route of its own, the spec edited and restored exactly, the
        # make rule from the record, the field's doors, the console's state; on scratch files
        import ship
        real = ship.PACKAGES                     # Chapter I as hand-wired: Orbonne and Gariland
        ship.PACKAGES, ship.DATA = Path(tmp) / 'packages', Path(tmp) / 'data'
        ship.PACKAGES.mkdir(); ship.DATA.mkdir()
        ship.SHIPPED, ship.MAKEFILE = ship.PACKAGES / 'shipped.json', Path(tmp) / 'shipped.mk'
        (ship.PACKAGES / 'core.json').write_text((real / 'core.json').read_text())
        spec = json.loads((real / 'chapter-01.json').read_text())
        spec = dict(spec, routes=spec['routes'][:2], variables=[v for v in spec['variables']
                    if not v.startswith('ff') or v[2] not in ship.PREFIXES])
        ship.spec_path(1).write_text(json.dumps(spec, indent=2) + '\n')
        ship._tools()
        import shop_assets
        shop_assets.SHIPPED = ship.SHIPPED
        shop_assets.story_encounter.fields = lambda *a: []     # as if no place had its own random battles yet
        assert ship.allocate(77, 1) == (3, 'd'), 'the first free band and prefix'
        e = dict(map=77, name='Lenalia', chapter=1, band=3, prefix='d', location=29, keep=[0, 2, 3], at='', by='user', before='ripped')
        ship.write_shipped([e])
        assert ship.allocate(77, 1) == (3, 'd') and ship.allocate(74, 1) == (4, 'h'), 'kept, then the next'
        with_route = ship.edit_spec(spec, 'd', 3, [0, 2, 3])
        assert with_route['routes'][-1] == dict(band=3, prefix='d') and with_route['variables'][-1] == 'ffsv'
        assert 'ffdv1' not in with_route['variables'] and {'ffdv0', 'ffdd', 'ffda', 'ffdi'} <= set(with_route['variables'])
        assert ship.edit_spec(with_route, 'd', 3, [0, 2, 3], add=False) == spec, 'unship restores the spec'
        mk = ship.makefile_text([e])
        assert 'SHIPPED_BANKS := ffdv0 ffdv2 ffdv3 ffda ffdi ffdd\n' in mk and 'data/ffdv1' not in mk
        assert ' &: ../manifest/maps/077.json ' in mk and '\t$(PY) ../studio/ship.py banks 77\n' in mk
        assert shop_assets.field_doors()[29] == (300, 300, 300) and shop_assets.field_doors()[24] == (0, 0, 0)
        ship.write_shipped([e, dict(e, map=76, band=4, prefix='h')])
        assert shop_assets.field_doors()[29] == (400, 300, 400), 'two maps of a field: in turn, by map number'
        assert ship.ship(56, 'user')['state'] == 'failed', 'a hand-shipped map has no Studio route'
        assert 'à la main' in ms.record(56)['ship']['headline'] and json.loads(ship.spec_path(1).read_text()) == spec
        tds.push(56)
        assert con.fs['studio/ship.txt'].startswith(b'failed\t\xe2\x9c\x97 '), 'Livrer\'s state on the console'
        # the forced weather's badge on the console's sheet, and the user's own Météo kept
        assert '☂ Météo forcée : pluie, effet 77' in tds.info(56).decode()
        assert any(p['code'] == 'weather-forced' for p in ms.verdict(56)['problems'])
        assert ms.decision(56, 'fx_weather') == [] and ms.record(56)['decisions']['weather']['value'] == 'rain', \
            'the user took the rain out: kept through the whole test'
        # the Scènes menu (user 2026-12-21): the maps only scenes use, each with its scenes,
        # on the web (api/scene-maps) and the console (studio/scenes.txt, pushed with a map)
        sm = cat.scene_maps()
        kinds = {e['map']: e['kind'] for e in cat.built()['maps']}
        assert len(sm) == 31 and sum(len(r['scenes']) for r in sm) == 48, (len(sm), sum(len(r['scenes']) for r in sm))
        assert all(kinds[r['map']] == 'scene' and r['scenes'] for r in sm), 'no battle map, no map without a scene'
        assert not {71, 75, 101, 102} & {r['map'] for r in sm}, 'the maps no scene uses stay out'
        r94 = next(r for r in sm if r['map'] == 94)
        assert [s['scene'] for s in r94['scenes']] == ['02a', '092', '0bd', '11a']
        assert r94['scenes'][0]['path'] == '/scenes/?scene=02a' and r94['scenes'][0]['trigger_fr'] == 'à la suite'
        lines = con.fs['studio/scenes.txt'].decode().splitlines()
        assert len(lines) == 31 and all(len(x.encode()) < 400 for x in lines), 'the console reads 400-byte lines'
        assert '94\tBroke down shed - Stone building\t1\t02a ch.1 à la suite;092 ch.2 à la suite;0bd ch.2' in \
            con.fs['studio/scenes.txt'].decode()
        # the bridge to the Scene Studio: each scene's rip state, one per scene, P T R or -
        for x in lines:
            f = x.split('\t')
            assert len(f) == 5 and len(f[4].split(';')) == len(f[3].split(';')), x
            assert all(st == '-' or set(st) <= set('PTR') for st in f[4].split(';')), x
        sc = {s['scene']: s for s in __import__('scenestudio').catalogue()}
        assert all(st == ''.join(c for c, k in (('P', 'ps1'), ('T', 'film'), ('R', 'record')) if sc[i.split()[0]][k]) or
                   st == '-' and not any(sc[i.split()[0]][k] for k in ('ps1', 'film', 'record'))
                   for x in lines for i, st in zip(x.split('\t')[3].split(';'), x.split('\t')[4].split(';')))
    print('studio-test: records, proposals, notes, the light, the rip catalogue, P1.1, undo, '
          'the look, the duel and the 3DS sync hold')


if __name__ == '__main__':
    main()
