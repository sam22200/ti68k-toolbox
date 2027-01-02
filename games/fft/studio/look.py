"""The TI look of any map, from the disc, with the knobs the Studio turns (STUDIO_PLAN P2
"The TI look"): which grey each pixel gets, which relief edges are drawn, and the numbers
that judge the result.

It is the shipped recipe made a function, not a new one:
  - 'c2' is Gariland's bank (isometric_style.prepare_iso + campaign_scenery): four greys by
    the percentiles 25/55/82 of view 0's luminance, pulled towards the middle threshold by
    `contrast` 0.65, water kept at the plain thresholds, then the visibility-tested
    geometric ledges (black on light faces, white on dark ones), white around the map;
  - 'c2-light' is c2 whose ledges turn white wherever the face allows it, 'flat' is c2
    without ledges;
  - 'bank' is a shipped map's bank as it is, decoded: Orbonne's opening recipe
    (opening_assets: per-view 1/50/96 greys, Gariland's floors borrowed, clamped water) is
    bespoke, so it is shown as shipped rather than imitated.
`test_look.py` proves 'c2' reproduces Gariland's four banks pixel for pixel and their
depth byte for byte; the knobs then move away from it on purpose:
  - contrast: the thresholds' spread around the middle one (lower = harder greys);
  - brightness: every threshold moved by that many quarters of the 25-82 spread
    (positive = lighter);
  - offsets: {palette: steps} after quantising, a material made lighter (-) or darker (+),
    which is what a "la pierre est trop blanche" note becomes;
  - shadow: the walls' black threshold alone, 15 points of their black share a step (-2..2,
    + = lighter; the C2 ledge lines stay black, so a third step would change nothing): walls turned from the light (Mandalia's +x walls) stop reading as solid black;
  - colour: the source's saturation folded into the grey before quantising (-2..2): +
    darkens the vivid colours and lightens the pale ones by up to a quarter of the 25-82
    spread a step, so two materials of one brightness but different saturation (Dorter's
    brown wood and pale plaster) split; it moves along contrast where brightness and
    saturation go together (Dorter -0.80), measured before it was added (user 2026-12-09);
  - outline: the C2 direction's 1 px white silhouette around the decor cards (shrubs,
    cacti, foliage: extract.card_polygons), outside them and only over what lies behind;
    unset, on for a map not shipped and off for a shipped bank approved without it
    (Gariland's bushes wait for the user's OK, 2026-12-09);
  - matter: the materials pulled apart before quantising (0-1, steps of a quarter): FFT
    paints doors, windows, timber frames and drapes into each tile's texture, and each
    palette holds its materials as ramps of one hue (wood, plaster, slate, grass), so a
    texel's material is its palette and hue group (ramps()). Two materials that touch and
    would take one grey are pushed apart (materials(): their mean luminances repelled,
    map-wide so the four views agree) and the grain inside a material is calmed by half
    at 1: doors and roofs stop melting into the walls (user 2026-12-09);
  - crisp: each TI pixel's luminance moved towards the commonest of its source samples
    (0-1): the texture's flat areas kept instead of the mean's grey mush;
  - light: a light from one side (-2..2, + = from the left, a quarter of the 25-82 spread
    a step): our PS1 render has no lighting, only the palettes' colours, so walls facing
    left and right lighten and darken in opposite ways and split without the ledges;
  - seams: a line one grey darker on the darker side of every border between two
    materials (regions of four pixels or more), where a grey step alone does not show it:
    0 off, 1 everywhere, 2 on the water tiles only (the default: user 2026-12-10, the
    water always reads better with them), 3 the water's all and the others' at 50 % (one
    seam pixel in two, a checkerboard of the canvas: (row + column) even);
  - features: the doors, windows and timber found on the walls (_wall_features), the
    vertical content the playable-surface data never names, each named once for the four
    views (elements(): P1.., F1.., C1..) and drawn by its treatment: 0 off, 1 contour (the
    rip kept, its edge black and a white ring around it, as the sprites' outline), 2 fill
    (a door black, a window dark grey in a white frame, timber black on a light wall),
    3 dark and 4 light (one grey darker or lighter), 5 contrast (its greys pushed to white
    or black); the knob is every element's treatment, `elements` {name: treatment} one
    element's own (P3) or a whole kind's (P: every door) (user 2026-12-09);
  - volumes: the scene's own 3D read where the greys lose it (0 off, 1 silhouettes, 2 and
    folds): two neighbouring pixels whose surfaces are a tile or more apart in depth (a roof
    before the street below), or at an angle (two walls' corner, a rock's facets), but took
    one grey get a 1 px line on the farther one, black on light and white on dark as the
    ledges; only there, so the picture is not a colouring book, and on every map with no
    setting of its own (_breaks, _volumes; St. Murond, Mandalia, Gariland: +18 to +170
    archive bytes a view, no depth byte; user 2026-12-10);
  - edge: the map's outer edge is one solid line, never dotted (user 2026-12-25, then the front
    sides 2026-12-27, _border), and has none where the border tile is water, whose surface
    runs to the picture's end; 1: the line there too;
  - fold: how far a fold's line moves from the grey it fused into (1 or 2 greys, 3 full:
    black on light, white on dark, as a silhouette's); a map of many facets (Mandalia's
    rocks) keeps its volume with softer folds (user 2026-12-10);
  - rim: a black rim of that many TI pixels around the terrain (0-4; props such as trees
    get none), on the background only; unset, RIM_NO_UNDERSIDE (2) on a map without its
    underside and none otherwise:
    a map without its underside stops floating on the white, and the rim costs no depth
    byte (it is outside the coverage) and no terrain pixel.

The renders are the expensive part (seconds a view); they are cached by map, view and
polygon set, so turning a knob costs a quantisation and the ledges only.
"""
import hashlib
import json
import re
import threading

import numpy as np

import mapstudio as ms
extract = ms.extract

STYLES = ('c2', 'c2-light', 'flat', 'bank')
SEAMS = ('off', 'all', 'water', 'water-half')   # the seams knob: none, every material border, the water's
SEAMS_FR = ('sans', 'partout', 'eau uniquement', 'eau + autres 50 %')   # only, the water's + half the others
DEFAULT = dict(style='c2', percentiles=[25, 55, 82], contrast=.65, brightness=0.0, offsets={}, rim=None, shadow=0.0, colour=0.0,
               outline=None, matter=0.0, crisp=0.0, light=0.0, seams=3, features=0, elements={}, volumes=2, fold=3,   # volumes: + plis by default (user 2026-12-10)
               relight=.5,       # the walls' lighting equalised by facing, half way (user 2026-12-10, Murond)
               relight_view=-1,  # -1 by facing; 0-3: every view's left/right walls lit as that view's (user 2026-12-10)
               views={},         # per view, its own lighting: {'2': {relight, relight_view}} (user 2026-12-11)
               under=3,          # the underside's grey, whatever its colours: 3 black (user 2026-12-11)
               thresholds=0,     # 0 the grey thresholds over the whole geometry, 1 without the underside (2026-12-22)
               unify=0.0,        # each material's tone in a view moved towards its four views' (user 2026-12-22)
               blocks=0,         # natural ground in blocks of colour: blur radius 1-3 + a majority pass (user 2026-12-22)
               trees=0,          # 1: each tree material one grey (user 2026-12-22: « jamais noir et blanc »)
               edge=0)           # the map's outer edge: 0 a solid line, none beside water (user 2026-12-27), 1 the line everywhere
EDGE_FR = ('sans trait côté eau', 'trait partout')   # the edge knob
THRESH_FR = ('géométrie entière', 'sans le dessous')   # the thresholds knob
BLOCKS_MAX = 3
BLOCKS_FR = ('non', 'fins', 'moyens', 'larges')   # blocks: off, blur radius 1, 2, 3
# The tile surfaces (decompilation map.h MAP_SURFACE_*) whose texture is ground or foliage,
# not masonry: the blocks knob calms their grain (user 2026-12-22: « le sol et le feuillage
# en blocs de couleur regroupés, comme le désert »); paving, roofs, wood and walls keep theirs.
NATURAL = (0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x0c, 0x1a, 0x27, 0x2b)
TREE = 0x1e                             # the trees knob's tiles
UNDER_FR = ('absent', 'gris clair', 'gris foncé', 'noir')   # under: 0 the background's white .. 3 black
RIM_NO_UNDERSIDE = extract.RIM_NO_UNDERSIDE   # 2 px around a map without its underside
WATER = ms.WATER                        # every wet surface (extract.STILL_WATER + FALLS)
_mem = {}
_mem_lock = threading.Lock()


def normal(params):
    """A full parameter set from a partial one (a decision may hold only what it changes)."""
    p = dict(DEFAULT, offsets={}, elements={}, views={})
    for k, v in (params or {}).items():
        if k not in DEFAULT:
            raise ValueError('look: unknown knob %r (one of %s)' % (k, ', '.join(DEFAULT)))
        p[k] = v
    if p['style'] not in STYLES:
        raise ValueError('look: style %r not in %s' % (p['style'], STYLES))
    p['contrast'] = float(p['contrast'])
    p['brightness'] = float(p['brightness'])
    p['shadow'] = float(p['shadow'])
    p['colour'] = float(p['colour'])
    p['matter'] = float(p['matter'])
    p['crisp'] = float(p['crisp'])
    p['light'] = float(p['light'])
    p['relight'] = float(p['relight'])
    if not 0 <= p['relight'] <= 1:
        raise ValueError('look: relight %g outside 0..1' % p['relight'])
    p['relight_view'] = int(p['relight_view'])
    if not -1 <= p['relight_view'] <= 3:
        raise ValueError('look: relight_view %r: -1 by facing, or the master view 0-3' % p['relight_view'])
    vw = {}
    for r, v in sorted((p['views'] or {}).items()):   # a view's own lighting, the others the look's
        if str(r) not in ('0', '1', '2', '3') or not isinstance(v, dict) or set(v) - {'relight', 'relight_view'}:
            raise ValueError('look: views %r: {"0".."3": {relight, relight_view}}' % (p['views'],))
        o = dict(relight=float(v.get('relight', p['relight'])), relight_view=int(v.get('relight_view', p['relight_view'])))
        if not 0 <= o['relight'] <= 1 or not -1 <= o['relight_view'] <= 3:
            raise ValueError('look: views[%s] %r: relight 0..1, relight_view -1..3' % (r, v))
        vw[str(r)] = o
    p['views'] = vw
    p['under'] = int(p['under'])
    if not 0 <= p['under'] <= 3:
        raise ValueError('look: under %r: the underside grey, 0 absent (white) .. 3 black' % p['under'])
    p['thresholds'] = int(p['thresholds'])
    if p['thresholds'] not in (0, 1):
        raise ValueError('look: thresholds %r: 0 the whole geometry, 1 without the underside' % p['thresholds'])
    p['unify'] = float(p['unify'])
    if not 0 <= p['unify'] <= 1:
        raise ValueError('look: unify %g outside 0..1' % p['unify'])
    p['blocks'] = int(p['blocks'])
    if not 0 <= p['blocks'] <= BLOCKS_MAX:
        raise ValueError('look: blocks %r: 0 off, 1-%d the blur radius on natural ground' % (p['blocks'], BLOCKS_MAX))
    p['trees'] = int(bool(p['trees']))
    p['edge'] = int(p['edge'])
    if p['edge'] not in (0, 1):
        raise ValueError('look: edge %r: 0 no line beside water, 1 a line everywhere' % p['edge'])
    p['seams'] = int(p['seams'])
    if not 0 <= p['seams'] < len(SEAMS):
        raise ValueError('look: seams %r: 0 off, 1 everywhere, 2 on the water, 3 the water and half the others' % p['seams'])
    p['features'] = int(p['features'])
    p['volumes'] = int(p['volumes'])
    if not 0 <= p['volumes'] < len(VOLUMES):
        raise ValueError('look: volumes %r: 0 off, 1 silhouettes, 2 silhouettes and folds' % p['volumes'])
    p['fold'] = int(p['fold'])
    if not 1 <= p['fold'] <= 3:
        raise ValueError('look: fold %r: 1 or 2 greys, 3 full' % p['fold'])
    if not 0 <= p['features'] < len(TREATMENTS):
        raise ValueError('look: features %r: an index of %s' % (p['features'], ', '.join(TREATMENTS)))
    import re
    el = {}
    for n, t in (p['elements'] or {}).items():
        if not re.fullmatch(r'[%s]([1-9][0-9]{0,3})?' % KINDS, str(n)) or t not in TREATMENTS:
            raise ValueError('look: element %r=%r (a name such as P1, F2, C3, or P, F, C for all of a kind, and one of %s)'
                             % (n, t, ', '.join(TREATMENTS)))
        el[str(n)] = t
    p['elements'] = dict(sorted(el.items(), key=lambda kv: (KINDS.index(kv[0][0]), int(kv[0][1:] or 0))))
    if not 0 <= p['crisp'] <= 1:
        raise ValueError('look: crisp %g outside 0..1' % p['crisp'])
    if not -2 <= p['light'] <= 2:
        raise ValueError('look: light %+g outside -2..2' % p['light'])
    if not 0 <= p['matter'] <= 1:
        raise ValueError('look: matter %g outside 0..1' % p['matter'])
    if not -2 <= p['colour'] <= 2:
        raise ValueError('look: colour %+g outside -2..2' % p['colour'])
    if not -2 <= p['shadow'] <= 2:
        raise ValueError('look: shadow %+g outside -2..2' % p['shadow'])
    p['percentiles'] = [float(x) for x in p['percentiles']]
    if not (len(p['percentiles']) == 3 and 0 <= p['percentiles'][0] < p['percentiles'][1]
            < p['percentiles'][2] <= 100):
        raise ValueError('look: percentiles must be three increasing values in 0..100')
    if not .05 <= p['contrast'] <= 2:
        raise ValueError('look: contrast %.2f outside 0.05..2' % p['contrast'])
    p['offsets'] = {str(int(k)): int(v) for k, v in p['offsets'].items() if int(v)}
    if p['outline'] is not None:
        p['outline'] = int(bool(p['outline']))
    if p['rim'] is not None:
        p['rim'] = int(p['rim'])
        if not 0 <= p['rim'] <= 4:
            raise ValueError('look: rim %d outside 0..4' % p['rim'])
    return p


def outline_on(m, p):
    """The decor's white silhouette in force: the look's own, else on (user 2026-12-10:
    "contour décor, ce sera toujours oui", the shipped maps too)."""
    return bool(p['outline']) if p['outline'] is not None else True


def rim_px(m, p):
    """The rim in force: the look's own when it sets one (0 = none), else RIM_NO_UNDERSIDE
    on a map whose underside is dropped and none on a map that keeps it."""
    if p['rim'] is not None:
        return p['rim']
    return RIM_NO_UNDERSIDE if extract.DROP_UNDERSIDE and extract.decision(m, 'underside') != 'keep' else 0


STEPS = {'brightness+': ('brightness', 1.0), 'brightness-': ('brightness', -1.0),
         'contrast+': ('contrast', -.1), 'contrast-': ('contrast', .1),   # more contrast = harder greys
         'shadow+': ('shadow', 1.0), 'shadow-': ('shadow', -1.0),        # + lighter shadows
         'colour+': ('colour', 1.0), 'colour-': ('colour', -1.0),        # + colours split more
         'matter+': ('matter', .25), 'matter-': ('matter', -.25),        # + materials split more
         'crisp+': ('crisp', .25), 'crisp-': ('crisp', -.25),            # + flatter textures
         'light+': ('light', 1.0), 'light-': ('light', -1.0),            # + light from the left
         'relight+': ('relight', .25), 'relight-': ('relight', -.25)}    # + the walls' facings evened out


