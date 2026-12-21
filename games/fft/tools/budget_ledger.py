#!/usr/bin/env python3
"""The per-chapter archive budget ledger (STUDIO_PLAN.md section 5): campaign/BUDGET_LEDGER.md.

Reads campaign/budget_ledger.json (the dated lines, the unit rates, the earmarks) and,
for a chapter not yet measured, its census (campaign/census/chapter-NN.json, written by
tools/chapter_census.py). The core's bytes come from the last `make packages` report, so
core growth shows up in every chapter's margin. Each line keeps its cold estimate beside
its measured value; the margin uses the measured value when there is one.

usage: budget_ledger.py [--check]   (--check: fail if BUDGET_LEDGER.md is out of date)
"""
import json
import re
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parents[1]
CAMPAIGN = HERE / 'campaign'
LEDGER = CAMPAIGN / 'budget_ledger.json'
OUT = CAMPAIGN / 'BUDGET_LEDGER.md'
PACKAGES = CAMPAIGN / 'x/build-packages/packages.json'


def core_bytes(rates):
    """Stored bytes plus the archive header of every core variable, as the inventory counts."""
    core = json.loads(PACKAGES.read_text())['core']
    return core['stored_variable_bytes'] + rates['header'] * len(core['variables']), core['sha256'][:12]


def census_lines(chapter, rates, calibration):
    """Cold estimate from a census: counts times unit rates, calibrated."""
    path = CAMPAIGN / chapter['census']
    if not path.exists():
        return None
    counts = json.loads(path.read_text())['counts']
    lines = []
    for key, rate in chapter['census_rates']:
        n = counts.get(key)
        if n is None:
            continue
        lines.append({'name': f'{key}: {n:,} x {rates[rate]:,} ({rate})',
                      'estimate': round(n * rates[rate] * calibration), 'measured': None,
                      'source': f'{chapter["census"]}, rate {rate}, x{calibration}'})
    return lines


BOSS = re.compile(r'^(queklain|velius|zalera|hashmalum|adramelk|belias|altima_)')


def pack_lines(pack, rates, calibration):
    """Cold estimate of one content pack (CAMPAIGN_PACK_REPORT.md section 6): its four-view maps
    and narrative rooms as listed in 6.2, its field doors, and from the chapter census the events
    of the scenarios whose story progress falls in the pack. Human bodies are the pack's measured
    native30 bank (4.2: generic jobs, stable humans and the active named NPCs, one body each) at
    the measured ZX0->LZSA1 ratio; 4.2 excludes non-human boss forms, which are charged one sheet
    each to the pack whose story battles first use them."""
    census = json.loads((CAMPAIGN / pack['census']).read_text())
    lo, hi = pack['progress']
    scen = census['story_battles'] + census['scenes']
    events = sum(len(s['events']) for s in scen if lo <= s['progress'] <= hi)
    events_all = sum(len(s['events']) for s in scen) or 1
    entd = {s['entd'].upper() for s in census['story_battles']
            if lo <= s['progress'] <= hi and s.get('entd')}
    bosses = [c['label'] for c in census['cast'] if c['new'] and BOSS.match(c['label'])
              and any(src.upper().startswith('ENTD') and src.upper()[5:] in entd for src in c['sources'])]
    text = census['text']['stored_bytes_referenced'] * events / events_all
    portraits = census['counts']['new_speaker_portraits'] if pack.get('first') else 0
    rows = [(f'{len(pack["maps"])} four-view maps (story + field terrains)', len(pack['maps']), ('battle_map', 'map_data')),
            (f'{len(pack["rooms"])} narrative rooms', len(pack['rooms']), ('room',)),
            (f'{pack["field_doors"]} field doors x {pack["formations_per_door"]} formations',
             pack['field_doors'] * pack['formations_per_door'], ('formation',)),
            (f'{events} events: flow', events, ('flow_per_event',)),
            (f'{events} events: not-yet-measured choreography etc.', events, ('pending_per_event',)),
            (f'event text, {events}/{events_all} events of the chapter', text, ('text_ratio',)),
            ('new speaker portraits (chapter\'s first pack)', portraits, ('portrait',)),
            (f'boss forms: {", ".join(bosses) or "none"}', len(bosses), ('sprite_sheet',))]
    src = f'{pack["census"]}, progress {lo}..{hi}'
    lines = [{'name': name, 'estimate': round(n * sum(rates[r] for r in rs) * calibration), 'measured': None,
              'source': f'{src}, {"+".join(rs)}, x{calibration}'}
             for name, n, rs in rows]
    lines.insert(0, {'name': 'human bodies, native30, LZSA1', 'estimate': round(pack['human_native30_zx0'] * rates['lzsa1_over_zx0']),
                     'measured': None,
                     'source': f'PACK_REPORT 4.2 measured {pack["human_native30_zx0"]:,} ZX0 x {rates["lzsa1_over_zx0"]}'})
    return lines


