"""The Studio's 3DS client, PC side (STUDIO_PLAN P2 "A 3DS client"), and the voice notes.

push(N): the map's eight pictures (PS1 and TI, four views, with the preview units), its
light, its notes and its waiting proposals, written to the console's SD through the ti3ds
API (`PUT /fs/studio/...`), then `POST /studio?act=open` shows them: PS1 on the top screen,
TI on the bottom one (tools/ti3ds/src/studio_3ds.inc). RGB565 raw, about 130 KB a picture,
1 MB a map: two seconds at the console's 545 KB/s, far under the 20 MB a push may take. Each
view's look kit (lk-R.bin, ~80 KB, re-sent only when the geometry or the units change) lets
the console compute a Look tap itself.

pull(): what the user gave on the console (notes pinned with the stylus, typed or dictated;
approve / reject; the rip state), one JSON file each in studio/out/, applied to the records
as the user's own and deleted. A push pulls first, so nothing written on the console is lost
under a new map.

The Effets page (fx.txt, the effects' animations in studio/fx/ once for every map, the
console's choice back as type fx / fxpick): fx_text, push_fx, fx_apply.

transcribe(): a voice note from the web client, through the ti3ds gateway's SamWhispers
(`POST /v1/transcriptions`, WAV 16-bit; other formats are converted with ffmpeg).

The console: TI3DS_HOST / TI3DS_TOKEN, else ~/.config/ti3ds/pairing.json (`ti-3ds pair`);
Azahar answers on 127.0.0.1:8089.
"""
import hashlib
import json
import os
import struct
import subprocess
import time
import urllib.error
import urllib.request

import numpy as np

import mapstudio as ms
import reports

PAIRING = os.path.expanduser('~/.config/ti3ds/pairing.json')


def _pairing():
    try:
        with open(PAIRING) as f:
            return json.load(f)
    except (OSError, ValueError):
        return {}


def target(host=None):
    p = _pairing()
    return (host or os.environ.get('TI3DS_HOST') or p.get('host') or '127.0.0.1:8089',
            os.environ.get('TI3DS_TOKEN', p.get('token', '')))


def req(host, token, method, path, body=None, timeout=60):
    r = urllib.request.Request('http://%s%s' % (host, path), data=body, method=method)
    if token:
        r.add_header('X-TI3DS-Token', token)
    try:
        with urllib.request.urlopen(r, timeout=timeout) as f:
            return f.status, f.read()
    except urllib.error.HTTPError as e:
        return e.code, e.read()
    except OSError as e:
        raise Unreachable('3DS %s unreachable (%s): TI3DS_HOST=<IP>:8089, Azahar 127.0.0.1:8089' % (host, e))


class Unreachable(RuntimeError):
    """The console does not answer (away, asleep, the app closed): the one sync loop waits."""


# THE STUDIOS' ONE PUSHER AND ONE OUTBOX READER (S5, STUDIO_CORE.md). Each Studio keeps its
# folder on the console's SD (studio/ the maps, studio/spr, studio/scn, studio/efx, studio/fx)
# with an index.txt of what it holds (key TAB sha), written last; the console writes its
# requests in that folder's out/, one JSON file each.
INDEX = {}           # (host, folder) -> {key: sha}: the console's index.txt, read once a loop


def _sha16(b):
    return hashlib.sha256(b).hexdigest()[:16]


def forget(host):
    """A console back from sleep or restarted: every index is read from it again."""
    for k in [k for k in INDEX if k[0] == host]:
        del INDEX[k]


def push_index(folder, files, host, token, cache=True, path=None):
    """files {key: bytes} into /fs/FOLDER: only what the console's index does not hold with
    the same sha, then the index (keys kept from before: a Studio pushes part of its folder
    at a time). path(key) is the file's name when it is not the key itself (studio/fx: the
    index names the effect, the file is ID.fxa). cache=False reads the index again (a CLI
    push beside the loop). Returns (keys sent, bytes sent)."""
    k = (host, folder)
    if not cache or k not in INDEX:
        st, body = req(host, token, 'GET', '/fs/%s/index.txt' % folder)
        INDEX[k] = dict(l.split('\t', 1) for l in body.decode(errors='replace').splitlines() if '\t' in l) \
            if st == 200 else {}
    held, sent, n = INDEX[k], [], 0
    for key, data in files.items():
        h = _sha16(data)
        if held.get(key) == h:
            continue
        name = path(key) if path else key
        st, b = req(host, token, 'PUT', '/fs/%s/%s' % (folder, name), data)
        if st != 200:
            INDEX.pop(k, None)
            raise RuntimeError('PUT %s/%s: HTTP %d %s' % (folder, name, st, b[:200]))
        held[key] = h; sent.append(key); n += len(data)
    if sent:
        req(host, token, 'PUT', '/fs/%s/index.txt' % folder, ''.join('%s\t%s\n' % kv for kv in sorted(held.items())).encode())
    return sent, n


def pull_outbox(folder, apply, host, token, studio=None, stale=None):
    """Every request the console wrote in /fs/FOLDER/out, oldest first: apply(obj) says what
    it did; then the file is deleted. One that fails stays on the console and is said here.
    studio: only the requests whose "studio" member names it (the console's one outbox,
    studio/out, S5b: "maps", "sprites", "scenes"; none written by an older app = "maps"),
    the others left for their Studio's round. stale(names): those deleted unread (a burst's
    older requests, superseded by its last). Returns (done, errors)."""
    st, body = req(host, token, 'GET', '/fs/%s/out' % folder)
    if st != 200:                                      # no out/ yet: nothing written
        return [], []
    done, errors = [], []
    entries = sorted((e for e in json.loads(body).get('entries', []) if not e.get('dir')), key=lambda e: e['name'])
    drop = stale([e['name'] for e in entries]) if stale else ()
    for e in entries:
        if e['name'] in drop:
            req(host, token, 'DELETE', '/fs/%s/out/%s' % (folder, e['name']))
            continue
        st, raw = req(host, token, 'GET', '/fs/%s/out/%s' % (folder, e['name']))
        try:
            o = json.loads(raw)
            if studio and o.get('studio', 'maps') != studio:
                continue
            r = apply(o)
        except Exception as x:                         # kept on the console, said here
            errors.append('%s: %s: %s' % (e['name'], type(x).__name__, x))
            continue
        if r:
            done.append(r)
        req(host, token, 'DELETE', '/fs/%s/out/%s' % (folder, e['name']))
    return done, errors


