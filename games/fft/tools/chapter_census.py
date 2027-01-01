#!/usr/bin/env python3
"""Content census of FFT's four chapters, read from the disc, for cold archive sizing.

usage: chapter_census.py DISC.cue OUT_DIR     writes OUT_DIR/chapter-0N.json, prints a table

Sizing input only: nothing here rips art or decides what ships. Every item names its disc
source. Facts about formats come from the byte-exact decompilation (sources/fft_decomp).

HOW A SCENARIO GETS ITS CHAPTER (OBSERVED, no list typed in by hand):
- EVENT/ATTACK.OUT's scenario table (0x801cf938, 24-byte rows) gives each event id its map,
  ENTD, deployment squads, a condition-script index (non-zero on a scenario's first row) and
  its finish operation (next scenario, or back to the world map). EVENT/TEST.EVT holds one
  8192-byte block per event id: bytecode (lengths from BATTLE.BIN's table at 0x8014d170),
  then the event's messages.
- The main story counter is script variable 0x6e (STORY_PROGRESS). Exactly one event of the
  scenario that advances the story writes it (ZERO then ADD n), n = 1..53, 99 at the ending.
- The world map starts a story scenario from WLDCORE's location scripts (pointer at
  0x80096a54; a LoadEvent or Choice action guarded by `var 0x6e == P`). Scenarios reached by
  a `next scenario` link inherit the progress their predecessor leaves; side scenarios guarded
  by flags inherit the progress of the event that sets those flags.
- The chapter titles are ShowGraphic 2/3/4 (EVENT/ETC.OUT's table: CHAPTER2..4.BIN). The
  progress at which each title's scenario plays opens the chapter: I = 0..13, II = 14..29,
  III = 30..40, IV = 41.. (ShowGraphic 1, in almost every event, is not a title change).
- Random fields: WLDCORE 0x80096a40, three routes for each location 24..42, four tiers chosen
  by the shop-tier variable 0x6f (written by the story too: 1..4 in chapter I, 5..8, 9..12,
  13..16), a chance and an 8-bit mask over eight ENTD ids. A field counts in a chapter when a
  world-map script draws the location by the chapter's last progress; a route when a script
  draws that path. Formations = distinct ENTD ids its active tiers can draw.

Battle versus scene: a scenario is a battle when it deploys a squad, or (the opening at
Orbonne alone) when it starts straight from a battle ENTD (0x180+) with no replay ENTD and a
multi-condition script. A scene room is a map only scenes use in that chapter: scenario
maps of non-battle scenarios plus ChangeMap targets, minus the chapter's battle and field maps.
"""
import argparse
import json
import re
import struct
import sys
from collections import defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parents[1]
ROOT = HERE.parents[1]
sys.path.insert(0, str(HERE / 'tools'))
import battle            # noqa: E402
import core_audit        # noqa: E402
import extract           # noqa: E402
import forced_weather    # noqa: E402
import management_data   # noqa: E402
import management_research as mtext   # noqa: E402
import roster_changes    # noqa: E402

ATTACK_BASE, SCENARIO_TABLE, CONDITIONS = 0x801bf000, 0x801cf938, 0x801d3938
BATTLE_BASE, OP_SIZES, SHEET_FILES = 0x80067000, 0x8014d170, 0x80094cd4
WLD_BASE, RANDOM_PTR, SCRIPT_PTR, ROUTES = 0x80067000, 0x80096a40, 0x80096a54, 0x2e008
ETC_BASE, ETC_GRAPHICS = 0x801bf000, 0x801c089c
WORLD_NAMES, LOCATIONS = 0x8e1a0, 43
STORY, SHOP = 0x6e, 0x6f
# Event opcodes (sources/fft_decomp/include/fft/script.h).
MESSAGE, CHANGE_MAP_BETA, CHANGE_DIALOG, ADD_GHOST, LOAD_EVTCHR = 0x10, 0x13, 0x51, 0x47, 0x58
CALL_FUNCTION = 0x43                                  # script.h EVENT_OPCODE_CALL_FUNCTION
CHANGE_MAP, SHOW_GRAPHIC, ZERO, END = 0x4c, 0x7d, 0xbe, 0xdb
# WLDCORE script opcodes: operand words of conditions, and of the actions that end a script.
WLD_COND = {0: 0, 1: 2, 2: 2, 3: 2, 4: 1, 0xc: 1, 0xd: 1, 0xe: 1, 0xf: 1, 0x10: 2, 0x11: 2,
            0x12: 1, 0x13: 1, 0x14: 1, 0x15: 1, 0x16: 0, 0x17: 3, 0x18: 4, 0x1b: 2, 0x1c: 2,
            0x25: 1, 0x26: 1, 0x27: 1, 0x28: 1, **{k: 2 for k in range(5, 0xc)}}
