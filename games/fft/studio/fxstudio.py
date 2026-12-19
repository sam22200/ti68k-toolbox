"""The Effects Studio (EFFECT_STUDIO.md): the combat effects of plan V3, the PS1 original
against the TI engine's battle frame, for the web client (fxserver.py) and the 3DS
sub-menu "Studio effets" (tools/ti3ds/src/studio_efx.inc).

A review and rip TOOL: effects shipping is frozen (user 2026-12-17). Nothing here writes
the shipped banks, effects.json, the Makefile or the budgets. Every disc-derived file
(the catalogue cache, the films, candidate banks) lives under x/studio/effects/ and is
never committed.

    catalogue()       plan V3's assets: tier, abilities, category, kind, sizes, reuse
    film(eid)         both sides of one effect (PS1 battle film, TI carrier film), cached
    fxc(frames)       the PS1 side for the console: FXC1 (256 colours, XOR + runs)
    push_3ds(ids)     the list and the films to the console's SD (studio/efx/)
"""
import json
import re
import struct
import sys
from pathlib import Path

FFT = Path(__file__).resolve().parent.parent
ROOT = FFT.parents[1]
TOOLS = FFT / 'tools'
CAMPAIGN = FFT / 'campaign'
PLAN = CAMPAIGN / 'EFFECT_PLAN.md'
SHIPPED = CAMPAIGN / 'effects.json'
OUT = FFT / 'x/studio/effects'
for p in (str(TOOLS), str(ROOT / '.claude/skills/ti-port-ps1/scripts'), str(Path(__file__).resolve().parent)):
    if p not in sys.path:
        sys.path.insert(0, p)

TIERS = {0: 'livré', 1: 'nominal', 2: 'secondaire', 3: 'optionnel'}
RATE = 6000                  # the planning rate an effect (BUDGET_LEDGER.md, 5-7 KB)

# The plan names a few assets by a word that is not an ability name, or by a set.
# The dragons' breaths are "Bracelet" in the USA disc's own ability names.
ALIASES = {'Sword Spirit': 'Asura', 'Accumulate': 'Yell', 'Steal': 'Steal Heart',
           'Fire Breath': 'Fire Bracelet', 'Ice Breath': 'Ice Bracelet', 'Thunder Breath': 'Thnder Brcelet'}

# Categories (user 2026-12-19: "une catégorie peut servir plusieurs aptitudes parce
# qu'elles se ressemblent"): what the effect looks like on screen, not its rule. A first
# grouping by Claude from the names and the plan; E2 measures it on the decoded effects.
CATEGORIES = {
    'sword': ("Arts d'épée", 'Stasis Sword|Split Punch|Crush Punch|Lightning Stab|Holy Explosion|'
              'Shellbust Stab|Blastar Punch|Hellcry Punch|Icewolf Bite|Dark Sword|Night Sword|Sword Spirit'),
    'fire': ('Feu', 'Fire 2|Fire 4|Fire Breath'),
    'ice': ('Glace', 'Ice 2|Ice 4|Ice Breath'),
    'bolt': ('Foudre', 'Bolt 2|Bolt 4|Thunder Soul|Thunder Breath'),
    'light': ('Lumière, ultime', 'Holy|Flare|Meteor|Ultima|Dark Holy'),
    'heal': ('Soin', 'Cure 2|Potion|Chakra|Esuna|Raise'),
    'buff': ('Renfort', 'Haste|Protect|Shell|Accumulate|Reflect|Quick|Mbarrier'),
    'time': ('Temps, gravité', 'Slow|Stop|Demi|Galaxy Stop|Quake'),
    'status': ('Altération', 'Poison|Death|Sleep|Petrify|Paralyze|Silence Song|Confusion Song|Blind|'
               'Death Sentence|Look of Fright|Black Ink|Odd Soundwave|Allure|Magic Ruin|Deathspell 2|'
               'Bio|Life Drain|Blood Suck|Poison Nail'),
    'monster': ('Coup de monstre', 'Choco Attack|Tackle|Goblin Punch|Eye Gouge|Scratch|Bite|Tentacle|'
                'Knife Hand|Scratch Up|Tail Swing|Shake Off|Shock!'),
    'blast': ('Explosion', 'Small Bomb|Self Destruct|Feather Bomb|Choco Ball|Choco Meteor'),
    'fist': ('Poing', 'Wave Fist|Earth Slash|Repeating Fist|Spin Fist'),
    'skill': ('Utilitaire', 'Steal|Dash'),
}

