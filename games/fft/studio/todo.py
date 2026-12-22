"""The user's turn across the Studios (STUDIO_CORE.md, S5d): the notes Claude answered and
the decisions Claude proposed, one row per map, person or scene, for the console hub's
« À faire » (studio/hub/todo.txt, pushed by the 3DS loop, sync3ds.py). Since P1-M3 the
head of Chapter I's worksite (chantier.py) comes first.

    STUDIO \t KEY \t LABEL        maps 091 / sprites ramza / scenes 003, newest first

Pure reads of the records: nothing here writes."""
import json
from pathlib import Path

FFT = Path(__file__).resolve().parents[1]
DIRS = dict(maps='manifest/maps', sprites='manifest/sprites', scenes='manifest/scenes')
SKIP = {'undo', 'redo', 'asks', 'events', 'annotations', 'notes'}   # past states, requests, notes


def _proposed(o, out):
    """Every decision of the record still 'proposed' (undo stacks and notes left out)."""
    if isinstance(o, dict):
        if o.get('state') == 'proposed':
            out.append(o)
        for k, v in o.items():
            if k not in SKIP:
                _proposed(v, out)
    elif isinstance(o, list):
        for v in o:
            _proposed(v, out)
    return out


def _at(x):
    return str(x.get('at') or (x.get('replies') or [{}])[-1].get('at') or '')


def rows(root=FFT):
    """[dict(studio, key, label, at)], the item waited on longest last."""
    out = []
    for studio, d in DIRS.items():
        for p in sorted((Path(root) / d).glob('*.json')):
            if studio == 'maps' and not p.stem.isdigit():          # catalogue, progress, notes
                continue
            try:
                rec = json.loads(p.read_text())
            except (OSError, ValueError):
                continue
            notes = [n for n in rec.get('annotations' if studio == 'maps' else 'notes', [])
                     if n.get('state') == 'answered']
            props = _proposed(rec, [])
            if not notes and not props:
                continue
            key = p.stem
            what = []
            if notes:
                what.append('%d réponse%s de Claude' % (len(notes), 's' if len(notes) > 1 else ''))
            if props:
                what.append('%d proposition%s' % (len(props), 's' if len(props) > 1 else ''))
            name = rec.get('name') or rec.get('person') or ''
            head = dict(maps='Carte %s' % key, sprites=name or key, scenes='Scène %s' % key)[studio]
            if studio != 'sprites' and name:
                head += ' ' + name
            out.append(dict(studio=studio, key=key, label='%s : %s' % (head, ', '.join(what)),
                            at=max(_at(x) for x in notes + props)))
    return sorted(out, key=lambda r: r['at'], reverse=True)


def worksite_rows(limit=6):
    """The head of Chapter I's worksite queue (chantier.py, P1-M3): what unblocks the most
    scenes and battles first. A failure there never stops the list."""
    try:
        import chantier
        return chantier.todo_rows(1, limit)
    except Exception as e:                       # noqa: BLE001 -- the Studios' rows still go
        print('todo: chantier: %s: %s' % (type(e).__name__, e))
        return []


def text(root=FFT, worksite=None):
    """todo.txt: the worksite's head first (the real records only), then the user's turn in
    every Studio; tabs and newlines out of the labels, UTF-8."""
    head = worksite_rows() if (root == FFT if worksite is None else worksite) else []
    return ''.join('%s\t%s\t%s\n' % (r['studio'], r['key'], ' '.join(r['label'].split()))
                   for r in head + rows(root)).encode()
