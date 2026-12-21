"""Every effect of the game, not only the plan's (the Effects Studio's point 5, 2026-12-21):
the 384 effect files the disc's abilities play, each with a category, a family and the jobs
that hold it, so the user can pick a share by hand from the whole game, sorted by category,
job or likeness.

The categories are CLAUDE'S PROPOSALS, the user decides (their words: "ce sont des
propositions de Claude, et c'est lui qui décide"). A proposal is computed, never stored:
the plan's own category, else the family of a planned effect (Fire 3 with Fire 2), else
the name rules, else the skill set, else Claude's hand list. The user's choice is stored in
the effect's record (manifest/effects/EID.json, `category` {value, by, at}) and wins.

A category says what the effect looks like on screen, not its rule (CATEGORIES)."""
import re

import fxdecide as D
import fxstudio as F

# Categories beyond the plan's: what the rest of the game draws.
EXTRA = {
    'summon': 'Invocation',
    'song': 'Chant, danse',
    'talk': 'Parole',
    'terrain': 'Géomancie',
    'passive': 'Sans effet visible',
    'other': 'À classer',
}

# Name rules, first match wins (on any of the effect's ability names).
RULES = [
    (r'Fire|Flame|Firaga|Ifrit|Salamander|Lava|Demon Fire|Blow Fire|Melt', 'fire'),
    (r'Ice|Blizzard|Shiva|Frost', 'ice'),
    (r'Bolt|Thunder|Thnder|Spark|Ramuh', 'bolt'),
    (r'Flare|Ultima|Holy|Meteor|Grand Cross|Ulmaguest|Nanoflare|Bahamut', 'light'),
    (r'Cure|Potion|Ether|Elixir|Raise|Revive|Phoenix|Esuna|Regen|Heal|Life|Antidote|Eye Drop|'
     r'Remedy|Echo Grass|Soft|Maiden|Holy Water|Wish|Care', 'heal'),
    (r'Protect|Shell|Wall|Reraise|Haste|Reflect|Quick|Barrier|Float|Spirit|Yell|Cheer|Scream|'
     r'Faith|Brave|PowerUp|LevelUp|Gather Power|Caution', 'buff'),
    (r'Slow|Stop|Demi|Gravi|Quake|Don\'t Move|Don\'t Act|Galaxy', 'time'),
    (r'Bio|Poison|Death|Sleep|Petrify|Paralyze|Silence|Blind|Confuse|Confusion|Frog|Toad|Zombie|'
     r'Berserk|Chicken|Despair|Darkness|Mute|Nightmare|Ruin|Break|Drain|Suck|Ink|Look of|Touch|'
     r'Charm|Allure|Foxbird|Dispel|Virus|Lose Voice|Spell', 'status'),
    (r'Bomb|Destruct|Choco Ball|Choco Meteor|Explosion', 'blast'),
    (r'Fist|Punch|Slash|Kick', 'fist'),
    (r'Steal|Gil|Dash|Throw|Ball$|Tame', 'skill'),
]

# Skill set -> category, when no name rule matched.
SETS = {
    'Summon Magic': 'summon', 'Sing': 'song', 'Dance': 'song', 'Talk Skill': 'talk',
    'Elemental': 'terrain', 'Draw Out': 'sword', 'Limit': 'sword', 'Holy Sword': 'sword',
    'Mighty Sword': 'sword', 'Dark Sword': 'sword', 'Truth': 'light', 'Un-truth': 'light',
    'Steal': 'skill', 'Throw': 'skill', 'Dragon': 'skill', 'Item': 'heal', 'Punch Art': 'fist',
    'monstre': 'monster', 'Math Skill': 'heal',
}