def fmt(n):
    return '-' if n is None else f'{n:,}'


def render(data):
    rates = data['rates']
    budget = data['ceiling'] - data['reserve']
    core, key = core_bytes(rates)
    content = budget - core
    out = [f'# Archive budget ledger, per content pack',
           '',
           f'Generated by `tools/budget_ledger.py` from `budget_ledger.json` -- edit that, not this.',
           f'Method: `STUDIO_PLAN.md` section 9. Ceiling {data["ceiling"]:,} archive bytes on an empty',
           f'Titanium ({data["ceiling_source"]}), minus the {data["reserve"]:,} reserve = **{budget:,}**.',
           f'Core {core:,} (last `make packages`, key {key}) stays installed while a content pack replaces',
           f'the previous one: **{content:,} bytes of content per pack**.',
           '',
           '| Pack | Estimate | Measured | Counted | Margin | Earmarked | Free | Status |',
           '|---|---:|---:|---:|---:|---:|---:|---|']
    details = []
    for ch in data['chapters']:
        if ch.get('pack'):
            lines = pack_lines(ch['pack'], rates, data['calibration']) + ch.get('lines', [])
        else:
            lines = ch.get('lines') or census_lines(ch, rates, data['calibration']) or []
        est = sum(l['estimate'] or 0 for l in lines)
        meas = sum(l['measured'] for l in lines if l['measured'] is not None)
        counted = sum(l['measured'] if l['measured'] is not None else (l['estimate'] or 0) for l in lines)
        ear = sum(e['bytes'] for e in ch.get('earmarks', []))
        if not lines:
            out.append(f'| {ch["id"]} | - | - | - | - | - | - | {ch["status"]} |')
        else:
            margin = content - counted
            out.append(f'| {ch["id"]} | {est:,} | {meas:,} | {counted:,} | {margin:,} | {ear:,} | '
                       f'{margin - ear:,} | {ch["status"]} |')
        details += ['', f'## Chapter {ch["id"]}: {ch["title"]}', '']
        if ch.get('note'):
            details += [ch['note'], '']
        if lines:
            details += ['| Line | Estimate | Measured | Deviation | Source |', '|---|---:|---:|---:|---|']
            for l in lines:
                dev = None if l['measured'] is None or l['estimate'] is None else l['measured'] - l['estimate']
                details.append(f'| {l["name"]} | {fmt(l["estimate"])} | {fmt(l["measured"])} | '
                               f'{"-" if dev is None else f"{dev:+,}"} | {l["source"]} |')
        for e in ch.get('earmarks', []):
            details.append(f'- earmarked: {e["name"]}, {e["bytes"]:,} bytes ({e["date"]})')
    out += ['', '"Counted" is the measured value where there is one, else the estimate.',
            '"Free" is the margin minus what the user earmarked (effects, poses...).', '',
            '## Unit rates', '', '| Rate | Bytes | Source |', '|---|---:|---|']
    out += [f'| {k} | {v:,} | {data["rate_sources"][k]} |' for k, v in rates.items()]
    out += details
    return '\n'.join(out) + '\n'


def main():
    text = render(json.loads(LEDGER.read_text()))
    if '--check' in sys.argv:
        if OUT.read_text() != text:
            sys.exit('budget_ledger: BUDGET_LEDGER.md is out of date, run tools/budget_ledger.py')
        return
    OUT.write_text(text)
    print(text.split('\n## Unit rates')[0])


if __name__ == '__main__':
    main()
