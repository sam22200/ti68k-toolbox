"""The blind duel (user 2026-12-10): the looks proposed for a map judged two by two, never
named, until each has a score and the best one becomes the map's look.

A duel is drawn once, when it starts, and kept in the record's `duel`:
- the candidates: the looks proposed (`look.propose`) and C2 by default as a control;
- the rounds: every pair of candidates on one or more of the kept orientations (about
  twelve rounds in all: 4 candidates = 6 pairs x 2 views, 3 = 3 pairs x 4), shuffled,
  each pair shown on the same view on both sides, which side is which drawn at random;
- the votes, one per round: 'L', 'R' or '=' (a tie, half a point each).
The web client and the console show the rounds in order with the names hidden; the
console plays the whole duel from `duel.txt` and sends each vote. The score is the wins
(each pair meets as often as any other, so wins are fair), the tie broken by the
pair's own rounds, then by the proposal order. The last vote makes the winner the map's
look decision (undoable like any other) and reveals the names and scores."""
import itertools
import random
import time

import look
import mapstudio as ms

ROUNDS = 12                             # the user's 10 to 15 duels


def _views(m):
    return list(ms.record(m)['decisions'].get('orientations', {}).get('value') or [0, 1, 2, 3])


def start(m, witness=True, rounds=ROUNDS, seed=None, author='claude'):
    """Draw a duel between the map's proposed looks (and C2 by default unless one of them
    is it, or witness=False). Replaces any duel left on the map; returns it."""
    rec = ms.record(m)
    cands = [dict(name=x['name'], params=x['params']) for x in rec.get('looks', [])]
    plain = {k: v for k, v in look.normal({}).items() if v != look.DEFAULT[k]}
    if witness and not any(look.normal(c['params']) == look.normal({}) for c in cands):
        cands.append(dict(name='C2 par défaut', params=plain))
    if len(cands) < 2:
        raise ValueError('map %d: a duel needs two looks or more (fft-studio looks N FILE)' % m)
    rng = random.Random(seed if seed is not None else time.time_ns())
    pairs = list(itertools.combinations(range(len(cands)), 2))
    views = _views(m)
    per = max(1, round(rounds / len(pairs)))      # more than the views kept: a view comes back
    order = []
    for i, (a, b) in enumerate(pairs):
        for j in range(per):                    # each view as often as the others
            rot = views[(i + j * max(1, len(views) // per)) % len(views)]
            order.append(dict(a=a, b=b, rot=rot, left=a if rng.random() < .5 else b))
    rng.shuffle(order)
    d = dict(id=rng.randrange(1, 1 << 30), cands=cands, rounds=order, votes=[], started=ms.now(),
             author=author, done=None)
    with ms._lock:
        rec = ms.record(m)
        rec['duel'] = d
        ms.save(rec)
    ms.event('duel', map=m, author=author, cands=len(cands), rounds=len(order))
    return d


def scores(d):
    """Each candidate's points (a win 1, a tie half) over the rounds voted."""
    pts = [0.0] * len(d['cands'])
    for r, v in zip(d['rounds'], d['votes']):
        right = r['b'] if r['left'] == r['a'] else r['a']
        if v == '=':
            pts[r['a']] += .5
            pts[r['b']] += .5
        else:
            pts[r['left'] if v == 'L' else right] += 1
    return pts


def ranking(d):
    """The candidates best first: points, then the rounds between the tied ones, then the
    proposal order."""
    pts = scores(d)

    def head(i):
        tied = {j for j, p in enumerate(pts) if p == pts[i]}
        sub = dict(d, rounds=[r for r in d['rounds'][:len(d['votes'])] if {r['a'], r['b']} <= tied],
                   votes=[v for r, v in zip(d['rounds'], d['votes']) if {r['a'], r['b']} <= tied])
        return scores(sub)[i]
    return sorted(range(len(pts)), key=lambda i: (-pts[i], -head(i), i))


def view(m, reveal=False):
    """What a client shows: the round to judge (its two looks, no names) or, once every
    round is voted, the names, points and ranking."""
    d = ms.record(m).get('duel')
    if not d:
        return None
    n, k = len(d['rounds']), len(d['votes'])
    out = dict(rounds=n, voted=k, done=k >= n)
    if k < n:
        r = d['rounds'][k]
        right = r['b'] if r['left'] == r['a'] else r['a']
        out.update(rot=r['rot'], left=d['cands'][r['left']]['params'], right=d['cands'][right]['params'])
    if k >= n or reveal:
        pts = scores(d)
        out.update(cands=[dict(name=c['name'], params=c['params'], points=pts[i]) for i, c in enumerate(d['cands'])],
                   ranking=ranking(d), winner=d.get('done'))
    return out


def vote(m, choice, at=None, author='user', draw=None):
    """One round's vote: 'L', 'R' or '='; at = the round it answers (a console's vote for a
    round already voted from the web is dropped), draw = the duel it was cast in (a vote
    for an earlier draw, kept on a console the PC did not hear for a while, is dropped).
    The last one adopts the winner."""
    if choice not in ('L', 'R', '='):
        raise ValueError('duel vote %r: L, R or =' % choice)
    with ms._lock:
        rec = ms.record(m)
        d = rec.get('duel')
        if not d or len(d['votes']) >= len(d['rounds']):
            raise ValueError('map %d: no duel waiting for a vote' % m)
        if (at is not None and int(at) != len(d['votes'])) or (draw is not None and int(draw) != d.get('id')):
            return view(m)
        d['votes'].append(choice)
        last = len(d['votes']) == len(d['rounds'])
        ms.save(rec)
    ms.event('duel-vote', map=m, author=author, round=len(d['votes']), vote=choice)
    if author == 'user':
        import ledger as lg
        lg.safe(lg.duel_round, m, d, choice)
    if last:
        adopt(m, author)
    return view(m)


def undo(m, draw=None):
    """Take the last vote back (not once the duel is over: its look is a decision, undone
    with the decisions' undo)."""
    with ms._lock:
        rec = ms.record(m)
        d = rec.get('duel')
        if d and d['votes'] and not d.get('done') and (draw is None or int(draw) == d.get('id')):
            d['votes'].pop()
            ms.save(rec)
    ms.event('duel-undo', map=m)
    return view(m)


def adopt(m, author='user'):
    """The ranking's first becomes the map's look decision; the duel keeps its name."""
    d = ms.record(m)['duel']
    best = ranking(d)[0]
    pts = scores(d)
    c = d['cands'][best]
    ms.decide(m, 'look', look.normal(c['params']), author,
              note='duel à l\'aveugle : « %s » %g pts sur %d manches' % (c['name'], pts[best], len(d['rounds'])),
              ledger=dict(act='duel', chosen_name=c['name'],
                          offered=[dict(name=x['name'], value=x['params'], source='duel', points=pts[i])
                                   for i, x in enumerate(d['cands'])]))
    with ms._lock:
        rec = ms.record(m)
        rec['duel']['done'] = c['name']
        ms.save(rec)
    ms.event('duel-won', map=m, author=author, name=c['name'], points=pts[best])
    return c


def clear(m):
    with ms._lock:
        rec = ms.record(m)
        rec.pop('duel', None)
        ms.save(rec)
    ms.event('duel-clear', map=m)
