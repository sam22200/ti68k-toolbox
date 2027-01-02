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
import os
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

DISC_VERSION = 3              # disc.json's layout; an older cache is read again
ABILITY_RANGE = 0x8005fbf0   # g_main_ability_range_data, 14 bytes an ability (RAM = SCUS)
MONSTER_SETS = 0x80065bc4    # g_main_ability_monster_skillset_abilities, 5 bytes a set from 0xB0
STAGE_MONSTER_SET = 0xB3     # Goblin's set: its slot 0 is poked to the technique to film


def disc_tables(refresh=False):
    cache = OUT / 'disc.json'
    if cache.exists() and not refresh:
        t = json.loads(cache.read_text())
        if t.get('version') == DISC_VERSION:
            return t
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
    monster = {}
    for k in range(0xB0, 0xE0):              # the monster families' sets: 3 + 1 techniques
        b = d.at(MONSTER_SETS + 5 * (k - 0xB0), 5)
        for i in range(4):
            a = b[1 + i] | (0x100 if b[0] & 0x80 >> i else 0)
            if a and a not in monster:
                monster[a] = (k, i)
    rng = {a: list(d.at(ABILITY_RANGE + 14 * a, 14)[:4]) for a in range(1, 0x170)}
    jobn = md.names(d.bat, md.JOB_NAMES, 0xA0)
    jobs = {}                                # ability -> the jobs whose skill set holds it
    for j in range(1, 0xA0):
        k = d.job(j)['set']
        if not jobn[j] or not k:
            continue
        if k < 0xB0:
            abil = d.skillset(k)
        elif k < 0xE0:
            b = d.at(MONSTER_SETS + 5 * (k - 0xB0), 5)
            abil = [b[1 + i] | (0x100 if b[0] & 0x80 >> i else 0) for i in range(4)]
        else:
            continue
        for a in abil:
            if a and jobn[j] not in jobs.setdefault(str(a), []):
                jobs[str(a)].append(jobn[j])
    t = dict(version=DISC_VERSION, names=names, sets=sets, effect=[e & 0x1ff if e >= 0 else -1 for e in ids],
             staging={str(a): v for a, v in skill.items()},
             monster={str(a): v for a, v in monster.items()}, jobs=jobs,
             range={str(a): v for a, v in rng.items()},
             generators=sorted(effect_catalog.overlays()))
    OUT.mkdir(parents=True, exist_ok=True)
    cache.write_text(json.dumps(t))
    return t


def stage(t, abil, monster=False):
    """How the PS1 film casts ability `abil` from Ramza at Gariland: a human job set if
    one holds it (the menu's skill-set entry), else a monster technique through a monster
    set whose slot 0 is poked to it (Act lists a monster set's techniques directly).
    Ranges under 2 are widened to 4 (vertical ignored) so the default aim, a unit up on
    the roofs, is a valid target; a self ability aims at Ramza; a line ability (flag 0x10:
    Earth Slash, Black Ink) aims one tile away, a direction. RAM pokes only, nothing on the
    disc. monster: through the monster set even when a human set holds it (a human set can
    be greyed out: Ramza's Steal). None: no way to stage it (an item beyond the Item set)."""
    if abil is None:
        return None
    pokes, aim = [], None
    r = t['range'].get(str(abil))
    if r:
        rng, area, vert, f1 = r
        a = ABILITY_RANGE + 14 * abil
        if rng == 0:
            aim = ''                     # a self ability: the cursor stays on the caster
        elif f1 & 0x10:
            aim = 'LEFT:40'              # a line: the direction is the next tile
        elif rng < 2:
            pokes += ['0x%x=4' % a, '0x%x=%d' % (a + 3, f1 & ~0x08)]
    h = None if monster else t['staging'].get(str(abil))
    if h:
        return dict(set=h[0], index=h[1], set_name=t['sets'][h[0]], pokes=pokes, aim=aim, how='humain')
    if abil >= 0x170 or str(abil) not in t['monster'] and not r:
        return None
    m = MONSTER_SETS + 5 * (STAGE_MONSTER_SET - 0xB0)
    home = t['monster'].get(str(abil))
    pokes += ['0x%x=%d' % (m, 0x80 if abil & 0x100 else 0), '0x%x=%d' % (m + 1, abil & 0xff)]
    return dict(set=STAGE_MONSTER_SET, index=0, pokes=pokes, aim=aim, how='monstre',
                set_name=('set de monstre 0x%02X' % home[0]) if home else 'set de monstre (emprunté)')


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
    shipped = [e for e in json.loads(SHIPPED.read_text())['effects'] if e['kind'] != 'shared']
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
        r['staging'] = stage(t, r['ability'])
        own = _abilities_of(t, eid) if eid is not None else []
        r['jobs'] = sorted({j for a in own for j in t['jobs'].get(str(a), [])})
        r['monster'] = any(str(a) in t['monster'] for a in own) and not any(str(a) in t['staging'] for a in own)
        tr = tri.get(eid)
        r['triage'] = {k: tr[k] for k in ('frames', 'area_max', 'peak', 'bytes') if k in tr} if tr else None
        r['size'] = r['shipped']['bytes'] if r['shipped'] else None
        r['duplicate_of'] = seen.get(eid)
        if eid is not None and eid not in seen:
            seen[eid] = r['id']
        r['film'] = film_state(r['id'])
        r['film_error'] = film_error(r['id'])
        r['light'] = light(r['film'])
    by_name = {r['name']: r['id'] for r in rows}
    gp = OUT / 'groups.json'
    g = json.loads(gp.read_text()) if gp.exists() else dict(groups=[], near={}, reuse={})
    member = {m['id']: dict(rep=x['rep'], label=x['label'], score=m['score'], size=len(x['members']))
              for x in g['groups'] for m in x['members']}
    names = {r['id']: r['name'] for r in rows}
    for r in rows:
        r['reuse'] = [dict(other=by_name.get(b if a == r['name'] else a), name=b if a == r['name'] else a, why=w,
                           score=g['reuse'].get('%s|%s' % (a, b)))
                      for a, b, w in REUSE if r['name'] in (a, b)]
        r['group'] = member.get(r['id'])
        r['near'] = [dict(id=o, name=names.get(o, o), score=sc) for o, sc in g['near'].get(r['id'], [])]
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


