#!/usr/bin/env python3
"""FFT's sound events on ti3ds-pc (make test; no ears needed): a battle state is driven by keys and
by State fields written in RAM, and the events audio.c gives (GET /audio) must be the ones the
original plays at those moments (games/fft/current/audio.md). Needs local data, all outside git:
the Titanium image, the sound tables (read from the disc in 2 s when `make -C games/fft audio` has
not run) and a battle state of the shipped packages; skipped without one of them.
    check_audio.py [--state BATTLE.t3s]    default: the newest x/ti3ds-check/battle-*.t3s here
    check_audio.py --story INSTALLED.t3s   the campaign from its title to the world map, its shops and
                                           its formation instead (~15 s): the tune of each screen"""
import argparse
import re
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

T3 = Path(__file__).resolve().parents[1]
FFT = T3.parents[1] / 'games/fft'
sys.path.insert(0, str(FFT / 'tools'))
import ti3ds_fft as t3  # noqa: E402

ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
ap.add_argument('--state', type=Path)
ap.add_argument('--story', type=Path)
a = ap.parse_args()
found = sorted((FFT / 'campaign/x/ti3ds-check').glob('battle-*.t3s'), key=lambda p: p.stat().st_mtime)
state = a.story or a.state or (found[-1] if found else None)
tables, tmp = FFT / 'audio/tables.bin', tempfile.TemporaryDirectory()
if not tables.exists():
    tables = Path(tmp.name) / 'tables.bin'
    subprocess.run([str(T3.parents[0] / 'pyenv/bin/python'), str(FFT / 'tools/audio_rip.py'), tmp.name, '--tables'],
                   capture_output=True)
for what, p in (('the Titanium image', t3.IMAGE), ('the sound tables', tables), ('a saved state', state)):
    if not p or not p.exists():
        print(f'skip  sound events: {what} is not here ({p})')
        sys.exit(0)

fails = []
emu = t3.Emu.start(state, extra=['--audio-tables', str(tables), '--journal'])
emu.L.update({k: int(v) for k, v in re.findall(r'#define L_(\w+) (\d+)', (T3 / 'src/audio_layout.h').read_text())})


class Heard:
    """The events since the last call, as text: 'music 12', 'sfx 3'..."""
    at = 0

    def __call__(self):
        r = emu.get(f'/audio?since={self.at}')
        self.at = r['next']
        return [f'{k} {i}' if not more else f'{k} {i & 255} at {i >> 8} in {more[0]}' for _, k, i, *more in r['events']]


heard = Heard()


def check(name, got, want):
    ok = got == want
    print(f"{'ok  ' if ok else 'FAIL'} {name}: {', '.join(got) or 'silent'}{'' if ok else '  (expected ' + (', '.join(want) or 'silent') + ')'}")
    if not ok:
        fails.append(name)


def poke(field, *values):
    emu.post(f'/mem?addr={emu.addr(field)}', bytes(values))


def unit(i, field):
    return emu.state + emu.L['State__unit'] + i * emu.L['Unit'] + emu.L['Unit__' + field]


def back(name='menu', wait=20):
    """The named state again; what loading it sounded is dropped."""
    emu.post(f'/state/load?name={name}'); emu.frames(wait); heard()


def defeat():
    """The last battle story() entered, lost: the party down, the climb, the Game Over, the menu."""
    emu.post('/state/load?name=fight'); emu.state = None; emu.find_state(); emu.frames(20); heard()
    for i in range(11):
        if emu.mem(unit(i, 'team'), 1)[0] != 1:
            emu.post(f"/mem?addr={unit(i, 'hp')}", bytes(2))
    got = []
    for _ in range(40):
        emu.frames(60); got += heard()
        if any(e['text'] == 'écran : défaite' for e in emu.events()):
            break
        emu.keys('SHIFT', gap=4)
    emu.frames(400); got += heard()
    check('a lost battle: its tune, through the Game Over', [e for e in got if e.startswith('music')], ['music 50'])
    emu.keys('ENTER', gap=60); emu.keys('ENTER', gap=60); got = heard()
    check('then the menu', [e for e in got if e.startswith('music')], ['music 100'])


