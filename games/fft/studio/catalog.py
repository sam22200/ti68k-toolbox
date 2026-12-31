"""The rip catalogue of fft-studio: every battle map of the census, how to find it at a glance
(TI pack, chapter, where the story uses it, who is fought there, tags, a one-line story, a
thumbnail) and how far its rip has gone (manifest/maps/progress.json).

Three files, two of them committed:
  - manifest/maps/catalog.json   BUILT here from the disc (`fft-studio catalog --build`): the
    maps, their battles and random fields, the enemies of each ENTD, depth and water. Facts,
    no Square data.
  - manifest/maps/notes.json     WRITTEN by Claude: nickname, tags, one sentence of story,
    the thumbnail's orientation. Read with the built file, never overwritten by the build.
  - manifest/maps/progress.json  the rip states (todo / wip / ripped / approved / shipped),
    changed by both clients; each change is an event in x/studio/events.jsonl too.
Thumbnails are local (x/studio/thumbs/NNN.png): the disc's colours are not shipped.
"""
import json
import re
from pathlib import Path

import mapstudio as ms

CATALOG = ms.FFT / 'manifest/maps/catalog.json'      # built from the disc: never sandboxed
NOTES = ms.FFT / 'manifest/maps/notes.json'
PROGRESS = ms.RECORDS / 'progress.json'                # FFT_STUDIO_SANDBOX moves it
THUMBS = ms.FFT / 'x/studio/thumbs'
CENSUS = ms.FFT / 'campaign/census'

# The seven TI packs by story progress (BUDGET_LEDGER.md): the first progress value of each pack.
# Chapter IV is cut once, on the world map after Limberry (the user, 2026-12-31): leaving Limberry plays 1AC.
PACKS = (('I', 0), ('II-A', 14), ('II-B', 25), ('III-A', 30), ('III-B', 35), ('IV-A', 41),
         ('IV-B', 50))
PACK_ENDS = {'I': 'Zeakden', 'II-A': 'Goug', 'II-B': 'Lionel', 'III-A': 'Orbonne',
             'III-B': 'Riovanes', 'IV-A': 'Limberry', 'IV-B': 'la fin'}
STATES = ('todo', 'wip', 'rejected', 'ripped', 'approved', 'shipped')
STATE_FR = dict(todo='à faire', wip='en cours', rejected='à revoir', ripped='rippée', approved='validée',
                shipped='livrée')     # rejected: the console's / web's "À revoir" (user 2026-12-10)
KINDS = ('story', 'random', 'both', 'scene', 'optional', 'other')
TAGS = ('ville', 'château', 'intérieur', 'forêt', 'plaine', 'désert', 'montagne', 'marais',
        'mine', 'ruines', 'église', 'cimetière', 'eau', 'cascade', 'neige', 'pont', 'toits',
        'lave', 'machines', 'animé', 'nuit', 'pluie', 'orage')


def pack_of(progress):
    return [p for p, first in PACKS if progress >= first][-1]


def _enums():
    """Job and identity names from the decompilation (local, sources/fft_decomp)."""
    inc = ms.ROOT / 'sources/fft_decomp/include/fft'
    if not inc.exists():
        inc = ms.ROOT.parents[2] / 'sources/fft_decomp/include/fft'
    jobs = {int(v, 16): n.lower() for n, v in
            re.findall(r'JOB_ID_(\w+) = (0x[0-9a-f]+),', (inc / 'data.h').read_text())}
    ident = {}
    for n, v in re.findall(r'CHARACTER_IDENTITY_(\w+) = (0x[0-9a-f]+),', (inc / 'unit.h').read_text()):
        ident.setdefault(int(v, 16), n.lower())
    return jobs, ident


def _label(text):
    return re.sub(r'_(chapter|enemy|guest|join|battle|events|human)(_\w+)?$', '', text).replace('_', ' ').title()


