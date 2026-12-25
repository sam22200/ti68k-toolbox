"""The Studios' shared record core (STUDIO_CORE.md, step S4): how every Studio stamps,
saves and logs. One clock, one atomic save, one event line format with the Studio's name.

Each Studio keeps its own records folder and its own events file (its web client polls
that file's size as its change stamp); the line format is the same everywhere:
{"at", "studio", "kind", ...fields}.
"""
import copy
import datetime
import json
import time
from pathlib import Path


def now():
    """The time a change is stamped with: local, to the second, with its UTC offset."""
    return datetime.datetime.now().astimezone().isoformat(timespec='seconds')


def write_json(path, obj):
    """A record written whole or not at all: a temporary file, then an atomic rename (a
    reader or a crash never sees half a record)."""
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(path.suffix + '.tmp')
    tmp.write_text(json.dumps(obj, indent=1, ensure_ascii=False) + '\n')
    tmp.replace(path)


def event(path, studio, kind, **fields):
    """One line in a Studio's event log: {at, studio, kind, ...}. The caller holds its lock."""
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, 'a') as f:
        f.write(json.dumps(dict(at=now(), studio=studio, kind=kind, **fields), ensure_ascii=False) + '\n')


def stamp(path):
    """A Studio's change counter: its event log's size (0 before any change)."""
    try:
        return Path(path).stat().st_size
    except FileNotFoundError:
        return 0


def events(path, tail=50):
    """The last lines of a Studio's event log."""
    try:
        lines = Path(path).read_text().splitlines()
    except FileNotFoundError:
        return []
    return [json.loads(x) for x in lines[-tail:]]


# ---------------------------------------------------------------- notes and requests to Claude

WATCH = Path(__file__).resolve().parent.parent / 'x/studio/claude-watch'   # local, git-ignored


def watch_beat():
    """A Claude session reads the requests now (`fft-studio asks`, `fft-effects asks`): the
    clients say « Claude écoute » from this file's age."""
    WATCH.parent.mkdir(parents=True, exist_ok=True)
    WATCH.touch()


def watching(age=60):
    """True when a Claude session read the requests in the last `age` seconds."""
    try:
        return time.time() - WATCH.stat().st_mtime < age
    except OSError:
        return False


def author(n):
    """Who wrote a note or a reply. Since S4b every Studio writes `author`; the sprite notes
    written before it say `by`."""
    return n.get('author') or n.get('by') or 'user'


def next_state(who, state=None):
    """A note after a reply: Claude's makes it 'answered' (the user's turn), the user's opens
    it again (Claude's turn); an explicit state ('done') wins."""
    return state or ('answered' if who != 'user' else 'open')


def ask_add(asks, what, note, who):
    """A button's request to Claude, added to a record's `asks` list (the last 30 kept).
    The same request while one waits is that one. Returns (request, added)."""
    same = next((x for x in asks if x['state'] == 'pending' and x['what'] == what and x.get('note') == note), None)
    if same:
        return same, False
    x = dict(id=1 + max([y['id'] for y in asks] + [0]), what=what, note=note, author=who, at=now(),
             state='pending')
    asks.append(x)
    del asks[:-30]
    return x, True


def ask_close(asks, what=None, note=None, ident=None, who='claude'):
    """Close a record's waiting requests: by id, or every one of `what` (and `note`).
    Returns how many closed."""
    n = 0
    for x in asks:
        if x['state'] in ('pending', 'working') and (x['id'] == ident if ident is not None
                                        else x['what'] == what and (note is None or x.get('note') == note)):
            x.update(state='done', done_at=now(), done_by=who)
            n += 1
    return n


# ---------------------------------------------------------------- undo and redo

UNDO_MAX = 50


def parts(rec, roots):
    """A copy of the parts of a record undo can restore, taken before a change. roots:
    [(name, per_item)]: per_item compares and restores each entry of that dict (a decision,
    a pose), otherwise the part is one value (a look)."""
    return copy.deepcopy({r: rec.get(r) for r, _ in roots})


def push_change(rec, before, roots, what=''):
    """After a change: the entries that differ from `before` go on the record's undo stack as
    one step (the redo stack empties). Nothing changed, no step. Returns whether one was kept."""
    ch = []
    for r, per_item in roots:
        b, a = before.get(r), rec.get(r)
        if per_item:
            b, a = b or {}, a or {}
            ch += [dict(path=[r, k], before=b.get(k), after=copy.deepcopy(a.get(k)))
                   for k in sorted(set(b) | set(a)) if b.get(k) != a.get(k)]
        elif b != a:
            ch.append(dict(path=[r], before=b, after=copy.deepcopy(a)))
    if ch:
        rec.setdefault('undo', []).append(dict(at=now(), what=what, changes=ch))
        del rec['undo'][:-UNDO_MAX]
        rec['redo'] = []
    return bool(ch)


def _put(rec, path, v):
    t = rec
    for p in path[:-1]:
        t = t.setdefault(p, {})
    if v is None:
        t.pop(path[-1], None)
    else:
        t[path[-1]] = copy.deepcopy(v)


def step(rec, which):
    """Undo ('undo') or redo ('redo') the record's last step in place; returns the step, or
    None when there is none. The step moves to the other stack."""
    stack = rec.get(which) or []
    if not stack:
        return None
    s = stack.pop()
    for c in (s['changes'] if which == 'redo' else reversed(s['changes'])):
        _put(rec, c['path'], c['before' if which == 'undo' else 'after'])
    rec.setdefault('redo' if which == 'undo' else 'undo', []).append(s)
    return s