# Reuse proposals between ASSETS (one bank for several), Claude's, to be judged on the films
# (E3 records the user's verdict). The plan's own factoring (an asset's "also plays") is
# already inside each asset; these go one step further and are only proposals.
REUSE = [
    ('Ice 2', 'Ice 4', "même glace, Ice 4 en plus grand : une banque à deux échelles ?"),
    ('Bolt 2', 'Bolt 4', "même éclair ; Bolt 4 plus long"),
    ('Bolt 2', 'Thunder Soul', "éclair d'un squelette : la foudre de Bolt 2 recadrée ?"),
    ('Fire 2', 'Fire 4', "Fire 2 est livrée (joue déjà Fire) ; Fire 4 = la même flamme plus haute ?"),
    ('Fire 2', 'Fire Breath', "souffle de feu : les flammes de Fire 2 en jet ?"),
    ('Protect', 'Shell', "même bulle, autre teinte : en quatre gris, une seule banque"),
    ('Slow', 'Stop', "même horloge du Time Mage"),
    ('Scratch', 'Scratch Up', "griffures : panthère et oiseau"),
    ('Choco Attack', 'Tackle', "coup au contact sans objet propre"),
    ('Poison', 'Poison Nail', "même nuage de poison"),
    ('Look of Fright', 'Odd Soundwave', "onde vers la cible"),
    ('Cure 2', 'Potion', "étincelles de soin : l'objet et le sort"),
]


def _md_cells(line):
    return [c.strip() for c in line.strip().strip('|').split('|')]


def _top_split(text):
    """'a, b (c, d), e' -> ['a', 'b (c, d)', 'e']."""
    out, depth, cur = [], 0, ''
    for ch in text:
        depth += ch == '('
        depth -= ch == ')'
        if ch == ',' and not depth:
            out.append(cur.strip())
            cur = ''
        else:
            cur += ch
    if cur.strip():
        out.append(cur.strip().rstrip('.'))
    return out


def parse_plan(text=None):
    """Plan V3's tiers 1-3: [{tier, n, name, effect (int or None), note, also, units, why}].
    Tier 0 comes from effects.json (shipped)."""
    text = text if text is not None else PLAN.read_text()
    rows, tier, para = [], None, []
    for line in text.splitlines() + ['## end']:
        if tier == 3 and para and not line.strip():
            line, para = ' '.join(para), None
            for i, item in enumerate(_top_split(line), 1):
                m = re.match(r'(.*?)\s*\((.*)\)\s*$', item)
                name, par = (m.group(1), m.group(2)) if m else (item, '')
                rows.append(dict(tier=3, n=i, name=name, effect=None, note=par, also=[], units=None, why=''))
            continue
        m = re.match(r'## Tier (\d)', line)
        if m:
            tier, para = int(m.group(1)), []
            continue
        if line.startswith('## '):
            tier = None
            continue
        if tier in (1, 2) and re.match(r'\|\s*\d+\s*\|', line):
            c = _md_cells(line)
            asset = c[1]
            m = re.match(r'(.*?)\s*\((.*)\)\s*$', asset)
            name, par = (m.group(1), m.group(2)) if m else (asset, '')
            e = re.match(r'E(\d+)', par)
            rows.append(dict(tier=tier, n=int(c[0]), name=name, effect=int(e.group(1)) if e else None,
                             note=par if not e or '-' in par else '',
                             also=[a for a in _top_split(c[2]) if a], units=int(c[3]) if tier == 1 and c[3].isdigit() else None,
                             why=c[-1]))
        elif tier == 3 and para is not None and line.strip() and not line.startswith('|'):
            para.append(line.strip())
    return rows


def category(name):
    for key, (_, names) in CATEGORIES.items():
        if name in names.split('|'):
            return key
    return 'other'


# ---------------------------------------------------------------------------------------
# The disc: ability names, ability -> effect file, skill sets (cached, disc-derived: x/)