def enemies(disc, entd, jobs, ident):
    """The enemies of one ENTD encounter: [name, count], bosses (named units) first."""
    named, generic = {}, {}
    for slot in range(16):
        b = disc.entd(entd, slot)
        if not b[0] or (b[24] >> 4 & 3) != 1:       # battle.py: team bits 1 = enemy
            continue
        if b[0] >= 0x80:
            name, into = _label(jobs.get(b[10], 'job %#x' % b[10])), generic
        else:
            name, into = _label(ident.get(b[0], 'unit %#x' % b[0])), named
        into[name] = into.get(name, 0) + 1
    return [[n, c] for n, c in named.items()] + sorted(([n, c] for n, c in generic.items()),
                                                       key=lambda r: -r[1])


# The tile surfaces (decompilation map.h MAP_SURFACE_*) that tag a map by themselves.
SURFACE = {0x01: 'sand', 0x04: 'thicket', 0x05: 'snow', 0x08: 'wasteland', 0x09: 'swamp',
           0x0a: 'marsh', 0x0b: 'poisoned marsh', 0x0c: 'lava rocks', 0x0d: 'ice',
           0x0e: 'waterway', 0x0f: 'river', 0x10: 'lake', 0x11: 'sea', 0x12: 'lava',
           0x14: 'wooden floor', 0x15: 'stone floor', 0x16: 'roof', 0x1a: 'salt', 0x1b: 'book',
           0x1d: 'rug', 0x1e: 'tree', 0x23: 'bridge', 0x24: 'water plant', 0x26: 'furniture',
           0x28: 'deck', 0x29: 'machine', 0x2a: 'iron plate', 0x2c: 'tombstone', 0x2d: 'waterfall',
           0x2e: 'coffin'}
AUTO = (('eau', ('waterway', 'river', 'lake', 'sea', 'water plant'), 4),
        ('cascade', ('waterfall',), 1), ('neige', ('snow', 'ice'), 4), ('toits', ('roof',), 6),
        ('marais', ('swamp', 'marsh', 'poisoned marsh'), 4), ('forêt', ('tree', 'thicket'), 8),
        ('désert', ('sand', 'wasteland', 'salt'), 30), ('pont', ('bridge',), 2),
        ('lave', ('lava', 'lava rocks'), 2), ('cimetière', ('tombstone', 'coffin'), 2),
        ('machines', ('machine', 'iron plate'), 4))
WEATHER_FR = {2: 'pluie', 3: 'orage', 4: 'orage'}      # ATTACK.OUT byte 3 & 7 (weather.md)


def surfaces(m):
    """Tiles per tagging surface, both tile layers."""
    g = ms.geometry(m)
    out = {}
    for b in g['cells']:
        name = SURFACE.get(b[0] & 0x3F)
        if name:
            out[name] = out.get(name, 0) + 1
    return out