# THE TI LIGHT (2026-12-21, thresholds the user approved): the filmed TI bank judged by its
# speed and its size, the worse of the two. Fire 2 (12 fps, 2.7 KB) is green, Flare (2.5 fps)
# red. The pool needs no criterion: the exporter builds every bank against it.
LIGHT_FPS = (10.0, 6.0)          # at least the first: green; under the second: red
LIGHT_BYTES = (4096, 6144)       # at most the first: green; over the second: red
LIGHT_LABELS = dict(green='vert', orange='orange', red='rouge')


def light(film):
    """{color green|orange|red, why} for a filmed TI bank, None without one."""
    if not film or film.get('ti_error') or not film.get('fps_ti') or not film.get('bytes'):
        return None
    fps, size = film['fps_ti'], film['bytes']
    rank = lambda v, good, bad, up: 0 if (v >= good if up else v <= good) else 2 if (v < bad if up else v > bad) else 1
    k = max(rank(fps, *LIGHT_FPS, True), rank(size, *LIGHT_BYTES, False))
    return dict(color=('green', 'orange', 'red')[k],
                why=('%.1f fps · %.1f Ko' % (fps, size / 1024)).replace('.', ','))


def film_error(key):
    f = film_dir(key) / 'error.txt'
    return f.read_text().strip() if f.exists() else None


def _ps1(r, d, log):
    """The original in a real Gariland battle (effect_film_ps1.py with the asset's staging:
    set, index, RAM pokes, aim), cached raw under EID/ps1raw, trimmed by battle_frames."""
    import effect_review as R
    st, eid = r['staging'], r['effect']
    source = R.source_frames(eid)
    frames = max(680, int(220 + source / 30.0 * PS1_FPS))
    raw = d / 'ps1raw'
    if len(list(raw.glob('p*.png'))) < frames:      # none, or a run cut short
        import shutil
        shutil.rmtree(raw, ignore_errors=True)
        log('%s PS1: set 0x%02x index %d (%s, %s)' % (r['id'], st['set'], st['index'], st['set_name'], st['how']))
        cmd = [R.PY, TOOLS / 'effect_film_ps1.py', '0x%02x' % st['set'], str(st['index']), raw,
               '--frames', str(frames)]
        cmd += ['--aim', st['aim']] if st['aim'] is not None else []
        for p in st['pokes']:
            cmd += ['--poke', p]
        R.sh(cmd)
    n = len(list(raw.glob('p*.png')))
    ps = R.battle_frames('0x%02x' % st['set'], st['index'], raw, frames, source=source)
    seen = len(ps) < n                       # all of it kept: no dim, no motion, no cast seen
    if not seen and st['how'] == 'humain':  # a greyed-out human set: the monster set instead
        r = dict(r, staging=stage(disc_tables(), r['ability'], monster=True))
        import shutil
        shutil.rmtree(raw, ignore_errors=True)
        log('%s: cast not seen through %s, again through the monster set' % (r['id'], st['set_name']))
        return _ps1(r, d, log)
    return ps, seen, st


CARRIERS = FFT / 'x/studio/carriers'
RENDERS = FFT / 'x/studio/renders'    # the decoder's frames (effect_anim.render): a Ton re-quantises them
os.environ.setdefault('FFT_RENDER_CACHE', str(RENDERS))   # every export the Studio runs keeps its render


