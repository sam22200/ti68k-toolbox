"""The Studios' shared record core (STUDIO_CORE.md, step S4): how every Studio stamps,
saves and logs. One clock, one atomic save, one event line format with the Studio's name.

Each Studio keeps its own records folder and its own events file (its web client polls
that file's size as its change stamp); the line format is the same everywhere:
{"at", "studio", "kind", ...fields}.
"""
import datetime
import json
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