def t3th(rgb):
    """"T3TH", u16 w, h, then RGB565 little-endian rows (the console's thumb format)."""
    rgb = rgb.astype(np.uint16)
    c = (rgb[:, :, 0] >> 3) << 11 | (rgb[:, :, 1] >> 2) << 5 | rgb[:, :, 2] >> 3
    h, w = c.shape
    return b'T3TH' + struct.pack('<HH', w, h) + c.astype('<u2').tobytes()


def _flat(text):
    return ' '.join(str(text or '').replace('\t', ' ').split())


def _sha(b):
    return hashlib.sha1(b).hexdigest()


def signature(m):
    """What the console shows of map m, in two parts: the pictures (decisions and units) and
    the text (light, notes, proposals, looks proposed, the duel). A sync re-pushes only the part that changed."""
    rec = ms.record(m)
    # the values IN FORCE: a proposal changes no picture, its approval does (2026-12-10: an
    # approved look changed only a state, the pictures were never re-sent)
    pics = json.dumps([{k: ms.decision(m, k) for k in rec['decisions']}, rec['units'], ms.scene_trim(m)], sort_keys=True, default=str)
    import catalog as cat                    # the rip state too: Validée / À revoir on the console
    text = json.dumps([rec['annotations'], rec['decisions'], cat.progress().get(str(m)), rec.get('looks'), rec.get('duel'),
                       rec.get('trial', {}).get('at'), rec.get('asks'), rec.get('ship'), rec.get('fx_proposals')],
                      sort_keys=True, default=str)
    return _sha(pics.encode()), _sha(text.encode())


def maps_list(shown=None, v=None):
    """studio/maps.txt: every map of the catalogue the console can ask for, in campaign order
    (map TAB light TAB name TAB rip state TAB pack TAB pictos); the pictos: L looks proposed,
    P decisions proposed, T the last Rip + test passed / X failed, R really ripped, then the
    original's forced weather W rain, O storm, N snow (mapstudio.FORCED_PICTO); the light is the Studio's verdict for the
    maps it has open (the one being sent, `shown`, with its verdict `v`; the others' as last
    known, mapstudio.lights), else the inventory's."""
    import catalog as cat
    c = cat.catalog()
    light = ms.lights()                      # as last known: never made while a map waits
    if shown is not None:
        light[shown] = v['light']
    order = {p: k for k, (p, _) in enumerate(cat.PACKS)}
    rows = sorted([r for r in c['maps'] if r['ripper']],         # the scene maps: another studio
                  key=lambda r: (r['kind'] not in cat.CAMPAIGN or not r['pack'],
                                            order.get(r['pack'], 99), r['order'] or 0, r['map']))
    if shown is not None and all(r['map'] != shown for r in rows) and not ms.scene_views(shown):   # (Scènes has it)
        rows.append(dict(map=shown, name=v['name'], light=v['light'], state='todo', pack=''))
    def pictos(f, w):
        return ''.join(c for c, on in (('L', f.get('looks')), ('P', f.get('proposed')), ('T', f.get('trial') is True),
                                       ('X', f.get('trial') is False), ('R', f.get('ripped'))) if on) \
            + ms.FORCED_PICTO.get(w, '')
    return ''.join('%d\t%s\t%s\t%s\t%s\t%s\n' % (r['map'], light.get(r['map'], r['light']), _flat(r['name'])[:40],
                                                  cat.STATE_FR.get(r['state'], r['state']), r.get('pack') or '-',
                                                  pictos(r.get('flags') or {}, r.get('weather_forced')))
                   for r in rows[:ST_MAPS]).encode()


def scenes_list():
    """studio/scenes.txt: the Cartes page's Scènes list (catalog.scene_maps), the maps only
    scenes use: map TAB name TAB chapter TAB the scenes 'id ch.N trigger' joined by ';' TAB
    each one's rip state in the Scene Studio, joined by ';' ('P' its PS1 film, 'T' its TI
    film, 'R' its record; '-' none). A touch shows the map's scenes on the top screen, a
    second one opens the map in the ripper on its scenes' view (user 2026-12-24: « J'aimerais
    pouvoir ripper la map / vue »), a button the first filmed scene in the Scene Studio."""
    import catalog as cat
    return ''.join('%d\t%s\t%s\t%s\t%s\n' % (r['map'], _flat(r['name'])[:40], r['chapter'] or '-',
                                             ';'.join('%s ch.%d %s' % (s['scene'], s['chapter'], s['trigger_fr'])
                                                      for s in r['scenes'][:ST_SCN_SCENES]),
                                             ';'.join(''.join(c for c, k in (('P', 'ps1'), ('T', 'film'), ('R', 'record'))
                                                              if s.get(k)) or '-' for s in r['scenes'][:ST_SCN_SCENES]))
                   for r in cat.scene_maps()[:ST_SCN]).encode()


ST_MAPS = 128         # the console's list (studio_3ds.inc ST_MAPS)
ST_SCN, ST_SCN_SCENES = 48, 6   # its Scènes list and the scenes kept a map (studio_3ds.inc ST_SCN, ST_SCN_SC)
LIGHT_MEANS = dict(green='VERT : la carte tient dans la TI, rien à signaler',
                   orange='ORANGE : ça tient, avec des risques ou des concessions',
                   red='ROUGE : ça ne tient pas, à corriger avant de livrer')