WLD_ACT = {0x19: 2, 0x1a: 8, 0x1d: 1, 0x1e: 3, 0x1f: 2, 0x20: 2, 0x21: 2, 0x22: 1, 0x23: 1,
           0x24: 1}
LOAD_EVENT, CHOICE, DEEP_DUNGEON, DRAW_PATH, DRAW_LOCATION = 0x19, 0x1a, 0x1e, 0x20, 0x22
NAMES_JSON = 'campaign/x/core-audit/map-viewer-names.json'


def u16(b, o):
    return struct.unpack_from('<H', b, o)[0]


def map_names():
    """Map labels only (the disc has map titles as pictures): the core-audit viewer names."""
    for base in (HERE, ROOT.parents[2] / 'games/fft'):
        p = base / NAMES_JSON
        if p.exists():
            return {int(k): v for k, v in json.loads(p.read_text()).items()}
    return {}


def identity_names():
    """CHARACTER_IDENTITY_* labels from the decompilation's unit.h, when it is present."""
    p = ROOT / 'sources/fft_decomp/include/fft/unit.h'
    if not p.exists():
        p = ROOT.parents[2] / 'sources/fft_decomp/include/fft/unit.h'
    out = {}
    if p.exists():
        for name, v in re.findall(r'CHARACTER_IDENTITY_(\w+) = (0x[0-9a-f]+),', p.read_text()):
            out.setdefault(int(v, 16), name.lower())
    return out