def carrier(abil, extra=()):
    """effect_review.build_carrier, built once per ability: the bank is data, so every
    variant of an effect is filmed by the same binary (18 s of the 27.5 s a variant took,
    Fire 2, 2026-12-21). Keyed by the ability, the defines and what it is built from: the
    C of games/fft and runtime and effect_review.py (its flags): their indexed blobs and
    their uncommitted diff. Nothing else: a Studio decision rewrites a tracked record
    (ledger.jsonl) and a merge moves the commit, and either rebuilt it (+17 s on the next
    variant) when the key held the commit and every diff under games/fft."""
    import hashlib
    import shutil
    import subprocess
    import tempfile
    import effect_review as R
    git = lambda *a: subprocess.run(['git', '-C', str(ROOT), *a], capture_output=True).stdout
    code = [':(glob)games/fft/**/*.%s' % x for x in ('c', 'h', 'inc', 's')] + ['runtime', 'games/fft/tools/effect_review.py']
    key = hashlib.sha1(b'|'.join([str(abil).encode(), ' '.join(extra).encode(), git('ls-files', '-s', '--', *code),
                                  git('diff', 'HEAD', '--', *code)])).hexdigest()[:16]
    binary = CARRIERS / ('render-%s' % key)
    if not binary.exists():
        CARRIERS.mkdir(parents=True, exist_ok=True)
        work = Path(tempfile.mkdtemp(prefix='carrier-', dir=CARRIERS))
        built = R.build_carrier(abil, work, list(extra))
        os.replace(built, binary)                      # atomic: parallel films share it
        shutil.rmtree(work, ignore_errors=True)
    return binary


def _ti(r, log, args=None, pool=None, variant=None):
    """The engine's battle frame with the bank staged: (frames, meta) or raises. `args`,
    `pool` and `variant` film another export of the same effect (E3's variants)."""
    import shutil
    import tempfile
    import effect_review as R
    import swordart_gif as S
    eid, abil = r['effect'], r['ability']
    work = Path(tempfile.mkdtemp(prefix='fxstudio-'))
    try:
        if r['shipped'] and r['shipped']['kind'] == 'native' and args is None:
            return _ti_native(r, work)
        if args is not None:
            pool = json.loads(SHIPPED.read_text())['pools'].get(pool or 'fx', pool)   # a name or the numbers
        elif r['shipped']:
            args = list(r['shipped']['args'])
            pool = json.loads(SHIPPED.read_text())['pools'][r['shipped']['pool']]
            variant = 'livré'
        else:
            args, pool, variant = [], R.POOL, 'candidat (normale)'
        bank, size, images, ticks, head = R.export(eid, work / ('ffe%03d.bin' % eid),
                                                   ['--pool', pool, '--sizes', work / 'sizes.json'] + args)
        sys.path.insert(0, str(R.CAMPAIGN))
        import check_core_boundaries
        check_core_boundaries.descriptor13 = S.duel_board
        binary = carrier(abil, ['-DCAP_FX_TRACE'])
        sizes = json.loads((work / 'sizes.json').read_text())
        ti, peak, shown = R.film(binary, work, "cmp", eid, abil, min(head or 82, R.CAM_REACH), bank, False,
                                 max(150, (ticks or 0) + 60), trace=True, land=sizes['land'])
        # the window is KNOWN (effect_review.ti_span): the action starts on the carrier's
        # first frame and the wash lasts `ticks` engine frames; nothing to detect
        t0, t1 = R.ti_span(ti, ticks or 0)
        kept = dict(source=sizes['source'], ticks=sizes['ticks'], archive=sizes['archive'],
                    src=[i['src'] for i in sizes['images']], raw=[i['raw'] for i in sizes['images']],
                    parts=sizes['parts'], args=args, pool=pool,
                    wash=[w for w, _ in shown[t0:t1 + 1]], image=[k for _, k in shown[t0:t1 + 1]])
        return ti[t0:t1 + 1], dict(variant=variant, bytes=size, images=images, ticks=ticks, head=head,
                                   peak=peak and [int(x) for x in peak], args=args, ti_window='ti_span', kept=kept)
    finally:
        shutil.rmtree(work, ignore_errors=True)


def native_entry(abil):
    """effects.json's entry of a shipped native program (Holy, Meteor, Holy Explosion):
    the index's `@N`, the program file's stem in campaign/data (ffpz_<stem>.bin), its head,
    ticks and `once` (the star of the index line); None for a bank."""
    for e in json.loads(SHIPPED.read_text())['effects']:
        if e.get("kind") == "native" and int(e["ability"], 0) == abil:
            return dict(prim=int(e['entry'].lstrip('@')), program=e['program'].split('_', 1)[1],
                        head=e['head'], ticks=e['ticks'], once=bool(e.get('once')), bytes=e.get('bytes', 0))
    return None