def disc_tables(refresh=False):
    cache = OUT / 'disc.json'
    if cache.exists() and not refresh:
        return json.loads(cache.read_text())
    import battle
    import core_audit
    import extract
    import management_data as md
    import effect_catalog
    d = battle.Disc(str(core_audit.DEFAULT_DISC))
    names = md.names(d.bat, md.ABILITY_NAMES, 512)
    sets = md.names(d.bat, md.SET_NAMES, 64)
    disc, files = extract.disc_files(str(core_audit.DEFAULT_DISC))
    bat = disc.read(*files['BATTLE.BIN'])
    ids = struct.unpack_from('<492h', bat, 0x801b63f0 - 0x80067000)
    skill = {}
    for k in range(1, 0x30):                 # the human job sets (above: monsters and specials)
        for i, a in enumerate(d.skillset(k)):
            if a and a not in skill:
                skill[a] = (k, i)
    t = dict(names=names, sets=sets, effect=[e & 0x1ff if e >= 0 else -1 for e in ids],
             staging={str(a): v for a, v in skill.items()},
             generators=sorted(effect_catalog.overlays()))
    OUT.mkdir(parents=True, exist_ok=True)
    cache.write_text(json.dumps(t))
    return t


def triage():
    """effect_triage.py's upper bounds (every layer drawn): {eid: {...}} if measured."""
    f = OUT / 'triage.json'
    return {r['id']: r for r in json.loads(f.read_text())} if f.exists() else {}


def _abilities_of(t, eid):
    return [a for a, e in enumerate(t['effect']) if e == eid]


def _resolve(t, name):
    """An asset's name -> (ability id, effect id) by the disc's names; (None, None) unknown."""
    want = ALIASES.get(name, name)
    for a, n in enumerate(t['names'][:len(t['effect'])]):
        if n == want and t['effect'][a] >= 0:
            return a, t['effect'][a]
    return None, None


def catalogue(t=None):
    """Plan V3's assets, shipped first: one dict an asset (see EFFECT_STUDIO.md)."""
    t = t or disc_tables()
    tri = triage()
    shipped = json.loads(SHIPPED.read_text())['effects']
    also0 = {'Fire 2': ['Fire'], 'Haste': ['Haste 2']}
    rows = []
    for i, s in enumerate(shipped, 1):
        abil = int(s['ability'], 16)
        rows.append(dict(tier=0, n=i, name=s['name'], effect=s.get('effect', t['effect'][abil]),
                         ability=abil, note='', also=also0.get(s['name'], []), units=None, why=s.get('why', ''),
                         shipped=dict(kind=s['kind'], bytes=s['bytes'], images=s.get('images'),
                                      ticks=s.get('ticks'), args=s.get('args', []), pool=s.get('pool', 'fx'),
                                      head=s.get('head'))))
    for r in parse_plan():
        a, e = _resolve(t, r['name'])
        if r['effect'] is None:
            r['effect'] = e
        if a is None and r['effect'] is not None:
            ab = _abilities_of(t, r['effect'])
            a = ab[0] if ab else None
        r['ability'], r['shipped'] = a, None
        rows.append(r)
    gens = set(t['generators'])
    seen = {}
    for r in rows:
        eid = r['effect']
        r['id'] = 'E%03d' % eid if eid is not None else 'X-' + re.sub(r'\W+', '', r['name'])
        r['category'] = category(r['name'])
        r['category_label'] = CATEGORIES.get(r['category'], ('Autre',))[0]
        r['kind'] = None if eid is None else ('générateur' if eid in gens else 'image')
        r['plays'] = [t['names'][a] for a in _abilities_of(t, eid)] if eid is not None else []
        st = t['staging'].get(str(r['ability'])) if r['ability'] is not None else None
        r['staging'] = dict(set=st[0], index=st[1], set_name=t['sets'][st[0]]) if st else None
        tr = tri.get(eid)
        r['triage'] = {k: tr[k] for k in ('frames', 'area_max', 'peak', 'bytes') if k in tr} if tr else None
        r['size'] = r['shipped']['bytes'] if r['shipped'] else None
        r['duplicate_of'] = seen.get(eid)
        if eid is not None and eid not in seen:
            seen[eid] = r['id']
        r['film'] = film_state(r['id'])
    by_name = {r['name']: r['id'] for r in rows}
    for r in rows:
        r['reuse'] = [dict(other=by_name.get(b if a == r['name'] else a), name=b if a == r['name'] else a, why=w)
                      for a, b, w in REUSE if r['name'] in (a, b)]
    return rows


def summary(rows):
    """Counts and bytes per tier, for the page's header."""
    out = {}
    for tier, label in TIERS.items():
        rs = [r for r in rows if r['tier'] == tier]
        out[label] = dict(n=len(rs), bytes=sum(r['size'] or 0 for r in rs),
                          estimate=sum(r['size'] or RATE for r in rs))
    return out


