"""E5 of the Effects Studio (EFFECT_STUDIO.md): an approved verdict becomes what the ISO
extractor builds. It writes the effect's line(s) in campaign/effects.json, its bank in the
campaign Makefile (FX_BANKS and the export rule) and its row in EFFECT_CHOICES.md, then
`effect_manifest.py record` exports the bank FROM THE DISC and writes its sha256 and figures.
Nothing the Studio filmed or exported is ever copied: the record holds choices, the
generator rebuilds the bytes (`make from-iso`, `golden-refresh` in the ship-gate).

EFFECTS SHIPPING IS FROZEN (user 2026-12-17) until the user says otherwise: `plan()` only
says what would change; `apply()` needs the user's approved verdict AND `confirm=True`,
which only a human's explicit "livre EID" may set (the CLI's --apply).

  keep / variant   a bank of its own: 'bank' line for the effect's ability, 'shared' lines
                   for the other abilities the disc plays the same effect with
  share            'shared' lines: this effect's abilities play the representative's bank,
                   which must already ship (a bank is never copied)
  drop             nothing to ship (refused for a shipped effect: removing one is not E5's)"""
import json
import re
from pathlib import Path

import fxdecide as D
import fxstudio as F

MAKEFILE = F.CAMPAIGN / 'Makefile'
CHOICES = F.CAMPAIGN / 'EFFECT_CHOICES.md'
DEPS = '$(FX_MANIFEST) ../tools/effect_export.py ../tools/effect_anim.py ../tools/effect_rip.py data/.fxpool'


def _abilities(t, eff):
    return [a for a, e in enumerate(t['effect']) if e == eff and t['names'][a]]


def plan(eid, rows=None, t=None):
    """{entries: [...effects.json lines], bank: name or None, rule: Makefile text or None,
    choice: EFFECT_CHOICES row or None, refused: why or None}. Writes nothing."""
    t = t or F.disc_tables()
    rows = rows or F.catalogue(t)
    rec = D.load(eid)
    v = rec.get('verdict')
    out = dict(id=eid, entries=[], bank=None, rule=None, choice=None, refused=None)
    if not v or v['state'] != 'approved' or v['by'] != 'user':
        out['refused'] = 'pas de verdict validé par toi'
        return out
    man = json.loads(F.SHIPPED.read_text())
    have = {e['ability'].lower(): e for e in man['effects']}
    eff = int(eid[1:])
    abil = [a for a in _abilities(t, eff)]
    r = next((x for x in rows if x['id'] == eid), None)
    main = (r and r['ability']) if r and r['ability'] is not None else (abil[0] if abil else None)
    if main is None:
        out['refused'] = 'aucune capacité ne joue cet effet'
        return out
    order = [main] + [a for a in abil if a != main]
    fresh = [a for a in order if '0x%03x' % a not in have]
    if v['value'] == 'drop':
        out['refused'] = 'abandonné : rien à livrer' if not (r and r['shipped']) else \
            'abandonner un effet livré n\'est pas du ressort d\'E5'
        return out
    if not fresh:
        out['refused'] = 'déjà livré (%s)' % ', '.join('0x%03x' % a for a in order)
        return out
    if v['value'] == 'share':
        rep = v['share_with']
        reff = int(rep[1:])
        src = next((e for e in man['effects'] if e.get('effect') == reff and e['kind'] == 'bank'), None)
        if src is None:
            out['refused'] = '%s ne livre pas encore de banque : livre-le d\'abord' % rep
            return out
        for a in fresh:
            out['entries'].append(dict(ability='0x%03x' % a, name=t['names'][a], effect=eff, kind='shared',
                                       bank=src['bank'], of=src['ability'], head=src['head'],
                                       why='Studio effets : joue la banque de %s (%s)%s'
                                       % (src['name'], rep, ' -- ' + v['note'] if v.get('note') else '')))
        return out
    name = v.get('variant') or 'normale'
    if name == 'normale':
        args, pool = [], 'fx'
    else:
        var = rec['variants'][name]
        args, pool = list(var['args']), var['pool']
    bank = 'ffe%03d' % eff
    film = (D.variant_dir(eid, name) / 'meta.json') if name != 'normale' else (F.film_dir(eid) / 'film.json')
    fm = json.loads(film.read_text()) if film.exists() else {}
    head = min(82, fm.get('head') or 82)
    why = 'Studio effets, %s %s%s' % (D.LABELS[v['value']], name, ' -- ' + v['note'] if v.get('note') else '')
    first, rest = fresh[0], fresh[1:]
    out['entries'].append(dict(ability='0x%03x' % first, name=t['names'][first], effect=eff, kind='bank', bank=bank,
                               args=args, pool=pool, head=head, why=why))
    for a in rest:
        out['entries'].append(dict(ability='0x%03x' % a, name=t['names'][a], effect=eff, kind='shared', bank=bank,
                                   of='0x%03x' % first, head=head, why='même effet que %s' % t['names'][first]))
    out['bank'] = bank
    out['rule'] = ('\n# %s (%s): %s\n%s.bin data/%s.89y &: %s\n\t$(PY) ../tools/effect_manifest.py build 0x%03x '
                   '--out data/%s.bin\n' % (t['names'][first], eid, why, 'data/' + bank, bank, DEPS, first, bank))
    out['choice'] = '| `0x%03x` %s | %s | `%s` | %s | %s | %s |' % (
        first, t['names'][first], eid, ' '.join(args) or '(normale)', fm.get('bytes', '?'), fm.get('images', '?'),
        v.get('note') or 'verdict du Studio effets (%s)' % name)
    return out


