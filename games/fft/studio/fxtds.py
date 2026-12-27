"""The Effects Studio on the 3DS, both ways (E3, EFFECT_STUDIO.md). The PC pushes with
fxstudio.push_3ds (studio/efx/: the list, the films, each effect's ID.txt with its verdict,
last note, coverage, 68000 peak and share candidate); the console writes one JSON file per
request in studio/efx/out/, which `pull` applies as the user's and deletes (a failure: its
reason written back as NAME.err, which the console's strip shows, and the request deleted; a
tone, layers or frames request is deleted as soon as it is taken, so the console's strip says
the PC is computing during the film):
  verdict {key, value keep|share|drop, share_with?}   approve {key}   note {key, text}
  share {key, with}: picked by hand in the whole game's list (fxcatalog.share_pick decides
  which of the two plays the other's bank)
The loop (pull, then push what changed) runs in the hub (`fft-studio serve --3ds`), in a thread
of its own; `fft-effects sync` runs it alone, never beside the hub's. The console reads « PC
relié » from its requests (api.c api_efx_t) and « Claude écoute » from claude.txt."""
import json
import os
import time

import core
import fxdecide as D
import fxstudio as F
import tds

DIR = '/fs/studio/efx'


def pull(host=None):
    import ledger
    ledger.VIA.set('3ds')
    host, token = tds.target(host)
    st, body = tds.req(host, token, 'GET', DIR + '/out')
    if st != 200:
        return dict(done=[], errors=[])
    done, errors, made, keys = [], [], [], []
    for e in sorted(json.loads(body).get('entries', []), key=lambda e: e['name']):
        if e.get('dir') or not e['name'].endswith('.json'):   # NAME.err: an answer for the console
            continue
        st, raw = tds.req(host, token, 'GET', '%s/out/%s' % (DIR, e['name']))
        try:
            o = json.loads(raw)
            key, t = o.get('key') or o.get('effect'), o['type']   # the shared reporter puts "effect" first-level
            keys.append(key)
            if t in ('tone', 'layers', 'frames'):     # taken now: the console says « le PC calcule »
                tds.req(host, token, 'DELETE', '%s/out/%s' % (DIR, e['name']))
            if t == 'verdict':
                D.decide(key, o['value'], 'user', o.get('variant') or None, share_with=o.get('share_with') or None)
                done.append('%s %s' % (key, o['value']))
            elif t == 'ai':                            # Claude's look validated on the console
                import fxai
                fxai.decide(key, o['value'] or 'approved', by='user')
                done.append('%s regard IA : %s' % (key, o['value']))
            elif t == 'tone':                          # « Ton »: a variant filmed now
                import fxlayers
                made.append((key, fxlayers.tone_variant(key, o['value'])))
                done.append('%s ton : %s' % made[-1])
            elif t == 'layers':                        # « Couches »: a variant filmed now
                import fxlayers
                made.append((key, fxlayers.kept_variant(key, o['value'])))
                done.append('%s couches : %s' % made[-1])
            elif t == 'frames':                        # « Images gardées »: a variant filmed now
                made.append((key, D.kept_variant(key, o['value'])))
                done.append('%s images : %s' % made[-1])
            elif t == 'ask':
                done.append('%s demande #%d' % (key, D.ask(key, o.get('value') or 'variants')['id']))
            elif t == 'share':
                import fxcatalog
                played, bank = fxcatalog.share_pick(key, o.get('with') or o['share_with'])
                done.append('%s joué par %s' % (played, bank))
            elif t == 'approve':
                D.approve(key)
                done.append('%s approved' % key)
            elif t == 'note' and 'side' in o:              # the shared reporter: checked, normalised
                import reports
                rp = reports.read(o, 'effects', subject=('studio', 'effect', 'key'))
                extra = {k: rp[k] for k in ('kind', 'side', 'x', 'y', 'region', 'context') if rp[k] not in (None, {})}
                done.append('%s note #%d' % (key, D.annotate(key, rp['text'], extra=extra)))
            elif t == 'note':
                done.append('%s note #%d' % (key, D.annotate(key, o.get('text') or '')))
            else:
                raise ValueError('unknown type %r' % t)
        except Exception as x:                         # said here and on the console (its strip, NAME.err)
            errors.append('%s: %s' % (e['name'], x))
            tds.req(host, token, 'PUT', '%s/out/%s.err' % (DIR, e['name']), str(x)[:110].encode('utf-8'))
            tds.req(host, token, 'DELETE', '%s/out/%s' % (DIR, e['name']))
            continue
        tds.req(host, token, 'DELETE', '%s/out/%s' % (DIR, e['name']))
    return dict(done=done, errors=errors, made=made, keys=sorted(set(k for k in keys if k)))


_cycles = None                                         # (queue, thread): fxcycles off the loop