# Claude's hand list (2026-12-21) for what the rules read wrong or not at all.
HAND = {
    'E001': 'heal',                 # Cure, also Math Skill's names (CT, Level...)
    'E063': 'summon', 'E065': 'summon', 'E066': 'summon', 'E067': 'summon', 'E071': 'summon',
    'E074': 'summon', 'E078': 'summon',                     # the summons, not their element
    'E099': 'fist', 'E100': 'fist',                         # Secret Fist, Stigma Magic
    'E111': 'talk', 'E117': 'status',                       # Invitation; Death Sentence (the plan's)
    'E121': 'terrain', 'E122': 'terrain', 'E125': 'terrain', 'E127': 'terrain', 'E130': 'terrain',
    'E132': 'terrain',                                      # Geomancy keeps its own look
    'E179': 'light', 'E180': 'light', 'E181': 'light', 'E182': 'light',   # Truth without its set
    'E189': 'status', 'E190': 'status', 'E191': 'status', 'E193': 'status', 'E194': 'status',
    'E195': 'status', 'E196': 'status', 'E197': 'status', 'E198': 'status', 'E200': 'status',
    'E201': 'status', 'E202': 'status', 'E203': 'status',  # the Bracelet / Ruin family of statuses
    'E228': 'light', 'E229': 'time', 'E245': 'time',        # Melt, Tornado, Return 2
    'E246': 'monster',                                      # Shock! (the plan's)
    'E255': 'sword', 'E256': 'sword', 'E257': 'sword', 'E258': 'sword',   # Limit
    'E285': 'skill',                                        # Ball
    'E314': 'status',                                       # Holy Bracelet
    'E323': 'monster', 'E325': 'monster', 'E332': 'monster', 'E333': 'blast', 'E339': 'status',
    'E340': 'status', 'E343': 'monster', 'E345': 'monster', 'E346': 'monster', 'E354': 'status',
    'E357': 'monster', 'E358': 'status', 'E360': 'monster', 'E361': 'monster', 'E362': 'status',
    'E363': 'monster', 'E364': 'monster', 'E365': 'heal', 'E366': 'monster', 'E372': 'monster',
    'E373': 'time', 'E376': 'monster', 'E377': 'status', 'E378': 'status', 'E379': 'status',
    'E381': 'monster', 'E382': 'status', 'E383': 'monster', 'E384': 'light', 'E385': 'light',
    'E391': 'monster', 'E392': 'status', 'E395': 'status',
    'E398': 'heal', 'E399': 'status', 'E401': 'status', 'E402': 'status', 'E403': 'monster',
    'E407': 'status', 'E408': 'light', 'E409': 'light', 'E410': 'light', 'E411': 'time',
    'E412': 'status', 'E413': 'monster',
    'E050': 'status', 'E053': 'status', 'E056': 'status',  # Aspel, Innocent, Berserk
    'E128': 'terrain', 'E178': 'light', 'E184': 'light',    # Quicksand; Truth's Asura
    'E242': 'light', 'E247': 'sword', 'E270': 'heal',       # All-ultima, Braver, Holy Water
}

PASSIVE_FROM = 450               # the support/movement abilities: no effect drawn


def labels():
    """{key: label} for every category, the plan's first."""
    out = {k: v[0] for k, v in F.CATEGORIES.items()}
    out.update(EXTRA)
    return out


def family(name):
    """"Fire 3" -> Fire, "Hi-Potion" -> Potion, "Asura Back" -> Asura."""
    n = re.sub(r'^(Hi-|X-)', '', name)
    n = re.sub(r'( \d+| Back|back|2)$', '', n).strip()
    return n or name


def _rule(names):
    for rx, cat in RULES:
        if any(re.search(rx, n) for n in names):
            return cat
    return None


def propose(eid, names, sets, planned, families):
    """(category, why) Claude proposes for one effect."""
    if eid in planned:
        return planned[eid], 'catégorie du plan'
    for n in names:
        if family(n) in families:
            return families[family(n)], 'même famille que %s' % family(n)
    if int(eid[1:]) >= PASSIVE_FROM or eid == 'E000':
        return 'passive', 'aptitude de soutien ou de déplacement'
    if eid in HAND:
        return HAND[eid], 'liste de Claude'
    c = _rule(names)
    if c:
        return c, "d'après le nom"
    for s in sets:
        if s in SETS:
            return SETS[s], "d'après le jeu d'aptitudes %s" % s
    return 'other', 'rien de sûr'


def game_effects(t=None, rows=None):
    """Every effect an ability plays: [{id, effect, abilities, sets, jobs, family, category,
    category_by (claude|user), why, planned, filmed, light}], sorted by id."""
    t = t or F.disc_tables()
    rows = rows if rows is not None else F.catalogue()
    setof = {}
    for a, (si, _) in t['staging'].items():
        setof[int(a)] = t['sets'][si] if si < len(t['sets']) else ''
    for a in t['monster']:
        setof.setdefault(int(a), 'monstre')
    by_effect = {}
    for a, e in enumerate(t['effect']):
        if e is None or e < 0 or e == 0xffff or a >= len(t['names']) or not t['names'][a]:
            continue
        by_effect.setdefault(e, []).append(a)
    planned = {r['id']: r['category'] for r in rows if r.get('effect') is not None}
    plan_row = {r['id']: r for r in rows}
    families = {}
    for r in rows:
        for n in r.get('plays') or [r['name']]:
            families.setdefault(family(n), r['category'])
    recs = D.all_records()
    import fxai
    fams = fxai.families(recs)
    out = []
    for e in sorted(by_effect):
        eid = 'E%03d' % e
        names = [t['names'][a] for a in by_effect[e]]
        sets = sorted({setof.get(a, '') for a in by_effect[e]} - {''})
        jobs = sorted({j for a in by_effect[e] for j in t['jobs'].get(str(a), [])})
        cat, why = propose(eid, names, sets, planned, families)
        mine = (recs.get(eid) or {}).get('category')
        r = plan_row.get(eid)
        ai = fxai.view(recs.get(eid))
        if ai:                       # Claude's look (fxai): the family with its head and size
            f = fams.get(ai['family']['id']) or dict(head=eid, members=[eid])
            ai = dict(family=ai['family']['id'], head=f['head'], members=len(f['members']),
                      confidence=ai['family']['confidence'], summary=ai['summary'], shape=ai['shape'],
                      motion=ai['motion'], element=ai['element'], scale=ai['scale'],
                      state=ai.get('state', 'proposed'))
        out.append(dict(id=eid, ai=ai, effect=e, abilities=names, sets=sets, jobs=jobs, family=family(names[0]),
                        category=mine['value'] if mine else cat, category_by='user' if mine else 'claude',
                        proposed=cat, why=why, planned=eid in planned,
                        filmed=bool(r and r.get('film')), light=(r or {}).get('light')))
    return out