class Census:
    def __init__(self, cue):
        self.disc, self.files = extract.disc_files(cue)
        self.d = battle.Disc(cue)
        read = lambda name: self.disc.read(*self.files[name])
        self.attack, self.evt = read('EVENT/ATTACK.OUT'), read('EVENT/TEST.EVT')
        self.bat, self.wld = read('BATTLE.BIN'), read('WORLD/WLDCORE.BIN')
        self.etc = read('EVENT/ETC.OUT')
        self.loc_names = management_data.names(read('WORLD/WORLD.BIN'), WORLD_NAMES, LOCATIONS)
        self.by_lba = {lba: name for name, (lba, _) in self.files.items()}
        self.sizes = self.bat[OP_SIZES - BATTLE_BASE:OP_SIZES - BATTLE_BASE + 0xf4]
        self.rows = self.scenarios()
        self.scripts = {e: self.script(e) for e in self.rows}

    # ---- ATTACK.OUT and TEST.EVT -------------------------------------------------------
    def scenarios(self):
        rows = {}
        for o in range(SCENARIO_TABLE - ATTACK_BASE, len(self.attack) - 23, 24):
            b = self.attack[o:o + 24]
            e = u16(b, 0)
            if not e:
                break
            script = u16(b, 0x16)
            at = CONDITIONS - ATTACK_BASE
            block = at + struct.unpack_from('<h', self.attack, at + 2 * script)[0]
            conds = 0
            while conds < 16 and struct.unpack_from('<h', self.attack, block + 2 * conds)[0]:
                conds += 1
            rows[e] = dict(event=e, map=b[2], weather=b[3] & 7, entd=u16(b, 7), squads=[u16(b, 9), u16(b, 11)],
                           replay_entd=u16(b, 0xf), next=u16(b, 0x12), after=b[0x14],
                           script=script, conditions=conds, offset=o)
        return rows

    def script(self, e):
        """Decoded bytecode and message table of one TEST.EVT block."""
        b = self.evt[e * 8192:(e + 1) * 8192]
        tx = struct.unpack_from('<I', b)[0]
        end = tx if tx < 8192 else 8192
        at, ops = 4, []
        while at < end and b[at] < len(self.sizes):   # the script ends at its first End;
            n = self.sizes[b[at]]                      # a scenario's first block is a stub
            ops.append((b[at], b[at + 1:at + 1 + n]))
            at += 1 + n
            if ops[-1][0] == END:
                break
        texts = set()
        for op, a in ops:
            if op == MESSAGE:
                texts.add(u16(a, 2))
            elif op == CHANGE_DIALOG and u16(a, 1) != 0xffff:
                texts.add(u16(a, 1))
        entries = []                                   # message n (1-based) is entry n - 1
        if tx < 8192 and texts:
            start = tx
            for i in range(tx, 8192):
                if len(entries) == max(texts):
                    break
                if b[i] >= 0xfe:
                    entries.append((start, i + 1))
                    start = i + 1
        writes, zeroed = {}, set()
        for op, a in ops:
            if op == ZERO:
                zeroed.add(u16(a, 0))
            elif 0xb0 <= op <= 0xbd and len(a) >= 4:
                var, val = u16(a, 0), u16(a, 2)
                if op == 0xb0 and var in zeroed:
                    writes[var] = val
                elif op in (0xb0, 0xbc) and val:
                    writes.setdefault(var, val)
        return dict(block=b, text_offset=tx if tx < 8192 else None, ops=ops, entries=entries,
                    writes=writes, texts=texts,
                    maps={u16(a, 0) for op, a in ops if op in (CHANGE_MAP, CHANGE_MAP_BETA)},
                    graphics=[a[0] for op, a in ops if op == SHOW_GRAPHIC],
                    speakers={u16(a, 4) for op, a in ops if op == MESSAGE},
                    portrait_overrides={a[6] - 1 for op, a in ops if op == MESSAGE and a[6]},
                    ghosts={u16(a, 0) for op, a in ops if op == ADD_GHOST},
                    evtchr={u16(a, 1) for op, a in ops if op == LOAD_EVTCHR},
                    # CallFunction(6) opens the save menu with NEXT_SCENARIO set: the game
                    # resumes at this event + 1 (battle_script_execute_event.c).
                    saves=any(op == CALL_FUNCTION and a[0] == 6 for op, a in ops))

    def weather(self, g):
        """The weather strength the scenario forces (tools/forced_weather.py), None when clear;
        its kind (snow from the map's GNS) and effect are the map Studio's (mapstudio.weather_of)."""
        return forced_weather.forced(self.attack[self.rows[g['head']]['offset'] + 3],
                                     [(e, self.scripts[e]['ops']) for e in g['events']])

    def roster_input(self, g):
        """Each event of a scenario with its ENTD units and opcodes, for tools/roster_changes.py."""
        out = []
        for e in g['events']:
            entd, units = self.rows[e]['entd'], []
            for slot in range(16 if entd else 0):
                b = self.d.entd(entd, slot)
                if b[0]:
                    units.append(dict(identity=b[0], flags=b[1], team=b[0x18], unit_id=b[0x20],
                                      source='ENTD %03X unit %02X flags 0x%02x' % (entd, b[0x20], b[1])))
            out.append(dict(event=e, entd=entd, units=units, ops=self.scripts[e]['ops']))
        return out

    def groups(self):
        """Scenarios: a row with a condition script starts one; its later rows are its events."""
        out, cur, prev = [], None, None
        for e in sorted(self.rows):
            r = self.rows[e]
            new = cur is None or r['script'] or (prev['after'] == 0x80 and
                                                 (r['map'], r['entd']) != (prev['map'], prev['entd']))
            if new:
                cur = dict(head=e, events=[])
                out.append(cur)
            cur['events'].append(e)
            prev = r
        for g in out:
            h = self.rows[g['head']]
            g.update(map=h['map'], entd=h['entd'], squads=h['squads'],
                     replay_entd=h['replay_entd'], conditions=h['conditions'])
            g['battle'] = bool(h['squads'][0]) or (h['entd'] >= 0x180 and not h['replay_entd']
                                                   and h['conditions'] >= 2)
            g['writes'] = {}
            for e in g['events']:
                for k, v in self.scripts[e]['writes'].items():
                    g['writes'][k] = v
            g['next'] = sorted({self.rows[e]['next'] for e in g['events']
                                if self.rows[e]['after'] == 0x81 and self.rows[e]['next']} |
                               {e + 1 for e in g['events']
                                if self.scripts[e]['saves'] and self.rows[e]['after'] == 0x80})
            if 0x12a in g['events']:              # attack_load_scenario_conditionals: 0x12b
                g['next'].append(0x12b)           # replaces 0x148 when var 0xa0 is set
        return out

    # ---- WLDCORE world scripts and random battles --------------------------------------
    def world_entries(self):
        """(location, conditions, action, args) of every world-map location script."""
        w = self.wld
        base = struct.unpack_from('<I', w, SCRIPT_PTR - WLD_BASE)[0] - WLD_BASE
        word = lambda o: u16(w, base + o)
        out = []
        for loc in range(LOCATIONS):
            lst = word(2 * loc) & 0xfffe
            for i in range(256):
                e = word(lst + 2 * i)
                if not e:
                    break
                ip, conds, off = 0, [], e & 0xfffe
                while True:
                    op = word(off + 2 * ip)
                    ip += 1
                    if op in WLD_ACT:
                        out.append((loc, conds, op, [word(off + 2 * (ip + k))
                                                     for k in range(WLD_ACT[op])]))
                        break
                    if op not in WLD_COND:
                        raise ValueError('WLDCORE script %d/%d: opcode %d' % (loc, i, op))
                    conds.append((op, [word(off + 2 * (ip + k)) for k in range(WLD_COND[op])]))
                    ip += WLD_COND[op]
        return out

    def routes(self):
        w, out = self.wld, []
        for r in range(48):
            p = struct.unpack_from('<I', w, ROUTES + 4 * r)[0] - WLD_BASE
            out.append(tuple(w[p + 1:p + 3]))
        return out

    def random_table(self):
        w = self.wld
        at = struct.unpack_from('<I', w, RANDOM_PTR - WLD_BASE)[0] - WLD_BASE
        out = []
        for loc in range(24, 24 + 19):
            for k in range(3):
                e = w[at + 72 * (loc - 24) + 24 * k:at + 72 * (loc - 24) + 24 * (k + 1)]
                out.append(dict(location=loc, route=e[0], squad=e[1] + 0x200,
                                tiers=[list(e[2 + 3 * t:5 + 3 * t]) for t in range(4)],
                                entd=list(e[14:22]), map=e[22], variable=e[23],
                                source='WORLD/WLDCORE.BIN 0x%x' % (RANDOM_PTR - WLD_BASE)))
        return out

    # ---- graphics ------------------------------------------------------------------------
    def chapter_titles(self):
        """ShowGraphic id -> chapter number, from ETC.OUT's graphic table (CHAPTERn.BIN)."""
        out = {}
        for g in range(13):
            lba = struct.unpack_from('<I', self.etc, ETC_GRAPHICS - ETC_BASE + 32 * g + 4)[0]
            m = re.fullmatch(r'EVENT/CHAPTER(\d)\.BIN', self.by_lba.get(lba, ''))
            if m:
                out[g] = int(m.group(1))
        return out

    def sheet_file(self, sheet):
        o = SHEET_FILES - BATTLE_BASE + 8 * sheet
        return self.by_lba.get(struct.unpack_from('<I', self.bat, o)[0], '?')

    def sheet_of(self, b):
        """main_unit_get_spritesheet_palette: the sprite sheet an ENTD record draws."""
        ident, job = b[0], b[10]
        if job in (0x5b, 0x5c):                       # Dancer and Mime borrow the job before
            job -= 1
        if ident < 0x80:
            return ident
        if ident == 0x80:
            return job * 2 - 0x34
        if ident == 0x81:
            return job * 2 - 0x33
        if ident == 0x82:
            return self.d.at(battle.JOBS + 48 * job + 0x2d, 1)[0]
        return job + 0x28

    def units(self, entd):
        out = []
        for slot in range(16):
            b = self.d.entd(entd, slot)
            if b[0]:
                out.append(dict(slot=slot, identity=b[0], job=b[10], unit_id=b[0x20],
                                sheet=self.sheet_of(b)))
        return out