def _ti_native(r, work):
    """A native program filmed as the chapter ships it: an `@N` index entry carrying its
    program (effect_review.film's prim path), on the same carrier and board as a bank."""
    import effect_review as R
    import swordart_gif as S
    n = native_entry(r['ability'])
    if n is None:
        raise ValueError('%s : programme natif absent de effects.json' % r['id'])
    sys.path.insert(0, str(R.CAMPAIGN))
    import check_core_boundaries
    check_core_boundaries.descriptor13 = S.duel_board
    binary = R.build_carrier(r['ability'], work)
    ti, peak = R.film(binary, work, 'cmp', r['effect'], r['ability'], min(n['head'], R.CAM_REACH), None, n['once'],
                      max(150, n['ticks'] + 60), prim=n['prim'], ticks=n['ticks'], shape_table=n['program'])
    t0, t1 = R.ti_span(ti, n['ticks'])
    # a program draws a new picture on every engine tick: images = ticks, 30 fps for the light
    return ti[t0:t1 + 1], dict(variant='livré (programme natif)', bytes=n['bytes'], images=n['ticks'], ticks=n['ticks'],
                               head=n['head'], peak=peak and [int(x) for x in peak], args=[], ti_window='ti_span')


def _write_kept(d, kept):
    """EID/images.json: the bank's images (source index, raw bytes, the pool's parts, the
    archive's size) and, a filmed frame, the wash's tick and the image it shows (-1 none):
    what the console needs to drop images and replay the effect without them."""
    if kept:
        (d / 'images.json').write_text(json.dumps(kept))
    else:
        (d / 'images.json').unlink(missing_ok=True)


def img_text(k):
    """The console's ID.img: "archive ticks n frames", the images' raw bytes, their source
    indices, a filmed frame's image (-1 none), its wash tick."""
    j = lambda v: ' '.join(str(x) for x in v)
    return '%d %d %d %d\n%s\n%s\n%s\n%s\n' % (k['archive'], k['ticks'], len(k['raw']), len(k['image']),
                                              j(k['raw']), j(k['src']), j(k['image']), j(k['wash']))


def kept_index(key, rows=None, log=print):
    """images.json for a film made before it existed: the TI side filmed again (same frames),
    only the map kept."""
    rows = rows or catalogue()
    r = next(x for x in rows if x['id'] == key)
    _ti_meta = _ti(r, log)[1]
    _write_kept(film_dir(key), _ti_meta.get('kept'))
    return _ti_meta.get('kept')


def film(key, rows=None, log=print):
    """Both sides of one catalogue asset. PS1: the staged cast filmed in a real Gariland
    battle (seconds, cached raw under EID/ps1raw). TI: the battle-fx carrier on Gariland's
    duel board with the shipped bank (effects.json's own arguments) or a candidate bank (the
    recipe's "normale" export); when the TI side cannot be made (a native program, an export
    or carrier failure) the film keeps the PS1 side and says why. Writes EID/ps1/p*.png,
    EID/ti/t*.png, film.json, the console's files (ps1.fxc, ti.fxa) and a web reel."""
    import shutil
    rows = rows or catalogue()
    r = next(x for x in rows if x['id'] == key)
    if r['effect'] is None or r['ability'] is None or not r['staging']:
        raise ValueError('%s: %s has no effect file or no way to be staged' % (key, r['name']))
    d = film_dir(key)
    d.mkdir(parents=True, exist_ok=True)
    (d / 'error.txt').unlink(missing_ok=True)
    ps, cast_seen, used = _ps1(r, d, log)
    try:
        ti, tmeta = _ti(r, log)
        ti_error = None
    except (Exception, SystemExit) as e:
        ti, tmeta, ti_error = [], dict(variant='aucun', bytes=0, images=0, ticks=0, head=None, peak=None, args=[]), \
            str(e).strip().splitlines()[-1][:200] if str(e).strip() else type(e).__name__
        log('%s TI: %s' % (key, ti_error))
    _write_kept(d, tmeta.pop('kept', None))
    for sub in ('ps1', 'ti'):
        shutil.rmtree(d / sub, ignore_errors=True)
        (d / sub).mkdir()
    for i, im in enumerate(ps):
        im.save(d / 'ps1' / ('p%03d.png' % i))
    for i, im in enumerate(ti):
        im.save(d / 'ti' / ('t%03d.png' % i))
    ticks, images = tmeta['ticks'], tmeta['images']
    meta = dict(id=key, name=r['name'], ability='0x%03x' % r['ability'], effect=r['effect'],
                fps_ti=round(30.0 * images / ticks, 1) if ticks else 0,
                ps1_s=round(len(ps) / PS1_FPS, 2), ti_s=round(len(ti) / TI_FPS, 2),
                ps1_frames=len(ps), ti_frames=len(ti), staging=used,
                cast_seen=cast_seen, ti_error=ti_error, **tmeta)
    (d / 'film.json').write_text(json.dumps(meta, indent=1))
    for f in ('features.json',):
        (d / f).unlink(missing_ok=True)
    encode_console(key)
    reel(key)
    log('%s: PS1 %d images %.2f s%s, TI %s' % (key, len(ps), meta['ps1_s'], '' if cast_seen else ' (CAST NON VU)',
        ti_error or '%d images %.2f s, banque %d o (%s)' % (len(ti), meta['ti_s'], meta['bytes'], meta['variant'])))
    return meta