def step(m, what, author='user'):
    """One step of a knob from a button (the 3DS Look page, its d-pad): 'brightness+' / '-'
    (a quarter of the spread), 'contrast+' / '-' (0.1, more = harder greys), 'shadow+' / '-'
    (the walls' black threshold alone, + = lighter shadows), 'colour+' / '-' (the source's
    saturation folded in, + = vivid darker and pale lighter), 'matter+' / '-' (a quarter:
    the materials pulled apart), 'style=NAME', 'reset' (the
    map's starting look: C2, Orbonne's bank).
    Several steps comma-separated ('contrast+,contrast+,brightness-': the console groups
    the taps of a second, user 2026-12-09) are one decision: one render, one undo.
    'pick=N' takes the map's proposed look N whole (`propose`: Claude's top looks).
    Saved as the map's look decision (undoable like any other); returns the new look."""
    cur = normal(ms.decision(m, 'look'))
    labels = []
    for w in what.split(','):
        if w == 'reset':                      # every knob back to the map's starting look
            cur = normal(ms.seeded(m)['decisions']['look']['value'])
            labels.append('tout par défaut')
        elif w.startswith('pick=') and w[5:].isdigit() and int(w[5:]) < len(ms.record(m).get('looks', [])):
            alt = ms.record(m)['looks'][int(w[5:])]
            cur = normal(alt['params'])
            labels.append('look proposé « %s »' % alt['name'])
        elif w.startswith('outline='):        # the decor's white silhouette: on, off, auto
            v = w.split('=', 1)[1]
            cur['outline'] = dict(on=1, off=0, auto=None)[v]
            labels.append('contour décor ' + dict(on='oui', off='non', auto='auto')[v])
        elif w.split('=')[0] == 'seams' and w.split('=')[-1] in SEAMS + ('on',):
            v = w.split('=')[-1]
            cur['seams'] = 1 if v == 'on' else SEAMS.index(v)
            labels.append('traits ' + SEAMS_FR[cur['seams']])
        elif w.split('=')[0] == 'features' and w.split('=')[-1] in ('on',) + TREATMENTS:
            v = w.split('=')[-1]
            cur['features'] = 1 if v == 'on' else TREATMENTS.index(v)
            labels.append('éléments ' + TREAT_FR[cur['features']])
        elif w.split('=')[0] == 'volumes' and w.split('=')[-1] in VOLUMES:
            cur['volumes'] = VOLUMES.index(w.split('=')[-1])
            labels.append('volumes ' + VOLUMES_FR[cur['volumes']])
        elif w.split('=')[0] == 'fold' and w.split('=')[-1] in ('1', '2', '3'):
            cur['fold'] = int(w.split('=')[-1])
            labels.append('plis ' + FOLD_FR[cur['fold']])
        elif w.startswith('el:') and '=' in w:      # one element's treatment: el:P3=fill, el:P3=auto
            n, v = w[3:].split('=')
            el = dict(cur['elements'])
            if v == 'auto':
                el.pop(n, None)
            else:
                el[n] = v
            cur['elements'] = el
            labels.append('%s %s' % (n, 'auto' if v == 'auto' else TREAT_FR[TREATMENTS.index(v)]))
        elif w in ('edge=0', 'edge=1'):       # the outer edge's line beside water
            cur['edge'] = int(w[-1])
            labels.append('bord : ' + EDGE_FR[cur['edge']])
        elif re.fullmatch(r'under=[0-3]', w):   # the underside's grey (user 2026-12-11: black)
            cur['under'] = int(w[6])
            labels.append('dessous ' + UNDER_FR[cur['under']])
        elif re.fullmatch(r'(relight@[0-3][+-]|master@[0-3]=(-1|[0-3])|common@[0-3])', w):
            r = w.split('@')[1][0]           # one view's own lighting (user 2026-12-11), from the look's
            vw = dict(cur['views'])
            o = dict(vw.get(r) or dict(relight=cur['relight'], relight_view=cur['relight_view']))
            if w.startswith('common'):
                vw.pop(r, None)
                labels.append('vue %s : éclairage commun' % r)
            else:
                if w.startswith('master'):
                    o['relight_view'] = int(w.split('=')[1])
                    labels.append('vue %s : éclairage %s' % (r, RELIGHT_VIEW_FR(o['relight_view'])))
                else:
                    o['relight'] = round(max(0.0, min(1.0, o['relight'] + (.25 if w[-1] == '+' else -.25))), 2)
                    labels.append('vue %s : éclairage %s' % (r, w[-1]))
                vw[r] = o
            cur['views'] = vw
        elif w.split('=')[0] == 'master' and w.split('=')[-1] in ('-1', '0', '1', '2', '3'):
            cur['relight_view'] = int(w.split('=')[-1])
            labels.append('éclairage ' + RELIGHT_VIEW_FR(cur['relight_view']))
        elif w.startswith('style='):
            cur['style'] = w.split('=', 1)[1]
            labels.append('style ' + cur['style'])
        elif w in STEPS:
            k, d = STEPS[w]
            lo, hi = dict(brightness=(-4.0, 4.0), contrast=(.2, 1.5), shadow=(-2.0, 2.0), colour=(-2.0, 2.0),
                          matter=(0.0, 1.0), crisp=(0.0, 1.0), light=(-2.0, 2.0), relight=(0.0, 1.0))[k]
            cur[k] = round(max(lo, min(hi, cur[k] + d)), 2)
            labels.append('%s %s' % (dict(brightness='luminosité', contrast='contraste', shadow='ombres',
                                          colour='couleurs', matter='matières', crisp='aplats',
                                          light='lumière', relight='éclairage')[k], w[-1]))
        else:
            raise ValueError('look step %r: brightness+/-, contrast+/-, shadow+/-, colour+/-, matter+/-, crisp+/-, light+/-, relight+/-, master=-1|0..3, relight@R+/-, master@R=-1|0..3, common@R, seams=off|all|water|water-half, volumes=off|sil|folds, fold=1|2|3, features=TREATMENT, el:P3|P=TREATMENT|auto, style=NAME, '
                             'outline=on|off|auto, pick=N, reset' % w)
        cur = normal(cur)
    ms.decide(m, 'look', cur, author, note='3DS : ' + ', '.join(labels))
    return cur


def propose(m, looks, author='claude'):
    """Looks proposed side by side for the user to pick (Claude's top looks, the
    "baguette magique"): [{name, params, note}] kept in the record's `looks`, shown in the
    web client's Look tab and on the console's Look ▸ Proposés page, each previewed there
    and taken whole by a pick (`step 'pick=N'`, the user's decision). An empty list
    clears them. Returns the list kept.

    The plain C2 is always the last choice (user 2026-12-10): at most three of Claude's
    looks, then "C2 de base" unless one of them already is it (the console shows four)."""
    out = []
    for i, x in enumerate(looks):
        out.append(dict(name=str(x['name'])[:40], params={k: v for k, v in normal(x['params']).items() if v != DEFAULT[k]},
                        note=str(x.get('note', ''))[:110], author=author))
    base = [x for x in out if normal(x['params']) == normal({})]
    if author != 'user':                  # Claude's looks ordered by the user's past choices (studio/ledger.py)
        import ledger
        out = ledger.safe(ledger.rank_looks, m, out) or out
    out = [x for x in out if x not in base][:4 - (1 if out else 0)] + base[:1]
    if out and not base:
        out.append(dict(name='C2 de base', params={k: v for k, v in normal({}).items() if v != DEFAULT[k]},
                        note='le C2 par défaut, toujours proposé', author=author))
    with ms._lock:
        rec = ms.record(m)
        rec['looks'] = out
        ms.save(rec)
    ms.event('looks', map=m, author=author, names=[x['name'] for x in out])
    if out and author != 'user':
        ms.ask_done(m, 'looks', author=author)
    return out


def current_name(m, rec=None):
    """The proposed look the map's look decision is, by name (user 2026-12-10: "rappeler
    quelque part qu'on est en mode C2 + volumes, herbe foncée"): None when the look in force
    is none of them (tuned by hand, or no looks proposed)."""
    rec = rec or ms.record(m)
    cur = key(rec['decisions'].get('look', {}).get('value') or {})
    return next((x['name'] for x in rec.get('looks', []) if key(x['params']) == cur), None)

def describe(p, m=None):
    """A look in one short line (the console's Look page); with the map, the rim in force."""
    p = normal(p)
    r = rim_px(m, p) if m is not None else p['rim']
    o = outline_on(m, p) if m is not None else p['outline']
    return '%s · contraste %.2f · luminosité %+g%s%s%s%s%s%s%s' % (p['style'], p['contrast'], p['brightness'],
                                                        ' · ombres %+g' % p['shadow'] if p['shadow'] else '',
                                                        ' · couleurs %+g' % p['colour'] if p['colour'] else '',
                                                        ' · matières %g' % p['matter'] if p['matter'] else '',
                                                        ''.join(t for t, on in ((' · aplats %g' % p['crisp'], p['crisp']),
                                                                                (' · lumière %+g' % p['light'], p['light']),
                                                                                (' · éclairage %s' % RELIGHT_FR(p['relight']), p['relight'] != DEFAULT['relight']),
                                                                                (' · éclairage ' + RELIGHT_VIEW_FR(p['relight_view']), p['relight_view'] >= 0),
                                                                                (''.join(' · vue %s : éclairage %s, %s' % (r, RELIGHT_FR(v['relight']), RELIGHT_VIEW_FR(v['relight_view']))
                                                                                         for r, v in p['views'].items()), p['views']),
                                                                                (' · traits ' + SEAMS_FR[p['seams']], p['seams']),
                                                                                (' · dessous ' + UNDER_FR[p['under']], p['under'] != 3),
                                                                                (' · seuils ' + THRESH_FR[1], p['thresholds']),
                                                                                (' · ton commun %d %%' % round(100 * p['unify']), p['unify']),
                                                                                (' · sol en blocs ' + BLOCKS_FR[p['blocks']], p['blocks']),
                                                                                (' · arbres d\'un ton', p['trees']),
                                                                                (' · bord : ' + EDGE_FR[1], p['edge']),
                                                                                (' · volumes ' + VOLUMES_FR[p['volumes']], p['volumes']),
                                                                                (' · plis ' + FOLD_FR[p['fold']], p['volumes'] == 2 and p['fold'] < 3),
                                                                                (' · éléments ' + TREAT_FR[p['features']], p['features']),
                                                                                (' · ' + ' '.join('%s %s' % (n, TREAT_FR[TREATMENTS.index(t)])
                                                                                                  for n, t in p['elements'].items()),
                                                                                 p['elements'])) if on),
                                                        ' · liseré %d px' % r if r else '',
                                                        ' · contour décor' if o else '',
                                                        ' · palettes ' + ' '.join('%s%+d' % kv for kv in sorted(p['offsets'].items()))
                                                        if p['offsets'] else '')


def _code():
    from pathlib import Path
    return ms._code_key() + hashlib.sha256(Path(__file__).read_bytes()).hexdigest()[:12]


def key(params):
    return hashlib.sha256(json.dumps(normal(params), sort_keys=True).encode()).hexdigest()[:12]


# ---------------------------------------------------------------- the cached renders

def _polyset(m):
    g = ms.geometry(m)
    if 'polyset' not in g:
        g['polyset'] = hashlib.sha256(repr([(v.tobytes(), None if uv is None else np.asarray(uv).tobytes(),
                                             pl, pg) for v, uv, pl, pg in g['polys']]).encode()
                                      + (repr([(r, sorted(c)) for r, c in g['cut'].items()] + [g['shown']]).encode()
                                         if g['cut'] else b'')
                                      + repr([v.tobytes() for v, *_ in g['parts']]).encode() * bool(g['parts'])
                                      ).hexdigest()[:16]
    return g['polyset']