def info(m, v=None, rec=None):
    """studio/info.txt: the map's sheet for the console's top screen, one line each (what it
    cannot edit: where it is in the story, the light and why, every concession, the rip state,
    the depth of each view)."""
    import catalog as cat
    v = v or ms.verdict(m)
    rec = rec or ms.record(m)
    row = next((r for r in cat.catalog()['maps'] if r['map'] == m), {})
    out = ['# %03d %s' % (m, v['name'])]
    if row.get('nick'):
        out.append(row['nick'])
    where = []
    if row.get('chapter'):
        where.append('Chapitre %s' % row['chapter'])
    if row.get('pack'):
        where.append('lot %s' % row['pack'])
    if row.get('kind'):
        where.append(dict(story='histoire', random='combat aléatoire', both='histoire et aléatoire', scene='scène',
                          optional='optionnelle', other='autre').get(row['kind'], row['kind']))
    if where:
        out.append(' · '.join(where))
    if row.get('story'):
        out.append(row['story'])
    if row.get('kind') == 'scene':             # its rip is one look, for the scenes played on it
        out.append('Scènes : %s · vue %s' % (', '.join(s['scenario'] for s in row['scenes']), ', '.join(map(str, ms.scene_views(m)))))
        out.append('Le look réglé ici devient celui de ces scènes. Sans réglage, elles gardent leur image.')
    foes = []
    for b in row.get('battles', []):
        foes += ['%s x%d' % (n, k) for n, k in b.get('enemies', [])]
    if foes:
        out.append('Ennemis : ' + ', '.join(foes[:8]))
    w = ms.decision(m, 'weather')
    if w in ms.FORCED_FX:
        b = ms.FORCED_BADGE[w]
        out.append('%s Météo forcée : %s, effet %s par défaut' % (ms.FORCED_BADGE_3DS.get(b, b), ms.FORCED_FR[w],
                                                                 ms.FORCED_FX[w]))
    out.append('')
    out.append('! ' + LIGHT_MEANS.get(v['light'], v['light']))
    out.append(v['result']['headline'])
    out += ['- ' + i for i in v['result']['items']]
    out = [x.replace('🌧', ms.FORCED_BADGE_3DS['🌧']) for x in out]
    out.append('')
    out.append('État du rip : %s' % cat.STATE_FR.get(row.get('state', 'todo'), row.get('state', '')))
    out.append('Profondeur : %s / %d o (marge %d)' % (' '.join(str(d) for d in v['depth']), v['depth_max'], v['spare']))
    opened = sum(a['state'] == 'open' for a in rec['annotations'])
    out.append('Notes : %d ouverte(s), %d en tout' % (opened, len(rec['annotations'])))
    return ''.join(_flat(x)[:200] + '\n' for x in out).encode()