def todo(rows, keys=None, force=False):
    """The assets a batch films: one per effect file, stageable, not filmed yet."""
    return [r for r in rows if r['duplicate_of'] is None and r['staging'] and r['effect'] is not None
            and (not keys or r['id'] in keys) and (force or not r['film'])]


def batch(keys=None, force=False, retry=False, workers=4, log=print):
    """E2: film every asset, `workers` at a time (each film is its own process: the PS1
    core and the carrier are single-threaded). Resumable: a filmed asset is skipped, a
    failed one too unless retry. Progress in x/studio/effects/batch.json for the page;
    the measured groups are recomputed at the end."""
    import subprocess
    import time
    from concurrent.futures import ThreadPoolExecutor, as_completed
    rows = catalogue()
    jobs = [r['id'] for r in todo(rows, keys, force) if retry or force or not film_error(r['id'])]
    state = dict(started=time.time(), total=len(jobs), done=[], failed={}, current=None, running_ids=[])
    path = OUT / 'batch.json'
    cli = ROOT / 'tools/bin/fft-effects'

    import threading
    lock = threading.Lock()

    def save():
        with lock:                       # four threads: one writer at a time, then a rename
            state['current'] = ', '.join(state['running_ids']) or None
            tmp = path.with_suffix('.tmp')
            tmp.write_text(json.dumps(state))
            tmp.replace(path)

    def one(key):
        state['running_ids'].append(key)
        save()
        p = subprocess.run([sys.executable, str(cli), 'film', key], capture_output=True, text=True)
        out = [l for l in (p.stdout + p.stderr).splitlines() if 'LUT' not in l and 'sub-par' not in l]
        return key, p.returncode, out

    with ThreadPoolExecutor(workers) as ex:
        for f in as_completed([ex.submit(one, k) for k in jobs]):
            key, rc, out = f.result()
            state['running_ids'].remove(key)
            for line in out[-4:] if rc else out:
                log(line)
            if rc:
                msg = (out or ['exit %d' % rc])[-1][:300]
                film_dir(key).mkdir(parents=True, exist_ok=True)
                (film_dir(key) / 'error.txt').write_text(msg + '\n')
                state['failed'][key] = msg
                log('%s: ÉCHEC %s' % (key, msg))
            else:
                state['done'].append(key)
            save()
    state['ended'] = time.time()
    save()
    groups(refresh=True)
    return state


# ---------------------------------------------------------------------------------------
# E2: measured look-alikes. Every asset is filmed by the original engine on the same
# battlefield, cast from the same unit at the same target, so the films compare directly.

GROUP_AT = 0.80              # two effects this close or closer share a group
# The same art played bigger or longer (Ice 2 / Ice 4) is the reuse a bank can serve:
# the silhouette is compared scale-free and its size apart, the colours weigh most.
WEIGHTS = dict(shape=0.30, colour=0.45, size=0.10, length=0.10, rhythm=0.05)


RENDER_MEM = '2G'               # one effect_anim render's ceiling (its own systemd scope)
FEATURE_PIXELS = 1 << 20        # a decoded frame past this is shrunk before it is read
HEAVY_WORKERS = 3               # renders at once: at most HEAVY_WORKERS x RENDER_MEM
RENDER_SECONDS = 240            # past this a render is stopped and kept as failed


def decoded(key, effect=None):
    """The effect alone on black, as the disc's own data draws it (effect_anim.py --render:
    sections 0, 1, 3 and the timeline; generators too), cached under EID/decoded/."""
    import shutil
    import subprocess
    d = film_dir(key) / 'decoded'
    if (d / 'failed').exists():
        return []
    if not (d / 'done').exists():
        if effect is None:
            effect = json.loads((film_dir(key) / 'film.json').read_text())['effect']
        for old in d.glob('f*.png'):            # a render cut short: start it again whole
            old.unlink()
        d.mkdir(parents=True, exist_ok=True)
        # ITS OWN SCOPE AND A MEMORY CEILING (2026-12-20): an effect whose bounds run away
        # renders a canvas that grows without limit, and twice a 20 GB python took the whole
        # Claude app's systemd scope down with it. Over RENDER_MEM only this render dies.
        cmd = [sys.executable, str(TOOLS / 'effect_anim.py'), str(effect), '--render', str(d)]
        if shutil.which('systemd-run'):
            cmd = ['systemd-run', '--user', '--scope', '-q', '-p', 'MemoryMax=' + RENDER_MEM,
                   '-p', 'MemorySwapMax=0'] + cmd
        # A TIME CEILING TOO (2026-12-21): E071-E080 never end (effect_anim loops), and
        # 2 GB is reached only after minutes. Stopped at RENDER_SECONDS, kept as failed
        # like a crash, so a coverage run does not try it again.
        try:
            ok = subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                                timeout=RENDER_SECONDS).returncode == 0
        except subprocess.TimeoutExpired:
            ok = False
        (d / ('done' if ok else 'failed')).write_text('')
        if not ok:
            return []
    return sorted(d.glob('f*.png'))


