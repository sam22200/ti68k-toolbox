"""The Studios' one 3DS sync loop (S5, STUDIO_CORE.md): every few seconds, one round per
Studio against the same console -- its requests into the records, then what changed pushed
back (tds.push_index, tds.pull_outbox):
  maps     tds.sync_once (the map open on the console, or the one the web client follows)
  sprites  sprite_tds.sync_once (the list and the character open)
  scenes   scenetds.sync_once (pushed when a scene record changed)
  todo     the hub's « À faire »: the user's turn in every Studio (todo.py, S5d)
A console away or asleep (tds.Unreachable) is waited for, every index read again when it is
back; any other failure is said once per Studio and that Studio's round is tried again on
the next turn, the other Studios going on. The combat effects push on demand only (their
Studio's "3DS" button) until S6 gives them records to pull into.

`fft-studio serve --3ds` (the hub) runs it whole; `fft-studio sync`, `fft-sprites sync` and
`fft-scenes sync-3ds` run it for their Studio alone."""
import sys
import time

import tds


def _maps(host, log):
    f = tds.FOLLOW.get(host)
    r = tds.sync_once(host, f)
    if tds.FOLLOW.get(host) == f:              # kept until a round succeeds, and a map asked
        tds.FOLLOW.pop(host, None)             # for during the round is kept
    if r['pulled']['applied'] or r['pushed']:
        return '%s%s' % (', '.join(r['pulled'].get('done', [])) or '-',
                         ' / pushed %03d: %s' % (r['pushed']['map'], ' '.join(r['pushed']['files'])) if r['pushed'] else '')
    return None


def _sprites(host, log):
    import sprite_tds
    r = sprite_tds.sync_once(host)
    p = r['pulled']
    if p['done'] or r['pushed'] or p['errors']:
        return '%s%s%s' % (', '.join(p['done']) or '-', ' / pushed %s' % ' '.join(r['pushed']) if r['pushed'] else '',
                           ' / errors %s' % '; '.join(p['errors']) if p['errors'] else '')
    return None


def _scenes(host, log):
    import scenetds
    r = scenetds.sync_once(host, log=lambda t: None)
    p = r['pulled']
    if p['done'] or r['pushed'] or p['errors']:
        return '%s%s%s' % (', '.join(p['done']) or '-', ' / pushed %d bytes' % r['pushed'] if r['pushed'] else '',
                           ' / errors %s' % '; '.join(p['errors']) if p['errors'] else '')
    return None


def _todo(host, log):
    """The hub's « À faire » (todo.py), after the rounds that may have changed it."""
    import todo
    host, token = tds.target(host)
    data = todo.text()
    keys, _ = tds.push_index('studio/hub', {'todo.txt': data}, host, token)
    return 'à faire: %d' % data.count(b'\n') if keys else None


ROUNDS = dict(maps=_maps, sprites=_sprites, scenes=_scenes, todo=_todo)


def _forget(host):
    """The console came back (or never answered): everything it holds is read again."""
    tds.forget(host)
    tds.SENT.pop(host, None)
    try:
        import scenetds
        scenetds.STAMP.pop(host, None)
    except ImportError:
        pass


def turn(host, only=None, log=print, said=None):
    """One turn: each Studio's round. Returns False when the console does not answer."""
    said = {} if said is None else said
    for name, round_ in ROUNDS.items():
        if only and name not in only:
            continue
        try:
            line = round_(host, log)
        except tds.Unreachable:
            raise
        except Exception as e:                     # that Studio again next turn, the others go on
            msg = '%s: %s' % (type(e).__name__, e)
            if said.get(name) != msg:
                log('3ds %s %s: %s' % (host, name, msg))
            said[name] = msg
            continue
        said.pop(name, None)
        if line:
            log('3ds %s %s: %s' % (host, name, line))
    return True


def _hot():
    """A scene's « Recadrage » page open on the console (scenetds.HOT)."""
    m = sys.modules.get('scenetds')
    return bool(m) and m.HOT[0] > time.time()


def loop(host=None, interval=2.0, log=print, only=None):
    """The loop, forever: every `interval`, or every 0.25 s for the scenes alone while a crop
    page is open (each other Studio still every `interval`)."""
    host, _ = tds.target(host)
    down, said, last = False, {}, 0.0
    while True:
        full = not _hot() or time.time() - last >= interval
        try:
            turn(host, only if full else ('scenes',), log, said)
            if full:
                last = time.time()
            if down:
                log('3ds %s: back' % host)
            down = False
        except tds.Unreachable as e:
            if not down:
                log('3ds %s: %s' % (host, e))
            down = True
            _forget(host)                          # a console back from sleep gets everything
            time.sleep(max(interval, 5.0))
        time.sleep(0.25 if _hot() else interval)