def chapter_of(progress, starts):
    return max(c for c, p in starts.items() if progress >= p)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('disc', type=Path)
    ap.add_argument('out', type=Path)
    args = ap.parse_args()
    c = Census(str(args.disc))
    mnames, idnames = map_names(), identity_names()
    mname = lambda m: mnames.get(m, 'map %03d' % m)
    groups = c.groups()
    head = {g['head']: g for g in groups}
    group_of = {e: g for g in groups for e in g['events']}

    # 1. Progress at which each scenario starts.
    world = c.world_entries()
    triggers = defaultdict(list)                     # event -> [(location, conditions)]
    for loc, conds, op, a in world:
        events = a[:1] if op == LOAD_EVENT else a[1::2] if op == CHOICE else \
            a[1:2] if op == DEEP_DUNGEON else []
        for e in events:
            if e in head:
                triggers[e].append((loc, conds))
    writers = defaultdict(list)
    for g in groups:
        for var, val in g['writes'].items():
            writers[var].append(g)
    for g in groups:
        g['trigger'] = None
        for loc, conds in triggers.get(g['head'], []):
            p = [v for op, (var, v) in [(o, x) for o, x in conds if o == 1] if var == STORY]
            if p:
                g['progress'], g['trigger'] = p[0], dict(kind='world', location=loc,
                                                         source='WLDCORE script, var 0x6e == %d' % p[0])
                break
    draw_flags = {}                                  # location -> flags its DrawLocation tests
    for loc, conds, op, a in world:
        if op == DRAW_LOCATION and a[0] not in draw_flags:
            draw_flags[a[0]] = [x[0] for o, x in conds if o == 1 and x[1] and x[0] != STORY]
    changed = True
    while changed:
        changed = False
        for g in groups:
            if 'progress' not in g:
                continue
            out = g['writes'].get(STORY, g['progress'])
            for n in g['next']:
                t = group_of.get(n)
                if t and t['head'] == n and 'progress' not in t:
                    t['progress'], t['trigger'] = out, dict(kind='chained', source='ATTACK next / save-and-continue of %03X' % g['head'])
                    changed = True
        for g in groups:                             # side scenarios guarded by flags
            if 'progress' in g or not triggers.get(g['head']):
                continue
            loc, conds = triggers[g['head']][0]
            # Flags the trigger tests as set, plus those that draw its location at all.
            need = [x[0] for o, x in conds if o == 1 and x[1] and x[0] != STORY]
            need += [v for v in draw_flags.get(loc, []) if v not in need]
            placed = {v: [s for s in writers.get(v, []) if 'progress' in s] for v in need}
            known = [v for v in need if placed[v]]
            if not known or any(writers.get(v) and not placed[v] for v in need):
                continue                             # wait until every event setter is placed
            p = max(min(s['writes'].get(STORY, s['progress']) for s in placed[v]) for v in known)
            g['progress'], g['optional'] = p, True
            g['trigger'] = dict(kind='flags', location=loc, flags=['0x%x' % v for v in known],
                                flags_without_event_setter=['0x%x' % v for v in need
                                                            if v not in known],
                                source='WLDCORE script flags, set by %s' %
                                ', '.join(sorted({'%03X' % s['head'] for v in known
                                                  for s in placed[v]})))
            changed = True
    for g in groups:                                 # the game's first scenario, and the rest
        if 'progress' not in g and STORY in g['writes']:
            g['progress'], g['trigger'] = g['writes'][STORY] - 1, dict(kind='writer', source='writes 0x6e')
        if g['head'] == 1 and 'progress' not in g:
            g['progress'], g['trigger'] = 0, dict(kind='new game', source='event 001')
    # Chained again, now that writer-anchored scenarios have a progress.
    for _ in range(4):
        for g in groups:
            if 'progress' in g:
                out = g['writes'].get(STORY, g['progress'])
                for n in g['next']:
                    t = group_of.get(n)
                    if t and t['head'] == n and 'progress' not in t:
                        t['progress'] = out
                        t['trigger'] = dict(kind='chained', source='ATTACK next / save-and-continue of %03X' % g['head'])

    # 2. Chapter starts from the title graphics.
    titles = c.chapter_titles()
    starts = {1: 0}
    for g in groups:
        for e in g['events']:
            for gr in c.scripts[e]['graphics']:
                if titles.get(gr, 1) > 1 and 'progress' in g:
                    starts[titles[gr]] = g['progress']
                    g.setdefault('title', titles[gr])
    unresolved = [g for g in groups if 'progress' not in g]
    for g in groups:
        if 'progress' in g:
            g['chapter'] = chapter_of(g['progress'], starts)
    # A flag-guarded scenario is optional side content unless its chain moves the story
    # (the endgame is entered by a flag-guarded Choice yet writes 0x6e); chained scenarios
    # inherit their entry's status.
    def chain(g, seen):
        seen.add(g['head'])
        for n in g['next']:
            t = head.get(n)
            if t and n not in seen and (t.get('trigger') or {}).get('kind') == 'chained':
                chain(t, seen)
        return seen
    for g in groups:
        g['optional'] = False
    for g in groups:
        if (g.get('trigger') or {}).get('kind') == 'flags':
            members = chain(g, set())
            side = not any(STORY in head[h]['writes'] for h in members)
            for h in members:
                head[h]['optional'] = side

    # 3. Shop tier (0x6f) on the world map, per chapter: walk scenarios in story order.
    story = sorted((g for g in groups if 'chapter' in g and not g['optional']),
                   key=lambda g: (g['progress'], g['head']))
    shop, shop_seen = 0, defaultdict(set)
    for g in story:
        if g['trigger'] and g['trigger']['kind'] == 'world':
            shop_seen[g['chapter']].add(shop)
        shop = g['writes'].get(SHOP, shop)
        if any(c.rows[e]['after'] == 0x80 and c.rows[e]['next'] == 0 for e in g['events']) and \
                not g['next']:
            shop_seen[g['chapter']].add(shop)
    # 3b. Who joins and leaves the party (tools/roster_changes.py), every scenario in story
    # order, side scenarios included where they fall (their joins hold once played).
    party = {}
    for g in sorted((g for g in groups if 'chapter' in g), key=lambda g: (g['progress'], g['head'])):
        g['roster'] = roster_changes.changes(c.roster_input(g), party, idnames)
    last = max(starts)
    ends = {ch: (starts[ch + 1] - 1 if ch + 1 in starts else 999) for ch in starts}

    # 4. Visibility of locations and paths, by story progress.
    visible, path_visible = {}, {}
    for loc, conds, op, a in world:
        if op not in (DRAW_LOCATION, DRAW_PATH):
            continue
        p = [x[1] for o, x in conds if o == 1 and x[0] == STORY]
        if not p:
            continue
        if op == DRAW_LOCATION:
            visible[a[0]] = min(visible.get(a[0], 999), p[0])
        else:
            key = frozenset(a[:2])
            path_visible[key] = min(path_visible.get(key, 999), p[0])
            for L in a[:2]:
                visible[L] = min(visible.get(L, 999), p[0])
    routes = c.routes()
    random_rows = c.random_table()
    seen_maps, seen_sheets, seen_scene_maps = set(), set(), set()
    report_rows = []
    args.out.mkdir(parents=True, exist_ok=True)
    for ch in sorted(starts):
        gs = [g for g in groups if g.get('chapter') == ch]
        main_gs = [g for g in gs if not g['optional']]
        battles = [g for g in main_gs if g['battle']]
        battle_maps = sorted({g['map'] for g in battles})

        # Random fields.
        fields, formations = {}, set()
        for r in random_rows:
            if not any(t[1] for t in r['tiers']) or visible.get(r['location'], 1000) > ends[ch]:
                continue
            s, e = routes[r['route']] if r['route'] < len(routes) else (None, None)
            pv = path_visible.get(frozenset((s, e)), 999)
            active = set()
            for v in sorted(shop_seen[ch]):
                t = next((i for i in range(4) if r['tiers'][i][0] >= v), None)
                if t is not None and r['tiers'][t][1]:
                    active.add(t)
            if not active:
                continue
            ids = sorted({r['entd'][7 - k] for t in active for k in range(8)
                          if r['tiers'][t][2] >> k & 1})
            f = fields.setdefault(r['location'], dict(
                location=r['location'], name=c.loc_names[r['location']], map=r['map'],
                map_name=mname(r['map']), visible_from_progress=visible[r['location']],
                routes=[], source=r['source']))
            f['routes'].append(dict(route=r['route'], ends=[s, e], path_visible_from=pv if pv < 999 else None,
                                    path_drawn_by_chapter_end=pv <= ends[ch], tiers=sorted(active),
                                    shop_values=sorted(shop_seen[ch]), formations_entd=ids))
        for f in fields.values():
            f['formations_entd'] = sorted({x for r in f['routes'] for x in r['formations_entd']})
            f['formations_entd_drawn_routes'] = sorted({x for r in f['routes'] if r['path_drawn_by_chapter_end']
                                                        for x in r['formations_entd']})
            formations.update((f['location'], x) for x in f['formations_entd'])
        field_maps = sorted({f['map'] for f in fields.values()})
        extra_fields = [m for m in field_maps if m not in battle_maps]

        # Scene rooms.
        scene_maps = defaultdict(set)
        for g in main_gs:
            if not g['battle']:
                scene_maps[g['map']].add('ATTACK %03X map' % g['head'])
            for e in g['events']:
                for m in c.scripts[e]['maps']:
                    scene_maps[m].add('TEST.EVT %03X ChangeMap' % e)
        rooms = sorted(m for m in scene_maps if m not in battle_maps and m not in field_maps)

        # Cast: ENTD units of the chapter's scenarios and formations, ghosts and EVTCHR.
        sheets = defaultdict(set)
        speakers = defaultdict(set)
        for g in main_gs:
            if g['entd']:
                units = c.units(g['entd'])
                for u in units:
                    sheets[u['sheet']].add('ENTD %03X' % g['entd'])
                spoken = set().union(*(c.scripts[e]['speakers'] for e in g['events']))
                for u in units:
                    if u['unit_id'] in spoken and u['identity'] < 0x80:
                        speakers[u['sheet']].add('ENTD %03X unit %02X' % (g['entd'], u['unit_id']))
            for e in g['events']:
                for s in c.scripts[e]['ghosts']:
                    sheets[s].add('TEST.EVT %03X AddGhostUnit' % e)
        for loc, x in formations:
            for u in c.units(x):
                sheets[u['sheet']].add('ENTD %03X (random)' % x)
        evtchr = sorted(set().union(*(c.scripts[e]['evtchr'] for g in main_gs for e in g['events'])))
        overrides = sorted(set().union(*(c.scripts[e]['portrait_overrides'] for g in main_gs
                                         for e in g['events'])))
        cast = []
        for s in sorted(sheets):
            cast.append(dict(sheet=s, file=c.sheet_file(s), label=idnames.get(s, ''),
                             named=s < 0x4a, new=s not in seen_sheets, speaker=s in speakers,
                             sources=sorted(sheets[s])[:6]))
        new_cast = [x for x in cast if x['new']]

        # Event text.
        text_all = text_ref = text_exp = 0
        for g in main_gs:
            for e in g['events']:
                sc = c.scripts[e]
                if not sc['entries']:
                    continue
                text_all += sc['entries'][-1][1] - sc['entries'][0][0]
                for t in sc['texts']:
                    if 1 <= t <= len(sc['entries']):
                        a, b = sc['entries'][t - 1]
                        text_ref += b - a
                        text_exp += len(mtext.expanded(sc['block'], a))

        doc = dict(
            schema='FFT_CHAPTER_CENSUS_1', chapter=ch,
            progress=dict(story_var='0x6e', first=starts[ch], last=ends[ch] if ends[ch] < 999 else None,
                          title_event=next(('%03X' % e for g in gs for e in g['events']
                                            if any(titles.get(x) == ch for x in c.scripts[e]['graphics'])), None),
                          shop_tier_values_on_world_map=sorted(shop_seen[ch])),
            story_battles=[dict(scenario='%03X' % g['head'], events=['%03X' % e for e in g['events']],
                                map=g['map'], map_name=mname(g['map']), entd='%03X' % g['entd'],
                                squads=g['squads'], progress=g['progress'], trigger=g['trigger'],
                                new_map=g['map'] not in seen_maps, weather=c.weather(g),
                                roster=g['roster'],
                                source='EVENT/ATTACK.OUT row 0x%x' % c.rows[g['head']]['offset'])
                           for g in battles],
            battle_maps=[dict(map=m, name=mname(m), new=m not in seen_maps) for m in battle_maps],
            random_fields=sorted(fields.values(), key=lambda f: f['location']),
            extra_random_maps=[dict(map=m, name=mname(m), new=m not in seen_maps) for m in extra_fields],
            scene_rooms=[dict(map=m, name=mname(m), new=m not in seen_maps | seen_scene_maps,
                              sources=sorted(scene_maps[m])[:8]) for m in rooms],
            scenes=[dict(scenario='%03X' % g['head'], events=['%03X' % e for e in g['events']],
                         map=g['map'], map_name=mname(g['map']), progress=g['progress'],
                         trigger=g['trigger'], weather=c.weather(g), roster=g['roster'])
                    for g in main_gs if not g['battle']],
            optional=[dict(scenario='%03X' % g['head'], map=g['map'], map_name=mname(g['map']),
                           battle=g['battle'], trigger=g['trigger'], roster=g['roster'])
                      for g in gs if g['optional']],
            roster=[dict(r, scenario='%03X' % g['head'], optional=g['optional'])
                    for g in sorted(gs, key=lambda g: (g['progress'], g['head'])) for r in g['roster']],
            cast=cast, evtchr_banks=evtchr, message_portrait_overrides=overrides,
            text=dict(stored_bytes_all_messages=text_all, stored_bytes_referenced=text_ref,
                      expanded_bytes_referenced=text_exp,
                      source='EVENT/TEST.EVT message tables of the chapter\'s events'),
            counts=dict(battles=len(battles), battle_maps=len(battle_maps),
                        new_battle_maps=sum(m not in seen_maps for m in battle_maps),
                        random_fields=len(fields), extra_random_maps=len(extra_fields),
                        formations=len({x for _, x in formations}),
                        formations_drawn_routes=len({x for f in fields.values()
                                                     for x in f['formations_entd_drawn_routes']}),
                        scene_rooms=len(rooms),
                        new_scene_rooms=sum(m not in seen_maps | seen_scene_maps for m in rooms),
                        scene_scenarios=sum(not g['battle'] for g in main_gs),
                        events=sum(len(g['events']) for g in main_gs),
                        sprite_sheets=len(cast), new_sprite_sheets=len(new_cast),
                        new_named_sheets=sum(x['named'] for x in new_cast),
                        speaker_portraits=sum(x['speaker'] for x in cast),
                        new_speaker_portraits=sum(x['speaker'] and x['new'] for x in cast),
                        evtchr_banks=len(evtchr), text_stored_bytes=text_all,
                        text_referenced_bytes=text_ref, text_expanded_bytes=text_exp,
                        optional_scenarios=sum(g['optional'] for g in gs),
                        joins_as_guest=sum(r['change'] == 'guest' for g in gs for r in g['roster']),
                        joins_for_good=sum(r['change'] in ('member', 'guest-to-member')
                                           for g in gs for r in g['roster']),
                        departures=sum(r['change'] == 'leaves' for g in gs for r in g['roster'])))
        (args.out / ('chapter-%02d.json' % ch)).write_text(json.dumps(doc, indent=1) + '\n')
        report_rows.append(doc['counts'])
        seen_maps |= set(battle_maps) | set(field_maps)
        seen_scene_maps |= set(rooms)
        seen_sheets |= set(sheets)

    unplaced = dict(schema='FFT_CHAPTER_CENSUS_1', chapter=None,
                    note='Scenarios no world script, link or story write places: tutorials, '
                         'Deep Dungeon floors, debug and alternative rows.',
                    scenarios=[dict(scenario='%03X' % g['head'], events=len(g['events']), map=g['map'],
                                    map_name=mname(g['map']), battle=g['battle'])
                               for g in unresolved])
    (args.out / 'unplaced.json').write_text(json.dumps(unplaced, indent=1) + '\n')

    cols = [('battle_maps', 'maps'), ('new_battle_maps', 'new'), ('battles', 'btl'),
            ('random_fields', 'fields'), ('extra_random_maps', '+maps'), ('formations', 'forms'),
            ('scene_rooms', 'rooms'), ('new_scene_rooms', 'new'), ('scene_scenarios', 'scenes'),
            ('events', 'events'), ('new_sprite_sheets', 'sheets+'), ('new_named_sheets', 'named+'),
            ('new_speaker_portraits', 'faces+'), ('text_stored_bytes', 'text'),
            ('text_referenced_bytes', 'textref'), ('optional_scenarios', 'opt'),
            ('joins_as_guest', 'guest+'), ('joins_for_good', 'join+'), ('departures', 'leave')]
    print('chapter starts (story progress 0x6e): %s; unplaced scenarios: %d'
          % (', '.join('%d@%d' % kv for kv in sorted(starts.items())), len(unresolved)))
    print('ch ' + ' '.join('%7s' % h for _, h in cols))
    for ch, row in zip(sorted(starts), report_rows):
        print('%2d ' % ch + ' '.join('%7d' % row[k] for k, _ in cols))


if __name__ == '__main__':
    main()
