"""The Studios' one rule for what a decision record puts in force.

A Studio decision is a dict {value, state, previous: {value, state, ...}}: a map's
(manifest/maps), a scene's (manifest/scenes), a sprite pose's verdict, look or shift
(manifest/sprites). The user's decisions are 'approved' or 'locked'; Claude's are 'proposed',
and a proposal changes nothing until the user approves it: the value in force is then the one
before it, which `previous` keeps. A proposal over another proposal (or over nothing) has no
approved value before it in the record: nothing is in force, the caller's default applies
(the legacy constant, the map's seed, the shipped converter).

Every Studio model and every generator that reads a record asks here, so the Studio shows
what the extractor rips (studio/STUDIO_CORE.md, step S1).
"""


def in_force(d):
    """(found, value): whether decision d puts a value in force, and that value."""
    if not d:
        return False, None
    if d.get('state') == 'proposed':
        prev = d.get('previous') or {}
        return ('value' in prev and prev.get('state') != 'proposed'), prev.get('value')
    return True, d.get('value')


def value(d, default=None):
    """The value decision d puts in force, else default."""
    found, v = in_force(d)
    return v if found else default


def previous(cur, snapshot, state):
    """The `previous` a new decision of `state` stores over decision cur (snapshot = cur's
    fields): what is in force before it. A proposal over a proposal keeps the one before
    both, so the user's approved value stays in force and a rejection restores it."""
    if state == 'proposed' and (cur or {}).get('state') == 'proposed' and cur.get('previous'):
        return cur['previous']
    return snapshot