# ---------------------------------------------------------------------------------------
# Films: PS1 battle film and TI carrier film, cached under x/studio/effects/EID/

PS1_FPS, TI_FPS = 59.5, 30.0


def film_dir(key):
    return OUT / key


def film_state(key):
    d = film_dir(key)
    m = d / 'film.json'
    return json.loads(m.read_text()) if m.exists() else None


def _png_frames(folder, pattern):
    from PIL import Image
    return [Image.open(f).convert('RGB') for f in sorted(folder.glob(pattern)) if '%' not in f.name]


def film(key, rows=None, frames=150, ps1_frames=680, log=print):
    """Both sides of one catalogue asset. PS1: effect_review.battle_frames (minutes the
    first time, cached raw under EID/ps1raw). TI: the battle-fx carrier on Gariland's duel
    board with the shipped bank (effects.json's own arguments) or a candidate bank (the
    recipe's "normale" export). Writes EID/ps1/p*.png, EID/ti/t*.png, film.json and the
    console's files (ps1.fxc, ti.fxa) and a web reel (reel.gif)."""
    import shutil
    import tempfile
    import effect_review as R
    import swordart_gif as S
    rows = rows or catalogue()
    r = next(x for x in rows if x['id'] == key)
    if r['effect'] is None or r['ability'] is None:
        raise ValueError('%s: no effect file or ability to stage' % key)
    st = r['staging']
    if not st:
        raise ValueError('%s: %s is in no human skill set; monster casters come with E2' % (key, r['name']))
    d = film_dir(key)
    d.mkdir(parents=True, exist_ok=True)
    eid, abil = r['effect'], r['ability']
    # PS1: the original in a real Gariland battle, trimmed to the effect's window
    log('%s PS1: set 0x%02x index %d (%s)' % (key, st['set'], st['index'], st['set_name']))
    source = R.source_frames(eid)
    ps = R.battle_frames('0x%02x' % st['set'], st['index'], d / 'ps1raw', ps1_frames, source=source)
    # TI: the engine's battle frame with the bank staged
    work = Path(tempfile.mkdtemp(prefix='fxstudio-'))
    try:
        if r['shipped'] and r['shipped']['kind'] == 'bank':
            args = list(r['shipped']['args'])
            pool = json.loads(SHIPPED.read_text())['pools'][r['shipped']['pool']]
            variant = 'livré'
        elif r['shipped']:
            raise ValueError('%s ships as a recorded program: E4 films the 68000 build' % key)
        else:
            args, pool, variant = [], R.POOL, 'candidat (normale)'
        bank, size, images, ticks, head = R.export(eid, work / ('ffe%03d.bin' % eid), ['--pool', pool] + args)
        sys.path.insert(0, str(R.CAMPAIGN))
        import check_core_boundaries
        check_core_boundaries.descriptor13 = S.duel_board
        binary = R.build_carrier(abil, work)
        ti, peak = R.film(binary, work, 'cmp', eid, abil, head or 82, bank, False, frames)
        t0, t1 = S.ti_window(ti)
        ti = ti[t0:t1 + 1]
    finally:
        shutil.rmtree(work, ignore_errors=True)
    for sub in ('ps1', 'ti'):
        shutil.rmtree(d / sub, ignore_errors=True)
        (d / sub).mkdir()
    for i, im in enumerate(ps):
        im.save(d / 'ps1' / ('p%03d.png' % i))
    for i, im in enumerate(ti):
        im.save(d / 'ti' / ('t%03d.png' % i))
    meta = dict(id=key, name=r['name'], ability='0x%03x' % abil, effect=eid, variant=variant,
                bytes=size, images=images, ticks=ticks, head=head,
                fps_ti=round(30.0 * images / ticks, 1) if ticks else 0,
                ps1_s=round(len(ps) / PS1_FPS, 2), ti_s=round(len(ti) / TI_FPS, 2),
                ps1_frames=len(ps), ti_frames=len(ti), peak=peak and [int(x) for x in peak],
                staging=st, args=args)
    (d / 'film.json').write_text(json.dumps(meta, indent=1))
    encode_console(key)
    reel(key)
    log('%s: PS1 %d images %.2f s, TI %d images %.2f s, bank %d o (%s)'
        % (key, len(ps), meta['ps1_s'], len(ti), meta['ti_s'], size, variant))
    return meta