def measure_later(made, log=print):
    """The 68000's cycles of each variant just filmed (fxcycles, ~22 s each: the battle carrier
    built for the PC and the TI, run under ti-cycles), in a thread: the film is pushed at once
    and the console says « cycles : mesure… »; the loop's next push carries the figure
    (ID.txt line 17's fifth field). A failed measure leaves the film without it."""
    global _cycles
    import queue
    import threading
    if _cycles is None:
        q = queue.Queue()

        def work():
            import fxcycles
            while True:
                eid, name = q.get()
                try:
                    fxcycles.measure(eid, name, log=lambda m: None)
                except Exception as x:                 # noqa: BLE001
                    log('3ds: %s %s cycles: %s' % (eid, name, str(x)[:200]))
        _cycles = q, threading.Thread(target=work, daemon=True)
        _cycles[1].start()
    for m in made:
        _cycles[0].put(m)


_told = {}                                             # host -> claude.txt's last content


def tell_claude(host=None):
    """studio/efx/claude.txt: 1 while a Claude session reads the requests (core.watching)."""
    host, token = tds.target(host)
    v = b'1' if core.watching() else b'0'
    if _told.get(host) != v and tds.req(host, token, 'PUT', DIR + '/claude.txt', v)[0] == 200:
        _told[host] = v


_pushed = [0.0, None]                                  # when, and the stamp of what was pushed
PUSH_EVERY = 5.0                                       # s: push_3ds encodes and hashes every film (~250 MB, 10 s)


def stamp(host):
    """What a whole push is made from: every record and film file's date and size (the frames'
    PNGs aside: 0.2 s for 127,000 files). None while the console's index is to be read again."""
    if (tds.target(host)[0], 'studio/efx') not in tds.INDEX:
        return None
    out, dirs = [], [str(F.OUT), str(D.records_dir())]
    while dirs:
        for e in os.scandir(dirs.pop()):
            if e.is_dir():
                dirs.append(e.path)
            elif not e.name.endswith('.png'):
                s = e.stat()
                out.append((e.path, s.st_mtime_ns, s.st_size))
    out += [(str(p), p.stat().st_mtime_ns) for p in (F.PLAN, F.SHIPPED)]
    return hash(tuple(sorted(out)))


def sync_once(host=None, log=print):
    """Pull the console's requests (each POLL seconds), push at once the effects they named
    when one was applied (push_3ds(keys): ~0.3 s, not the ~2 s of hashing every film), and
    everything every PUSH_EVERY seconds when a film or a record changed (the cycles measured in
    the background, the combos filmed)."""
    p = pull(host)
    tell_claude(host)
    if p.get('made'):
        measure_later(p['made'], log)
    sent = 0
    if (p['done'] or p['errors']) and p.get('keys'):
        sent = F.push_3ds(p['keys'], host, log=lambda m: None)
    elif p['done'] or p['errors'] or time.time() - _pushed[0] >= PUSH_EVERY:
        now = stamp(host)                              # before: a film made meanwhile goes next time
        if now is None or now != _pushed[1]:
            sent = F.push_3ds(None, host, log=lambda m: None)
            _pushed[1] = now
        _pushed[0] = time.time()
    if p['done'] or p['errors'] or sent:
        log('3ds: %s%s%s' % (', '.join(p['done']) or '-', ' / %d o envoyés' % sent if sent else '',
                             ' / erreurs %s' % '; '.join(p['errors']) if p['errors'] else ''))
    return dict(pulled=p, sent=sent)


POLL = 0.25                                            # s: a request is taken within a quarter second


def sync(host=None, interval=POLL, log=print):
    """The loop: a console away or asleep is waited for."""
    down = False
    while True:
        try:
            sync_once(host, log)
            if down:
                log('3ds: de retour')
            down = False
        except Exception as e:                         # noqa: BLE001
            if not down:
                log('3ds: %s' % e)
            down = True
            _told.clear()                              # a console back is told again
            time.sleep(max(interval, 5.0))
        time.sleep(interval)


def api_act(name):
    """`fft-effects 3ds ACT`'s name -> the console's act (studio_efx.inc efx_api): open -> efx,
    tap -> efxtap; an efx... name passes as it is."""
    return name if name.startswith('efx') else 'efx' if name == 'open' else 'efx' + name


def act(name, host=None, shot_dir=None, **params):
    """One action of the console's Effects Studio (/studio?act=efx...): Claude's QA. `shot`
    fetches both screens as PNGs into shot_dir; a shot_dir with another action takes one after."""
    a = api_act(name)
    if a == 'efxshot':
        return tds.shot(shot_dir or '.', host, action='efxshot')
    r = tds.act(a, host, **params)
    if shot_dir:
        r = dict(r, shot=tds.shot(shot_dir, host, action='efxshot')['files'])
    return r
