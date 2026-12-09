#!/usr/bin/env python3
"""fft-studio's record and verdict rules, on scratch copies of the records (no disc, no
render): who may change a decision, what a rejection restores, how a note moves between the
user and Claude, what turns the light orange or red. The shipped banks are decoded for real
(the verdict reads them), so a bank that no longer decodes fails here too.

usage: test_mapstudio.py        (make -C games/fft studio-test)
"""
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import catalog as cat    # noqa: E402
import mapstudio as ms   # noqa: E402


def main():
    with tempfile.TemporaryDirectory() as tmp:
        ms.RECORDS = Path(tmp) / 'maps'
        ms.WORK = Path(tmp) / 'work'
        ms.EVENTS = ms.WORK / 'events.jsonl'
        m = 56

        seed = ms.record(m)
        assert seed['schema'] == ms.SCHEMA and len(seed['units']) == 11
        assert sum(u['team'] for u in seed['units']) == 5, 'Orbonne: five enemies'
        assert ms.seed(22)['units'][6]['name'] == 'Ramza'
        assert seed['decisions']['underside']['value'] == ('keep' if m in ms.extract.KEEP_UNDERSIDE else 'drop')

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

        # a record written before a decision existed gets its seeded value; the result names
        # the concessions the map ships with
        rec = ms.record(m)
        del rec['decisions']['water_tone']
        ms.save(rec)
        assert ms.record(m)['decisions']['water_tone']['value'] == 'dark'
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
        cat.PROGRESS = Path(tmp) / 'progress.json'
        built, notes = cat.built(), cat.notes()
        assert len(built['maps']) >= 100 and all(str(e['map']) in notes for e in built['maps'])
        assert all(t in cat.TAGS for n in notes.values() for t in n['tags'])
        assert [p['pack'] for p in built['packs']] == [p for p, _ in cat.PACKS]
        v = cat.catalog()
        by = {r['map']: r for r in v['maps']}
        assert by[22]['state'] == by[56]['state'] == 'shipped' and by[22]['pack'] == 'I'
        assert 'cascade' in by[83]['tags'] and by[83]['effort']['level'] == 'long'
        assert by[v['next']]['pack'] == 'I' and by[v['next']]['state'] == 'todo'
        cat.set_progress(83, 'wip', 'claude', 'test')
        assert cat.catalog()['next'] == 83, 'a map in progress comes before the next new one'
        assert [e['state'] for e in cat.history(83)] == ['wip'] and not cat.history(84)
        try:
            cat.set_progress(83, 'finished')
            raise AssertionError('an unknown rip state was accepted')
        except ValueError:
            pass
    print('studio-test: records, proposals, notes, the light and the rip catalogue hold')


if __name__ == '__main__':
    main()