# ---------------------------------------------------------------------------------------
# Encodings: the web reel (GIF, x1) and the console's two files

STEP_MS = 50


def timeline(n_ps, n_ti):
    """One real-time clock (effect-to-ti.md §0a): [(ps index, ti index)] a 50 ms step,
    each side by its own rate, the shorter one holding its last picture."""
    span = max(n_ps / PS1_FPS, n_ti / TI_FPS)
    steps = max(1, int(round(span * 1000 / STEP_MS)))
    return [(min(n_ps - 1, int(k * STEP_MS / 1000 * PS1_FPS)), min(n_ti - 1, int(k * STEP_MS / 1000 * TI_FPS)))
            for k in range(steps)]


def _ascii(t):
    """PIL's default font has no accents: 'livré' would print 'livr?'."""
    import unicodedata
    return unicodedata.normalize('NFKD', t).encode('ascii', 'ignore').decode()


def reel(key, height=240):
    from PIL import Image, ImageDraw
    d = film_dir(key)
    meta = json.loads((d / 'film.json').read_text())
    ps, ti = _png_frames(d / 'ps1', 'p*.png'), _png_frames(d / 'ti', 't*.png')
    ps = [x.resize((int(x.width * height / x.height), height), Image.NEAREST) for x in ps]
    ti = [x.resize((int(x.width * height / x.height), height), Image.NEAREST) for x in ti]
    W = ps[0].width + ti[0].width + 12
    out = []
    for k, (i, j) in enumerate(timeline(len(ps), len(ti))):
        f = Image.new('RGB', (W, height + 22), (16, 16, 20))
        f.paste(ps[i], (0, 22))
        f.paste(ti[j], (ps[0].width + 12, 22))
        g = ImageDraw.Draw(f)
        g.text((4, 6), _ascii('%s - PS1 Gariland 30 fps %.2f s' % (meta['name'], meta['ps1_s'])), fill=(200, 200, 255))
        g.text((ps[0].width + 16, 6), _ascii('TI %s  %d o  %.1f fps  %d img  %.2f s'
               % (meta['variant'], meta['bytes'], meta['fps_ti'], meta['images'], meta['ti_s'])), fill=(160, 230, 160))
        f.putpixel((W - 1, height + 21), (16, 16, 20 + (k & 1)))    # PIL drops equal frames
        out.append(f)
    out[0].save(d / 'reel.gif', save_all=True, append_images=out[1:], duration=STEP_MS, loop=0)
    return d / 'reel.gif'


def ti_levels(im):
    """A carrier frame (RGB, the TI's four greys) -> 160x100 of 0..3 (0 white)."""
    import numpy as np
    from PIL import Image
    if im.size != (160, 100):
        im = im.resize((160, 100), Image.NEAREST)
    a = np.asarray(im.convert('L'), dtype=np.int16)
    return np.abs(a[..., None] - np.array([255, 170, 85, 0])).argmin(-1).astype(np.uint8)