def base(m, rot):
    """The source render of view rot in the shipped handedness: TI-sized luminance and
    background, each pixel's face, palette and tile diagonal, the supersampled depth (the
    ledges' visibility test), mirrored as campaign_scenery mirrors Gariland's views."""
    k = (m, rot, _polyset(m))
    with _mem_lock:
        if k in _mem:
            return _mem[k]
    g = ms.geometry(m)

    def make():
        K = extract.K
        with ms.canvas(g):
            lum, diag, face, zb, cidx, pid = extract.render(ms.view_polys(g, rot), g['tex'], g['pal'], rot, g['nx'],
                                                            g['nz'], g['sc_h'], return_depth=True,
                                                            return_index=True, return_poly=True)
        off = ms.unshown(g, rot, K, False)
        if off is not None:                      # outside what a scene map's scenes show
            lum[off], diag[off], face[off], zb[off], cidx[off], pid[off] = extract.BG, -1, -1, -1e9, -1, -1
        h = g['sc_h']
        c = g['pal'].reshape(-1)[np.clip(cidx, 0, 255)].astype(int)
        rgb = np.stack([c & 31, c >> 5 & 31, c >> 10 & 31])
        hi = rgb.max(0)
        sat = np.where(cidx >= 0, (hi - rgb.min(0)) / np.maximum(hi, 1), 0.0)
        tile = diag[K // 2::K, K // 2::K]
        still, tile = _still(m, g, rot, lum, zb, tile) if g['parts'] else (np.zeros(tile.shape, np.uint8), tile)
        return dict(small=lum.reshape(h, K, extract.SC_W, K).mean((1, 3)), still=still,
                    sat=sat.reshape(h, K, extract.SC_W, K).mean((1, 3)),
                    bg=(lum == extract.BG).reshape(h, K, extract.SC_W, K).mean((1, 3)) > .5,
                    ground=_ground(m, rot),
                    face=face[K // 2::K, K // 2::K], diag=tile,
                    pal=(cidx[K // 2::K, K // 2::K] >> 4).astype(np.int8),
                    mat=_pixel_material(cidx, ramps(g['pal']), h, K),
                    mode=_pixel_mode(lum, h, K),
                    **_wall_features(m, rot, lum, face, cidx, pid, h, K, g['pal']),
                    pidc=pid[K // 2::K, K // 2::K], zb=zb)
    out = ms._cached('look-base|%d|%d|%s|%s' % (m, rot, k[2], _code()), make)
    with _mem_lock:
        _mem[k] = out
    return out


SAIL_BEAM = 75          # the sails' luminance below which a pixel is a beam, not cloth
GEAR_CUTS = (20, 60, 98)   # the gears' own thresholds, percentiles: next to no white, their foot stands on a pale floor


def _still(m, g, rot, lum, zb, tile):
    """(still, tile diagonals): the map's animated parts, stopped (extract.STILL_PARTS), as painted
    over the finished look, whose greys they do not move: 1 white .. 4 black, 5 the line around
    them, black on a light pixel and white on a dark one. A windmill's sails: white cloth, black
    beams (user 2026-12-28, « A, voiles blanches »); gears: their own four greys. They cover and
    hide like scenery, their line included."""
    from scipy import ndimage
    K, h = extract.K, g['sc_h']
    with ms.canvas(g):
        lum2, diag2, _, zb2 = extract.render(g['parts'], g['tex'], g['pal'], rot, g['nx'], g['nz'], h, return_depth=True)
    seen = zb2 > zb
    on = seen[K // 2::K, K // 2::K]
    if not on.any():
        return np.zeros(tile.shape, np.uint8), tile
    small = np.where(seen, lum2, lum).reshape(h, K, extract.SC_W, K).mean((1, 3))
    own = np.where(small < SAIL_BEAM, 4, 1) if extract.STILL_PARTS[m] == 'sails' \
        else quantise(small, np.percentile(small[on], GEAR_CUTS)) + 1
    line = ndimage.binary_dilation(on) & ~on
    near = ndimage.maximum_filter(np.where(on, diag2[K // 2::K, K // 2::K], -1), 3)
    still = np.where(line, 5, np.where(on, own, 0)).astype(np.uint8)
    return still, np.where(on | line, np.maximum(tile, near), tile)


def ramps(pal, hue_bins=8, grey=.18):
    """Each palette colour's material (palette * 16 + group): FFT's 16-colour palettes hold
    their materials as ramps of one hue at several brightnesses, so the greys (and the
    near-blacks) are one group and the rest one per hue sector of 45 degrees."""
    import colorsys
    out = np.zeros(pal.size, np.int16)
    for i, c in enumerate(pal.reshape(-1).astype(int)):
        r, g, b = (c & 31) / 31, (c >> 5 & 31) / 31, (c >> 10 & 31) / 31
        hi = max(r, g, b)
        sat = (hi - min(r, g, b)) / max(hi, 1e-6)
        grp = 0 if sat < grey or hi < .12 else 1 + int(colorsys.rgb_to_hls(r, g, b)[0] * hue_bins + .5) % hue_bins
        out[i] = (i // 16) * 16 + grp
    return out


def _pixel_material(cidx, lab, h, K):
    """A TI pixel's material: the one most of its K x K samples show (-1 none: background,
    untextured skirt)."""
    W = extract.SC_W
    mat = np.where(cidx >= 0, lab[np.clip(cidx, 0, None)], -1)
    blk = mat.reshape(h, K, W, K).transpose(0, 2, 1, 3).reshape(h, W, K * K)
    out = np.full((h, W), -1, np.int16)
    best = np.zeros((h, W), int)
    for v in np.unique(blk):
        if v < 0:
            continue
        cnt = (blk == v).sum(2)
        better = cnt > best
        out[better], best[better] = v, cnt[better]
    return out


def _pixel_mode(lum, h, K):
    """A TI pixel's commonest source sample (the lowest of equally common ones)."""
    W = extract.SC_W
    blk = np.sort(lum.reshape(h, K, W, K).transpose(0, 2, 1, 3).reshape(h, W, K * K), 2)
    cnt = (blk[..., :, None] == blk[..., None, :]).sum(-1)
    return np.take_along_axis(blk, cnt.argmax(2)[..., None], 2)[..., 0]


def _wall_side(face, rot):
    """+1 where a wall faces the screen's right, -1 its left, 0 elsewhere (the render's
    handedness): the face's world normal turned into view rot (extract.render's table
    inverted), its screen x from sx ~ u - w."""
    f = np.where(face >= 0, face % 5, 0)
    wx = np.select([f == 1, f == 2], [1, -1], 0)
    wz = np.select([f == 3, f == 4], [1, -1], 0)
    n0, n1 = [(wx, wz), (-wz, wx), (-wx, -wz), (wz, -wx)][rot]
    return np.sign(n0 - n1).astype(np.int8)


def _seams(mat, M, bg):
    """The darker side of every border between two materials, regions under four pixels
    ignored (a misread texel is not a material)."""
    from scipy import ndimage
    ok = (mat >= 0) & ~bg
    for v in np.unique(mat[ok]):
        lab, n = ndimage.label(mat == v)
        size = np.bincount(lab.ravel())
        ok &= ~((mat == v) & (size[lab] < 4))
    Mp = np.where(mat >= 0, M[np.maximum(mat, 0)], 0)
    out = np.zeros(mat.shape, bool)
    h, W = mat.shape
    for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        ys, yd = slice(max(dy, 0), h + min(dy, 0)), slice(max(-dy, 0), h + min(-dy, 0))
        xs, xd = slice(max(dx, 0), W + min(dx, 0)), slice(max(-dx, 0), W + min(-dx, 0))
        out[yd, xd] |= ok[yd, xd] & ok[ys, xs] & (mat[yd, xd] != mat[ys, xs]) & (Mp[yd, xd] < Mp[ys, xs])
    return out


def _wall_features(m, rot, lum, face, cidx, pid, h, K, g_pal):
    """The doors, windows and timber painted on the walls, read on the supersampled render
    (K x K samples a TI pixel: about the textures' own resolution, the facades already
    assembled), then given to the TI pixels most of whose samples they cover (timber: a
    third, the lines are thin). A facade is a run of wall turned to one side of the screen,
    its ground the lightest colour covering a sixth of it (per tile face would fail: a door
    often fills a whole face; the commonest too: the wood outweighs the plaster). A region of clearly other colours (48 apart in RGB: not a material nor a
    brightness, Gariland's plaster and door wood share one palette ramp and nearly one
    brightness), of two TI
    pixels' area and two rows high, is
      timber where it is a stripe (what an opening a TI pixel and a half wide removes: the
      frames that touch a door no longer hide it), and of the masses left
      a door, column by column, where it rises from the facade's foot and stops in the
      plaster (the beams it merges with, running on to the roof, are cut away from it),
      a window when the facade surrounds it entirely (it gets a frame: the TI wall pixels
      around it); what reaches the facade's top or sides is left as it is.
    The vertical content the playable-surface data never names (user 2026-12-09)."""
    from scipy import ndimage
    H, W = lum.shape
    wall = (face >= 0) & (face % 5 != 0) & (cidx >= 0)
    side = _wall_side(face, rot)
    fac = np.zeros((H, W), np.int64)
    nf = 0
    for sd in (-1, 1):
        f, n = ndimage.label(wall & (side == sd))
        fac[f > 0] = f[f > 0] + nf
        nf += n
    # a facade's ground: the lightest colour covering a sixth of it or more (on a timbered
    # wall the wood outweighs the plaster); a candidate is a sample of a clearly other
    # colour. Not the materials nor the brightness: Gariland's plaster and its doors' wood
    # are one ramp of one palette, and nearly one brightness -- only the colour tells them
    pal = g_pal.reshape(-1).astype(int)
    ci = np.clip(cidx, 0, 255)
    rgb = np.stack([pal & 31, pal >> 5 & 31, pal >> 10 & 31], 1).astype(float) * 255 / 31
    cnt = np.bincount((fac * 256 + ci)[fac > 0], minlength=(nf + 1) * 256).reshape(nf + 1, 256)
    share = cnt / np.maximum(cnt.sum(1, keepdims=True), 1)
    light = rgb @ [.299, .587, .114]
    ground_c = np.where(share >= .15, light[None, :], -1).argmax(1)    # the lightest major colour
    dist = np.sqrt(((rgb[ci] - rgb[ground_c[fac]]) ** 2).sum(-1))
    cand = (fac > 0) & (dist > 48)
    comps, nc = ndimage.label(cand)
    door = np.zeros((H, W), bool)
    window = np.zeros((H, W), bool)
    timber = np.zeros((H, W), bool)
    for i, sl in enumerate(ndimage.find_objects(comps), 1):
        ys, xs = sl
        hh, ww = ys.stop - ys.start, xs.stop - xs.start
        if hh < 2 * K or hh * ww < 2 * K * K:
            continue
        y0, y1, x0, x1 = max(ys.start - 1, 0), min(ys.stop + 1, H), max(xs.start - 1, 0), min(xs.stop + 1, W)
        c = comps[y0:y1, x0:x1] == i
        if c.sum() < 2 * K * K:
            continue
        own = fac[y0:y1, x0:x1][c][0]
        edge = ndimage.binary_dilation(c) & ~c
        ring = edge & (fac[y0:y1, x0:x1] == own) & ~cand[y0:y1, x0:x1]
        if not ring.any():
            continue
        # the masses (doors, windows) apart from the stripes that touch them (timber): an
        # opening a TI pixel and a half wide keeps the masses, the rest is timber
        S = max(2, int(1.5 * K))
        mass = ndimage.binary_opening(c, structure=np.ones((S, S), bool))
        timber[y0:y1, x0:x1] |= c & ~mass
        blobs, nb = ndimage.label(mass)
        for j in range(1, nb + 1):
            bl = blobs == j
            by = np.nonzero(bl.any(1))[0]
            if bl.sum() < 2 * K * K or by[-1] - by[0] + 1 < 2 * K:
                continue
            fo = fac[y0:y1, x0:x1]
            out = ndimage.binary_dilation(bl) & ~bl & (fo != own)
            if not out.any():
                window[y0:y1, x0:x1] |= bl
                continue
            # a door, column by column: the wood that rises from the facade's foot (the
            # pixel under it is no longer this facade) and stops in the plaster (the pixel
            # above it is this facade's ground) -- the beams that frame it and run on to
            # the roof or the sides are cut away from it, so a door merged with its
            # timber is still found (Gariland's gable doors)
            dr = np.zeros_like(bl)
            for x in np.nonzero(bl.any(0))[0]:
                col = bl[:, x]
                yb = np.nonzero(col)[0][-1]
                if yb + 1 < col.size and fo[yb + 1, x] == own:
                    continue
                yt = yb
                while yt > 0 and col[yt - 1]:
                    yt -= 1
                if yt == 0 or fo[yt - 1, x] != own or cand[y0 + yt - 1, x0 + x] or yb - yt + 1 < 2 * K:
                    continue
                dr[yt:yb + 1, x] = True
            dr = ndimage.binary_opening(dr, structure=np.ones((1, 2 * K), bool))
            door[y0:y1, x0:x1] |= dr

    def ti(a, share):
        return a.reshape(h, K, extract.SC_W, K).mean((1, 3)) >= share
    tdoor, twindow, ttimber = ti(door, .5), ti(window, .5), ti(timber, 1 / 3)
    ttimber &= ~tdoor & ~twindow
    # the elements of this view: each door and window a connected region of TI pixels,
    # the timber of a facade one element; each with the polygons it lies on (elements()
    # names them across the four views by those)
    elem = np.zeros((h, extract.SC_W), np.int16)
    kinds, owner, polys = [], [], []
    tfac = fac.reshape(h, K, extract.SC_W, K).max((1, 3))
    groups = [(0, ndimage.label(tdoor, np.ones((3, 3), bool))[0], door),
              (1, ndimage.label(twindow, np.ones((3, 3), bool))[0], window),
              (2, np.where(ttimber, tfac, 0), timber)]
    for kind, lab_, fine in groups:
        for v in np.unique(lab_[lab_ > 0]):
            sel = lab_ == v
            big = np.repeat(np.repeat(sel, K, 0), K, 1) & fine & (pid >= 0)
            ps = np.unique(pid[big]) if big.any() else np.unique(pid[np.repeat(np.repeat(sel, K, 0), K, 1) & (pid >= 0)])
            if not len(ps):
                continue
            kinds.append(kind)
            elem[sel] = len(kinds)
            owner.append(np.full(len(ps), len(kinds) - 1))
            polys.append(ps)
    return dict(elem=elem, ekind=np.asarray(kinds, np.int8),
                epoly=np.concatenate(polys).astype(np.int32) if polys else np.zeros(0, np.int32),
                eowner=np.concatenate(owner).astype(np.int32) if owner else np.zeros(0, np.int32))


KINDS = 'PFC'                           # porte, fenêtre, colombage: the elements' letters
TREATMENTS = ('off', 'contour', 'fill', 'dark', 'light', 'contrast')
VOLUMES = ('off', 'sil', 'folds')       # the volumes knob: 0, 1 silhouettes, 2 silhouettes and folds
VOLUMES_FR = ('non', 'silhouettes', 'silhouettes + plis')
FOLD_FR = ('', '1 gris', '2 gris', 'plein')   # the fold knob: a fold's line 1, 2 greys or full
VOL_JUMP = 1.0          # a silhouette: the depths of two neighbours a tile or more apart
VOL_FOLD = .8           # a fold: two faces whose normals' |cos| is below this (~37 degrees)
VOL_BRIDGE = 2          # a line fused along most of its run drawn whole: gaps of up to 4 px bridged
VOL_THIN = 4            # no line inside a thin piece against the background (a spire's ornament)
TREAT_FR = ('rien', 'contour', 'aplat', 'plus sombre', 'plus clair', 'contraste')


def elements(m):
    """The map's wall elements named once for its four views: a view's door, window or
    facade timber (_wall_features) is the same element in another view when it is of the
    same kind and shares a polygon with it. Named by kind and position, P1.., F1.., C1..
    (ordered by the polygons' mean position), so a treatment given to P3 holds
    in every view. Returns names, kind and, per view, each local element's index."""
    k = ('elements', m, _polyset(m))
    with _mem_lock:
        if k in _mem:
            return _mem[k]

    def make():
        nodes, kind, parent = [], [], []

        def find(i):
            while parent[i] != i:
                parent[i] = parent[parent[i]]
                i = parent[i]
            return i
        seen = {}
        bases = [base(m, rot) for rot in range(4)]
        for rot, b in enumerate(bases):
            for i, kd in enumerate(b['ekind']):
                n = len(nodes)
                nodes.append((rot, i))
                kind.append(int(kd))
                parent.append(n)
                for pp in b['epoly'][b['eowner'] == i]:
                    j = seen.setdefault((int(kd), int(pp)), n)
                    if j != n:
                        parent[find(n)] = find(j)
        polys = ms.geometry(m)['polys']
        groups = {}
        for n, (rot, i) in enumerate(nodes):
            groups.setdefault(find(n), []).append(n)
        order = []
        for root, ns in groups.items():
            ps = np.unique(np.concatenate([bases[nodes[n][0]]['epoly'][bases[nodes[n][0]]['eowner'] == nodes[n][1]]
                                           for n in ns]))
            c = np.mean([polys[pp][0].mean(0) for pp in ps], 0)
            order.append((kind[root], round(float(c[2])), round(float(c[0])), root))
        order.sort()
        names, kinds, glob = [], [], {}
        count = [0, 0, 0]
        for kd, _, _, root in order:
            count[kd] += 1
            glob[root] = len(names)
            names.append('%s%d' % (KINDS[kd], count[kd]))
            kinds.append(kd)
        out = dict(names=np.asarray(names, dtype='<U8'), kind=np.asarray(kinds, np.int8))
        for rot, b in enumerate(bases):
            out['g%d' % rot] = np.asarray([glob[find(n)] for n, (r, i) in enumerate(nodes) if r == rot], np.int32)
        return out
    out = ms._cached('look-elements|%d|%s|%s' % (m, _polyset(m), _code()), make)
    with _mem_lock:
        _mem[k] = out
    return out


def treatments(p, names, kinds):
    """Each element's treatment (an index of TREATMENTS): the look's own for that name, else
    its kind's (P, F or C: all the doors, windows or timber), else the features knob's."""
    over = p['elements']
    return np.asarray([TREATMENTS.index(over[n]) if n in over else
                       TREATMENTS.index(over[KINDS[k]]) if KINDS[k] in over else p['features']
                       for n, k in zip(names, kinds)], np.uint8)


def materials(m):
    """The map's materials as the matter knob moves them: each one's mean luminance M over
    the four views and its target T, the means of materials that touch pushed apart until
    they lie half the 25-82 spread from each other (weighted by how much border they share,
    the smaller one moving more), so neighbours quantise to different greys. Map-wide: a
    door keeps its grey whatever the view."""
    def make():
        q = thresholds(m, DEFAULT['percentiles'])
        labs, sums, cnts, pairs = {}, {}, {}, {}
        for rot in range(4):
            b = base(m, rot)
            mat, small = b['mat'], b['small']
            for v in np.unique(mat[mat >= 0]):
                sel = mat == v
                sums[int(v)] = sums.get(int(v), 0.0) + float(small[sel].sum())
                cnts[int(v)] = cnts.get(int(v), 0) + int(sel.sum())
            for a, c in ((mat[:, 1:], mat[:, :-1]), (mat[1:], mat[:-1])):
                d = (a != c) & (a >= 0) & (c >= 0)
                lo, hi = np.minimum(a[d], c[d]), np.maximum(a[d], c[d])
                for (x, y), n in zip(*np.unique(np.stack([lo, hi], 1), axis=0, return_counts=True)):
                    pairs[(int(x), int(y))] = pairs.get((int(x), int(y)), 0) + int(n)
        ids = sorted(cnts)
        ix = {v: i for i, v in enumerate(ids)}
        area = np.array([cnts[v] for v in ids], float)
        M = np.array([sums[v] / cnts[v] for v in ids])
        gap = (q[2] - q[0]) / 2
        T = M.copy()
        edges = [(ix[a], ix[c], min(1.0, n / 80)) for (a, c), n in pairs.items()]
        for _ in range(60):
            D = np.zeros(len(ids))
            for i, j, w in edges:
                d = T[i] - T[j]
                if abs(d) < gap:
                    push = (gap - abs(d)) * (1 if d >= 0 else -1) * w * .1
                    D[i] += push * area[j] / (area[i] + area[j])
                    D[j] -= push * area[i] / (area[i] + area[j])
            T += D
        return dict(ids=np.array(ids, np.int16), M=M, T=T)
    return ms._cached('look-mat|%d|%s|%s' % (m, _polyset(m), _code()), make)


def _ground(m, rot):
    """The TI-sized mask of the terrain alone in view rot: the shipped polygons less every
    prop (extract.terrain's decorative tiles: trees, cacti, towers), whose outline is the
    one the rim follows -- the user 2026-12-09: the edge of the map, not its scenery."""
    g = ms.geometry(m)
    with ms.canvas(g):
        lum = extract.render(extract.ground_polygons(g['mesh'], g['nx'], g['nz'], m, rot), g['tex'], g['pal'],
                             rot, g['nx'], g['nz'], g['sc_h'])[0]
    K, h = extract.K, g['sc_h']
    off = ms.unshown(g, rot, K, False)
    if off is not None:
        lum[off] = extract.BG
    return (lum != extract.BG).reshape(h, K, extract.SC_W, K).mean((1, 3)) >= .5


def thresholds(m, pcts, top=0):
    """Percentiles of view 0's luminance over the map's whole geometry (a removed underside
    must not re-quantise the map), its textured polygons alone when the black skirt
    collapses them (extract.quant_thresholds: Zirekile), unmirrored like iso_thresholds.
    top=1 (the look's `thresholds` knob, 2026-12-22): on the textured polygons alone, the
    underside left out whatever its share -- at 18 % of view 0 the skirt already pulls the
    black threshold to 1 (whole) against 31 (map 7), and Dorter's terrain went 53 %
    white."""
    k = ('thr', m, tuple(pcts), top)
    with _mem_lock:
        if k in _mem:
            return _mem[k]
    g = ms.geometry(m)

    def make():
        K, h = extract.K, g['sc_h']

        def measure(textured):
            with ms.canvas(g):
                lum = extract.render(extract.quant_polygons(g['mesh'], textured), g['tex'], g['pal'], 0,
                                     g['nx'], g['nz'], h)[0]
            return (lum.reshape(h, K, extract.SC_W, K).mean((1, 3)),
                    (lum == extract.BG).reshape(h, K, extract.SC_W, K).mean((1, 3)) > .5)
        if top:
            small, bg = measure(True)
            return dict(q=np.percentile(small[~bg], pcts))
        return dict(q=extract.quant_thresholds(measure, pcts))
    q = ms._cached('look-thr|%d|%s|%s%s' % (m, list(pcts), _code(), '|top' if top else ''), make)['q']
    with _mem_lock:
        _mem[k] = q
    return q


def _edges(m, rot):
    g = ms.geometry(m)
    k = ('edges', m, _polyset(m), rot if g['cut'].get(rot) else None)
    with _mem_lock:
        if k not in _mem:
            import isometric_style
            _mem[k] = isometric_style.ledges(ms.view_polys(g, rot))
        return _mem[k]


def water_tiles(m):
    g = ms.geometry(m)
    return np.array([i for i, b in enumerate(g['cells']) if (b[0] & 0x3F) in WATER], int)


def water_stones(water, mat):
    """The stones and sand the PS1 paints inside its water tiles (user 2026-12-18, Fovoham: "des
    textures de pierre que t'as pas rendues"): a water pixel whose material's hue lies two
    sectors or more from the water's own (the commonest coloured hue on the water), in patches
    of 4 pixels or more. The look renders them; the water's flat grey skips them. Greys stay
    water (the dark seams of a canal's texture, 32), and so does blue: the open water between
    a marsh's green (Sweegy, 74: three dark patches by the rock, user 2026-12-27)."""
    from scipy import ndimage
    g = np.where(mat >= 0, mat % 16, 0)
    vals, cnt = np.unique(g[water & (g > 0)], return_counts=True)
    if not vals.size:
        return np.zeros_like(water)
    dom = vals[cnt.argmax()]
    far = water & (g > 0) & (np.abs((g - dom + 4) % 8 - 4) >= 2) & (g != 5) & (g != 6)
    lab, n = ndimage.label(far)
    if not n:
        return far
    return np.isin(lab, 1 + np.nonzero(ndimage.sum(far, lab, range(1, n + 1)) >= 4)[0])


def falls_tiles(m):
    g = ms.geometry(m)
    return np.array([i for i, b in enumerate(g['cells']) if (b[0] & 0x3F) in extract.FALLS], int)


# ---------------------------------------------------------------- the look

def quantise(small, q):
    return np.where(small > q[2], 0, np.where(small > q[1], 1, np.where(small > q[0], 2, 3))).astype(np.uint8)


def grey(m, rot, params=None):
    """The full-canvas TI picture of view rot with these knobs, source-handed (mirrored),
    plus its ledge mask: what the window then cuts. render() on the view's kit."""
    p = normal(params)
    if p['style'] == 'bank':
        raise ValueError('look: the bank style has no render (view() decodes the bank)')
    return render(kit(m, rot), p, thresholds(m, p['percentiles'], p['thresholds']))


# ---------------------------------------------------------------- the lighting by facing

RELIGHT_MIN = 200                       # a facing's wall pixels over the four views to be equalised


def RELIGHT_FR(v):
    return {0: 'PS1', .25: 'un peu égalisé', .5: 'égalisé', .75: 'très égalisé', 1: 'tout égalisé'}.get(v, '%g' % v)


def RELIGHT_VIEW_FR(v):
    return 'par orientation' if v < 0 else 'de la vue %d' % v


def relight_tables(m):
    """The map's wall lighting by facing (user 2026-12-10, Murond: views 1-3 "burned by the
    shadow"): the PS1 lights every wall facing from one fixed direction, so in the views that
    show the facings turned from it the walls fall under view 0's black threshold. Over the
    four views' wall pixels, each facing's 101 percentiles (rows 1-4) and those of the two
    brightest facings pooled (row 0, the target); a facing with fewer than RELIGHT_MIN pixels
    keeps NaNs and is left alone. render() moves a wall pixel `relight` of the way to its
    percentile's place in the target (relit)."""
    k = ('relight', m, _polyset(m))
    with _mem_lock:
        if k in _mem:
            return _mem[k]

    def make():
        pool = {f: [] for f in range(1, 5)}
        for rot in range(4):
            b = base(m, rot)
            wall = (b['face'] >= 0) & (b['face'] % 5 != 0) & ~b['bg']
            for f in pool:
                pool[f].append(b['small'][wall & (b['face'] % 5 == f)])
        pool = {f: np.concatenate(v) for f, v in pool.items()}
        qs = np.linspace(0, 100, 101)
        rq = np.full((5, 101), np.nan)
        lit = [f for f in pool if len(pool[f]) >= RELIGHT_MIN]
        if len(lit) >= 2:
            for f in lit:
                rq[f] = np.percentile(pool[f], qs)
            lit.sort(key=lambda f: float(np.median(pool[f])))
            rq[0] = np.percentile(np.concatenate([pool[f] for f in lit[-2:]]), qs)
        return dict(rq=rq)
    rq = ms._cached('look-relight|%d|%s|%s' % (m, k[2], _code()), make)['rq']
    with _mem_lock:
        _mem[k] = rq
    return rq


def master_tables(m):
    """The master-view lighting (user 2026-12-10, Murond: "view 0 governs views 1-3"): per
    view (axis 0) and screen side (axis 1: the walls facing the kit's left, then its right),
    the 101 percentiles of that view's wall pixels; -1 where a side has fewer than
    RELIGHT_MIN. With relight_view = M, render() moves each wall pixel of view rot `relight`
    of the way from its place in rot's side to the same place in M's: the lighting turns with
    the camera, every view's left and right walls read as M's."""
    def make():
        qs = np.linspace(0, 100, 101)
        t = np.full((4, 2, 101), -1.0)
        for rot in range(4):
            b = base(m, rot)
            wall = (b['face'] >= 0) & (b['face'] % 5 != 0) & ~b['bg']
            side = _wall_side(b['face'], rot)
            for i, s in enumerate((1, -1)):          # the kit's left is the source's right (fliplr)
                v = b['small'][wall & (side == s)]
                if len(v) >= RELIGHT_MIN:
                    t[rot, i] = np.percentile(v, qs)
        return dict(t=t)
    return ms._cached('look-master|%d|%s|%s' % (m, _polyset(m), _code()), make)['t']


def relit(v, xp, fp):
    """v through the table xp -> fp (101 increasing values each, ties allowed), linearly
    between the bracketing entries, clamped outside: the clients repeat it (lookkit.js relit,
    lookkit.h lk_relit) -- the last entry at or below v, never a zero width."""
    v = np.asarray(v, float)
    i = np.clip(np.searchsorted(xp, v, side='right') - 1, 0, len(xp) - 2)
    a, b = xp[i], xp[i + 1]
    inside = (v > xp[0]) & (v < xp[-1])
    with np.errstate(divide='ignore', invalid='ignore'):
        t = (v - a) / (b - a)
        r = fp[i] + t * (fp[i + 1] - fp[i])
    return np.where(inside, r, np.where(v <= xp[0], fp[0], fp[-1]))


# ---------------------------------------------------------------- the kit

KIT_VERSION = 8


def kit(m, rot):
    """Everything a look of view rot is computed from, source-handed, on the whole canvas:
    the luminance and saturation of each TI pixel (exact floats, as the PC computes them),
    its flags (background, wall, water, ledge), its palette, its distance to the terrain on
    the background (the rim), the map's thresholds and median saturation; for a shipped map
    its bank's greys and coverage on the window. The knobs move none of it: render() turns
    it into greys, and so do the web client (web/lookkit.js) and the 3DS
    (tools/ti3ds/src/lookkit.h) -- the same arithmetic in the same order, so a look is
    computed on the device that shows it, pixel for pixel the PC's (test_lookkit.py)."""
    shipped = m in ms.SHIPPED and ms.bank_path(m, rot).exists()   # (not yet in an empty tree:
    k = ('kit', m, rot, shipped, _polyset(m),                       # record_views builds it from this kit)
         json.dumps([extract.decision(m, 'underside'), extract.decision(m, 'crop')]))
    with _mem_lock:
        if k in _mem:
            return _mem[k]
    b = base(m, rot)
    gm = ms.geometry(m)
    bg = b['bg']
    wall = (b['face'] >= 0) & (b['face'] % 5 != 0) & ~bg
    water = np.isin(b['face'], water_tiles(m) * 5)
    falls = np.isin(b['face'] // 5, falls_tiles(m)) & wall     # the falling faces: the ropes (WATERFALL.md)
    if m not in ms.SHIPPED:
        water |= np.isin(b['pal'], ms.water_palettes(m)) & ~bg
    water &= ~water_stones(water, b['mat'])

    top, rows = window(m, rot)
    mats = materials(m)
    mat = np.searchsorted(mats['ids'], b['mat']).astype(np.int16)    # an index into the table
    mat[b['mat'] < 0] = -1
    kmat, kbg = np.fliplr(mat), np.fliplr(bg)
    kside = -np.fliplr(np.where(wall & (b['mat'] >= 0), _wall_side(b['face'], rot), 0)).astype(np.int8)
    rq = relight_tables(m)
    mt = master_tables(m)
    wside = -np.fliplr(np.where(wall, _wall_side(b['face'], rot), 0)).astype(np.int8)
    facing = np.where(wall, b['face'] % 5, 0)
    facing[~np.isin(facing, [f for f in range(1, 5) if not np.isnan(rq[f, 0])])] = 0
    outline = ms._cached('look-outline|%d|%d|%s|%s' % (m, rot, _polyset(m), _code()),
                         lambda: dict(outline=outline_mask(m, rot)))['outline']
    untex = np.array([q[1] is None for q in gm['polys']] + [False])   # the untextured skirt under the terrain
    under = untex[np.where(b['pidc'] >= 0, b['pidc'], -1)] & ~bg
    lines = ms._cached('look-border|%d|%d|%s|%s' % (m, rot, _polyset(m), _code()),
                       lambda: _border(gm, b, rot, _edges(m, rot), water, under))
    grain = _grain(gm, b['face'], bg | under | water)
    kmatv = np.fliplr(mat)
    on = (kmatv >= 0) & ~np.fliplr(bg | under)
    n = len(mats['M'])
    cnt = np.bincount(kmatv[on], minlength=n)
    matV = np.where(cnt > 0, np.bincount(kmatv[on], weights=np.fliplr(b['small'])[on], minlength=n)
                    / np.maximum(cnt, 1), mats['M'])     # this view's mean of each material (unify)
    out = dict(small=np.fliplr(b['small']), sat=np.fliplr(b['sat']), bg=np.fliplr(bg), wall=np.fliplr(wall),
               water=np.fliplr(water), falls=np.fliplr(falls), ledge=np.fliplr(lines['ledge']), border=np.fliplr(lines['border']),
               shore=np.fliplr(lines['shore']), pal=np.fliplr(b['pal']),
               rimd=np.fliplr(_rim_distance(b['ground'], bg)),
               q=np.asarray(thresholds(m, DEFAULT['percentiles']), float),
               q_top=np.asarray(thresholds(m, DEFAULT['percentiles'], 1), float),
               med=float(np.median(b['sat'][~bg])) if (~bg).any() else 0.0,
               outline=np.fliplr(outline), outline_default=outline_on(m, DEFAULT),
               mat=kmat, matM=mats['M'], matT=mats['T'], matV=matV, grain=np.fliplr(grain),
               mode=np.fliplr(b['mode']), side=kside,
               seam=_seams(kmat, mats['M'], kbg), **_kit_elements(m, rot, b, np.fliplr(wall & ~bg)),
               brk=_breaks(m, b), facing=np.fliplr(facing).astype(np.uint8), relight=np.nan_to_num(rq),
               wside=wside, master=np.concatenate([mt[rot:rot + 1], mt]),
               under=np.fliplr(under), top=top, rows=rows, rim=rim_px(m, DEFAULT), rot=rot)
    _shore_wall(out)
    if shipped:
        s = ms.shipped_view(m, rot)
        out['bank'] = s['grey']
        out['cover'] = s['cover']
        out['rimb'] = _rim_distance(np.fliplr(b['ground'])[top:top + rows], ~s['cover'])
    out['drawn'] = _drawn(out)
    out['still'] = np.fliplr(b['still'])
    out['bg'] = out['bg'] & (out['still'] == 0)      # (the drawn background keeps the land's outer edge)
    for a in out.values():
        if isinstance(a, np.ndarray):
            a.flags.writeable = False
    with _mem_lock:
        _mem[k] = out
    return out


def _shore_wall(k):
    """The wall under the water's side of the map (k['shore']): its first pixels, averaged
    with the lit water above them, came out one grey lighter every other row, dots again; they
    take the wall's own tone, the first pixel below that is clear of the water, and no seam."""
    from scipy import ndimage
    sea = k['shore'] > 0
    wall = k['wall'] & ~sea
    near = wall & ndimage.binary_dilation(sea, iterations=3)
    y, x = np.nonzero(near)
    to = y.copy()
    for _ in range(6):
        to = np.where(near[to, x], np.minimum(to + 1, len(near) - 1), to)
    clear = wall[to, x] & ~near[to, x]
    for name in ('small', 'sat', 'mode'):
        k[name] = k[name].copy()
        k[name][y[clear], x[clear]] = k[name][to[clear], x[clear]]
    k['seam'] = k['seam'] & ~near


def _border(gm, b, rot, edges, water, under):
    """The relief lines, those of the map's outer edge apart (the four sides of its rectangle;
    source-handed): ledge, every line drawn by default; border, the outer edge's own pixels, 1 a
    black line, 2 a white one (beside the black underside, where a dark ground's black line
    would be lost); shore, the same for the sides that are water: no line there unless the edge
    knob asks for it. One answer a tile side, by the majority of its visible pixels, so a line
    never starts and stops along it (user 2026-12-27, Lenalia: « pas de pointillés sur les
    4 bords », then no line on the water's sides)."""
    from scipy import ndimage
    import isometric_style
    nx, nz = gm['nx'], gm['nz']
    blank = np.zeros(b['bg'].shape, np.uint8)
    side = lambda e: any(np.all(np.abs(e[:, i] / 28 - v) < .01) for i, v in ((0, 0), (0, nx), (2, 0), (2, nz)))
    beside = lambda mask: ndimage.binary_dilation(mask, np.ones((3, 3)))   # noqa: E731
    wet, low = beside(water), beside(under)
    border, shore = blank.copy(), blank.copy()
    with ms.canvas(gm):
        draw = lambda es: isometric_style.outline(blank, b['zb'], es, rot, nx, nz)[1]   # noqa: E731
        ledge = draw([e for e in edges if not side(e)])
        for e in edges:
            if side(e) and (on := draw([e])).any():
                out = shore if wet[on].mean() > .5 else border
                out[on] = np.maximum(out[on], 2 if low[on].mean() > .5 else 1)
    shore[(border > 0) | ledge] = 0
    return dict(ledge=ledge | (border > 0), border=border, shore=shore)


def _drawn(k):
    """The kit's masks as drawn, kept apart (k['drawn']): the kit's own water and background,
    which the effects' masks and costs read, keep their pixels, and so do coverage and depth.
    The map's outer edge (_border) is solid whatever the knobs: its black pixels join the
    background and its white ones the underside, where every renderer (render(), lookkit.js,
    lookkit.h) draws a relief line in that one colour, and lose what could repaint them before
    it. The same for any other line on the silhouette, beside the background: it fell by turns
    on the background (black) and on the terrain's own border pixel, darkened by the background
    it is averaged with, hence white (user 2026-12-25, Mandalia: « pas de pointillés sur les
    bords, même si l'option est ON »). Without relief lines (flat) the back edges are white, the
    front ones a thin line. No volumes line on the outer edge, water or not."""
    from scipy import ndimage
    rim = k['ledge'] & ~k['bg'] & (k['border'] == 0) & ndimage.binary_dilation(k['bg'])   # beside, not across a corner
    out = dict(bg=(k['bg'] | rim | (k['border'] == 1)) & (k['border'] != 2), under=k['under'])
    edge = k['ledge'] & out['bg'] | (k['border'] > 0)
    for name in ('water', 'under', 'seam', 'elem', 'ring'):
        out[name] = np.where(edge, 0, k[name]).astype(k[name].dtype)
    out['under'] = out['under'] | (k['border'] == 2)
    sea = (k['shore'] > 0) & ~out['bg']      # no line beside water: its pixels are the surface's, whole
    out['water'] = out['water'] | sea
    for name in ('under', 'seam', 'elem', 'ring'):
        out[name] = np.where(sea, 0, out[name]).astype(out[name].dtype)
    off = edge | ndimage.binary_dilation((k['border'] > 0) | (k['shore'] > 0), np.ones((3, 3)))
    brk = k['brk'].copy()                  # and no volumes line on them (its bridges cross the relief lines)
    for sh, a, c in ((0, np.s_[:, :-1], np.s_[:, 1:]), (3, np.s_[:-1, :], np.s_[1:, :])):
        line = np.where((brk[a] >> sh & 4) > 0, off[c], off[a])      # the pair's pixel the line goes on
        brk[a] &= np.where(line, 0xFF & ~(3 << sh), 0xFF).astype(brk.dtype)
    return dict(out, brk=brk)


def _grain(gm, face, off):
    """Each pixel's ground kind from its tile's surface: 1 natural ground or foliage
    (NATURAL: the blocks knob), 2 a tree (the trees knob), 0 the rest (paving, roofs, wood,
    masonry, water, the underside, the background)."""
    surf = np.array([c[0] & 0x3F for c in gm['cells']] + [0x3F], np.int16)
    t = np.where(face >= 0, face // 5, -1)
    s = surf[np.clip(t, -1, len(surf) - 2)]
    s[t < 0] = 0x3F
    out = np.where(np.isin(s, NATURAL), 1, np.where(s == TREE, 2, 0)).astype(np.uint8)
    out[off] = 0
    return out


def outline_mask(m, rot):
    """The TI pixels of view rot (unmirrored) the decor's white silhouette paints: outside
    the cards (a pixel where they are frontmost on half its samples), 4-next to one, and
    showing something BEHIND that card -- never over a nearer wall or the ground in front
    (the C2 rule: hidden parts and nearer foreground excluded)."""
    g = ms.geometry(m)
    b = base(m, rot)
    K, h, W = extract.K, g['sc_h'], extract.SC_W
    cards = extract.card_polygons(g['polys'], g['tex'], g['pal'])
    if not cards:
        return np.zeros((h, W), bool)
    with ms.canvas(g):
        shown = ms.view_polys(g, rot)
        zc = extract.render([shown[i] for i in cards], g['tex'], g['pal'], rot, g['nx'], g['nz'], h,
                            return_depth=True)[3]
    zb = b['zb']
    front = (zc > -1e8) & (zc == zb)
    card = front.reshape(h, K, W, K).mean((1, 3)) >= .5
    cz = np.where(front, zc, -np.inf).reshape(h, K, W, K).max((1, 3))      # the card's nearest sample
    fz = zb.reshape(h, K, W, K).max((1, 3))                                # what the pixel shows
    out = np.zeros((h, W), bool)
    for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        nb = np.zeros((h, W), bool)
        nz = np.full((h, W), -np.inf)
        ys, yd = slice(max(dy, 0), h + min(dy, 0)), slice(max(-dy, 0), h + min(-dy, 0))
        xs, xd = slice(max(dx, 0), W + min(dx, 0)), slice(max(-dx, 0), W + min(-dx, 0))
        nb[yd, xd] = card[ys, xs]
        nz[yd, xd] = cz[ys, xs]
        out |= nb & (nz > fz)
    return out & ~card


def _rim_distance(ground, bg, most=4):
    """Each background pixel's rim step (1..most: in the rim of that many pixels and the
    wider ones), 0 elsewhere: rim(ground, bg, n) is rimd in 1..n."""
    d = np.zeros(ground.shape, np.uint8)
    for n in range(most, 0, -1):
        d[rim(ground, bg, n)] = n
    return d


def _breaks(m, b):
    """Where the scene breaks in 3D between two neighbouring TI pixels, in the kit's
    handedness (the volumes knob draws a line there when both took one grey): a byte a pixel,
    bits 0-1 its pair with the pixel on its right (1 silhouette: their depths a tile or more
    apart; 2 fold: two faces at an angle, both on the grid), bit 2 the line on that right pixel
    (the farther one) rather than on this one; bits 3-5 the same with the pixel below. The
    frontmost polygon and depth are the TI pixel's centre sample; the untextured skirt
    breaks nothing, nor does a card of the decor (crossed billboards: a tree's middle, a cactus's
    edges, user 2026-12-10; the outline knob draws their silhouette)."""
    K = extract.K
    p = np.fliplr(b['pidc'])
    z = np.fliplr(b['zb'][K // 2::K, K // 2::K])
    face = np.fliplr(b['face'])
    polys = ms.geometry(m)['polys']
    nrm = np.zeros((len(polys) + 1, 3))
    tex = np.zeros(len(polys) + 1, bool)
    card = np.zeros(len(polys) + 1, bool)           # a decor card (crossed billboards: trees, shrubs)
    g = ms.geometry(m)
    card[list(extract.card_polygons(polys, g['tex'], g['pal']))] = True
    for i, (v, uv, *_) in enumerate(polys):
        n = np.cross(v[1] - v[0], v[2] - v[0])
        ln = np.linalg.norm(n)
        nrm[i] = n / ln if ln else 0
        tex[i] = uv is not None
    out = np.zeros(p.shape, np.uint8)
    for sh, a, c in ((0, np.s_[:, :-1], np.s_[:, 1:]), (3, np.s_[:-1, :], np.s_[1:, :])):
        pa, pc, dz = p[a], p[c], z[a] - z[c]
        ok = (pa >= 0) & (pc >= 0) & (pa != pc) & tex[pa] & tex[pc] & ~card[pa] & ~card[pc]
        sil = ok & (np.abs(dz) > VOL_JUMP)
        fold = ok & ~sil & (np.abs((nrm[pa] * nrm[pc]).sum(-1)) < VOL_FOLD) & (face[a] >= 0) & (face[c] >= 0)
        kind = sil * 1 | fold * 2
        out[a] |= ((kind | (kind > 0) * (dz > 0) * 4) << sh).astype(np.uint8)
    return out


def _volumes(g, k, level, ledge, fold=3):
    """The volumes knob on the window (render's last step): where two neighbours break in 3D
    (k['brk']: silhouettes, and at level 2 folds) but took one grey, the farther one becomes
    a line -- black on a light grey, white on a dark one, as the ledges; a break fused along
    most of its run is drawn whole (VOL_BRIDGE), a lone pixel is not a line; none inside a
    piece thin against the background (VOL_THIN px of it on both sides on the row: a
    spire's crossed ornament, user 2026-12-10). Pixels of the ledges drawn are left alone.
    A silhouette's line is full; a fold's (a pixel no silhouette asked for) moves `fold`
    greys the same way. In place on g."""
    top, rows = k['top'], k['rows']
    w, br, led = g[top:top + rows], k['brk'][top:top + rows], ledge[top:top + rows]
    cand = np.zeros(w.shape, bool)
    hit = np.zeros(w.shape, bool)
    sil = np.zeros(w.shape, bool)       # a silhouette asked for this pixel: its line is full
    for sh, a, c in ((0, np.s_[:, :-1], np.s_[:, 1:]), (3, np.s_[:-1, :], np.s_[1:, :])):
        bits = br[a] >> sh
        want = ((bits & 1) > 0) | (((bits & 2) > 0) & (level >= 2))
        onc = (bits & 4) > 0
        fused = want & (w[a] == w[c]) & ~led[a] & ~led[c]
        cand[a] |= want & ~onc
        cand[c] |= want & onc
        sil[a] |= ((bits & 1) > 0) & ~onc
        sil[c] |= ((bits & 1) > 0) & onc
        hit[a] |= fused & ~onc
        hit[c] |= fused & onc
    bg = k['bg'][top:top + rows]
    W = bg.shape[1]
    pb = np.pad(bg, ((0, 0), (VOL_THIN, VOL_THIN)))
    left = np.any([pb[:, VOL_THIN - d:VOL_THIN - d + W] for d in range(1, VOL_THIN + 1)], 0)
    right = np.any([pb[:, VOL_THIN + d:VOL_THIN + d + W] for d in range(1, VOL_THIN + 1)], 0)
    cand &= ~(left & right)
    hit &= ~(left & right)

    def around(m):                      # how many of the 8 neighbours are set
        pm = np.pad(m, 1).astype(np.uint8)
        H, W = m.shape
        return sum(pm[1 + dy:1 + dy + H, 1 + dx:1 + dx + W] for dy in (-1, 0, 1) for dx in (-1, 0, 1) if dy or dx)
    for _ in range(VOL_BRIDGE):
        hit = hit | (cand & (around(hit) > 0))
    hit &= around(hit) > 0
    step = np.where(sil[hit], 3, fold)
    w[hit] = np.where(w[hit] >= 2, np.maximum(w[hit].astype(int) - step, 0), np.minimum(w[hit].astype(int) + step, 3))


def _kit_elements(m, rot, b, wall):
    """View rot's elements in the kit's handedness: elem (0 none, else 1 + an index into
    elnames / elkinds, the map-wide names of the elements this view shows), edge (an
    element pixel beside another or none: the contour's black) and ring (a wall pixel
    outside every element beside one: 1 + that element's index, the first of up, down,
    left, right; the contour's white, a window's frame)."""
    el = elements(m)
    loc = b['elem']
    gid = np.where(loc > 0, el['g%d' % rot][np.maximum(loc, 1) - 1], -1) if len(el['g%d' % rot]) else np.full(loc.shape, -1)
    present = np.unique(gid[gid >= 0])
    assert len(present) < 256, 'look kit: more than 255 elements in a view'
    e = np.fliplr(np.where(gid >= 0, np.searchsorted(present, gid) + 1, 0)).astype(np.uint8)
    pad = np.pad(e, 1)
    nbs = (pad[:-2, 1:-1], pad[2:, 1:-1], pad[1:-1, :-2], pad[1:-1, 2:])
    edge = (e > 0) & np.any([nb != e for nb in nbs], 0)
    ring = np.zeros(e.shape, np.uint8)
    for nb in nbs:
        ring = np.where((ring == 0) & (e == 0) & (nb > 0) & wall, nb, ring)
    return dict(elem=e, edge=edge, ring=ring.astype(np.uint8), elnames=el['names'][present], elkinds=el['kind'][present])


def render(k, params, q=None):
    """A kit's full-canvas greys and ledge mask with these knobs (q: the thresholds of the
    look's percentiles, the kit's own by default). The reference the web client and the
    3DS repeat step for step; the bank style has its own, render_bank()."""
    p = normal(params)
    if str(k.get('rot')) in p['views']:      # this view's own lighting (user 2026-12-11)
        p = dict(p, **p['views'][str(k['rot'])])
    k = dict(k, **k['drawn'])                # the map's outer edge solid (_drawn)
    q = (k['q_top'] if p['thresholds'] else k['q']) if q is None else q
    small, bg = k['small'], k['bg']
    strong = q[1] + (q - q[1]) * p['contrast'] - p['brightness'] * (q[2] - q[0]) / 4
    plain = quantise(small, q)
    if p['crisp']:
        small = small + p['crisp'] * (k['mode'] - small)          # towards the commonest sample
    if p['unify']:
        # each material's mean in this view moved towards its four views' (matV -> matM):
        # one material, one tone whatever the view (user 2026-12-22: the shadows matter less
        # than a material keeping its grey when the camera turns)
        sel = k['mat'] >= 0
        mi = k['mat'][sel]
        small = small.copy()
        small[sel] = small[sel] + p['unify'] * (k['matM'][mi] - k['matV'][mi])
    if p['matter']:
        # each material's grain calmed and its mean moved towards its target (materials())
        s_ = p['matter']
        sel = k['mat'] >= 0
        mm, tt = k['matM'][k['mat'][sel]], k['matT'][k['mat'][sel]]
        small = small.copy()
        small[sel] = mm + (1 - s_ / 2) * (small[sel] - mm) + s_ * (tt - mm)
    if p['trees']:
        # a tree's materials each one grey: their target, no grain (user 2026-12-22: « les
        # arbres d'un seul ton, jamais noir et blanc »)
        sel = (k['grain'] == 2) & (k['mat'] >= 0)
        small = small.copy()
        small[sel] = k['matT'][k['mat'][sel]]
    if p['light']:
        small = small - p['light'] * k['side'] * (q[2] - q[0]) / 4  # + : the left-facing walls lighter
    if p['colour']:
        # the source's saturation, centred on the map's own median: + darkens the vivid
        # colours and lightens the pale ones (a quarter of the 25-82 spread a step at 0.5)
        small = small - p['colour'] * (k['sat'] - k['med']) * (q[2] - q[0]) / 2
    if p['relight'] and p['relight_view'] >= 0:
        # every view's left and right walls lit as the master view's (master_tables): row 0
        # this view's sides, row 1 + M the master's
        small = small.copy()
        mt = k['master']
        for i, s in enumerate((-1, 1)):
            sel = k['wside'] == s
            src, dst = mt[0, i], mt[1 + p['relight_view'], i]
            if sel.any() and src[0] >= 0 and dst[0] >= 0:
                v = small[sel]
                small[sel] = v + p['relight'] * (relit(v, src, dst) - v)
    elif p['relight'] and k['facing'].any():
        # each wall facing's luminance moved towards the lit facings' (relight_tables): the
        # PS1's fixed light burns the walls turned from it once view 0's thresholds cut them
        small = small.copy()
        rq = k['relight']
        for f in range(1, 5):
            sel = k['facing'] == f
            if sel.any():
                v = small[sel]
                small[sel] = v + p['relight'] * (relit(v, rq[f], rq[0]) - v)
    if p['blocks']:
        small = blocks_blur(small, block_masks(k), p['blocks'])
    g = quantise(small, strong)
    if p['shadow']:
        # the walls' black threshold alone, 15 points of their black share a step (+ =
        # fewer blacks): walls turned from the source's light go black (Mandalia's +x
        # walls, 76-86 %), the floors keep their greys
        wall = k['wall']
        if wall.any():
            share = float((small[wall] <= strong[0]).mean()) * 100
            shade = strong.copy()
            shade[0] = min(np.percentile(small[wall], min(100.0, max(0.0, share - 15 * p['shadow']))),
                           shade[1] - 1e-6)
            g[wall] = quantise(small[wall], shade)
    if p['blocks']:
        g = blocks_majority(g, block_masks(k))
    g[bg] = 0
    # the water: wet tiles' tops, and on a map not shipped the disc's water palettes too
    # (falls, banks' sides; a shipped bank keeps the recipe it was built with)
    water = k['water']
    g[water] = plain[water]
    for pal, step in p['offsets'].items():
        sel = (k['pal'] == int(pal)) & ~bg
        g[sel] = np.clip(g[sel].astype(int) + step, 0, 3)
    if p['seams']:
        sel = k['seam']
        if p['seams'] >= 2:                   # the water's; 3: and one other in two (a checkerboard)
            half = (np.add(*np.indices(sel.shape)) & 1) == 0 if p['seams'] == 3 else False
            sel = sel & (water | half)
        if p['blocks']:                       # natural ground in blocks: no seam lines on it
            sel = sel & ~((k['grain'] == 1) & ~water)
        g[sel] = np.minimum(g[sel] + 1, 3)
    t = np.concatenate([[0], treatments(p, k['elnames'], k['elkinds'])])
    if t.any():
        # the wall elements, each by its treatment: fill (a door black, a window dark grey
        # in a white frame, timber black where the wall is light) or contour (the rip kept,
        # its edge black inside and its ring white outside, as the sprites' outline)
        kd = np.concatenate([[255], k['elkinds']])
        e, r = k['elem'], k['ring']
        te, ke = t[e], kd[e]
        g[(te == 2) & (ke == 2) & (g <= 1)] = 3
        g[(te == 2) & (ke == 0)] = 3
        g[(te == 2) & (ke == 1)] = 2
        g[(te == 1) & k['edge']] = 3
        g[te == 3] = np.minimum(g[te == 3] + 1, 3)          # one grey darker
        g[te == 4] = np.maximum(g[te == 4].astype(int) - 1, 0)   # one grey lighter
        g[te == 5] = np.where(g[te == 5] <= 1, 0, 3)        # contrast: the greys pushed to white or black
        tr, kr = t[r], kd[r]
        g[(tr == 1) | ((tr == 2) & (kr == 1))] = 0
    g[k['under']] = p['under']                # the underside one grey, black by default (user 2026-12-11)
    mask = np.zeros(g.shape, bool)
    if p['style'] in ('c2', 'c2-light'):
        # isometric_style.outline's colours on its visibility-tested ledges; a ledge pixel
        # on the background stays black, as in the shipped banks (prepare_iso never
        # re-blanks them)
        mask = k['ledge'].copy()
        g[mask] = np.where(g[mask] >= (1 if p['style'] == 'c2-light' else 2), 0, 3)
    if k['outline_default'] if p['outline'] is None else p['outline']:
        g[k['outline']] = 0                   # the decor's white silhouette wins over the ledges
    r = k['rim'] if p['rim'] is None else p['rim']
    if r:
        g[(k['rimd'] > 0) & (k['rimd'] <= r)] = 3
    if p['volumes']:
        _volumes(g, k, p['volumes'], mask, p['fold'])
    if p['edge'] and p['style'] in ('c2', 'c2-light'):     # the outer edge's line beside water too
        on = (k['shore'] > 0) & ~(k['outline'] & bool(k['outline_default'] if p['outline'] is None else p['outline']))
        g[on] = np.where((k['shore'][on] == 2) & (p['under'] >= (1 if p['style'] == 'c2-light' else 2)), 0, 3)
        mask = mask | on
    s = k['still']                            # the stopped sails or gears over everything
    g[s == 5] = np.where(g[s == 5] < 2, 3, 0)
    on = (s > 0) & (s < 5)
    g[on] = s[on] - 1
    return g, mask & (s == 0)


def edges(k, g, level):
    """render()'s lines alone, in place on greys g that are not its own: the ledges, the decor's
    white silhouette and the volumes knob's (a story scene keeps its greys, scene_picture.look_greys)."""
    mask = k['ledge'].copy()
    g[mask] = np.where(g[mask] >= 2, 0, 3)
    g[k['border'] == 1] = 3                   # the map's outer edge in one colour, as drawn (_border)
    g[k['border'] == 2] = 0
    if k['outline_default']:
        g[k['outline']] = 0
    _volumes(g, k, level, mask)
    return g


def block_masks(k):
    """The blocks knob's two regions: natural ground's tops and its sides (each blurred
    and voted on its own, so a cliff never bleeds into the grass above it)."""
    nat = (k['grain'] == 1) & ~k['bg'] & ~k['under'] & ~k['water']
    return nat & ~k['wall'], nat & k['wall']


def blocks_blur(small, masks, r):
    """Each region's luminance replaced by its mean over the (2r+1)^2 square, counting only
    that region's pixels: the texture's grain becomes blocks that follow its broad light.
    Sums in row-major order of the offsets, dy then dx, the same in lookkit.js and lookkit.h."""
    out = small.copy()
    H, W = small.shape
    for sel in masks:
        if not sel.any():
            continue
        a = np.pad(np.where(sel, small, 0.0), r)
        c = np.pad(sel.astype(float), r)
        sa = np.zeros((H, W))
        sc = np.zeros((H, W))
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                sa += a[r + dy:r + dy + H, r + dx:r + dx + W]
                sc += c[r + dy:r + dy + H, r + dx:r + dx + W]
        out[sel] = sa[sel] / sc[sel]
    return out


def blocks_majority(g, masks):
    """One vote over each region: a pixel whose grey five or more of its eight neighbours
    in the region do not share, and that one grey holds, takes it (the darkest grey on a
    tie); read from the greys before the vote."""
    out = g.copy()
    H, W = g.shape
    for sel in masks:
        if not sel.any():
            continue
        pg = np.pad(g.astype(np.int16), 1, constant_values=-1)
        ps = np.pad(sel, 1)
        cnt = np.zeros((4, H, W), np.int16)
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                if dy or dx:
                    nb = pg[1 + dy:1 + dy + H, 1 + dx:1 + dx + W]
                    ns = ps[1 + dy:1 + dy + H, 1 + dx:1 + dx + W]
                    for c in range(4):
                        cnt[c] += (nb == c) & ns
        best = cnt.max(0)
        maj = 3 - np.argmax(cnt[::-1], 0)          # the darkest grey among the most counted
        here = np.take_along_axis(cnt, g[None].astype(np.intp), 0)[0]
        ch = sel & (best >= 5) & (here < best)
        out[ch] = maj[ch]
    return out


def render_bank(k, params):
    """The bank style on the window: the shipped greys, the palette offsets on the covered
    pixels, the rim around the coverage."""
    p = normal(params)
    top, rows = k['top'], k['rows']
    pal = k['pal'][top:top + rows]
    g = k['bank'].copy()
    for key_, step in p['offsets'].items():
        sel = (pal == int(key_)) & k['cover']
        g[sel] = np.clip(g[sel].astype(int) + step, 0, 3)
    if k['outline_default'] if p['outline'] is None else p['outline']:
        g[k['outline'][top:top + rows]] = 0
    r = k['rim'] if p['rim'] is None else p['rim']
    if r:
        g[(k['rimb'] > 0) & (k['rimb'] <= r)] = 3
    return g


WOB = np.array([0, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0, -1, -1, -1, -1, -1])


TONE_GREY = {'light': 1, 'dark': 2}   # the water's surface (user 2026-12-10: a constant grey under white glints)
TONE_SCALES = {'scales-light': (0, 1), 'scales-dark': (1, 2)}   # (base, scale): Lenalia's water (user 2026-12-10)


SCALES = [8392243, 409730, 14731009, 15212289, 2051076, 131296, 14891008, 532580, 7347724, 15736449, 12599796, 917536]
# the scales' tile (user 2026-12-11: "exactly Lenalia's, a constant, light and dark"): 12 rows
# of 24 columns, bit x of row y a scale at canvas column x, row y (mod 12 / 24) -- Lenalia's
# (77) water texture in its approved look, view 1, folded on its lattice (6 rows, 12 columns)
# by majority: 31 % scales, 92 % of that view's water pixels agree


def water_scale(top, rows, W):
    """The scales on the canvas rows top..top+rows of a view W wide: the constant SCALES tile,
    the same on every map (the clients repeat it: lookkit.js SCALES, lookkit.h lk_scales)."""
    y = np.arange(top, top + rows) % 12
    x = np.arange(W) % 24
    return (np.asarray(SCALES)[y][:, None] >> x[None, :]) & 1 > 0


def water_surface(g, wet, tone, scale=None):
    """The water's surface in one flat grey (user 2026-12-10: "light grey with white waves",
    whatever the look gives the PS1 texture): light 1, dark 2; 'texture' keeps the look's
    greys (the shipped maps' water); the scales two greys, a scale where `scale` (water_scale,
    on g's rows: Lenalia's constant tile) is set and the base elsewhere: scales-light white with light-grey scales,
    scales-dark light grey with dark-grey scales. In place on g, which it returns."""
    if tone in TONE_GREY:
        g[wet] = TONE_GREY[tone]
    elif tone in TONE_SCALES:
        base, sc = TONE_SCALES[tone]
        g[wet] = np.where(scale[wet], sc, base)
    return g


MIRROR_ROWS, MIRROR_FADE = 22, 16


def water_mirror(g, wet, deep=False, light=False):
    """The shore's mirror baked on the water (user 2026-12-18, "comme dans un lac avec
    montagne"; the Lenalia mock-up 29, water10.py p29): down each column, a wet run shows the
    scenery standing above its far edge upside down, MIRROR_ROWS deep, a grey darker (white
    stays white, light grey stays light, dark grey a light/dark checker, black dark grey) and
    half of it gone past MIRROR_FADE. The battle ripples it (surface effect 29, k_rowshift).
    `deep` (the pattern mirror-dark, Orbonne: user 2027-01-01): white becomes light grey too,
    so that a pale shore still reads in the water, and the white page around the map is no shore.
    `light` (mirror-light, user 2027-01-01, GIF 492: "il y a trop de noir"): dark grey becomes light
    grey and black the light/dark checker.
    In place on g (0 white .. 3 black), which it returns."""
    h, w = g.shape
    src = g.copy()
    tone = (1, 1, 2, 2) if deep else (0, 1, 1, 2) if light else (0, 1, 2, 2)
    checker = 3 if light else 2           # the source grey drawn as a light/dark checker
    page = np.zeros(g.shape, bool)
    if deep:
        from scipy import ndimage
        part = ndimage.label(g == 0)[0]
        rim = np.concatenate([part[0], part[-1], part[:, 0], part[:, -1]])
        page = np.isin(part, rim[rim > 0])
    for c in range(w):
        col = wet[:, c]
        r = 0
        while r < h:
            if not col[r]:
                r += 1
                continue
            s0 = r
            while r < h and col[r]:
                d = r - s0
                s = s0 - d - 1
                if d < MIRROR_ROWS and s >= 0 and not wet[s, c] and not page[s, c]:
                    v = tone[src[s, c]]
                    if src[s, c] == checker and (r + c) & 1:
                        v = 1
                    if d >= MIRROR_FADE and (r + c) & 1:
                        v = g[r, c]
                    g[r, c] = v
                r += 1
    return g


def water_frame(bits, unit, top, g, t, mode='still', tone='light'):
    """Frame t (the TI's 30 fps) of the battle's water over a view's final greys g (window
    rows, units drawn), as the decisions `water` and `water_tone` say -- what the Studio
    clients play over the TI picture (web/lookkit.js water, tools/ti3ds/src/lookkit.h
    lookkit_water: the same arithmetic). bits and unit are the kit's whole canvas (bits 4
    water top, 64 falling face; unit pixels are never touched). draw_glints: 2-px dashes
    on even rows at even columns, phase ((x/2)+3(y/2))&7 (4..7 never: half the dashes), one every 8 frames (rapid 4,
    static 0), cleared white on every tone; the surface flat (water_surface): light grey,
    dark grey, or the look's own texture ('texture', the shipped water). falls also
    pours the ropes of WATERFALL.md on the falling faces, one pixel down every 2 frames."""
    g = g.copy()
    if mode not in ('still', 'rapid', 'static', 'falls', 'plain'):
        return g
    rows, W = g.shape
    b = bits[top:top + rows].astype(np.int32)
    free = unit[top:top + rows] == 0
    y = np.arange(top, top + rows)[:, None]
    x = np.arange(W)[None, :]
    fall = (b & 64 > 0) & free if mode == 'falls' else np.zeros_like(free)
    wet = (b & 4 > 0) & free & ~fall
    ph = 0 if mode == 'static' else (t >> (2 if mode == 'rapid' else 3)) & 3
    right = np.zeros_like(wet)
    right[:, :-1] = wet[:, 1:]
    start = wet & right & (y % 2 == 0) & (x % 2 == 0) & ((((x >> 1) + 3 * (y >> 1)) & 7) == ph)
    dash = start.copy()
    dash[:, 1:] |= start[:, :-1]
    scale = water_scale(top, rows, W) if tone in TONE_SCALES else None
    water_surface(g, wet, tone, scale)
    if mode != 'plain':                      # plain: the glints off (decision fx_base), the surface alone
        g[dash] = 0
    if fall.any():
        i = y - (t >> 1) + 5 * (x >> 3)
        u = (x + WOB[i % 16]) % 8
        rope = np.where(u < 2 + (i % 14 < 6), 0, 1)
        g[fall] = np.broadcast_to(rope, g.shape)[fall]
    return g


def overlay(m, rot):
    """The preview units on the window as a plane: 0 nothing, 1 + the grey (0 white .. 3
    black) of a unit pixel -- ms.draw_units on the TI side, which the look never moves."""
    top, rows = window(m, rot)
    sentinel = np.full((rows, extract.SC_W), 7, np.uint8)
    drawn = ms.draw_units(sentinel, m, rot, ms.record(m)['units'], ms.source_view(m, rot)['diag'][top:top + rows],
                          True)
    out = np.zeros(drawn.shape, np.uint8)
    for i, v in enumerate(ms.GREYS):
        out[drawn == v] = i + 1
    return out


def kit_bytes(m, rot, units=True):
    """The kit of view rot as the clients read it, little-endian:
        'T3LK' u16 version, u16 W, u16 H (the canvas), u16 top, u16 rows (the window),
        u8 flags (1: a bank, 2: u32 indices, 4: the decor outline on by default), u8 default rim,
        u32 pairs,
        f64 q0 q1 q2 (the default percentiles' thresholds), f64 median saturation,
        u32 length of the zlib stream, u16 materials, u16 elements, then the stream:
        f64 luminance[pairs], f64 saturation[pairs], f64 commonest sample[pairs] (each distinct
        triple once),
        u16|u32 pair index[H*W], u8 bits[H*W] (1 background, 2 wall, 4 water, 8 ledge,
        16 covered by the bank, 32 the decor's white silhouette, 64 a falling face of a
        waterfall tile: the clients animate the water from 4 and 64, water_frame; 128 the
        untextured underside, painted the look's `under` grey), i8 palette[H*W], u8 rim[H*W] (low nibble: rim step,
        high: the bank's), u8 extra[H*W] (bits 0-1 bank grey, 4-6 unit pixel 1 + grey),
        f64 material mean[materials], f64 material target[materials], u8 material[H*W]
        (0 none, else 1 + its index), u8 marks[H*W] (1 wall facing left, 2 right, 4 seam,
        8 an element's edge, 16 / 32 any wall facing left / right: relight_view), u8 element kind[elements] (0 door P, 1 window F, 2 timber C),
        u16 element number[elements] (P3: kind 0, number 3), u8 element[H*W] (0 none, else
        1 + its index), u8 ring[H*W] (the element whose ring this wall pixel is, same),
        u8 breaks[H*W] (_breaks: bits 0-1 the right pair 1 silhouette 2 fold, 2 the line on the
        right pixel; 3-5 the same below), u8 facing[H*W] (0 none, else the wall facing 1-4
        relight moves), f64 relight[5*101] (relight_tables: the target's percentiles, then
        each facing's), f64 master[5*2*101] (master_tables: this view's left and right
        walls' percentiles, then views 0-3's; -1 a side too small), f64 material mean in this
        view[materials] (the unify knob: matV), u8 ground kind[H*W] (_grain: 1 natural
        ground, the blocks knob; 2 a tree, the trees knob; 0 the rest) -- these two since 8.
    After the stream, outside it (2026-12-22, no version change: a client that does not know
    it reads up to the stream's end and stops), f64 q_top q1 q2: the thresholds without the
    underside (the look's `thresholds` knob 1); then (2026-12-27) u32 length and a zlib stream,
    u8 shore[H*W]: the outer edge beside water, 1 a black line, 2 a white one (the `edge` knob 1);
    then (2026-12-28), on a map with stopped parts only, the same for u8 still[H*W] (_still).
    Bank planes and the units live on the window's rows of the canvas."""
    import struct
    import zlib
    mk = ('kitb', m, rot, units, _polyset(m), json.dumps([extract.decision(m, 'underside'), extract.decision(m, 'crop'),
                                                         ms.record(m)['units'] if units else None], default=str))
    with _mem_lock:
        if mk in _mem:
            return _mem[mk]
    k = kit(m, rot)
    k = dict(k, **k['drawn'])
    H, W = k['small'].shape
    top, rows = k['top'], k['rows']
    pairs, idx = np.unique(np.stack([k['small'], k['sat'], k['mode']], -1).reshape(-1, 3), axis=0, return_inverse=True)
    wide = len(pairs) > 0xFFFF
    bits = (k['bg'] * 1 | k['wall'] * 2 | k['water'] * 4 | k['ledge'] * 8 | k['outline'] * 32
            | k['falls'] * 64 | k['under'] * 128).astype(np.uint8)
    rimd = k['rimd'].astype(np.uint8).copy()
    extra = np.zeros((H, W), np.uint8)
    if 'bank' in k:
        bits[top:top + rows] |= (k['cover'] * 16).astype(np.uint8)
        rimd[top:top + rows] |= (k['rimb'] << 4).astype(np.uint8)
        extra[top:top + rows] |= k['bank'].astype(np.uint8)
    if units:
        extra[top:top + rows] |= (overlay(m, rot) << 4).astype(np.uint8)
    marks = ((k['side'] < 0) * 1 | (k['side'] > 0) * 2 | k['seam'] * 4 | k['edge'] * 8
             | (k['wside'] < 0) * 16 | (k['wside'] > 0) * 32).astype(np.uint8)
    body = b''.join([pairs[:, 0].astype('<f8').tobytes(), pairs[:, 1].astype('<f8').tobytes(),
                     pairs[:, 2].astype('<f8').tobytes(),
                     idx.reshape(-1).astype('<u4' if wide else '<u2').tobytes(), bits.tobytes(),
                     k['pal'].astype(np.int8).tobytes(), rimd.tobytes(), extra.tobytes(),
                     k['matM'].astype('<f8').tobytes(), k['matT'].astype('<f8').tobytes(),
                     (k['mat'] + 1).astype(np.uint8).tobytes(), marks.tobytes(),
                     k['elkinds'].astype(np.uint8).tobytes(),
                     np.asarray([int(n[1:]) for n in k['elnames']], '<u2').tobytes(),
                     k['elem'].astype(np.uint8).tobytes(), k['ring'].astype(np.uint8).tobytes(),
                     k['brk'].tobytes(), k['facing'].tobytes(), k['relight'].astype('<f8').tobytes(),
                     k['master'].astype('<f8').tobytes(), k['matV'].astype('<f8').tobytes(),
                     k['grain'].astype(np.uint8).tobytes()])
    assert len(k['matM']) < 256, 'look kit: more than 255 materials'
    z = zlib.compress(body, 6)
    head = b'T3LK' + struct.pack('<HHHHHBBI4dIHH', KIT_VERSION, W, H, top, rows, ('bank' in k) | 2 * wide | 4 * k['outline_default'],
                                 k['rim'], len(pairs), *k['q'], k['med'], len(z), len(k['matM']), len(k['elnames']))
    shore = zlib.compress(k['shore'].tobytes(), 6)
    out = head + z + struct.pack('<3d', *k['q_top']) + struct.pack('<I', len(shore)) + shore
    if k['still'].any():
        still = zlib.compress(k['still'].tobytes(), 6)
        out += struct.pack('<I', len(still)) + still
    with _mem_lock:
        _mem[mk] = out
    return out


def wire(params):
    """A look on one line for the console (map.txt lookp= / lookseed=, studio_3ds.inc
    st_parse_look): style index;contrast;brightness;shadow;colour;rim (-1 default);outline
    (-1 default);matter;crisp;light;seams;features (0 off, 1 contour, 2 fill);1 when the kit
    computes it;palette:step,...;element=treatment,... (P3=2: 0 off, 1 contour, 2 fill);volumes
    (0 off, 1 silhouettes, 2 and folds);fold (a fold's line 1, 2 greys or 3 full);relight (0
    the PS1's lighting .. 1 the wall facings equalised);relight_view (-1 by facing, 0-3 the
    master view);a view's own lighting R:relight:relight_view,...;under (the underside's grey
    0-3);thresholds (0 the whole geometry, 1 without the underside);unify (0..1);blocks (0-3);
    trees (0, 1);edge (0, 1) -- floats in repr, read back exactly."""
    p = normal(params)
    return '%d;%r;%r;%r;%r;%d;%d;%r;%r;%r;%d;%d;%d;%s;%s;%d;%d;%r;%d;%s;%d;%d;%r;%d;%d;%d' % (
        STYLES.index(p['style']), p['contrast'], p['brightness'], p['shadow'], p['colour'],
        -1 if p['rim'] is None else p['rim'], -1 if p['outline'] is None else p['outline'], p['matter'],
        p['crisp'], p['light'], p['seams'], p['features'], local(p),
        ','.join('%s:%d' % kv for kv in sorted(p['offsets'].items())),
        ','.join('%s=%d' % (n, TREATMENTS.index(t)) for n, t in p['elements'].items()), p['volumes'], p['fold'], p['relight'], p['relight_view'],
        ','.join('%s:%r:%d' % (r, v['relight'], v['relight_view']) for r, v in p['views'].items()), p['under'],
        p['thresholds'], p['unify'], p['blocks'], p['trees'], p['edge'])


def from_wire(line):
    """`wire` read back: the full look a console sends as its snapshot (user 2026-12-10: the
    Look taps of a minute sent as one state, not step by step). Only a local look travels so
    (the kit computes it), so the percentiles are the default ones."""
    f = line.strip().split(';')
    if len(f) not in (19, 20, 21, 22, 25, 26):
        raise ValueError('look wire: %d fields, 26 expected' % len(f))
    if f[12] != '1':
        raise ValueError('look wire: not a local look (its percentiles do not travel)')
    num = lambda v: int(v) if int(v) >= 0 else None
    return normal(dict(
        style=STYLES[int(f[0])], contrast=float(f[1]), brightness=float(f[2]), shadow=float(f[3]),
        colour=float(f[4]), rim=num(f[5]), outline=num(f[6]), matter=float(f[7]), crisp=float(f[8]),
        light=float(f[9]), seams=int(f[10]), features=int(f[11]),
        offsets={k: int(v) for k, v in (x.split(':') for x in f[13].split(',') if x)},
        elements={n: TREATMENTS[int(t)] for n, t in (x.split('=') for x in f[14].split(',') if x)},
        volumes=int(f[15]), fold=int(f[16]), relight=float(f[17]), relight_view=int(f[18]),
        views={r: dict(relight=float(a), relight_view=int(b)) for r, a, b in
               (x.split(':') for x in (f[19] if len(f) > 19 else '').split(',') if x)},
        under=int(f[20]) if len(f) > 20 else DEFAULT['under'],
        thresholds=int(f[21]) if len(f) > 21 else DEFAULT['thresholds'],
        unify=float(f[22]) if len(f) > 22 else DEFAULT['unify'],
        blocks=int(f[23]) if len(f) > 22 else DEFAULT['blocks'],
        trees=int(f[24]) if len(f) > 22 else DEFAULT['trees'],
        edge=int(f[25]) if len(f) > 25 else DEFAULT['edge']))


def snapshot(m, line, taps=0, author='user'):
    """A console's look as it stands (`from_wire`), saved as the map's look decision when it
    differs from the one in force: one decision, one undo for a minute of taps. Returns the
    look, None when nothing changed. The knobs are rounded to a hundredth as `step` does."""
    new = from_wire(line)
    for k in ('contrast', 'brightness', 'shadow', 'colour', 'matter', 'crisp', 'light', 'relight'):
        new[k] = round(new[k], 2)
    new['percentiles'] = normal(ms.decision(m, 'look'))['percentiles']
    if len(line.strip().split(';')) < 22:   # a console built before the thresholds knob keeps the PC's
        new['thresholds'] = normal(ms.decision(m, 'look'))['thresholds']
    if len(line.strip().split(';')) < 26:   # nor the edge knob
        new['edge'] = normal(ms.decision(m, 'look'))['edge']
    if new == normal(ms.decision(m, 'look')):
        return None
    ms.decide(m, 'look', {k: v for k, v in new.items() if v != DEFAULT[k]}, author,
              note='3DS : %s' % ('%d réglages' % taps if taps > 1 else 'réglage'))
    return new


def local(params):
    """Whether a client can compute this look from the kit alone (the default percentiles;
    every other knob is the kit's arithmetic)."""
    return normal(params)['percentiles'] == DEFAULT['percentiles']


rim = extract.rim                       # the game's rim (views() draws the same)


def front_masks(diag):
    """The two frontmost depth masks of each 8-pixel byte, as extract.views() packs them."""
    h = diag.shape[0]
    mk, dd = np.zeros(diag.shape, bool), diag.copy()
    for _ in range(2):
        thr = dd.reshape(h, extract.SC_W // 8, 8).max(2)
        front = (dd == np.repeat(thr, 8, 1)) & (dd >= 0)
        mk |= front
        dd = np.where(front, -1, dd)
    return mk


def row_costs(front):
    """Each row's ragged-depth bytes (fft.c depth_rows): 4 + four planes over its even span."""
    out = np.full(front.shape[0], 4)
    for y in range(front.shape[0]):
        nz = np.nonzero(np.packbits(front[y]))[0]
        if len(nz):
            out[y] += 4 * (((int(nz[-1]) + 2) & ~1) - (int(nz[0]) & ~1))
    return out


def window(m, rot=None):
    """(top, rows) of map m's scene window, the same for its four views: a shipped map's own,
    else the crop decision (rows, offset below the first lit row), else the whole content
    of a scene map, or when it fits SC_HMAX, else the SC_HMAX rows that cost the least depth over the worst view
    (the census's cheapest window)."""
    if m in ms.SHIPPED:                  # (its rows written down: the views are built from it,
        return ms.SHIPPED[m]['top'], ms.SHIPPED[m]['rows']   # tools/record_views.py)
    k = ('win', m, _polyset(m), json.dumps([ms.decision(m, 'crop'), ms.scene_views(m)]))
    with _mem_lock:
        if k in _mem:
            return _mem[k]
    seen = ms.scene_views(m)             # a scene map: its scenes' views whole, their own window cuts them
    fronts = [front_masks(np.fliplr(base(m, r)['diag'])) for r in seen or range(4)]
    lit = [np.nonzero(f.any(1))[0] for f in fronts]
    lo = min(int(x[0]) for x in lit if len(x))
    hi = max(int(x[-1]) for x in lit if len(x)) + 1
    crop = None if seen else ms.decision(m, 'crop')      # (a scene has no depth budget to crop for)
    if crop:
        rows, off = crop
        out = (lo + off, rows)
    elif seen or hi - lo <= ms.SC_HMAX:
        out = (lo, hi - lo)
    else:
        costs = np.max([row_costs(f) for f in fronts], 0)
        sums = np.convolve(costs[lo:hi], np.ones(ms.SC_HMAX, int), 'valid')
        out = (lo + int(np.argmin(sums)), ms.SC_HMAX)
    with _mem_lock:
        _mem[k] = out
    return out


def view(m, rot, params=None):
    """The preview bank of view rot: what an export with these decisions would ship (grey,
    coverage, ragged depth bytes on the window), without writing a bank. Style 'bank': the
    shipped bank itself, with the offsets applied on top.

    Kept in memory per look and geometry, read-only: a 3DS push asks the verdict several
    times and each asked the four views again, half a second each for the ledges
    (isometric_style.outline) -- 5 to 8 s of a push that sent 4 KB of text (2026-12-09)."""
    p = normal(params)
    k = ('view', m, rot, key(p), _polyset(m), json.dumps([extract.decision(m, 'underside'),
                                                           extract.decision(m, 'crop')]))
    with _mem_lock:
        if k in _mem:
            return _mem[k]
    out = _view(m, rot, p)
    for a in out.values():
        if isinstance(a, np.ndarray):
            a.flags.writeable = False
    with _mem_lock:
        if sum(1 for x in _mem if x[0] == 'view') > 256:
            for x in [x for x in _mem if x[0] == 'view']:
                del _mem[x]
        _mem[k] = out
    return out


def _view(m, rot, p):
    top, rows = window(m, rot)
    diag = np.fliplr(base(m, rot)['diag'])
    if p['style'] == 'bank':
        if m not in ms.SHIPPED:
            raise ValueError('look: map %d has no shipped bank' % m)
        s = ms.shipped_view(m, rot)
        pal = np.fliplr(base(m, rot)['pal'])[top:top + rows]
        g = render_bank(kit(m, rot), p)
        return dict(grey=g, ledges=np.zeros(g.shape, bool), cover=s['cover'], depth=s['depth'],
                    rows=rows, width=s['width'], top=top, pal=pal)
    g, mask = grey(m, rot, p)
    front = front_masks(diag)[top:top + rows]
    return dict(grey=g[top:top + rows], ledges=mask[top:top + rows], cover=(diag >= 0)[top:top + rows],
                depth=int(row_costs(front).sum()), rows=rows, width=extract.SC_W, top=top,
                pal=np.fliplr(base(m, rot)['pal'])[top:top + rows])


# ---------------------------------------------------------------- the scores

SCORE_FR = dict(balance='équilibre des gris', edges='arêtes / pixel', step='écart moyen entre voisins',
                materials='séparation des matières', relief='relief lisible', units='contraste unités',
                specks='points isolés', score='note')


SCORE_TERMS = ('balance', 'edges', 'materials', 'relief', 'units', 'specks', 'step')
SCORE_W0 = dict(balance=2, edges=1.5, materials=1, relief=1, units=.6, specks=-6, step=-1)   # the starting weights


def score_terms(s):
    """The terms `score` weighs, from the raw numbers: edges saturate at .35, the step
    counts by its distance to .55."""
    return dict(balance=s['balance'], edges=min(s['edges'] / .35, 1), materials=s['materials'], relief=s['relief'],
                units=s['units'], specks=s['specks'], step=abs(s['step'] - .55))


def scores(m, v, units=None):
    """Numbers a look is judged on (the auto mode ranks variants by `score`):
      balance   entropy of the four greys over the map, 0..1 (1: equal shares);
      edges     share of map pixels whose right or lower neighbour differs;
      step      mean grey difference between neighbours (texture strength);
      materials share of palette boundaries drawn as a grey change;
      relief    share of ledge pixels that differ from both sides' greys;
      units     mean |grey under a unit's feet - the outline's white| over the roster's
                tiles: a mid or dark floor keeps the white outline readable;
      specks    share of map pixels alone in their grey among their 8 neighbours (detail
                under 2 px, which the LCD loses).
    score = a weighted sum of score_terms(), higher is better: SCORE_W0, or the weights
    ledger.recalibrate() adopted from the user's kept/rejected looks (score_weights.json beside
    the ledger, adopted only when they predict held-out choices better)."""
    g = v['grey'].astype(int)
    on = v['cover']
    n = max(int(on.sum()), 1)
    hist = np.bincount(g[on], minlength=4) / n
    nzh = hist[hist > 0]
    balance = float(-(nzh * np.log(nzh)).sum() / np.log(4))
    dx = (g[:, 1:] != g[:, :-1]) & on[:, 1:] & on[:, :-1]
    dy = (g[1:] != g[:-1]) & on[1:] & on[:-1]
    edges = float((dx.sum() + dy.sum()) / n)
    step = float((np.abs(np.diff(g, axis=1))[on[:, 1:] & on[:, :-1]].sum()
                  + np.abs(np.diff(g, axis=0))[on[1:] & on[:-1]].sum()) / (2 * n))
    pal = v['pal'].astype(int)
    bx = (pal[:, 1:] != pal[:, :-1]) & (pal[:, 1:] >= 0) & (pal[:, :-1] >= 0)
    materials = float(((g[:, 1:] != g[:, :-1]) & bx).sum() / max(int(bx.sum()), 1))
    lm = v['ledges']
    if lm.any():
        ys, xs = np.nonzero(lm[1:-1, 1:-1])
        ys, xs = ys + 1, xs + 1
        here = g[ys, xs]
        relief = float(((here != g[ys - 1, xs]) & (here != g[ys + 1, xs])
                        | (here != g[ys, xs - 1]) & (here != g[ys, xs + 1])).mean())
    else:
        relief = 0.0
    pad = np.pad(g, 1, constant_values=-1)
    same = sum((pad[1 + dy_:1 + dy_ + g.shape[0], 1 + dx_:1 + dx_ + g.shape[1]] == g).astype(int)
               for dy_ in (-1, 0, 1) for dx_ in (-1, 0, 1) if dy_ or dx_)
    specks = float(((same == 0) & on).sum() / n)
    unit = 0.0
    if units:
        vals = []
        for u in units:
            try:
                sx, sy = ms.project(m, v.get('rot', 0), u['x'] + .5, u['z'] + .5, ms.tile(m, u['x'], u['z'])['h'])
            except Exception:
                continue
            sx, sy = int(sx), int(sy)
            patch = g[max(sy - 2, 0):sy + 3, max(sx - 6, 0):sx + 7]
            if patch.size:
                vals.append(float(np.mean(patch)) / 3)
        unit = float(np.mean(vals)) if vals else 0.0
    t = score_terms(dict(balance=balance, edges=edges, materials=materials, relief=relief, units=unit,
                         specks=specks, step=step))
    import ledger                       # SCORE_W0, or the weights recalibrated on the user's choices
    w = ledger.score_weights()
    score = 0.0
    for k in SCORE_TERMS:
        score += w[k] * t[k]
    return dict(balance=round(balance, 3), edges=round(edges, 3), step=round(step, 3),
                materials=round(materials, 3), relief=round(relief, 3), units=round(unit, 3),
                specks=round(specks, 4), score=round(score, 3))


# ---------------------------------------------------------------- the user's greys (2026-12-22)

# The user's approved looks, measured: the four greys' shares (white, light, dark, black) on
# the terrain less the underside, floors and walls apart, and the mean tone (0 white .. 3
# black), over their twelve approved looks of 2026-12-22 (16 and 88, plain C2 of 2026-11-23,
# left out). Claude's looks of that day were judged « beaucoup trop fades, beaucoup trop
# clairs »: their walls had 23 % black and 30 % white against these 32 % and 22 %.
# ledger.look_target() gives the target in force: TARGET0, or look_target.json beside the
# ledger once ledger.retarget(adopt=True) measured the user's final looks again.
TARGET0 = dict(floor=[.281, .273, .259, .187], wall=[.224, .196, .263, .318], tone=1.454,
               maps=[22, 32, 34, 50, 56, 72, 74, 76, 77, 85, 91, 103])
TONE_W = .5                             # a view's tone gap (greys) against the histograms' L1
LIGHTINGS = [(-1, 0.0)] + [(v, s) for v in range(-1, 4) for s in (.25, .5, .75, 1.0)]   # (relight_view, relight)
VIEW_GAIN = .02                         # the fit a view must gain to keep its own lighting
CAL_CONTRASTS = (.45, .55, .65, .75, .85, .95, 1.05, 1.15)
CAL_BRIGHTNESS = (-2, -1.5, -1, -.5, 0, .5, 1)   # up to +1: the thresholds without the underside darken
CAL_SHADOWS = (-1, 0)
CAL_VOLUMES = (1, 2)                    # the user's « silhouette ou plein »: silhouettes, or folds drawn full
CAL_THRESHOLDS = (1, 0)                 # without the underside first: it wins ties


def parts(m, rot):
    """View rot's terrain less the underside, as floor and wall masks of the window."""
    k = kit(m, rot)
    v = view(m, rot, DEFAULT)
    t, n = v['top'], v['rows']
    top = (v['cover'] > 0) & ~k['under'][t:t + n].astype(bool)
    wall = k['wall'][t:t + n].astype(bool)
    return top & ~wall, top & wall, top


def _shares(g):
    return np.bincount(g.ravel().astype(int), minlength=4)[:4] / max(g.size, 1)


def fit(m, rot, p, target=None):
    """How far view rot of look p lies from the user's greys: the L1 distance of its floor and
    wall shares to the target's (weighted by their pixels), plus TONE_W x its tone's gap to
    the target tone, so every view of a map lands on one tone. {cost, dist, tone}."""
    if target is None:
        import ledger
        target = ledger.look_target()
    g = view(m, rot, p)['grey']
    fl, wa, top = parts(m, rot)
    nf, nw = int(fl.sum()), int(wa.sum())
    dist = (nf * np.abs(_shares(g[fl]) - target['floor']).sum()
            + nw * np.abs(_shares(g[wa]) - target['wall']).sum()) / max(nf + nw, 1)
    tone = float((_shares(g[top]) * np.arange(4)).sum())
    return dict(cost=float(dist + TONE_W * abs(tone - target['tone'])), dist=float(dist), tone=tone)


def lightings(m, p=None, target=None):
    """The wall lightings the auto mode tries before the styles: by facing at 0 %, and by
    facing or each master view at 25, 50, 75, 100 %, with the look p's other knobs (the look
    in force by default); each with its share of black wall pixels per view and its fit to
    the user's greys (fit()), ranked by the mean fit (ties: the gentler, then by facing).
    Until 2026-12-22 the rank was the fewest black walls (user 2026-12-10): it chose 100 %
    on six maps of eleven and washed the walls out (23 % black against the user's 32 %).
    Then per view (user 2026-12-11): a view draws with its own pair alone, so each view's
    best of the same candidates is read off the same table; a view whose best beats the
    common one by VIEW_GAIN or more gets it in `views`, and that lighting (the common best
    plus those views) heads the list. Every entry carries `views`."""
    p = normal(ms.decision(m, 'look') if p is None else p)
    if p['style'] == 'bank':
        return [dict(relight_view=p['relight_view'], relight=p['relight'], views={}, black=[], mean=0.0, fit=[], cost=0.0)]
    if target is None:
        import ledger
        target = ledger.look_target()
    ks = [kit(m, r) for r in range(4)]
    out = []
    for rv, rl in LIGHTINGS:
        black, fits = [], []
        q = dict(p, relight=rl, relight_view=rv, views={})
        for r, k in enumerate(ks):
            g, _ = render(k, q, thresholds(m, p['percentiles'], p['thresholds']))
            black.append(round(100 * float((g[k['wall']] == 3).mean()), 1) if k['wall'].any() else 0.0)
            fits.append(round(fit(m, r, q, target)['cost'], 4))
        out.append(dict(relight_view=rv, relight=rl, views={}, black=black, mean=round(float(np.mean(black)), 1),
                        fit=fits, cost=round(float(np.mean(fits)), 4)))
    return per_view(out)


def per_view(out):
    """lightings()' ranking: the common candidates by mean fit (ties the gentler, then by
    facing), then, when a view's best beats the common best's by VIEW_GAIN, the common
    best with those views' own pairs at the head."""
    gentle = lambda r: (r['relight'], r['relight_view'] >= 0)
    out = sorted(out, key=lambda r: (r['cost'], *gentle(r)))
    top, views, black, fits = out[0], {}, list(out[0]['black']), list(out[0]['fit'])
    for i in range(len(fits)):
        b = min(out, key=lambda r: (r['fit'][i], *gentle(r)))
        if b['fit'][i] <= top['fit'][i] - VIEW_GAIN:
            views[str(i)] = dict(relight=b['relight'], relight_view=b['relight_view'])
            black[i], fits[i] = b['black'][i], b['fit'][i]
    if views:
        out.insert(0, dict(top, views=views, black=black, mean=round(float(np.mean(black)), 1),
                           fit=fits, cost=round(float(np.mean(fits)), 4)))
    return out


COH_W = .5          # coherence() against fit(): a material a grey apart between two views costs half a fit
COH_MIN = 40        # a material's pixels in a view to count in coherence()
GRAIN_TARGET = .15  # odd pixels on natural ground: the desert the user made by hand (76: .144)
GRAIN_BAND = .03    # no cost within the band: fewer is flat (« un bloc de couleur »), more is noise
GRAIN_W = 2.0
DET_MIN = 300       # a wall material's pixels in a view to count in the detail term
DET_W = 1.0         # rule 4: a wall's texture lost (its darkest fifth not one grey under its lighter half)
CAL_UNIFY = (0, .5, 1)
CAL_UNIFY_FINE = (0, .25, .5, .75, 1)
CAL_BLOCKS = (0, 1, 2, 3)


def _odd(g, sel):
    """Pixels of sel whose grey is not the commonest among their neighbours in sel (counted
    when five or more share one), and the number of sel's pixels."""
    H, W = g.shape
    pg = np.pad(g.astype(np.int16), 1, constant_values=-1)
    ps = np.pad(sel, 1)
    cnt = np.zeros((4, H, W), np.int16)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            if dy or dx:
                nb = pg[1 + dy:1 + dy + H, 1 + dx:1 + dx + W]
                ns = ps[1 + dy:1 + dy + H, 1 + dx:1 + dx + W]
                for c in range(4):
                    cnt[c] += (nb == c) & ns
    return int((sel & (cnt.argmax(0) != g)).sum()), int(sel.sum())


def assess(m, p, target=None, views=(0, 1, 2, 3)):
    """A look judged on the user's rules of 2026-12-22, from one render of each view:
      fits       fit() per view: the user's greys;
      coherence  rule 1, « une matière = un même ton dans les 4 vues »: per material, the
                 spread (greys) of its mean grey between the views showing COH_MIN pixels of
                 it, weighted by its smallest such view (terrain less the underside, the
                 water and the ledges);
      grain      rule 2, « le sol et le feuillage en blocs, pas en moucheture »: the share of
                 natural ground's top pixels (NATURAL) whose grey its neighbours do not
                 share (_odd); None on a map without any;
      detail     rule 4, « garder les détails lisibles (dalles, colombages, tuiles…) sans en
                 faire des blocs »: per wall material of DET_MIN pixels or more in a view (not
                 natural ground), how far its source's darkest fifth (joints, timber, cracks)
                 falls short of one grey under its lighter half, weighted by its pixels
                 (Zaland's ramparts lost their joints at 4 % black: the user 2026-12-22);
      cost       mean fit + COH_W x coherence + GRAIN_W x grain's distance past
                 GRAIN_TARGET +- GRAIN_BAND + DET_W x detail."""
    if target is None:
        import ledger
        target = ledger.look_target()
    fits, per, odd, nat, dl, dw = [], {}, 0, 0, 0.0, 0
    for r in views:
        k = kit(m, r)
        v = view(m, r, p)
        t, n = v['top'], v['rows']
        g = v['grey']
        fl, wa, top = parts(m, r)
        nf, nw = int(fl.sum()), int(wa.sum())
        dist = (nf * np.abs(_shares(g[fl]) - target['floor']).sum()
                + nw * np.abs(_shares(g[wa]) - target['wall']).sum()) / max(nf + nw, 1)
        tone = float((_shares(g[top]) * np.arange(4)).sum())
        fits.append(dict(cost=float(dist + TONE_W * abs(tone - target['tone'])), dist=float(dist), tone=tone))
        mat = k['mat'][t:t + n]
        sel = top & ~k['water'][t:t + n] & ~v['ledges'] & (mat >= 0)
        ids = mat[sel]
        cnt = np.bincount(ids, minlength=len(k['matM']))
        sm = np.bincount(ids, weights=g[sel].astype(float), minlength=len(k['matM']))
        for i in np.nonzero(cnt >= COH_MIN)[0]:
            per.setdefault(int(i), []).append((sm[i] / cnt[i], int(cnt[i])))
        o, c = _odd(g, top & ~k['wall'][t:t + n] & (k['grain'][t:t + n] == 1) & ~k['water'][t:t + n])
        odd, nat = odd + o, nat + c
        src = k['small'][t:t + n]
        ws = wa & ~v['ledges'] & (k['grain'][t:t + n] == 0) & (mat >= 0)
        wids = mat[ws]
        for i in np.nonzero(np.bincount(wids, minlength=len(k['matM'])) >= DET_MIN)[0]:
            s_ = ws & (mat == i)
            lum, gg = src[s_], g[s_].astype(float)
            lo, hi = np.percentile(lum, 20), np.percentile(lum, 50)
            dk, br = gg[lum <= lo], gg[lum >= hi]
            if len(dk) and len(br):
                dl += len(lum) * max(0.0, 1 - float(dk.mean() - br.mean()))
                dw += len(lum)
    tot = w = 0.0
    for x in per.values():
        if len(x) > 1:
            wt = min(c for _, c in x)
            tot += wt * (max(a for a, _ in x) - min(a for a, _ in x))
            w += wt
    coh = tot / w if w else 0.0
    grain = odd / nat if nat else None
    gp = max(0.0, abs(grain - GRAIN_TARGET) - GRAIN_BAND) if grain is not None else 0.0
    det = dl / dw if dw else 0.0
    mf = float(np.mean([f['cost'] for f in fits]))
    return dict(fits=fits, coherence=coh, grain=grain, detail=det, fit=mf,
                cost=mf + COH_W * coh + GRAIN_W * gp + DET_W * det)


def calibrate(m, base=None, target=None, contrasts=CAL_CONTRASTS, brightness=CAL_BRIGHTNESS, shadows=CAL_SHADOWS,
              volumes=CAL_VOLUMES, views=(0, 1, 2, 3), thresholds=CAL_THRESHOLDS, unify=CAL_UNIFY, blocks=CAL_BLOCKS):
    """The user's recipe (2026-12-22), fitted to their greys and judged on their rules
    (assess()): C2, volumes silhouettes or full folds, contrast / brightness / shadow and the
    thresholds searched; base's other knobs (crisp, matter, colour, offsets, elements...) kept.
    After the blind duel of b004 (user 2026-12-22: « une matière = un même ton dans les 4
    vues », « je m'en fiche des zones d'ombre ») one lighting for the four views and the
    unify knob, never a lighting per view: it turned a material from black to light grey
    between two views (Zaland 35, coherence .75 -> .39 without it). Trees one grey whenever
    the map has some (rule 3); blocks searched for natural ground (rule 2), the seams « eau + 50 % »
    kept (the user's recipe), off natural ground under blocks (render).
    Coordinate search, cheap stage first: lighting x unify, then blocks x volumes,
    then contrast x brightness x shadow x thresholds, then the first and the last again.
    Returns {look (full), cost (assess), fits (per view), tone, spread, coherence, grain,
    by_thresholds {1: best cost, 0: ...}}."""
    if target is None:
        import ledger
        target = ledger.look_target()
    keep = {k: v for k, v in normal(base).items()
            if k not in ('style', 'seams', 'volumes', 'fold', 'contrast', 'brightness', 'shadow', 'relight',
                         'relight_view', 'views', 'thresholds', 'percentiles', 'unify', 'blocks', 'trees')}
    trees = int(any((kit(m, r)['grain'] == 2).any() for r in views))
    natural = any((kit(m, r)['grain'] == 1).any() for r in views)
    cur = dict(keep, style='c2', seams=3, volumes=max(volumes), fold=3, contrast=.75, brightness=0.0, shadow=0.0,
               thresholds=thresholds[0], relight=.5, relight_view=-1, views={}, unify=max(unify), trees=trees, blocks=0)
    seen = {}

    def cost(p):
        k = key(normal(p))
        if k not in seen:
            seen[k] = assess(m, p, target, views)
        return seen[k]['cost']

    def best(cands):
        return min(cands, key=lambda p: (cost(p), p.get('blocks', 0)))

    by_th = {}

    def stage(name):
        nonlocal cur
        if name == 'light':
            cur = best([dict(cur, relight_view=rv, relight=rl, unify=u) for rv, rl in LIGHTINGS for u in unify])
            if len(unify) > 1:
                cur = best([dict(cur, unify=u) for u in CAL_UNIFY_FINE])
        elif name == 'grain':
            bl = blocks if natural else (0,)
            cur = best([dict(cur, blocks=b, volumes=v) for b in bl for v in volumes])
        else:
            cands = [dict(cur, contrast=c, brightness=br, shadow=sh, thresholds=th)
                     for th in thresholds for c in contrasts for br in brightness for sh in shadows]
            for p in cands:
                by_th[p['thresholds']] = min(by_th.get(p['thresholds'], 9e9), cost(p))
            cur = best(cands)
    for name in ('light', 'grain', 'fit', 'light', 'grain', 'fit'):
        stage(name)
    p = normal(cur)
    a = seen[key(p)]
    tones = [x['tone'] for x in a['fits']]
    return dict(look=p, cost=a['cost'], fits=[round(x['cost'], 4) for x in a['fits']], fit=a['fit'],
                tone=float(np.mean(tones)), spread=max(tones) - min(tones), coherence=a['coherence'],
                grain=a['grain'], detail=a['detail'], by_thresholds={t: round(v, 4) for t, v in by_th.items()})


def LIGHTING_FR(li):
    """A lighting in words: the common pair, then each view's own."""
    t = '%s %d %%' % (RELIGHT_VIEW_FR(li['relight_view']), round(100 * li['relight']))
    for r, o in sorted(li.get('views', {}).items()):
        t += ' ; vue %s : %s %d %%' % (r, RELIGHT_VIEW_FR(o['relight_view']), round(100 * o['relight']))
    return t


def grid(m, rot=0, styles=None, contrasts=(.45, .65, .85), brightness=(-1, 0, 1), volumes=(0, 1, 2), extra=None,
         light=None):
    """The variants the auto mode compares: every style x contrast x brightness x volumes on
    view rot (the record's offsets kept; the bank style draws no volumes), each with its
    scores. Sorted best first. The score ranks volumes 2 > 1 > 0 on every map tried (85, 22,
    74, 28, 56: more edges, a stronger step), the user's own verdict on them. light: the
    wall lighting every variant takes ({relight, relight_view}, lightings())."""
    current = normal(ms.decision(m, 'look'))
    out = []
    styles = styles or [s for s in STYLES if s != 'bank' or m in ms.SHIPPED]
    for s in styles:
        for c in (contrasts if s != 'bank' else (current['contrast'],)):
            for br in (brightness if s != 'bank' else (0,)):
                for vol in (volumes if s != 'bank' else (current['volumes'],)):
                    p = dict(current, style=s, contrast=c, brightness=br, volumes=vol, **(light or {}))
                    v = view(m, rot, p)
                    v['rot'] = rot
                    out.append(dict(params=normal(p), key=key(p), scores=scores(m, v, ms.record(m)['units']),
                                    current=key(p) == key(current)))
    out.sort(key=lambda r: -r['scores']['score'])
    return out


def auto(m, rot=0, author='claude'):
    """The auto mode ("la baguette magique"): rank the variants and, when the best is not
    the look in force, PROPOSE it (the user approves; a locked look refuses). The wall
    lighting first (lightings(): the nearest the user's greys over the four views, each view its own where it gains), then the
    styles on view rot with it. Claude reads the variant sheet before trusting the numbers:
    they find a candidate, the eye decides."""
    li = lightings(m)[0]
    g = grid(m, rot, light=dict(relight=li['relight'], relight_view=li['relight_view'], views=li['views']))
    import ledger                       # near-equal scores: the variant nearest the user's taste first
    g = ledger.safe(ledger.rank_auto, m, g) or g
    best = g[0]
    cur = next((r for r in g if r['current']), None)
    if cur is None:                     # the look in force outside the grid (another lighting): scored alone
        p = normal(ms.decision(m, 'look'))
        v = view(m, rot, p)
        v['rot'] = rot
        cur = dict(params=p, key=key(p), scores=scores(m, v, ms.record(m)['units']), current=True)
    out = dict(best=best, current=cur, proposed=False, ranked=g, lighting=li)
    if cur is None or best['key'] != cur['key']:
        params = {k: v for k, v in best['params'].items() if v != DEFAULT[k]}
        why = 'auto, vue %d : note %.3f contre %.3f pour le look en vigueur (%s) ; éclairage %s : %s %% de murs noirs' % (
            rot, best['scores']['score'], cur['scores']['score'] if cur else float('nan'),
            ', '.join('%s %s' % (SCORE_FR[k], v) for k, v in best['scores'].items() if k != 'score'),
            LIGHTING_FR(li), '/'.join('%g' % b for b in li['black']))
        ms.decide(m, 'look', params, author, note=why)
        out['proposed'] = True
    return out


def sheet(m, rot, ranked, n=6, scale=1):
    """The variants side by side with their scores (the user and Claude judge on this)."""
    from PIL import Image, ImageDraw, ImageFont
    try:
        font = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 11)
    except OSError:
        font = ImageFont.load_default()
    pics = []
    for r in ranked[:n]:
        v = view(m, rot, r['params'])
        pics.append((Image.fromarray(ms.GREYS[v['grey']]), r))
    w, h = pics[0][0].size
    cols = 3
    out = Image.new('RGB', (cols * (w + 8) + 8, -(-len(pics) // cols) * (h + 40) + 8), 'white')
    d = ImageDraw.Draw(out)
    for i, (img, r) in enumerate(pics):
        x, y = 8 + (i % cols) * (w + 8), 8 + (i // cols) * (h + 40)
        out.paste(img.convert('RGB'), (x, y + 32))
        p, s = r['params'], r['scores']
        d.text((x, y), '#%d %s c%.2f b%+g v%d%s  note %.3f' % (i + 1, p['style'], p['contrast'], p['brightness'],
                                                             p['volumes'], ' *' if r['current'] else '', s['score']),
               fill='black', font=font)
        d.text((x, y + 15), 'gr %.2f ar %.2f mat %.2f rel %.2f un %.2f pts %.3f'
               % (s['balance'], s['edges'], s['materials'], s['relief'], s['units'], s['specks']),
               fill=(80, 80, 80), font=font)
    if scale > 1:
        out = out.resize((out.width * scale, out.height * scale), Image.NEAREST)
    return out