def set_category(eid, value, by='user'):
    """The user's category for one effect (any key of labels()); 'claude' clears it back to
    the proposal."""
    rec = D.load(eid)
    prev = rec.get('category')
    if value == 'claude':
        rec.pop('category', None)
    else:
        if value not in labels():
            raise ValueError('catégorie inconnue %r' % value)
        rec['category'] = dict(value=value, by=by, at=D._now())
    D.save(rec)
    if by == 'user':
        import ledger
        ledger.safe(ledger.write, 'effects', eid, 'category', 'decide', dict(value=value),
                    previous=dict(value=prev['value'], state='approved', author=prev['by']) if prev else None)
    return rec.get('category')


def summary(effects):
    """{category: {n, user}} for the CLI and the web."""
    out = {}
    for x in effects:
        s = out.setdefault(x['category'], dict(n=0, user=0))
        s['n'] += 1
        s['user'] += x['category_by'] == 'user'
    return out


def similar(eid, rows=None, top=18):
    """The effects most like EID, best first: the unplanned ones whose coverage names its bank
    (coverage.json, the decoded likeness) and the planned ones measured near it."""
    import json
    rows = rows if rows is not None else F.catalogue()
    scored = {}
    p = F.OUT / 'coverage.json'
    if p.exists():
        for x in json.loads(p.read_text())['effects']:
            for s in x['suggest']:
                if s['id'] == eid:
                    scored[x['id']] = max(scored.get(x['id'], 0), s['score'])
                elif x['id'] == eid:
                    scored[s['id']] = max(scored.get(s['id'], 0), s['score'])
    # Claude's family first (fxai): its members, the head before the rest, above any measure
    import fxai
    recs = D.all_records()
    me = fxai.view(recs.get(eid))
    if me:
        f = fxai.families(recs).get(me['family']['id']) or dict(members=[])
        for k, m in enumerate(f['members']):
            scored[m] = 10.0 - k / 100.0
    r = next((r for r in rows if r['id'] == eid), None)
    for n in (r or {}).get('near') or []:
        scored[n['id']] = max(scored.get(n['id'], 0), n['score'])
    scored.pop(eid, None)
    return [k for k, _ in sorted(scored.items(), key=lambda kv: -kv[1])][:top]


def all_text(effects):
    """studio/efx/all.txt for the console's share picker, one effect a line, TAB-separated:
    id, name (its first ability), category key, category label, jobs (comma), family,
    planned (1/0), TI light (g/o/r, '-'), Claude's family (fxai, '' none), head of it (1/0)."""
    lab = labels()
    out = []
    for x in effects:
        out.append('\t'.join([x['id'], x['abilities'][0][:30], x['category'], lab[x['category']],
                              ', '.join(x['jobs'])[:60], x['family'][:30], '1' if x['planned'] else '0',
                              (x.get('light') or {}).get('color', '-')[0],
                              ((x.get('ai') or {}).get('family') or '')[:30],
                              '1' if (x.get('ai') or {}).get('head') == x['id'] else '0']))
    return ('\n'.join(out) + '\n').encode('utf-8')


def share_pick(eid, other, by='user', t=None, rows=None):
    """The user picked OTHER in EID's share list: which effect plays which bank. A planned
    effect keeps its own bank and lends it (Fire 2 picks Fire: Fire is played by Fire 2's
    bank); otherwise EID is the one played by OTHER's. Returns (played, bank)."""
    rows = rows if rows is not None else F.catalogue()
    planned = {r['id'] for r in rows if r.get('effect') is not None}
    played, bank = (other, eid) if eid in planned and other not in planned else (eid, other)
    D.decide(played, 'share', by, share_with=bank)
    return played, bank
