"""Verdicts by family (P5, 2026-12-22): the user judges one representative per family,
the other members inherit that verdict unless excepted.

The families are `fxai.families()` (the AI's description of each decoded effect: 136
families over the 384 effects of the server's records). Inheriting is only ever a
PROPOSAL: each member gets the head's verdict as Claude's, with a confidence, and the
user approves them through the shared batch approval (studio/batch.py: the high ones
make the block, judged on a random sample first; the others are doubts, one by one).
Nothing here approves anything.

What a member inherits from its head's approved verdict:

    head keep / variant      share with the head (the member plays the head's bank)
    head share with X        share with X
    head drop                drop

A member is excepted (no proposal) when the user already judged it, when it ships, or
when its family groups effects by what the decoder could NOT draw (`nothing-visible`:
Shell sits there because its decoded film is empty, while the PS1 film shows it).
A member's confidence: high when its family's confidence is at FAMILY_HIGH or more and
it draws the same shapes as its head colour-blind (fxshape.score at SHAPE_HIGH or more),
low when the colour-blind score is under SHAPE_LOW or cannot be measured, medium else.
"""
import fxdecide as D

NOT_A_LOOK = frozenset({'nothing-visible'})
FAMILY_HIGH = 0.80
SHAPE_HIGH = 0.80
SHAPE_LOW = 0.60


def inherited(head_verdict, head):
    """(value, share_with) a member inherits from its head's verdict."""
    v = head_verdict['value']
    if v in ('keep', 'variant'):
        return 'share', head
    if v == 'share':
        return 'share', head_verdict['share_with']
    return 'drop', None


def _shape_scores(fams):
    """{(member, head): colour-blind score} for every member of a family that has a look."""
    import fxshape
    keys = sorted({m for fid, f in fams.items() if fid not in NOT_A_LOOK for m in f['members']})
    kept, tot = fxshape.matrix(keys)
    at = {k: i for i, k in enumerate(kept)}
    out = {}
    for fid, f in fams.items():
        for m in f['members'][1:]:
            if m in at and f['head'] in at:
                out[m, f['head']] = round(float(tot[at[m], at[f['head']]]), 3)
    return out


def confidence(fam_conf, shape):
    if shape is None or shape < SHAPE_LOW:
        return 'low'
    return 'high' if fam_conf >= FAMILY_HIGH and shape >= SHAPE_HIGH else 'medium'


def plan(recs=None, fams=None, shapes=None, shipped=()):
    """Every family, its head's verdict and what each member would inherit:
    [{family, head, size, confidence, head_verdict, members: [{id, shape, confidence,
    inherit (value, share_with) or None, except}]}], the biggest families first."""
    import fxai
    recs = recs if recs is not None else D.all_records()
    fams = fams if fams is not None else fxai.families(recs)
    shapes = shapes if shapes is not None else _shape_scores(fams)
    out = []
    for fid, f in fams.items():
        hv = (recs.get(f['head']) or {}).get('verdict')
        hv = hv if hv and hv['by'] == 'user' and hv['state'] == 'approved' else None
        rows = []
        for m in f['members'][1:]:
            v = (recs.get(m) or {}).get('verdict')
            sc = shapes.get((m, f['head']))
            why = ('famille sans image' if fid in NOT_A_LOOK else
                   'déjà jugé' if v and v['by'] == 'user' else
                   'livré' if m in shipped else '')
            rows.append(dict(id=m, shape=sc, confidence=confidence(f['confidence'], sc),
                             inherit=None if why or not hv else inherited(hv, f['head']), **{'except': why}))
        out.append(dict(family=fid, head=f['head'], size=len(f['members']), confidence=f['confidence'],
                        head_verdict=hv, members=rows))
    out.sort(key=lambda x: (-x['size'], x['family']))
    return out


def propose(rows=None, log=print):
    """Claude's proposals: every member whose head the user judged gets the inherited verdict,
    as a proposal carrying its confidence (batch.collect reads it). Returns [(member, value,
    share_with, confidence)]."""
    rows = rows if rows is not None else plan()
    made = []
    for f in rows:
        for m in f['members']:
            if not m['inherit']:
                continue
            value, with_ = m['inherit']
            cur = D.load(m['id'])['verdict']
            if cur and cur['by'] == 'claude' and cur['state'] == 'proposed' and cur['value'] == value \
                    and cur.get('share_with') == with_ and cur.get('confidence') == m['confidence']:
                continue
            D.decide(m['id'], value, by='claude', share_with=with_, confidence=m['confidence'],
                     note='famille %s : hérite du verdict de %s (forme %s)' % (
                         f['family'], f['head'], '-' if m['shape'] is None else '%.2f' % m['shape']))
            made.append((m['id'], value, with_, m['confidence']))
            log('%s -> %s %s (%s, %s)' % (m['id'], value, with_ or '', f['family'], m['confidence']))
    return made


def tally(rows):
    """The P5 bilan's counts: effects a per-family verdict covers, and the decisions left."""
    looks = [f for f in rows if f['family'] not in NOT_A_LOOK]
    members = [m for f in looks for m in f['members'] if not m['except']]
    conf = {c: sum(m['confidence'] == c for m in members) for c in ('high', 'medium', 'low')}
    return dict(effects=sum(f['size'] for f in rows), families=len(rows),
                heads=len(looks), inheriting=len(members), by_confidence=conf,
                excepted=sum(len(f['members']) + 1 for f in rows if f['family'] in NOT_A_LOOK)
                + sum(1 for f in looks for m in f['members'] if m['except']))
