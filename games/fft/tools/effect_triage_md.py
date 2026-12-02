#!/usr/bin/env python3
"""Turn effect_triage.py's JSON into the ranked table the campaign keeps.

    effect_triage_md.py x/triage.json --out ../campaign/EFFECT_TRIAGE.md
"""
import argparse, json, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE.parents[2] / '.claude/skills/ti-port-ps1/scripts'))
import effect_catalog as C

BUDGET, CEILING = 360000, 418810


def band(p):
    return 'OK' if p <= BUDGET else ('limite' if p <= CEILING else 'trop gros')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('json', type=Path)
    ap.add_argument('--out', type=Path)
    a = ap.parse_args()
    rows = json.loads(a.json.read_text())
    ov = C.overlays()
    by = {r['id']: r for r in rows}
    gen = sorted((n for n in by if n in ov), key=lambda n: by[n].get('peak', 10 ** 9))
    pic = sorted((n for n in by if n not in ov), key=lambda n: by[n].get('peak', 10 ** 9))

    def table(ids, head):
        L = ['| effet | routine / taille disque | images | aire moy | aire max | pic prevu | verdict |',
             '|---|---|---:|---:|---:|---:|---|']
        for n in ids:
            r = by[n]
            what = ' + '.join(ov[n]) if n in ov else '%d o' % r['bytes']
            known = C.KNOWN.get(n)
            name = ' **%s**' % known[1] if known else ''
            if 'peak' not in r:
                L.append('| E%03d%s | `%s` | — | — | — | — | %s |' % (n, name, what, r['error']))
                continue
            L.append('| E%03d%s | `%s` | %d | %d | %d | %d | %s |'
                     % (n, name, what, r['frames'], r['area_mean'], r['area_max'],
                        r['peak'], band(r['peak'])))
        return [head, ''] + L + ['']

    ok = [n for n in gen + pic if 'peak' in by[n] and by[n]['peak'] <= BUDGET]
    lim = [n for n in gen + pic if 'peak' in by[n] and BUDGET < by[n]['peak'] <= CEILING]
    L = ['# Le tri des effets du disque, par cout prevu',
         '',
         'Genere par `games/fft/tools/effect_triage.py` puis `effect_triage_md.py`;',
         'ne pas editer a la main.',
         '',
         "Le cout d'un effet ne depend ni de l'archive (environ 4 Ko piece) ni de la",
         'RAM (zero par effet: le pool est les deux memes blocs quel que soit le',
         'nombre), mais des PIXELS. Mesure sur les neuf banques expediees:',
         '',
         '    pic ~= 315 000 + 29,4 x (aire de la plus grande boite dessinee)',
         '',
         'moindres carres sur neuf points, residu maximal 33 000. Le plafond accepte',
         "pour une image d'effet est 418 810 (2026-12-01), soit environ 3 500 px; le",
         'budget ordinaire 360 000, environ 1 500 px.',
         '',
         '**Toutes les aires ici sont des BORNES SUPERIEURES**: le rendu garde toutes',
         'les couches et ne redimensionne pas, la ou un rip en retient quelques-unes',
         '(`--keep`) et peut reduire (`--scale`). Un effet marque `trop gros` nest pas',
         'condamne, il demande une passe de coupe; un effet marque `OK` passe tel quel.',
         '',
         '    %d emplacements mesures    %d OK    %d limite    %d trop gros    %d muets'
         % (len(rows), len(ok), len(lim),
            sum(1 for r in rows if 'peak' in r and r['peak'] > CEILING),
            sum(1 for r in rows if 'peak' not in r)),
         '']
    L += table(gen, '## Les 110 generateurs, du moins cher au plus cher')
    L += table(pic, '## Les 291 images, du moins cher au plus cher')
    text = '\n'.join(L) + '\n'
    if a.out:
        a.out.write_text(text)
        print('%s : %d lignes' % (a.out, len(rows)))
    else:
        sys.stdout.write(text)


if __name__ == '__main__':
    main()