def _region(pts):
    """An outline for notes.txt: at most 32 points 'x,y;x,y' (the console's pin holds 32)."""
    if not pts:
        return ''
    step = max(1, (len(pts) + 31) // 32)
    return ';'.join('%d,%d' % (p[0], p[1]) for p in pts[::step][:32])


def look_kit(m, rot):
    """View rot's look kit (look.kit_bytes): every Look tap redraws the TI views on the
    console (tools/ti3ds/src/lookkit.h), the PC's pixels before the PC has answered."""
    import look
    return look.kit_bytes(m, rot)


def payload(m, pictures=True):
    """The files of one map's push, {SD path under studio/: bytes}."""
    v = ms.verdict(m)
    rec = ms.record(m)
    files = {}
    if pictures:
        for rot in range(4):
            for kind in ('ps1', 'ti'):
                img = ms.picture(m, kind, rot)
                if img.ndim == 2:
                    img = np.repeat(img[:, :, None], 3, 2)
                files['%s-%d.bin' % (kind, rot)] = t3th(img)
            files['lk-%d.bin' % rot] = look_kit(m, rot)     # the console computes the looks itself
    head = v['result']['headline'] + (' ' + ' '.join(v['result']['items'][:2]) if v['result']['items'] else '')
    files['notes.txt'] = ''.join('%d\t%s\t%d\t%d\t%s\t%s\t%s\n' % (a['id'], a['view'], -1 if a['x'] is None else a['x'],
                                                             -1 if a['y'] is None else a['y'], a['state'],
                                                             _flat(a['text'])[:110], _region(a.get('region')))
                                 for a in rec['annotations'] if a['view'].split(':')[0] in ('ps1', 'ti')
                                 and a['state'] != 'done').encode()         # a closed note's lasso goes
    import look
    files['props.txt'] = ''.join('%s\t%s\t%s\t%s\t%s\n' % (k, _flat(json.dumps(d['value'], ensure_ascii=False))[:60],
                                                           _flat(d.get('author')), _flat(d.get('note'))[:110],
                                                           look.wire(d['value']) if k == 'look' and look.local(d['value']) else '')
                                 for k, d in rec['decisions'].items() if d.get('state') == 'proposed').encode()   # a look's wire: avant | après
    files['asks.txt'] = ''.join('%s\t%s\n' % (x['what'], '' if x.get('note') is None else x['note'])
                                for x in rec.get('asks', []) if x['state'] == 'pending').encode()   # waiting on Claude
    files['looks.txt'] = ''.join('%s\t%s\t%s\n' % (_flat(x['name'])[:40], look.wire(x['params']), _flat(x.get('note', ''))[:110])
                                 for x in rec.get('looks', [])[:4]).encode()   # the looks proposed (look.propose)
    d = rec.get('duel')                        # the blind duel, played on the console (duel.py)
    files['duel.txt'] = ('' if not d else
                         ''.join('C\t%s\t%s\n' % (_flat(c['name'])[:40], look.wire(c['params'])) for c in d['cands'])
                         + ''.join('R\t%d\t%d\t%d\t%d\n' % (r['a'], r['b'], r['rot'], r['left']) for r in d['rounds'])
                         + 'V\t%s\n' % ''.join(d['votes']) + 'I\t%d\n' % d.get('id', 0)).encode()
    tr = rec.get('trial', {})                 # Rip + test's last result: its line, its date, then the
    import trial                              # Résultat page's rows (level TAB label TAB value)
    files['trial.txt'] = ('%s\n%s\n' % (_flat(tr.get('headline', '')), _flat(tr.get('at', '')))
                          + ''.join('%s\t%s\t%s\n' % (x['level'], _flat(x['label'])[:30], _flat(x['value'])[:150])
                                    for x in (trial.report(tr) if tr else []))).encode()
    import ship                               # Livrer's state: state TAB its line, then its rows
    s = rec.get('ship') or {}
    files['ship.txt'] = ('%s\t%s\n' % (s.get('state', 'none'), _flat(s.get('headline', '')))
                         + ''.join('%s\t%s\t%s\n' % (x['level'], _flat(x['label'])[:30], _flat(x['value'])[:150])
                                   for x in ship.report(s))).encode()
    files['fx.txt'] = fx_text(m, rec)
    files['maps.txt'] = maps_list(m, v)
    files['scenes.txt'] = scenes_list()
    files['info.txt'] = info(m, v, rec)
    import fxprev
    import look
    files['map.txt'] = ('map=%d\nname=%s\nlight=%s\nhead=%s\nwater=%s\nwatertone=%s\nwtiles=%d\nfxkey=%s\nkeep=%s\nlook=%s\nlookp=%s\nlookseed=%s\n' % (   # last: the console reads it first
        m, _flat(rec['name']), ms.LIGHT_FR[v['light']], _flat(head)[:190],
        ms.decision(m, 'water') or 'none', ms.decision(m, 'water_tone') or 'light',   # played over the TI view
        ms.water_tiles(m),                     # the Look page's water setting shows only with water
        fxprev._key(m),                        # the console drops the films of another state of the map
        ','.join(map(str, ms.decision(m, 'orientations') or (0, 1, 2, 3))),   # Décis.' kept views
        _flat(look.describe(ms.decision(m, 'look'), m))[:120], look.wire(ms.decision(m, 'look')),
        look.wire(ms.seeded(m)['decisions']['look']['value']))).encode()
    return files


ZONE_N = dict(all=1, low=2, high=3)


def fx_text(m, rec=None):
    """studio/fx.txt, the Effets page (user 2026-12-12): the budget, then each catalogue effect
    with its price on this map and its state, then Claude's sets. A selection is a digit an
    effect: 0 off, 1 on (a weather effect: on the whole ground), 2 the low parts, 3 the heights.
        B TAB limit TAB peak free TAB water animated (0/1)
        E TAB w|t TAB id TAB name TAB scroll (H held, L lightened, V live, C baked)
          TAB kind (a area, f fixed, s chimneys, w whole map) TAB cycles all TAB low TAB high
          TAB what TAB in force (digit) TAB why it does not suit the map (effects.advice; empty: it does;
          'EXCLU : ' first when the battle-start draw leaves it out, effects.excluded)
          TAB coherent with the map (1: in its categorised pool, effects.pool, its own light; 0 not)
          TAB the zone a tap gives it (digit, effects.ZONE_OF: 1 the ground, 2 low, 3 high)
          TAB the water's layer (1 a bottom or surface, 2 the map's glints: id 'base', first
          line, BASE_FX; the two exclude each other: a layer replaces the glints, fft.c)
          TAB the user's rating (effects.RANKS index: 0 top, 1 medium, 2 not rated, 3 poor,
          4 useless; the lines come in that order)
        P TAB name TAB cycles TAB note TAB selection (a digit per E line)
        C TAB name TAB cycles TAB scroll (the one effect a scroll keeps) TAB animation TAB selection TAB what
          TAB coherent (1: every effect of it is) TAB its rating (as E): a duo or
          trio (effects.combos: WATER_SETS, SKY_SETS) as one tile, its selection a digit per E
          line of its menu and 'x' per line of the other (left as it is); its animation
          studio/fx/ANIMATION.fxa
        M TAB pattern TAB name TAB what TAB 1 in force: the « Motif cuit » tab (effects.patterns)
        D TAB weather TAB design seed TAB scroll option: the random draws' state (effects.redraw)"""
    import effects as fx
    import fxtiles
    rec = rec or ms.record(m)
    pr = fx.prices(m)
    cat = fx.catalogue()                     # the lists in the user's rating order (effects.RANKS)
    water, weather = ms.decision(m, 'fx_water') or [], ms.decision(m, 'fx_weather') or []
    lines, order = ['B\t%d\t%d\t%d\n' % (fx.LIMIT, fx.PEAK_FREE, pr['animated'])], []
    # coherent: what the categorisation keeps for this map, in its own light (user 2026-12-14:
    # "mettre en premier les effets cohérents avec la map", no torches on Gariland by day)
    ok = {i for ids in fx.pool(m).values() for i in ids}
    def cells(i):                            # a spot effect's cells: its own choice, else its default
        return max(1, len(next((x['tiles'] for x in weather if x['id'] == i and 'tiles' in x), None)
                          or fx.spot_tiles(m, i)))

    def sel(menu, i, chosen):
        if menu == 'fx_water':
            return int(i in chosen)
        x = next((x for x in chosen if x['id'] == i), None)
        return 0 if x is None else ZONE_N.get(x.get('zone'), 1)
    glints = base_shown(m)
    if glints:                               # the map's glints as a choice of their own (BASE_FX)
        order.append(('fx_water', 'base'))
        lines.append('E\tw\tbase\t%s\tV\tf\t0\t0\t0\t%s\t%d\t\t1\t1\t2\t2\n' % (
            BASE_FX[0], BASE_FX[1], base_on(m, water)))
    for i, name, what, on in pr['patterns']:     # the « Motif cuit » tab
        lines.append('M\t%s\t%s\t%s\t%d\n' % (i, _flat(name)[:30], _flat(what.split(' (GIF')[0])[:60], on))
    for menu, e in [(k, e) for k, lst in cat['menus'].items() for e in lst if e['id'] not in fx.BAKED]:
        c = pr['prices'][menu][e['id']]
        if menu == 'fx_water':
            c3 = (c, 0, 0)
        elif e['kind'] == 'spot':
            c3 = (c['spot'] * cells(e['id']), 0, 0)
        else:
            c3 = (c['all'], c['low'], c['high'])
        scroll = 'C' if e['cycles'] <= 0 else 'H' if e['held'] else 'L' if e['pan_light'] else 'V'
        kind = 's' if e['kind'] == 'spot' else 'w' if e['id'] in fx.WHOLE else e['kind'][0]
        order.append((menu, e['id']))
        lines.append('E\t%s\t%s\t%s\t%s\t%s\t%d\t%d\t%d\t%s\t%d\t%s\t%d\t%d\t%d\t%d\n' % (
            'w' if menu == 'fx_water' else 't', e['id'], _flat(e['name'])[:42], scroll, kind, *c3,
            _flat(e['what'])[:78], sel(menu, e['id'], water if menu == 'fx_water' else weather),
            _flat(('EXCLU : ' + pr['excluded'][menu][e['id']]) if e['id'] in pr['excluded'][menu]
                  else pr['advice'][menu].get(e['id'], ''))[:46], e['id'] in ok,
            ZONE_N.get(fx.ZONE_OF.get(e['id'], 'all'), 1) if menu == 'fx_weather' and kind == 'a' else 1,
            int(menu == 'fx_water' and no_glints(e['id'])), fx.rank(menu, e['id'])[0]))
    for x in cat['combos']:
        if set(x['ids']) & set(fx.BAKED):        # (a pattern: its own tab)
            continue
        # a scroll draws one effect of a set (surface.inc surf_frame, effects.combo_scroll): the
        # first in catalogue order that goes on while the camera moves; the others hold until
        # it stands. A water set leaves the weather as it is ('x'), a weather set the water.
        ids, menu = x['ids'], x['menu']
        cost = sum(pr['prices']['fx_water'][i] if menu == 'fx_water' else
                   pr['prices']['fx_weather'][i]['spot'] * cells(i) if 'spot' in pr['prices']['fx_weather'][i]
                   else pr['prices']['fx_weather'][i]['all'] for i in ids)
        lines.append('C\t%s\t%d\t%s\t%s\t%s\t%s\t%d\t%d\n' % (
            _flat(x['name'])[:40], cost, dict(baked='C', held='H', light='L', live='V')[x['scroll']], fxtiles.set_id(ids),
            ''.join(('0' if any(map(no_glints, ids)) else 'x') if i == 'base' and k == menu
                    else str(int(i in ids)) if k == menu else 'x' for k, i in order), _flat(x['what'])[:78],
            all(i in ok for i in ids), fx.rank('sets', x['name'])[0]))
    dr = rec.get('fx_draw')
    if dr:                                   # the random draws' state (effects.redraw)
        lines.append('D\t%s\t%d\t%s\n' % (_flat(fx.WEATHER_FR.get(dr.get('weather'), 'tout temps')), dr.get('seed', 0),
                                            dr.get('scroll') or ''))
    for x in (rec.get('fx_proposals') or [])[:5]:
        lines.append('P\t%s\t%d\t%s\t%s\n' % (_flat(x['name'])[:40], x['cycles'], _flat(x.get('note', ''))[:110],
                                                 ''.join(str(base_on(m, x['water'])) if i == 'base' else
                                                         str(sel(k, i, x['water'] if k == 'fx_water' else x['weather']))
                                                         for k, i in order)))
    return ''.join(lines).encode()


# The map's glints (fft.c draw_glints, its 'water' decision still / rapid) as an Eau choice
# (user 2026-12-14: "il faudrait rajouter cet effet basique aux choix des effets"): an effect
# drawn on plain water (effects.GLINTLESS, user 2026-12-18) takes them off (surface.inc
# surf_dark), so choosing them takes those effects off and those take them off; otherwise they
# are on unless taken off (user 2026-12-16: Vider took everything but them) -- the decision
# fx_base, False ships the map without glints.
BASE_FX = ('Reflets de base', "Les reflets blancs de l'eau de la carte ; les effets sur eau unie (ronds, pluie, scintillement, vapeur...) les retirent.")
GLINT_WATER = ('still', 'rapid')


def no_glints(i):
    import effects as fx
    return fx.glintless(i)


def base_shown(m):
    return ms.decision(m, 'water') in GLINT_WATER


def base_on(m, water):
    """1 when map m shows its glints under this water choice."""
    return int(ms.decision(m, 'water') in GLINT_WATER and ms.decision(m, 'fx_base') is not False
               and not any(map(no_glints, water)))


def fx_apply(m, water, weather, author='user'):
    """The Effets page's choice: 'water' '1,24d' ('base': the map's glints), 'weather'
    '38:low,47:high,52b' (a chimney effect keeps its tiles, or its default cells, effects.spot_tiles). Only a menu
    that changed is decided; without a layer, 'base' present or not is fx_base (a layer
    replaces the glints: fx_base stays as it is)."""
    import effects as fx
    w = [i for i in water.split(',') if i and i != 'base']
    w += [i for i in ms.decision(m, 'fx_water') or [] if i in fx.BAKED]   # (a pattern: not on this page)
    base = 'base' in water.split(',')
    prev = {x['id']: x for x in ms.decision(m, 'fx_weather') or []}
    t = []
    for tok in filter(None, weather.split(',')):
        i, _, z = tok.partition(':')
        if fx.BY_ID['fx_weather'][i]['kind'] == 'spot':
            t.append(dict(id=i, tiles=prev.get(i, {}).get('tiles') or fx.spot_tiles(m, i) or fx.chimneys(m)))
        else:
            t.append(dict(id=i, zone=z or 'all'))
    out = []
    for key, v in (('fx_water', fx.valid('fx_water', w)), ('fx_weather', fx.valid('fx_weather', t))):
        if v != (ms.decision(m, key) or []):
            ms.decide(m, key, v, author, note='3DS : page Effets')
            out.append(key)
    if base_shown(m) and not ms.scales(m) and not any(map(no_glints, w)) and base != (ms.decision(m, 'fx_base') is not False):
        ms.decide(m, 'fx_base', base, author, note='3DS : page Effets')
        out.append('fx_base')
    return out


FXPREV = {}          # host -> the latest preview asked (the thread renders the last one only)


def fxprev_ask(host, token, m, rot, water, weather):
    """The Effets page's choice drawn by the engine on map m's view rot (fxprev.film), in the
    background: studio/fxprev.fxa, then studio/fxprev.txt naming it with the console's own key
    (map:rot:water:weather as it sent them), so a film for an older choice is never shown, and
    the window's place in the view on its second line (x y: 0 0, the whole view), then what
    the battle's camera reaches of it (x0 y0 x1 y1: the rest is greyed), and on its third the
    route it was filmed on (map.txt's fxkey: the console ignores another's). Then the
    map's battle and plan (fxprev.push): the console films its next choices itself."""
    import threading
    key = '%03d:%d:%s:%s' % (m, rot, water, weather)
    busy = host in FXPREV and FXPREV[host].get('busy')
    FXPREV.setdefault(host, {}).update(want=(m, rot, water, weather, key))
    if busy:
        return

    def run():
        import fxprev
        st = FXPREV[host]
        try:
            while st.get('want'):
                m_, rot_, w_, t_, key_ = st.pop('want')
                ws = [i for i in w_.split(',') if i]
                ts = []
                for tok in filter(None, t_.split(',')):
                    i, _, z = tok.partition(':')
                    ts.append(dict(id=i, tiles=fx_tiles(m_, i)) if fx_kind(i) == 'spot' else dict(id=i, zone=z or 'all'))
                route = fxprev._key(m_)              # (before: a change meanwhile makes it an old film)
                try:
                    data, cam = fxprev.film(m_, rot_, ws, ts)
                except Exception as x:               # said on the PC and on the console (a "!" line:
                    ms.event('fxprev-error', map=m_, error=str(x)[:300])   # user 2026-12-20, never
                    if not st.get('want'):           # a wait that cannot end)
                        why = (str(x).strip().splitlines() or [type(x).__name__])[-1][:90]
                        req(host, token, 'PUT', '/fs/studio/fxprev.txt', ('%s\n!%s\n%s\n' % (key_, why, route)).encode())
                    continue
                if st.get('want'):                   # already stale: the next one
                    continue
                req(host, token, 'PUT', '/fs/studio/fxprev.fxa', data)
                req(host, token, 'PUT', '/fs/studio/fxprev.txt', ('%s\n%s\n%s\n' % (key_, ' '.join(map(str, cam)), route)).encode())   # the film's place, the camera's reach
                try:                                 # the next choices: filmed by the console itself
                    fxprev.push(m_, host, token)
                except Exception as x:
                    ms.event('fxprev-error', map=m_, error='push: %s' % str(x)[:300])
        finally:
            st['busy'] = False
    FXPREV[host]['busy'] = True              # before the thread: a second ask only updates `want`
    threading.Thread(target=run, daemon=True).start()


def fx_kind(i):
    import effects as fx
    return fx.BY_ID['fx_weather'][i]['kind']


def fx_tiles(m, i):
    import effects as fx
    prev = {x['id']: x for x in ms.decision(m, 'fx_weather') or []}
    return prev.get(i, {}).get('tiles') or (fx._placed(m, i) or {}).get('tiles') or fx.chimneys(m)


def push_fx(host, token):
    """The effects' animations (fxtiles: x/studio-review/fxa, Square-derived, never in git)
    on the console's SD once, the same for every map: studio/fx/ID.fxa, then fx/index.txt
    (id TAB sha) last. Only the files the console's index does not name with the same sha."""
    import fxtiles
    fxtiles.build()
    files = {f.stem: f.read_bytes() for f in sorted(fxtiles.OUT.glob('*.fxa'))} if fxtiles.OUT.exists() else {}
    return push_index('studio/fx', files, host, token, path=lambda k: k + '.fxa')[1]


SENT = {}            # host -> {map, pics, text, files: {name: sha}}: what the console holds


def push(m, host=None, open_=True, pull_first=True, force=True):
    """The map on the console's Studio screen. Only the files that differ from what this
    process last sent are written (a note re-sends two small text files, not 1 MB of
    pictures); force=True sends everything (a console restarted, an SD swapped)."""
    host, token = target(host)
    pulled = pull(host) if pull_first else None
    t0 = time.time()
    held = SENT.setdefault(host, {})
    if force or held.get('map') != m:
        held.clear()
    fxsent = push_fx(host, token)
    pics, text = signature(m)
    files = payload(m, pictures=held.get('pics') != pics)
    sent, names = 0, []
    for name, data in files.items():
        if held.get('files', {}).get(name) == _sha(data) and name != 'map.txt':
            continue
        st, body = req(host, token, 'PUT', '/fs/studio/' + name, data)
        if st != 200:
            held.clear()
            raise RuntimeError('PUT studio/%s: HTTP %d %s' % (name, st, body[:200]))
        held.setdefault('files', {})[name] = _sha(data)
        sent += len(data)
        names.append(name)
    if fxsent:
        sent += fxsent
        names.insert(0, 'fx/')
    held.update(map=m, pics=pics, text=text)
    # what the console holds, on the console: another PC process (the CLI, a restarted
    # server) picks up from it instead of sending the whole map again
    req(host, token, 'PUT', '/fs/studio/sent.json', json.dumps(held).encode())
    state = None
    if open_:
        st, body = req(host, token, 'POST', '/studio?act=open', b'')
        state = json.loads(body or b'{}')
        if st != 200:
            raise RuntimeError('studio open: HTTP %d %s' % (st, state.get('error')))
    ms.event('push-3ds', map=m, host=host, bytes=sent, files=names, seconds=round(time.time() - t0, 1))
    return dict(map=m, host=host, files=names, bytes=sent, seconds=round(time.time() - t0, 1),
                pulled=pulled, state=state)


WANT = {}            # host -> (map, whole re-send): asked for on the console, not shown there yet


def _apply(o, host, token, ctx):
    """One request the console wrote in studio/out/, applied as the user's own; ctx takes
    the map asked for (want) and a whole re-send (refresh)."""
    import catalog
    m = int(o['map'])
    if o['type'] == 'note':
        kind = o.get('kind') or 'fix'
        if kind == 'fix':                      # "trop blanc" said on the console darkens at once
            kind = ms.note_kind(o['text'])
        if 'side' in o:                        # the shared reporter's shape (S5c): side + rot
            r = reports.read(dict(o, kind=kind), 'maps', subject=('map', 'studio', 'rot'))
            view, x, y, region, text = '%s:%d' % (r['side'], int(o['rot'])), r['x'], r['y'], r['region'], r['text']
        else:                                  # an app before S5c: "view": "ti:2", x = -1 for the whole map
            x, y = int(o.get('x', -1)), int(o.get('y', -1))
            view, x, y, region, text = o['view'], (x if x >= 0 else None), (y if y >= 0 else None), o.get('region'), o['text']
        a = ms.annotate(m, view, x, y, text, kind, 'user', region=region)
        return 'note #%d on %03d (%s)' % (a['id'], m, kind)
    elif o['type'] == 'open':
        ctx['want'] = int(o['want'])
        WANT[host] = (ctx['want'], False)
        return 'map %03d asked for' % ctx['want']
    elif o['type'] == 'refresh':               # the Cartes page's "Recevoir du PC": everything again
        ctx['want'], ctx['refresh'] = m, True
        WANT[host] = (m, True)
        return 'map %03d re-sent whole' % m
    elif o['type'] == 'decision':
        ms.set_state(m, o['key'], o['state'], 'user')
        return '%s %s on %03d' % (o['key'], o['state'], m)
    elif o['type'] == 'look':                   # the Look page and the d-pad: one knob step
        import look
        look.step(m, o['what'], 'user')
        return 'look %s on %03d' % (o['what'], m)
    elif o['type'] == 'lookset':                # the Look page's state, once a minute when it changed
        import look
        return 'look snapshot on %03d%s' % (m, '' if look.snapshot(m, o['value'], int(o.get('taps') or 0), 'user')
                                            else ' (unchanged)')
    elif o['type'] == 'duel':                   # a blind duel's vote ('3:L': round 3, the top screen)
        import duel
        draw, _, v = o['vote'].rpartition('/')   # 'ID/3:L': the draw it was cast in
        draw = int(draw) if draw else None
        if v == 'start':                         # 'start': a new duel; 'undo': the last vote back
            duel.start(m, author='user')
        elif v == 'undo':
            duel.undo(m, draw)
        else:
            at, choice = v.split(':')
            duel.vote(m, choice, int(at), 'user', draw)
        return 'duel vote %s on %03d' % (o['vote'], m)
    elif o['type'] in ('undo', 'redo'):
        getattr(ms, o['type'])(m, 'user')
        return '%s on %03d' % (o['type'], m)
    elif o['type'] == 'trial':                  # Rip + test: ~20 s, the console's spinner turns;
        import threading, trial                 # in the background (2026-12-18: run here it held
        def run(m=m):                           # the sync behind trial.LOCK -- a preview's route
            with trial.LOCK:                    # rebuilt meanwhile, minutes -- and the Look page's
                trial.trial(m, 'user')          # taps waited, the console reverting them)
        threading.Thread(target=run, daemon=True).start()
        return 'trial on %03d started' % m
    elif o['type'] in ('ship', 'unship'):       # Livrer: the map into its chapter's package, in
        import ship, threading, trial           # the background (make packages: minutes); the
        def run(m=m, what=o['type']):           # console follows rec['ship'] (ship.txt)
            with trial.LOCK:
                (ship.ship if what == 'ship' else ship.unship)(m, 'user')
        threading.Thread(target=run, daemon=True).start()
        return '%s on %03d started' % (o['type'], m)
    elif o['type'] == 'water':                  # the Look page's water setting: 'dark/rapid'
        tone, w = o['value'].split('/')
        ms.decide(m, 'water', w, 'user')
        if tone in ms.DECISIONS['water_tone']:   # an older app's baked bottoms (galets, sable...,
            ms.decide(m, 'water_tone', tone, 'user')   # retired 2026-12-18): the tone is dropped,
        return 'water %s on %03d' % (o['value'], m)   # not left to fail every round
    elif o['type'] == 'ask':                    # "Claude ▶": a request to the open session
        ms.ask(m, o['what'], o.get('note') or None, 'user')
        return 'ask %s on %03d' % (o['what'], m)
    elif o['type'] == 'fx':                     # the Effets page's choice
        keys = fx_apply(m, o.get('water', ''), o.get('weather', ''))
        return 'fx %s on %03d' % (','.join(keys) or 'unchanged', m)
    elif o['type'] == 'pattern':                # the « Motif cuit » tab
        ms.decide(m, 'water_pattern', o['value'], 'user', note='3DS : motif cuit')
        return 'pattern %s on %03d' % (o['value'], m)
    elif o['type'] == 'fxpick':                 # one of Claude's sets, whole
        import effects as fx
        fx.pick(m, int(o['i']), 'user')
        return 'fx set %s on %03d' % (o['i'], m)
    elif o['type'] == 'fxdraw':                 # the random draws: what weather|design, scroll ''|ok|degraded
        import effects as fx
        r = fx.redraw(m, o.get('what', 'design'), o.get('scroll') or None, None, o.get('moment') or None)
        return 'fx draw %s (%s) on %03d' % (o.get('what'), r['weather'], m)
    elif o['type'] == 'fxprev':                 # the choice stacked on the real map (fxprev.py)
        fxprev_ask(host, token, m, int(o.get('rot') or o.get('text') or 0), o.get('water', ''), o.get('weather', ''))   # (st_out: rot as its text)
        return 'fx preview asked on %03d' % m
    elif o['type'] == 'views':                  # Décis.' kept views: '2,3' (user 2026-12-10)
        keep = sorted({int(x) for x in o['value'].split(',')})
        ms.decide(m, 'orientations', keep, 'user', note='3DS : vues gardées %s' % ', '.join(map(str, keep)))
        return 'views %s on %03d' % (o['value'], m)
    elif o['type'] == 'progress':
        catalog.set_progress(m, o['state'], 'user', 'depuis la 3DS')
        return 'state %s on %03d' % (o['state'], m)
    else:
        raise ValueError('unknown type %r' % o['type'])


def pull(host=None):
    """Apply and delete every file the console wrote in studio/out/."""
    import ledger
    ledger.VIA.set('3ds')                 # the decision ledger's `via`
    host, token = target(host)
    ctx = dict(want=None, refresh=False)
    done, errors = pull_outbox('studio', lambda o: _apply(o, host, token, ctx), host, token, studio='maps')
    if done:
        ms.event('pull-3ds', host=host, applied=done)
    return dict(applied=len(done), done=done, errors=errors, want=ctx['want'], refresh=ctx['refresh'])


def sync_once(host=None, follow=None):
    """One round of the two-way sync: the console's notes, decisions, rip states and map
    requests into the records, then the console brought up to date with the records (the
    web client's and Claude's changes, and the console's own, numbered). The map shown is
    the one asked for last: on the console's map list, by the web client (follow), or the
    one already open."""
    host, token = target(host)
    p = pull(host)
    ask = WANT.get(host)                     # its file is gone from the console: kept here until
    try:                                     # the map is shown, through the rounds a link cut stops
        r = _bring(host, token, p, ask or (None, False), follow)
    except Unreachable:
        raise
    except Exception:                        # a map that cannot be made: said once, not every round
        WANT.pop(host, None)
        raise
    if WANT.get(host) == ask:
        WANT.pop(host, None)
    return r


def _bring(host, token, p, ask, follow):
    """sync_once's second half: the map to show, sent when the console does not hold it."""
    want, force = ask
    st = state(host)
    shown = st.get('map') if st.get('open') and st.get('map', -1) >= 0 else None
    if host not in SENT:
        code, raw = req(host, token, 'GET', '/fs/studio/sent.json')
        try:
            SENT[host] = json.loads(raw) if code == 200 else {}
        except ValueError:
            SENT[host] = {}
    held = SENT.get(host, {})
    asked = want if want is not None else follow
    m = asked if asked is not None else shown if shown is not None else held.get('map')
    if m is None:
        return dict(pulled=p, pushed=None)
    if asked is None and m == held.get('map') and signature(m) == (held.get('pics'), held.get('text')):
        return dict(pulled=p, pushed=None)
    # the Studio screen opens by itself only when asked for; else it is refreshed if open
    return dict(pulled=p, pushed=push(m, host, open_=asked is not None or shown is not None,
                                      pull_first=False, force=force))


FOLLOW = {}          # host -> the map the web client last showed on the console


def sync(host=None, interval=2.0, log=print):
    """`fft-studio sync`: the one loop (sync3ds.py), the map Studio alone."""
    import sync3ds
    sync3ds.loop(host, interval, log, only=('maps',))


def state(host=None, timeout=5):
    host, token = target(host)
    st, body = req(host, token, 'GET', '/studio', timeout=timeout)
    return json.loads(body or b'{}')


def act(action, host=None, **params):
    """One action of the console's Studio mode (/studio?act=...): Claude's QA."""
    host, token = target(host)
    q = '&'.join('%s=%s' % (k, urllib.request.quote(str(v), safe='')) for k, v in params.items())
    st, body = req(host, token, 'POST', '/studio?act=%s%s' % (action, '&' + q if q else ''), b'')
    return json.loads(body or b'{}')


def fnv(img):
    """FNV-1a of a picture's RGB565 little-endian bytes, as the console hashes its TI views
    (studio_3ds.inc st_hash)."""
    b = t3th(np.repeat(img[:, :, None], 3, 2) if img.ndim == 2 else img)[8:]
    a = np.frombuffer(b, np.uint8)
    h = 2166136261
    for x in a.tolist():
        h = ((h ^ x) * 16777619) & 0xFFFFFFFF
    return h


LOOK_CHECKS = [{}, dict(contrast=.35), dict(brightness=-2), dict(shadow=1), dict(colour=1, shadow=-1),
               dict(style='c2-light'), dict(style='flat', offsets={'1': 1}), dict(rim=3, colour=-1),
               dict(matter=.5), dict(matter=1, colour=1), dict(crisp=1, light=2), dict(seams=1, features=1, light=-1), dict(volumes=1), dict(volumes=2, colour=1), dict(volumes=2, fold=1),
               dict(features=2, elements={'P3': 'contour', 'F1': 'off', 'C2': 'fill'})]


def look_check(host=None, looks=None):
    """Claude's QA of the console's own looks, without a screenshot: the map it shows, each
    look computed THERE (act=lookhash: nothing sent, its pictures restored) against the
    PC's picture of the same look (ms.picture), hash for hash, its four TI views."""
    import look
    st = state(host)
    m = st.get('map', -1)
    if not st.get('open') or m < 0:
        raise RuntimeError('the console shows no map (fft-studio push-3ds N)')
    if st.get('kits') != 4:
        raise RuntimeError('the console holds %s look kits of 4: push the map again' % st.get('kits'))
    out = []
    base = [fnv(ms.picture(m, 'ti', r)) for r in range(4)]
    out.append(dict(look='en vigueur (poussée)', same=st['tihash'] == base, console=st['tihash'], pc=base))
    for p in looks or LOOK_CHECKS:
        p = dict(p, style='bank') if look.normal(ms.decision(m, 'look'))['style'] == 'bank' and 'style' not in p else p
        if not look.local(p):
            continue
        r = act('lookhash', host, lp=look.wire(p))
        pc = [fnv(ms.picture(m, 'ti', k, params=p)) for k in range(4)]
        out.append(dict(look=look.describe(p), same=r.get('tihash') == pc and r.get('ok'), console=r.get('tihash'),
                        pc=pc, error=r.get('error')))
    return dict(map=m, checked=len(out), same=sum(bool(x['same']) for x in out), looks=out)


def shot(out_dir, host=None, action='shot'):
    """Both console screens as PNGs (act=shot writes them on the SD; fetched here). `action`:
    another Studio's shot act (efxshot), same two files."""
    host, token = target(host)
    r = act(action, host)
    os.makedirs(out_dir, exist_ok=True)
    paths = []
    for name in ('shot-top.png', 'shot-bottom.png'):
        st, data = req(host, token, 'GET', '/fs/studio/' + name)
        if st == 200:
            p = os.path.join(out_dir, name)
            with open(p, 'wb') as f:
                f.write(data)
            paths.append(p)
    return dict(state=r, files=paths)


def gateway():
    p = _pairing()
    return os.environ.get('FFT_STUDIO_GATEWAY', 'http://127.0.0.1:8790'), p.get('token', '')


def transcribe(audio, ctype=''):
    """A voice note -> text, French (SamWhispers through the gateway)."""
    if not audio:
        raise ValueError('empty audio')
    if audio[:4] != b'RIFF':
        r = subprocess.run(['ffmpeg', '-loglevel', 'error', '-i', 'pipe:0', '-ac', '1', '-ar', '16000',
                            '-sample_fmt', 's16', '-f', 'wav', 'pipe:1'], input=audio, capture_output=True)
        if r.returncode or not r.stdout:
            raise ValueError('audio conversion failed: %s' % r.stderr.decode(errors='replace')[:200])
        audio = bytearray(r.stdout)                    # piped, ffmpeg leaves the sizes unknown
        i = audio.find(b'data')
        audio[4:8] = struct.pack('<I', len(audio) - 8)
        audio[i + 4:i + 8] = struct.pack('<I', len(audio) - i - 8)
        audio = bytes(audio)
    url, token = gateway()
    rq = urllib.request.Request(url + '/v1/transcriptions?language=fr', data=audio, method='POST')
    rq.add_header('Content-Type', 'audio/wav')
    if token:
        rq.add_header('X-TI3DS-Token', token)
    try:
        with urllib.request.urlopen(rq, timeout=60) as f:
            return json.loads(f.read())
    except urllib.error.HTTPError as e:
        raise ValueError('gateway: HTTP %d %s' % (e.code, e.read()[:200]))
    except OSError as e:
        raise ValueError('gateway %s unreachable (%s): tools/ti3ds/gateway.py runs it' % (url, e))