def choices_with(text, row):
    """EFFECT_CHOICES.md with `row` after the last row of its verdict table (the one headed
    `| Ability | Effect | Retenu |`)."""
    lines = text.split('\n')
    i = next(k for k, l in enumerate(lines) if l.startswith('| Ability | Effect | Retenu'))
    while i + 1 < len(lines) and lines[i + 1].startswith('|'):
        i += 1
    return '\n'.join(lines[:i + 1] + [row] + lines[i + 1:])


def apply(eid, confirm=False, log=print):
    """Write the plan. Refused unless the user approved the verdict and a human asked for it
    (confirm). Then `effect_manifest.py record` fills the sha256 from a disc export."""
    import subprocess
    p = plan(eid)
    if p['refused']:
        raise ValueError('%s : %s' % (eid, p['refused']))
    if not confirm:
        raise ValueError('%s : livraison gelée, il faut ta demande explicite (--apply)' % eid)
    man = json.loads(F.SHIPPED.read_text())
    man['effects'].extend(p['entries'])
    F.SHIPPED.write_text(json.dumps(man, indent=2, ensure_ascii=False) + '\n')
    if p['bank']:
        mk = MAKEFILE.read_text()
        m = re.search(r'^FX_BANKS := ((?:.*\\\n)*.*)$', mk, re.M)
        if p['bank'] not in m.group(1):
            mk = mk[:m.end()] + ' ' + p['bank'] + mk[m.end():]
        anchor = mk.index('data/.fxpool: Makefile')
        anchor = mk.index('\n\n', anchor) + 1
        mk = mk[:anchor] + p['rule'] + mk[anchor:]
        MAKEFILE.write_text(mk)
        CHOICES.write_text(choices_with(CHOICES.read_text(), p['choice']))
        subprocess.run([F.ROOT / 'tools/pyenv/bin/python', F.TOOLS / 'effect_manifest.py', 'record',
                        p['entries'][0]['ability']], check=True)
    log('%s livré dans effects.json (%d lignes)%s' % (eid, len(p['entries']),
                                                       ', banque %s' % p['bank'] if p['bank'] else ''))
    return p
