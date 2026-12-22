"""The Effects Studio on the 3DS, both ways (E3, EFFECT_STUDIO.md). The PC pushes with
fxstudio.push_3ds (studio/efx/: the list, the films, each effect's ID.txt with its verdict,
last note, coverage, 68000 peak and share candidate); the console writes one JSON file per
request in studio/efx/out/, which `pull` applies as the user's and deletes (a failure: its
reason written back as NAME.err, which the console's strip shows, and the request deleted):
  verdict {key, value keep|share|drop, share_with?}   approve {key}   note {key, text}
  share {key, with}: picked by hand in the whole game's list (fxcatalog.share_pick decides
  which of the two plays the other's bank)
`fft-effects sync` loops: pull, then push what changed."""
import json
import time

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
    done, errors = [], []
    for e in sorted(json.loads(body).get('entries', []), key=lambda e: e['name']):
        if e.get('dir') or not e['name'].endswith('.json'):   # NAME.err: an answer for the console
            continue
        st, raw = tds.req(host, token, 'GET', '%s/out/%s' % (DIR, e['name']))
        try:
            o = json.loads(raw)
            key, t = o.get('key') or o.get('effect'), o['type']   # the shared reporter puts "effect" first-level
            if t == 'verdict':
                D.decide(key, o['value'], 'user', o.get('variant') or None, share_with=o.get('share_with') or None)
                done.append('%s %s' % (key, o['value']))
            elif t == 'ai':                            # Claude's look validated on the console
                import fxai
                fxai.decide(key, o['value'] or 'approved', by='user')
                done.append('%s regard IA : %s' % (key, o['value']))
            elif t == 'tone':                          # « Ton »: a variant filmed now
                import fxlayers
                done.append('%s ton : %s' % (key, fxlayers.tone_variant(key, o['value'])))
            elif t == 'layers':                        # « Couches »: a variant filmed now
                import fxlayers
                done.append('%s couches : %s' % (key, fxlayers.kept_variant(key, o['value'])))
            elif t == 'frames':                        # « Images gardées »: a variant filmed now
                done.append('%s images : %s' % (key, D.kept_variant(key, o['value'])))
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
    return dict(done=done, errors=errors)


def sync_once(host=None, log=print):
    p = pull(host)
    sent = F.push_3ds(None, host, log=lambda m: None)
    if p['done'] or p['errors'] or sent:
        log('3ds: %s%s%s' % (', '.join(p['done']) or '-', ' / %d o envoyés' % sent if sent else '',
                             ' / erreurs %s' % '; '.join(p['errors']) if p['errors'] else ''))
    return dict(pulled=p, sent=sent)


def sync(host=None, interval=3.0, log=print):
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