def story():
    """fftstory() played by ti3ds_ram.py's keys, each battle won at once, then the map's screens."""
    import ti3ds_story
    tunes, dialogue, won, noises = [], 0, False, []

    def listen():
        nonlocal dialogue
        got = heard()
        dialogue += got.count('sfx 115')
        noises.extend(got)
        for e in got:
            if e.startswith('music') and [e] != tunes[-1:]:
                tunes.append(e)
        return got
    emu.post('/run?prog=fftstory&args='); emu.post('/wait'); emu.frames(700)
    check('the title', listen(), ['music 100'])
    for key in ('DOWN', 'UP'):
        emu.keys(key, gap=20); check(f'the main menu, [{key}]', listen(), ['sfx 3'])
    emu.keys('ENTER', gap=20)
    check('New Game', listen(), ['fade 24', 'sfx 1'])
    emu.frames(260)                     # (at 200 the second line was still opening on a bigger chapter)
    check("Alazlam's introduction, its letters silent", listen(), ['music 34'])
    for what, key, want in (('its first line whole', 'ENTER', []), ('its page turned', 'ENTER', []), ('Skip scene?', 'ESC', ['sfx 1']),
                            ('Yes', 'DOWN', ['sfx 3']), ('closed', 'ESC', ['sfx 2'])):
        emu.keys(key, gap=30); check(f'the introduction: {what}', listen(), want)
    for i in range(1, 260):
        emu.state = None
        if emu.find_state() is None:
            won = False
        elif not won and emu.read('open_stage') == 0 and emu.read('banner') and not emu.read('end'):
            emu.frames(120); emu.post('/state/save?name=fight'); poke('end', 1); won = True
        # no skip before Orbonne's scene has its tune
        emu.keys(ti3ds_story.KEYS[i % len(ti3ds_story.KEYS)] if tunes[-1:] != ['music 34'] else 'ENTER', gap=30); listen()
        if tunes[-1:] == ['music 27']:
            break
    # Orbonne's scene, its battle map's, its battle; the Academy; save, deployment; Gariland, its victory; the map
    check('every tune from the title to the map', tunes, [f'music {n}' for n in (100, 34, 51, 52, 12, 53, 41, 42, 3, 43, 27)])
    check('the dialogues type', [f'{dialogue > 30}'], ['True'])
    check('no page sound in any of them', [f"{noises.count('sfx 45')}"], ['0'])
    emu.frames(900)                                             # Mandalia's road, then Igros's, each with its place
    for _ in range(10):                                         # the finished chapter's panel, once the map has loaded
        emu.keys('SHIFT', gap=60)
        if listen():
            break
    listen()
    check('two roads, two places', [n for n in noises if n in ('sfx 118', 'sfx 119')], ['sfx 118', 'sfx 119'] * 2)
    for name, keys, want in (('a town', 'ENTER', ['sfx 1']), ('its store', 'ENTER', ['sfx 1', 'fade 16', 'music 28']),
                             ('the store left', 'SHIFT', ['sfx 2', 'fade 16', 'music 27']), ('the town left', 'SHIFT', ['sfx 2']),
                             ('the map\'s menu', 'DIAMOND', ['sfx 1']), ('its next entry', 'DOWN', ['sfx 3'])):
        emu.keys(keys, gap=60)
        check(name, heard(), want)
    emu.keys('ENTER', gap=400)
    check('Formation', heard(), ['sfx 1', 'fade 16', 'music 31'])
    emu.keys('ENTER', gap=60); heard(); emu.keys('RIGHT', gap=60)
    check('the next tab of a unit\'s sheet', heard(), ['sfx 6'])
    told = [e['text'] for e in emu.events()]
    check('the journal, screen by screen', [t for t in told if t.startswith(('écran', 'victoire'))][-7:],
          ['écran : ville', 'écran : magasin', 'écran : ville', 'écran : carte',
           'écran : formation', 'écran : équipement', 'écran : capacités'])
    # Mandalia Plains from the map: first Ramza's father's scene (event 00D, tune 73) and the map
    # again, then the deployment, the battle's tune under its scenes, its victory, the scene that
    # follows at once (event 018, tune 40), the map; then Igros Castle: its office (event 01A, tune 71, then the
    # citadel's 67 as its own script switches) and at once the citadel (event 01C, the same 67, never 71 again), the map
    import ti3ds_ram
    for _ in range(4):
        emu.keys('SHIFT', gap=400)                              # the sheet, Formation, then the map
        if 'music 27' in listen():
            break
    del tunes[:]
    check('the way to Mandalia Plains', [str(ti3ds_ram.travel(emu, 10))], ['True'])
    won = False
    for i in range(1, 160):
        emu.state = None
        if emu.find_state() is None:
            won = False
        elif not won and emu.read('open_stage') == 0 and emu.read('banner') and not emu.read('end'):
            emu.frames(120); poke('end', 1); won = True
        # no skip from the victory on, until the scene's tune: on its first frame it has none yet
        emu.keys(ti3ds_story.KEYS[i % len(ti3ds_story.KEYS)] if tunes[-1:] != ['music 43'] else 'ENTER', gap=30); listen()
        if tunes[-1:] == ['music 27']:
            break
    check('its tunes, from the deployment back to the map', tunes, [f'music {n}' for n in (73, 27, 42, 6, 43, 40, 27)])
    del tunes[:]
    emu.frames(400)
    for key, n in (('UP', 26), ('LEFT', 12)):                   # the hand from Mandalia to Igros
        emu.post(f'/hold?key={key}&down=1'); emu.frames(n); emu.post(f'/hold?key={key}&down=0'); emu.frames(4)
    emu.frames(60); emu.keys('ENTER', gap=30); emu.frames(700); listen()
    for i in range(200):
        if tunes[-1:] == ['music 27']:
            break
        emu.keys('ENTER', gap=80); listen()
    check('its tunes, from Igros and back to the map', tunes, ['music 71', 'music 67', 'music 27'])
    # Mandalia Plains again and again until the road's 30 %: the map's tune leaves, one sound with the
    # effect, the deployment, one of the four random tunes, the victory, the map: no path opens
    met, won = [], False
    for trip in range(60):
        emu.frames(200); emu.keys('SHIFT', gap=60); listen()
        for key, n in ((('DOWN', 26), ('RIGHT', 12)) if trip % 2 == 0 else (('UP', 26), ('LEFT', 12))):
            emu.post(f'/hold?key={key}&down=1'); emu.frames(n); emu.post(f'/hold?key={key}&down=0'); emu.frames(4)
        emu.frames(30); listen(); del tunes[:], noises[:]
        emu.keys('ENTER', gap=10); emu.frames(1100); listen(); met = list(noises)
        if 'music 42' in tunes:
            break
    check('a random battle met', [e for e in met if e in ('fade 60', 'sfx 108', 'sfx 67', 'music 42')], ['fade 60', 'sfx 108', 'music 42'])   # (no arrival, 67: as in the original)
    for i in range(1, 120):
        emu.state = None
        if emu.find_state() is None:
            won = False
        elif not won and emu.read('open_stage') == 0 and emu.read('banner') and not emu.read('end'):
            emu.frames(120); poke('end', 1); won = True
        emu.keys(ti3ds_story.KEYS[i % len(ti3ds_story.KEYS)], gap=30); listen()
        if tunes[-1:] == ['music 27']:
            break
    emu.frames(400); listen()
    check('its tunes', ['music random' if t in ('music 4', 'music 5', 'music 14', 'music 15') else t for t in tunes],
          ['music 42', 'music random', 'music 43', 'music 27'])
    check('no path opens after it', [f"{noises.count('sfx 118')}"], ['0'])
    # Sweegy Woods, the story's: the deployment, tune 2 under its lines and its battle, the victory, the
    # map. Dorter: Wiegraf's scene between the two and the hut's after the victory (event 025,
    # tune 57), both played whole ([ENTER] alone once their text is there). The Windmill Shed: its scene
    # on arriving at Fovoham Plains and the one after its victory (event 044, tune 63; event 04C, tune 68). Fort Zeakden: its opening scene on arriving (event 04F, tunes 6
    # then 12); the chapter's last scene after its victory (event 05A, tune 79 with its second blast), the Save screen, the chapter's end.
    # The Cellar of Sand Mouse: Wiegraf's scene after its victory (event 02A, tune 54). The Thieves' Fort:
    # Miluda's after its own (event 033) has sounds and no tune, as in the original, then the Beoulve
    # residence's (event 035, tune 76), both played whole
    for place, band, want in (('Sweegy Woods', 12, ['music 42', 'music 2', 'music 43', 'music 27']),
                              ('Dorter', 14, ['music 42', 'music 59', 'music 7', 'music 43', 'music 57', 'music 27']),
                              ('the Cellar of Sand Mouse', 17, ['music 42', 'music 8', 'music 43', 'music 54', 'music 27']),
                              ("the Thieves' Fort", 18, ['music 42', 'music 10', 'music 43', 'music 76', 'music 27']),
                              ('Lenalia Plateau', 20, ['music 42', 'music 36', 'music 43', 'music 27']),
                              ('the Windmill Shed', 16, ['music 63', 'music 42', 'music 11', 'music 43', 'music 68', 'music 27']),
                              ('Fort Zeakden', 22, ['music 6', 'music 12', 'music 42', 'music 12', 'music 43', 'music 79', 'music 41', 'music 79', 'music 27'])):
        for _ in range(4):
            emu.keys('SHIFT', gap=200)
        emu.frames(400); listen(); del tunes[:], noises[:]
        check(f'the way to {place}', [str(ti3ds_ram.travel(emu, band))], ['True'])
        won, hut, over = False, 0, False
        for i in range(1, 400):
            emu.state = None
            if emu.find_state() is None:
                over |= won and band == 18; won = False
            elif not won and emu.read('open_stage') == 0 and emu.read('banner') and not emu.read('end'):
                emu.frames(120); poke('end', 1); won = True
            emu.keys(ti3ds_story.KEYS[i % len(ti3ds_story.KEYS)] if not over and tunes[-1:] not in (['music 59'], ['music 57'], ['music 63'], ['music 68'], ['music 54'], ['music 6'], ['music 79']) and not (band == 22 and tunes[-1:] == ['music 43']) else 'ENTER', gap=30); listen()
            if tunes[-1:] in (['music 57'], ['music 76']) and not hut:
                hut = len(noises)
            if tunes[-1:] == ['music 27']:
                break
        for k in range(len(tunes) - 3):                           # won by hand before a first turn's lines: they come after, then the victory again
            if tunes[k + 1] == 'music 43' and tunes[k:k + 2] == tunes[k + 2:k + 4]:
                del tunes[k:k + 2]
                break
        check('its tunes', tunes[-len(want):], want)
        if band == 22:
            check('the shot in the snow: the order, the bolt, the fall', [e for e in noises if e in ('sfx 76', 'sfx 59', 'sfx 125', 'sfx 120')][:4],
                  ['sfx 76', 'sfx 59', 'sfx 125', 'sfx 120'])
            check("the chapter's last scene: Teta laid down, the far blast, the two blasts", [e for e in noises if e in ('sfx 65', 'sfx 83') or e.split(' at')[0] in ('env 26', 'env 5')][-6:],
                  ['sfx 65', 'sfx 83', 'env 26 at 80 in 0', 'env 26 at 80 in 0', 'env 5 at 30 in 80', 'env 26 at 20 in 80'])
        if band == 18:
            check("the residence: the riders, the four steps, Zalbag's sword, the fall, Dycedarg's", [e for e in noises[hut:] if e in ('sfx 40', 'sfx 65', 'sfx 24', 'sfx 68', 'sfx 83')],
                  ['sfx 40', 'sfx 65', 'sfx 65', 'sfx 65', 'sfx 65', 'sfx 24', 'sfx 68', 'sfx 83'])
        # Igros again, on arriving: Larg's scene (event 02D) after the cellar, Dycedarg's room (event 038) then the residence at
        # dusk (event 03A, tune 68) after the fort, then the map; Mandalia Plains after them: the reed flute (event 03C, tune 61)
        for scene, spot, flag, heard_ in {17: [("Larg's scene at Igros", ti3ds_ram.IGROS, 16384, ['music 70'])],
                                          18: [("Dycedarg's room and the dusk at Igros", ti3ds_ram.IGROS, 524288, ['music 70', 'music 68']),
                                               ('the reed flute at Mandalia', ti3ds_ram.MANDALIA, 1048576, ['music 61'])]}.get(band, ()):
            after, place_after = {17: (18, ti3ds_ram.FORT), 18: (20, ti3ds_ram.LENALIA)}[band]
            for _ in range(8):                                      # a random battle met on the way is won, the way taken again
                emu.frames(800); emu.keys('SHIFT', gap=30)                # (the map in, then the roads it unveils, all at once)
                listen(); del tunes[:]
                for key, n in ti3ds_ram.HAND[ti3ds_story.variable(emu, 'ffsave')[ti3ds_story.LOC], spot]:
                    emu.post(f'/hold?key={key}&down=1'); emu.frames(n); emu.post(f'/hold?key={key}&down=0'); emu.frames(4)
                emu.frames(60); emu.keys('ENTER', gap=30); won = False
                for i in range(400):
                    emu.state = None
                    if not won and emu.find_state() is not None and emu.read('open_stage') == 0 and emu.read('banner'):
                        emu.frames(120); poke('end', 1); won = True
                    if 'music 42' in tunes:
                        emu.keys(ti3ds_story.KEYS[i % len(ti3ds_story.KEYS)], gap=30)
                    elif tunes:
                        emu.keys('ENTER', gap=80)
                    else:
                        emu.frames(80)
                    listen()
                    if len(tunes) > 1 and tunes[-1] == 'music 27':
                        break
                if 'music 42' not in tunes:
                    break
            check(f'{scene}, then the map', tunes, heard_ + ['music 27'])
            ti3ds_ram.TRAVEL[after] = (spot, flag, ((place_after, 0),))
        if place != 'Dorter':
            continue
        check("Wiegraf's scene: the grip, the shove, the sword", [e for e in noises[:hut] if e in ('sfx 82', 'sfx 59', 'sfx 24', 'sfx 35', 'sfx 27', 'sfx 101', 'sfx 61')],
              ['sfx 82', 'sfx 59', 'sfx 24', 'sfx 35', 'sfx 27', 'sfx 101', 'sfx 61'])
        check('the hut: the first blow, the two kicks and the falls', [e for e in noises[hut:] if e in ('sfx 44', 'sfx 24', 'sfx 83', 'sfx 82', 'sfx 150', 'sfx 25')],
              ['sfx 44', 'sfx 24', 'sfx 83', 'sfx 82', 'sfx 44', 'sfx 24', 'sfx 150', 'sfx 25', 'sfx 44', 'sfx 24', 'sfx 150'])