def fxc(frames, ms_frame):
    """FXC1, the PS1 side for the console: u16 w, h, frames, ms a frame, colours; the
    palette (colours x RGB565 LE); then per frame u32 bytes, the frame's palette indices
    (one byte a pixel, rows of w) XOR'd with the frame before and run-length coded as FXA1
    (c < 128: c + 1 literals; c >= 128: c - 126 zeros). One palette for the whole film
    (median cut over a sample of every frame)."""
    import numpy as np
    from PIL import Image
    import fxtiles
    w, h = frames[0].size
    sample = Image.new('RGB', (w, h * min(len(frames), 8)))
    step = max(1, len(frames) // 8)
    for k, im in enumerate(frames[::step][:8]):
        sample.paste(im, (0, h * k))
    pal_im = sample.quantize(colors=256, method=Image.Quantize.MEDIANCUT)
    pal = np.array(pal_im.getpalette()[:768], dtype=np.uint16).reshape(-1, 3)
    n = len(pal)
    rgb565 = (pal[:, 0] >> 3) << 11 | (pal[:, 1] >> 2) << 5 | pal[:, 2] >> 3
    head = b'FXC1' + struct.pack('<5H', w, h, len(frames), ms_frame, n) + rgb565.astype('<u2').tobytes()
    body, prev = bytearray(), np.zeros(w * h, np.uint8)
    for im in frames:
        cur = np.asarray(im.quantize(palette=pal_im, dither=Image.Dither.NONE), dtype=np.uint8).reshape(-1)
        dd = fxtiles.rle((cur ^ prev).tobytes())
        body += len(dd).to_bytes(4, 'little') + dd
        prev = cur
    return head + bytes(body)


def unfxc(data):
    """FXC1 back to frames of RGB565 (for the tests)."""
    import numpy as np
    import fxtiles
    w, h, n, ms, ncol = struct.unpack_from('<5H', data, 4)
    pal = np.frombuffer(data, '<u2', ncol, 14)
    i, prev, out = 14 + 2 * ncol, np.zeros(w * h, np.uint8), []
    for _ in range(n):
        k = int.from_bytes(data[i:i + 4], 'little')
        cur = np.frombuffer(fxtiles.unrle(data[i + 4:i + 4 + k]), np.uint8) ^ prev
        out.append(pal[cur].reshape(h, w))
        prev, i = cur, i + 4 + k
    return out, ms


def encode_console(key):
    """EID/ps1.fxc (every other PS1 frame: 29.75 fps, 34 ms) and EID/ti.fxa (the TI side
    at 30 fps, 33 ms; FXA1, the map Studio's tile format)."""
    import fxtiles
    d = film_dir(key)
    ps = _png_frames(d / 'ps1', 'p*.png')[::2]
    ti = [ti_levels(im) for im in _png_frames(d / 'ti', 't*.png')]
    (d / 'ps1.fxc').write_bytes(fxc(ps, 34))
    (d / 'ti.fxa').write_bytes(fxtiles.encode(ti, 33, at=(28, 21)))


# ---------------------------------------------------------------------------------------
# The console: studio/efx/ on the SD

def list_text(rows):
    """studio/efx/list.txt, one asset a line, TAB-separated:
    id, tier, category label, name, size (bytes or -), kind, film (1/0), plays (comma),
    reuse (names, comma), note."""
    out = []
    for r in rows:
        out.append('\t'.join([r['id'], str(r['tier']), r['category_label'], r['name'],
                              str(r['size']) if r['size'] else ('~%d' % RATE),
                              r['kind'] or '-', '1' if r['film'] else '0',
                              ', '.join(r['plays'][:6]), ', '.join(x['name'] for x in r['reuse']),
                              (r['film'] or {}).get('variant', '') if r['film'] else r['note']]))
    return ('\n'.join(out) + '\n').encode('utf-8')


def push_3ds(keys=None, host=None, log=print):
    """The list and the filmed effects to the console: studio/efx/list.txt, ID.fxc, ID.fxa,
    ID.txt (the film's figures). Only what changed (studio/efx/index.txt of shas)."""
    import hashlib
    import tds
    host, token = tds.target(host)
    rows = catalogue()
    files = {'list.txt': list_text(rows)}
    for r in rows:
        if r['film'] and (not keys or r['id'] in keys) and r['duplicate_of'] is None:
            d = film_dir(r['id'])
            if (d / 'ps1.fxc').exists():
                f = r['film']
                files[r['id'] + '.fxc'] = (d / 'ps1.fxc').read_bytes()
                files[r['id'] + '.fxa'] = (d / 'ti.fxa').read_bytes()
                files[r['id'] + '.txt'] = ('%s\n%s\n%d\n%d\n%.1f\n%.2f\n%.2f\n%s\n' % (
                    f['name'], f['variant'], f['bytes'], f['images'], f['fps_ti'], f['ps1_s'], f['ti_s'],
                    ' '.join(f['args']))).encode()
    shas = {k: hashlib.sha256(v).hexdigest()[:16] for k, v in files.items()}
    st, body = tds.req(host, token, 'GET', '/fs/studio/efx/index.txt')
    old = dict(l.split('\t', 1) for l in body.decode(errors='replace').splitlines() if '\t' in l) if st == 200 else {}
    sent = 0
    for k, v in files.items():
        if old.get(k) != shas[k]:
            st, b = tds.req(host, token, 'PUT', '/fs/studio/efx/' + k, v)
            if st != 200:
                raise RuntimeError('PUT studio/efx/%s: HTTP %d %s' % (k, st, b[:200]))
            sent += len(v)
    tds.req(host, token, 'PUT', '/fs/studio/efx/index.txt',
            ''.join('%s\t%s\n' % kv for kv in sorted(shas.items())).encode())
    log('3DS %s: %d files, %d bytes sent' % (host, len(files), sent))
    return sent