def animations(m):
    """The mesh's animation table (32 records of 20 bytes at the pointer at 0x6C,
    water-and-falls.md): palette cycles [palette, mode, frames] and texture animations
    [mode, frames]. Mode 1 or 2 with several frames loops (falls, lava, water); mode 5 to 8
    with one frame is not decoded (doors and event states?)."""
    import struct
    mesh = ms.geometry(m)['mesh']
    a = struct.unpack_from('<I', mesh, 0x6c)[0]
    pal, tex = [], []
    if a and a + 640 <= len(mesh):
        for i in range(32):
            b = mesh[a + 20 * i:a + 20 * i + 20]
            if not any(b):
                continue
            w0, w1, w2 = struct.unpack_from('<hhh', b)
            if w1 == 480 and w2 == 16:
                pal.append([w0 // 16, b[14], b[15]])
            else:
                tex.append([b[14], b[15]])
    return dict(palette=pal, texture=tex)


def animated(anims):
    return (any(mode in (3, 4) for _, mode, _ in anims['palette'])
            or any(mode in (1, 2) and frames > 1 for mode, frames in anims['texture']))


def auto_tags(surf):
    return [t for t, names, least in AUTO if sum(surf.get(n, 0) for n in names) >= least]


def build():
    """catalog.json from the census, the depth census and the disc (a minute or so)."""
    import battle
    import core_audit
    disc = battle.Disc(ms.DISC)
    rows = {r['event']: bytes.fromhex(r['raw']) for r in core_audit.scenarios(ms._read('EVENT/ATTACK.OUT'))}
    jobs, ident = _enums()
    census = ms._census() or {}
    chapters = {c: json.loads((CENSUS / ('chapter-%02d.json' % c)).read_text()) for c in (1, 2, 3, 4)}
    unplaced = json.loads((CENSUS / 'unplaced.json').read_text())
    maps = {}

    def entry(m, name):
        return maps.setdefault(m, dict(map=m, name=name, battles=[], fields=[], scenes=[],
                                       optional=[], unplaced=[], chapter=None, pack=None,
                                       order=None))

    def first(e, progress, chapter):
        if e['order'] is None or progress < e['order']:
            e.update(order=progress, pack=pack_of(progress), chapter=chapter)

    for c, d in chapters.items():
        for b in d['story_battles']:
            e = entry(b['map'], b['map_name'])
            row = rows.get(int(b['scenario'], 16), bytes(24))
            e['battles'].append(dict(scenario=b['scenario'], progress=b['progress'], chapter=c,
                                     entd=b['entd'], weather=row[3] & 7, time=row[4],
                                     enemies=enemies(disc, int(b['entd'], 16), jobs, ident)))
            first(e, b['progress'], c)
        for f in d['random_fields']:
            e = entry(f['map'], f['map_name'])
            ents = sorted({x for r in f['routes'] for x in r.get('formations_entd', [])})
            if not any(x['chapter'] == c for x in e['fields']):
                foes = {}
                for x in ents:
                    for n, k in enemies(disc, x, jobs, ident):
                        foes[n] = foes.get(n, 0) + k
                e['fields'].append(dict(chapter=c, location=f['name'], formations=len(ents),
                                        enemies=sorted(([n, k] for n, k in foes.items()), key=lambda r: -r[1])))
            first(e, max(f['visible_from_progress'], d['progress']['first']), c)
        for f in d['extra_random_maps']:
            e = entry(f['map'], f['name'])
            if not any(x['chapter'] == c for x in e['fields']):
                e['fields'].append(dict(chapter=c, location=f['name'], formations=0, enemies=[], extra=True))
            first(e, d['progress']['first'], c)
        for s in d['scenes']:
            e = entry(s['map'], s['map_name'])
            e['scenes'].append(dict(scenario=s['scenario'], progress=s['progress'], chapter=c))
            first(e, s['progress'], c)
        for o in d['optional']:
            e = entry(o['map'], o['map_name'])
            e['optional'].append(dict(scenario=o['scenario'], chapter=c, battle=o.get('battle', False)))
            if e['chapter'] is None:
                e['chapter'] = c
    for s in unplaced['scenarios']:
        entry(s['map'], s['map_name'])['unplaced'].append(s['scenario'])
    for m, c in census.items():
        entry(m, c['name'])

    for m, e in maps.items():
        c = census.get(m)
        story, field = bool(e['battles']), bool(e['fields'])
        e['kind'] = ('both' if story and field else 'story' if story else 'random' if field
                     else 'scene' if e['scenes'] else 'optional' if e['optional'] or (c and c['optional'])
                     else 'other')
        if e['kind'] == 'optional' and e['pack'] is None:
            e['pack'] = PACKS[-1][0] if e['chapter'] == 4 else None
        if c:
            e.update(depth=c['depth'], rows=c['rows'], fits=c['fits'], spare=ms.DEPTH_MAX - c['depth'],
                     with_underside=c.get('with_underside'), optional_group=c['optional'])
        try:
            e['surfaces'] = surfaces(m)
        except Exception as x:                          # a map the mesh loader refuses
            e['surfaces'] = {}
            e['error'] = str(x)
        e['auto_tags'] = auto_tags(e['surfaces'])
        try:
            e['animations'] = animations(m)
            if animated(e['animations']):
                e['auto_tags'].append('animé')
        except Exception:
            e['animations'] = None
        if 'neige' not in e['auto_tags']:           # on a snowy map the same strength snows
            e['auto_tags'] += sorted({WEATHER_FR[b['weather']] for b in e['battles'] if b['weather'] in WEATHER_FR})
        if any(b['time'] == 1 for b in e['battles']):  # ATTACK.OUT byte 4, the time of day
            e['auto_tags'].append('nuit')
    out = dict(schema='FFT_STUDIO_CATALOG_1',
               note='Built by `fft-studio catalog --build` from campaign/census and the disc; '
                    'hand notes live in notes.json, rip states in progress.json.',
               packs=[dict(pack=p, first=f, ends=PACK_ENDS[p]) for p, f in PACKS],
               maps=[maps[m] for m in sorted(maps)])
    CATALOG.write_text(json.dumps(out, indent=1, ensure_ascii=False) + '\n')
    return out


# ---------------------------------------------------------------- thumbnails (local)

def thumb_path(m):
    return THUMBS / ('%03d.png' % m)


def make_thumb(m, rot=None):
    """The map's source colours in one orientation, cropped to what is drawn: how the user
    recognises it at a glance. A few seconds a map, kept in x/studio/thumbs (not in git)."""
    import cosmetic_prop_review as cpr
    from PIL import Image
    if rot is None:
        rot = notes().get(str(m), {}).get('thumb_rot', 0)
    g = ms.geometry(m)
    with ms.canvas(g, source_camera=True):
        rgb, _, visible = cpr.colour_view(g['polys'] + g['parts'], g['tex'], g['pal'], rot, g['nx'], g['nz'], g['sc_h'])
    drawn = (rgb < 250).any(2)
    rows, cols = drawn.any(1).nonzero()[0], drawn.any(0).nonzero()[0]
    if len(rows):
        rgb = rgb[rows[0]:rows[-1] + 1, cols[0]:cols[-1] + 1]
    THUMBS.mkdir(parents=True, exist_ok=True)
    tmp = thumb_path(m).with_suffix('.tmp.png')
    Image.fromarray(rgb).save(tmp)
    tmp.replace(thumb_path(m))
    return thumb_path(m)


def make_thumbs(maps=None, force=False, jobs=4):
    """Every missing thumbnail, a few processes at once (the renderer holds a lock)."""
    from concurrent.futures import ProcessPoolExecutor
    todo = [m for m in (maps or [e['map'] for e in built()['maps']]) if force or not thumb_path(m).exists()]
    with ProcessPoolExecutor(jobs) as pool:
        for m, err in zip(todo, pool.map(_thumb_job, todo)):
            print('%03d %s' % (m, err or thumb_path(m)), flush=True)
    return todo


def _thumb_job(m):
    try:
        make_thumb(m)
    except Exception as e:
        return 'FAIL %s: %s' % (type(e).__name__, e)


def built():
    return json.loads(CATALOG.read_text())


def notes():
    return json.loads(NOTES.read_text())['maps'] if NOTES.exists() else {}


# ---------------------------------------------------------------- rip progress

def progress():
    """{map: {state, at, by, note}}; a map not listed is 'todo', a shipped Studio map 'shipped'."""
    rows = json.loads(PROGRESS.read_text())['maps'] if PROGRESS.exists() else {}
    out = {str(m): dict(state='shipped', at=None, by='seed', note='') for m in ms.SHIPPED}
    import ship                              # the Studio's shipped routes (committed, packages/shipped.json)
    out.update({str(e['map']): dict(state='shipped', at=e['at'], by=e['by'], note='porte %d' % (100 * e['band']))
                for e in ship.shipped()})
    out.update(rows)
    return out


def set_progress(m, state, author='user', note=''):
    if state not in STATES:
        raise ValueError('state %r: one of %s' % (state, ', '.join(STATES)))
    with ms._lock:
        rows = json.loads(PROGRESS.read_text())['maps'] if PROGRESS.exists() else {}
        before = progress().get(str(m), {}).get('state', 'todo')
        rows[str(m)] = dict(state=state, at=ms.now(), by=author, note=note)
        PROGRESS.write_text(json.dumps(dict(schema='FFT_STUDIO_PROGRESS_1', maps=dict(sorted(
            rows.items(), key=lambda kv: int(kv[0])))), indent=1, ensure_ascii=False) + '\n')
    ms.event('progress', map=m, state=state, before=before, author=author, note=note)
    if author == 'user' and state != before:
        import ledger as lg
        lg.safe(lg.write, 'maps', m, 'progress', 'progress', dict(value=state), previous=dict(value=before),
                words=note or None)
        if state == 'approved' and ms.record_path(m).exists():   # the user validates the whole map
            lg.safe(lg.map_ship, m, ms.record(m), True, words=note or None, act='validate')
    return rows[str(m)]


def history(m, tail=30):
    """The change log, this map's lines only (notes, decisions, measures, progress)."""
    try:
        lines = ms.EVENTS.read_text().splitlines()
    except FileNotFoundError:
        return []
    out = [e for e in map(json.loads, lines) if e.get('map') == m]
    return out[-tail:]


# ---------------------------------------------------------------- the view

def effort(e, items):
    """How long a rip will take, from what is known before it starts: short / medium / long."""
    pts, why = 0, []
    if any(i['level'] == 'red' for i in items):
        pts += 3; why.append('ne tient pas')
    elif e.get('spare') is not None and e['spare'] < ms.TIGHT:
        pts += 1; why.append('marge serrée')
    if 'cascade' in e['tags']:
        pts += 2; why.append('cascade')
    elif 'eau' in e['tags']:
        pts += 1; why.append('eau')
    if e['map'] in ms.extract.MAP_CROP:
        pts += 1; why.append('recadrage')
    if (e.get('with_underside') or 0) > ms.DEPTH_MAX and e['map'] not in ms.extract.KEEP_UNDERSIDE:
        pts += 1; why.append('sans underside')
    if 'toits' in e['tags'] or 'forêt' in e['tags']:
        pts += 1; why.append('props verticaux' if 'forêt' in e['tags'] else 'toits')
    return dict(level='long' if pts >= 3 else 'medium' if pts else 'short', points=pts, why=why)


# The ripper is for the maps fought on (user 2026-12-09). A map only the story's scenes use
# (kind 'scene', and 'other': unused or tutorial) belongs to a later Scene Studio with other
# constraints -- one orientation, the source's surroundings trimmed, the real scene played
# to judge it (STUDIO_PLAN.md, "Scene maps"). CAMPAIGN is what the progress counts.
COMBAT = ('story', 'random', 'both', 'optional')
CAMPAIGN = ('story', 'random', 'both')


def flags(m):
    """What the map's record holds beyond its rip state, for the list's pictos (user
    2026-12-10): the proposals waiting (looks proposed, decisions Claude proposed), the last
    Rip + test (passed or not) and the proposed look in force by name."""
    import look
    rec = ms.record(m)
    tr = rec.get('trial') or {}
    return dict(looks=len(rec.get('looks', [])),
                proposed=sum(d.get('state') == 'proposed' for d in rec['decisions'].values()),
                trial=tr.get('passed') if tr else None, trial_at=tr.get('at'),
                ripped=bool((tr.get('sizes') or {}).get('real')),
                look_name=look.current_name(m, rec))


TRIGGER_FR = {'chained': 'à la suite', 'world': 'carte du monde', 'new game': 'nouvelle partie',
              'writer': 'script', 'flags': 'conditions'}      # the census's scene triggers


def scene_maps():
    """The Scènes menu (user 2026-12-21): the maps only the story's scenes use (kind 'scene':
    no battle, no encounter), listed before any rip, each with the scenes played on it, linked
    to the Scene Studio (items.ref). The 'other' maps no scene uses stay out."""
    import items
    import scenestudio
    hand = notes()
    by_map = {}
    for s in scenestudio.catalogue():
        by_map.setdefault(s['map'], []).append(items.ref(
            items.ident('scene', s['scene']), scene=s['scene'], chapter=s['chapter'], trigger=s['trigger'],
            trigger_fr=TRIGGER_FR.get(s['trigger'], s['trigger'] or ''), ps1=s['ps1'], film=s['film'],
            record=s['record']))
    rows = []
    for e in built()['maps']:
        if e['kind'] != 'scene':
            continue
        h = hand.get(str(e['map']), {})
        rows.append(dict(map=e['map'], name=e['name'], nick=h.get('nick', ''), story=h.get('story', ''),
                         chapter=e['chapter'], pack=e['pack'], order=e['order'], thumb=thumb_path(e['map']).exists(),
                         scenes=by_map.get(e['map'], [])))
    rows.sort(key=lambda r: (r['chapter'] or 9, r['order'] or 0, r['map']))
    return rows


def catalog():
    """Everything the selection page shows: every map merged with its notes, rip state,
    inventory light and effort; the progress per pack; the next map to rip."""
    cat, hand, prog = built(), notes(), progress()
    inv = {r['map']: r for r in ms.inventory().get('maps', [])}
    studio = set(ms.opened())
    rows = []
    for e in cat['maps']:
        h = hand.get(str(e['map']), {})
        e = dict(e, nick=h.get('nick', ''), story=h.get('story', ''))
        e['tags'] = sorted(set(h.get('tags', [])) | set(e.get('auto_tags', [])), key=TAGS.index)
        p = prog.get(str(e['map']), dict(state='todo'))
        i = inv.get(e['map'], dict(light='green', items=[]))
        e.update(state=p['state'], state_at=p.get('at'), light=i['light'], items=i['items'],
                 in_studio=e['map'] in studio, thumb=thumb_path(e['map']).exists())
        e['effort'] = effort(e, i['items'])
        e['flags'] = flags(e['map']) if e['in_studio'] else {}
        e['ripper'] = e['kind'] in COMBAT
        w = ms.forced_weather(e['map']) if e['battles'] else 'none'    # the badge: the disc's forced
        e['weather_forced'] = w if w != 'none' else None                 # weather (mapstudio.FORCED_FX)
        rows.append(e)
    order = {p: k for k, (p, _) in enumerate(PACKS)}
    camp = [r for r in rows if r['kind'] in CAMPAIGN and r['pack']]
    camp.sort(key=lambda r: (order[r['pack']], r['order'] or 0, r['map']))
    done = lambda r: r['state'] in ('approved', 'shipped')
    nxt = next((r for r in camp if r['state'] in ('wip', 'rejected')), None) or next((r for r in camp if not done(r)), None)
    packs = []
    for p, first in PACKS:
        mine = [r for r in camp if r['pack'] == p]
        packs.append(dict(pack=p, ends=PACK_ENDS[p], maps=len(mine),
                          states={s: sum(r['state'] == s for r in mine) for s in STATES},
                          done=sum(map(done, mine))))
    total = dict(maps=len(camp), done=sum(map(done, camp)),
                 states={s: sum(r['state'] == s for r in camp) for s in STATES})
    total['percent'] = round(100 * total['done'] / max(1, total['maps']), 1)
    return dict(maps=rows, packs=packs, total=total, next=nxt and nxt['map'],
                states=STATES, state_fr=STATE_FR, kinds=KINDS, tags=TAGS)