try:
    if a.story:
        story(); defeat(); raise SystemExit(bool(fails))
    emu.find_state(); emu.watch_fft(); emu.frames(20)
    check('Orbonne: its battle tune', heard(), ['music 12'])
    emu.until('act', 'eq', 0, max=8000); emu.until('mode', 'eq', t3.mode('MENU'), max=900); emu.frames(60)
    emu.post('/state/save?name=menu'); heard()
    emu.post('/state/load?name=menu'); emu.frames(60)
    check('a state loaded: no phantom sound, the same tune goes on', heard(), [])
    for keys, want in (('DOWN', ['sfx 3']), ('UP', ['sfx 3']), ('ENTER', ['sfx 1']), ('ESC', ['sfx 2'])):
        emu.keys(keys, gap=150)
        check(f'the turn menu, [{keys}]', heard(), want)
    back()
    emu.keys('ESC', gap=60); heard()
    for key, start in (('F1', 11), ('F5', 12)):
        emu.keys(key, gap=150)
        check(f'the camera, [{key}]', heard(), [f'sfx {start}', f'off {start}', 'sfx 13'])
    # Wait: the facing asked, turned, validated; and a turn of the view the game asks for (ai_camera.inc) sounds too
    back()
    poke('mode', t3.mode('FACE')); emu.frames(20); heard()
    for key in ('UP', 'DOWN'):
        emu.keys(key, gap=30)
    check('the facing turned', sorted(set(heard())), ['sfx 3'])
    emu.keys('ENTER', gap=6)
    check('the facing validated', heard()[:1], ['sfx 1'])
    back()
    poke('turn_t', 255); poke('turn', 1); emu.frames(1); emu.frames(150)
    got = [e for e in heard() if e.startswith(('sfx 11', 'sfx 12', 'off', 'sfx 13'))]
    check('the view turned by the game', got[1:3], ['off' + got[0][3:], 'sfx 13'] if got else ['a turn'])
    # a crystal or a chest taken, by anyone
    for ai in (0, 1):
        back(); poke('ai', ai); poke('mode', t3.mode('PICK')); emu.frames(3)
        check(f'a crystal taken, ai {ai}', heard()[:1], ['sfx 133'])
    back()
    emu.post(f'/mem?addr={unit(0, "hp")}', bytes(2)); emu.frames(1)
    check('Ramza falls: the man\'s cry', heard(), ['sfx 154'])
    hurt = emu.events()[-1]['text']
    check('the journal tells it', [hurt[:15], hurt[-9:]], ['  Ramza : PV 15', '-154), KO'])
    r = emu.post('/bug?title=journal&desc=')
    kept = emu.get(f"/fs/bug-reports/{r['report_id']}/report.json")['journal']
    check('a bug report ends with it', [kept[-1].split('s  ', 1)[1]], [hurt])
    for end, want in ((1, ['fade 120']), (2, ['fade 90', 'music 50'])):
        for w in (20, 21):                       # on one frame in two the battle has already gone on to its last lines
            back(wait=w); poke('end', end); emu.frames(1)
            if emu.read('end') == end:
                break
        got = [e for e in heard() if not e.startswith('env')]   # the opening lines' ambience may still be fading
        check(['', 'victory at Orbonne: no tune', 'defeat: Game Over\'s tune'][end], got, want)
    # a real blow: the AI plays both sides until a unit attacks, then hit, crit... are written in State
    back()
    party = sum(1 << u['i'] for u in emu.snapshot()['units'] if u['team'] == 'P')
    poke('auto_units', party >> 8, party & 255); poke('ai', t3.ai('THINK')); poke('mode', t3.mode('BROWSE'))
    for _ in range(40):
        if not emu.until('mode', 'eq', t3.mode('ACT'), max=6000).get('met') or emu.read('abil', 2) == 0xFFFF:
            break
        emu.until('mode', 'ne', t3.mode('ACT'), max=2000)
    atk, tgt = emu.read('atk'), emu.read('tgt')
    check('the AI attacks with a weapon', [str(emu.read('abil', 2) == 0xFFFF and emu.read('mode') == t3.mode('ACT'))], ['True'])
    emu.post('/state/save?name=blow')
    tab = tables.read_bytes()[4 + 128 * 4:]                  # item types, then swing, hit, guard by type
    swing, struck, rings = tab[256:288], tab[288:320], tab[320:352]
    for name, hit, crit, lvup, by in (('hit', 1, 0, 0, 255), ('critical', 1, 1, 0, 255), ('hit, level up', 1, 0, 1, 255), ('miss, nothing in the way', 0, 0, 0, 255),
                                      ('miss, its class', 0, 0, 0, 3), ('miss, an accessory', 0, 0, 0, 0), ('guarded, a weapon', 0, 0, 0, 1), ('guarded, a shield', 0, 0, 0, 2)):
        back('blow', 1)
        poke('hit', hit); poke('crit', crit); poke('lvup', lvup); poke('push_cell', by)
        emu.post(f'/mem?addr={unit(tgt, "hp")}', bytes((0, 200)))
        emu.frames(130)
        got = [e for e in heard() if e not in ('sfx 1', 'sfx 2')]
        kinds = [k for k in range(32) if got and got[0] == f'sfx {swing[k]}']
        first = got[0] if kinds else 'the swing of a weapon'
        guard = [f'sfx {rings[k]}' for k in kinds]
        blow = ([], ['sfx 48'], [got[1] if len(got) > 1 and got[1] in guard else "the same weapon's guard"])[0 if by == 255 else 1 if by in (0, 3) else 2] if not hit else ['sfx 114'] if crit else [got[1] if len(got) > 1 and any(got[1] == f'sfx {struck[k]}' for k in kinds)
                                                           else "the same weapon's hit"]
        check(f'unit {atk} attacks unit {tgt}, {name}', got, [first] + blow + ['tune 45'] * lvup)
    # the same blow as a spell: the sounds of its effect file (the disc's own table), its cast then its strike
    cast = struct.unpack_from('<512h', tables.read_bytes(), 4 + 128 * 4 + 256 + 96)
    # ... after the lights round the caster and their own sound, a spell's or a summon's, nothing for a sword skill
    for name, abil, light in (('Cure', 1, 31), ('Moogle', 0x3C, 33), ('Stasis Sword', 0x9B, 0)):
        back('blow', 1)
        poke('abil', abil >> 8, abil & 255); poke('hit', 1); poke('act_t', 0); poke('lvup', 0); heard(); emu.frames(300)
        got = [e for e in heard() if e.startswith(('spell', 'load')) or e in ('sfx 31', 'off 31', 'sfx 33', 'off 33')]
        lights = [f'sfx {light}', f'off {light}'] if light else []
        check(f'{name}: its lights, its effect file E{cast[abil]:03d}', got[:3 + len(lights)],
              [f'load {cast[abil]}'] + lights + [f'spell {cast[abil]}', f'spell {cast[abil] | 1 << 12}'])
    back()
    for w, want in ((3, ['env 2 at 96 in 30']), (0, ['env 2 at 0 in 30'])):
        poke('weather', w); emu.frames(2)
        check(f'weather {w}', heard(), want)
finally:
    emu.stop()
    print(f'sound events: {len(fails)} failures')
sys.exit(bool(fails))