def features(key, effect=None):
    """What an effect looks like, from its DECODED frames (the effect alone on black, the
    disc's own data: `decoded`), cached EID/features.json. The battle film is no good for
    this: the camera pans and zooms, the dim fades in and out and the status labels come
    up, and all of that read as the effect.
    shape   where it draws, summed over its life, cropped to itself and resampled to 8x8
            (scale-free: the same art drawn bigger is the same shape);
    size    how big that is: its box's share of the 256x240 frame;
    colour  the hue of its pixels (12 bins weighted by saturation) and the light of the
            grey ones (3 bins), weighted by brightness;
    rhythm  how much of it is on screen, frame by frame, resampled to 16 steps;
    length  its duration in seconds (30 fps)."""
    import numpy as np
    from PIL import Image
    f = film_dir(key) / 'features.json'
    if f.exists():
        return json.loads(f.read_text())
    files = decoded(key, effect)
    if len(files) < 2:
        return None
    heat = None
    hue = np.zeros(12, np.float32)
    grey = np.zeros(3, np.float32)
    rhythm = []
    for fn in files:
        im = Image.open(fn).convert('RGB')
        if im.width * im.height > FEATURE_PIXELS:     # a runaway canvas: the shape is scale-free
            im.thumbnail((1024, 1024))
        a = np.asarray(im, dtype=np.float32) / 255.0
        mx = a.max(-1)
        m = mx > 0.12
        heat = m.astype(np.float32) if heat is None else heat + m
        rhythm.append(float(m.mean()))
        if m.any():
            px, v = a[m], mx[m]
            mn = px.min(-1)
            sat = (v - mn) / np.maximum(v, 1e-3)
            r, g, b = px[:, 0], px[:, 1], px[:, 2]
            dv = np.maximum(v - mn, 1e-3)
            h = np.where(v == r, (g - b) / dv % 6, np.where(v == g, (b - r) / dv + 2, (r - g) / dv + 4)) / 6.0
            np.add.at(hue, np.minimum(11, (h * 12).astype(int)), sat * v)
            low = sat < 0.25
            np.add.at(grey, np.minimum(2, (v[low] * 3).astype(int)), v[low])
    hot = heat > heat.max() * 0.05 if heat.max() else heat > 0
    if not hot.any():
        return None
    ys, xs = np.nonzero(hot)
    crop = heat[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    shape = np.asarray(Image.fromarray(crop.astype(np.float32), 'F').resize((8, 8), Image.BILINEAR))
    col = np.concatenate([hue, grey])
    rh = np.interp(np.linspace(0, len(rhythm) - 1, 16), np.arange(len(rhythm)), rhythm)
    out = dict(shape=(shape / max(1e-6, shape.sum())).round(5).ravel().tolist(),
               colour=(col / max(1e-6, col.sum())).round(5).tolist(),
               size=round(float((ys.max() - ys.min() + 1) * (xs.max() - xs.min() + 1)) / heat.size, 4),
               rhythm=(rh / max(1e-6, rh.max())).round(4).tolist(),
               length=round(len(files) / 30.0, 2))
    f.write_text(json.dumps(out))
    return out


def _cos(a, b):
    import numpy as np
    a, b = np.asarray(a), np.asarray(b)
    n = float(np.linalg.norm(a) * np.linalg.norm(b))
    return float(a @ b) / n if n else 0.0


def likeness(fa, fb):
    """0..1, and its four parts: two effects that draw in the same place, the same
    colours, with the same rhythm for as long look alike."""
    ratio = lambda a, b: min(a, b) / max(a, b, 1e-3)
    parts = dict(shape=_cos(fa['shape'], fb['shape']), colour=_cos(fa['colour'], fb['colour']),
                 size=ratio(fa.get('size', 0), fb.get('size', 0)), length=ratio(fa['length'], fb['length']),
                 rhythm=_cos(fa['rhythm'], fb['rhythm']))
    return round(sum(WEIGHTS[k] * v for k, v in parts.items()), 3), {k: round(v, 2) for k, v in parts.items()}


def cluster(ids, score, at=GROUP_AT):
    """Average-link grouping: merge the two closest groups while their mean likeness is
    at least `at`. score: {(a, b): 0..1} both ways."""
    clusters = [[k] for k in ids]
    while True:
        best, pair = at, None
        for i in range(len(clusters)):
            for j in range(i + 1, len(clusters)):
                s = sum(score[a, b] for a in clusters[i] for b in clusters[j]) / (len(clusters[i]) * len(clusters[j]))
                if s >= best:
                    best, pair = s, (i, j)
        if not pair:
            return clusters
        i, j = pair
        clusters[i] += clusters.pop(j)


def groups(refresh=False, rows=None):
    """Plan V3's effects grouped by measured likeness of their decoded frames (average
    link, GROUP_AT; filmed or not: the decoded effect needs no battle), each
    group with a representative: the shipped one, else the smallest TI bank. Also each
    effect's three nearest, and the score of every REUSE proposal. Cached groups.json."""
    path = OUT / 'groups.json'
    if path.exists() and not refresh:
        return json.loads(path.read_text())
    rows = rows or catalogue()
    films = [r for r in rows if r['effect'] is not None and r['duplicate_of'] is None]
    from concurrent.futures import ThreadPoolExecutor

    def feat(r):
        try:
            return r['id'], features(r['id'], r['effect'])
        except (Exception, SystemExit):
            return r['id'], None
    with ThreadPoolExecutor(HEAVY_WORKERS) as ex:  # effect_anim renders: 3-40 s each
        feats = dict(ex.map(feat, films))
    films = [r for r in films if feats[r['id']]]
    ids = [r['id'] for r in films]
    by = {r['id']: r for r in films}
    score, parts = {}, {}
    for i, a in enumerate(ids):
        for b in ids[i + 1:]:
            s, p = likeness(feats[a], feats[b])
            score[a, b] = score[b, a] = s
            parts[a, b] = parts[b, a] = p
    clusters = cluster(ids, score)

    def rank(k):
        r = by[k]
        f = r['film'] or {}
        return (0 if r['shipped'] else 1, 0 if f.get('bytes') else 1, f.get('bytes') or 1 << 30, k)
    out = []
    for c in clusters:
        if len(c) < 2:
            continue
        rep = min(c, key=rank)
        mem = sorted(c, key=lambda k: (k != rep, -score.get((rep, k), 1.0)))
        out.append(dict(rep=rep, label='%s : %s' % (by[rep]['category_label'], by[rep]['name']),
                        members=[dict(id=k, name=by[k]['name'], score=1.0 if k == rep else score[rep, k],
                                      parts=None if k == rep else parts[rep, k]) for k in mem],
                        saving=sum((by[k]['film'] or {}).get('bytes') or RATE for k in c if k != rep)))
    out.sort(key=lambda g: -len(g['members']))
    near = {k: [[o, score[k, o]] for o in sorted((o for o in ids if o != k), key=lambda o: -score[k, o])[:3]] for k in ids}
    names = {r['name']: r['id'] for r in films}
    reuse = {'%s|%s' % (a, b): score.get((names.get(a), names.get(b))) for a, b, _ in REUSE}
    g = dict(threshold=GROUP_AT, weights=WEIGHTS, filmed=len(ids), groups=out, near=near, reuse=reuse)
    path.write_text(json.dumps(g, ensure_ascii=False, indent=1))
    return g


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
    if not ti:                               # no TI side: say why in its place
        blank = Image.new('RGB', (height * 8 // 5, height), (40, 40, 44))
        ImageDraw.Draw(blank).text((8, height // 2 - 6), _ascii('TI : ' + (meta.get('ti_error') or '-'))[:60],
                                   fill=(230, 190, 120))
        ti = [blank]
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
        if not meta.get('cast_seen', True):
            g.text((4, height + 8), 'CAST NOT SEEN: no dim, no motion', fill=(255, 120, 120))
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
    (d / 'ti.fxa').unlink(missing_ok=True)
    if ti:
        (d / 'ti.fxa').write_bytes(fxtiles.encode(ti, 33, at=(28, 21)))


# ---------------------------------------------------------------------------------------
# The console: studio/efx/ on the SD

def _group_text(r):
    g = r.get('group')
    if not g:
        return ''
    if g['rep'] == r['id']:
        return 'représentant de %d effets' % g['size']
    return 'proche de %s (%.2f)' % (g['label'].split(' : ', 1)[-1], g['score'])   # '~' reads as '-' on the console


def _clip(text, n=95):
    return text if len(text) <= n else text[:n - 1].rsplit(', ', 1)[0] + '…'


def size_text(r):
    """The size the console and the web show: '2,7 Ko' (shipped or filmed), 'est. 6 Ko'
    (the plan's rate: no bank yet). A bare '~6000' read as '-6000' on the console."""
    b = r['size'] or (r['film'] or {}).get('bytes')
    if b:
        return ('%.1f Ko' % (b / 1000)).replace('.', ',')
    return 'est. %d Ko' % round(RATE / 1000)


def list_text(rows):
    """studio/efx/list.txt, one asset a line, TAB-separated:
    id, tier, category label, name, size ("2,7 Ko" shipped, else the filmed candidate's,
    else "est. 6 Ko" the plan's rate), kind, film (1/0), plays (comma, up to 95 characters),
    reuse (names, comma), note, measured group, verdict (E3: "garder", "partager E019",
    "+" when it is Claude's proposal, "-" none), open notes (count), the jobs whose skill set
    holds one of its abilities (comma), monster technique (1/0), what its bank could also
    play (E3 coverage: "Ether, Hi-Ether"), the TI light (g/o/r, "-" not filmed)."""
    out = []
    for r in rows:
        v = r.get('verdict')
        vt = '-' if not v else '%s%s%s' % ({'keep': 'garder', 'variant': 'variante', 'share': 'partager',
                                             'drop': 'abandonner'}[v['value']],
                                            ' ' + v.get('share_with', v.get('variant', '')) if v['value'] in
                                            ('share', 'variant') else '', '' if v['state'] == 'approved' else ' +')
        out.append('\t'.join([r['id'], str(r['tier']), r['category_label'], r['name'],
                              size_text(r),
                              r['kind'] or '-', '1' if r['film'] else '0',
                              _clip(', '.join(r['plays'])), ', '.join(x['name'] for x in r['reuse']),
                              (r['film'] or {}).get('variant', '') if r['film'] else r['note'],
                              _group_text(r), vt, str(r.get('notes_open', 0)), _clip(', '.join(r.get('jobs', []))),
                              '1' if r.get('monster') else '0',
                              _clip(', '.join(c['name'] for c in r.get('covers', []))),
                              (r.get('light') or {}).get('color', '-')[0]]))
    return ('\n'.join(out) + '\n').encode('utf-8')


def push_3ds(keys=None, host=None, log=print):
    """The list and the filmed effects to the console: studio/efx/list.txt, ID.fxc, ID.fxa,
    ID.txt (the film's figures; its line 16 the ids most like it, 17 the variants, whose films
    are ID~NAME.fxa), all.txt (every effect of
    the game, the share picker's list). Only what changed (studio/efx/index.txt of shas, tds.push_index)."""
    import tds
    import fxdecide
    host, token = tds.target(host)
    rows = fxdecide.enrich(catalogue())
    import fxcatalog
    import fxai
    recs = fxdecide.all_records()
    fams = fxai.families(recs)
    files = {'list.txt': list_text(rows + fxdecide.forgotten_rows()),
             'all.txt': fxcatalog.all_text(fxcatalog.game_effects(rows=rows))}
    for r in rows:
        if r['film'] and (not keys or r['id'] in keys) and r['duplicate_of'] is None:
            d = film_dir(r['id'])
            if (d / 'ps1.fxc').exists():
                f = r['film']
                vline, vfilms = fxdecide.console_variants(r['id'])
                for name, b in vfilms.items():               # ID~NAME.fxa, a variant's TI film
                    files['%s~%s.fxa' % (r['id'], name)] = b
                import fxlayers                               # ID.lay + ID_L<n>.fxa, the layers
                files.update(fxlayers.console_files(r['id'], r))
                if (d / 'images.json').exists():              # ID.img, the kept images' map
                    files[r['id'] + '.img'] = img_text(json.loads((d / 'images.json').read_text())).encode()
                files[r['id'] + '.fxc'] = (d / 'ps1.fxc').read_bytes()
                if (d / 'ti.fxa').exists():
                    files[r['id'] + '.fxa'] = (d / 'ti.fxa').read_bytes()
                files[r['id'] + '.txt'] = ('%s\n%s\n%d\n%d\n%.1f\n%.2f\n%.2f\n%s\n%s\n%s\n' % (
                    f['name'], f['variant'], f['bytes'], f['images'], f['fps_ti'], f['ps1_s'], f['ti_s'],
                    ' '.join(f['args']), f.get('ti_error') or '',
                    ' · '.join('%s %.2f' % (n['name'], n['score']) for n in r['near']))
                    + fxdecide.console_lines(r) + ' '.join(fxcatalog.similar(r['id'], rows)) + '\n'
                    + vline + '\n' + fxai.console_line(r['id'], recs, fams) + '\n'
                    + fxdecide.ask_state(r['id']) + '\n').encode()
    sent = tds.push_index('studio/efx', files, host, token)[1]
    log('3DS %s: %d files, %d bytes sent' % (host, len(files), sent))
    return sent
