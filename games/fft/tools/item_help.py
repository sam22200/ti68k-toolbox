#!/usr/bin/env python3
"""FFT's own item descriptions, for the campaign's shared detail panel (FID3).

usage: item_help.py DISC.cue OUT.bin

OBSERVED on the disc: **EVENT/ATCHELP.LZW** is not compressed despite its name.
It opens with 32 little-endian u32 section offsets into the text that follows at
0x80, and each section is a run of 0xFE-terminated strings in FFT's ordinary
text encoding. The sections that matter:

    11   40 strings
    12  160 strings   job descriptions
    13  256 strings   **item descriptions**
    15  512 strings   ability descriptions
    19  188 strings

Within an entry the prose comes first, then a format code in 0xE0..0xEF opens
the stat block the original prints under it ("Attack power 3  Evade 5%", the
list of jobs that may equip it). Those numbers are already in `ffmg`'s item
record, so this bank keeps the prose alone: 253 of the 256 items have one,
11,855 bytes in all.

A code in 0xE0..0xEF takes exactly one argument byte. Reading it as two ate the
following letter and produced "~ttack power"; the whole file decodes cleanly
once that is right, which is also what shows that nothing here is compressed.

The stat block also carries the item's effects, which nothing else in the port derives:
"Cancel:Poison" (a consumable's cure, a piece's immunity), "Add:", "Always:", "Absorb:",
"Half:", "Weakness:", "Strengthen:", "Magic:", "<Element> elemental" and two bare words
(Stone Gun's Petrify, Vanish Mantle's Transparent): 86 items (KCK_08); and a weapon's
"Range:5", which the original prints beside its power on the 47 that reach past the next tile
(the user, 2027-01-01), always its first line; and a shield's, a cloak's two evades
("Evade:Physical 10%/Magic 3%"). An ability's description ends the same way with its reach
("Range:4  Effect:2/Vertical 1", 366 of them: `ability_text`), kept once
for all behind a byte 1 and its u16 distance, which item_detail.inc's wrap follows). `effects()` keeps those segments and nothing
else, one per line.

And it lists the jobs that may equip the piece, the others dimmed (0xE3 04), after a weapon's
"2-swords", "2 hands" or "2 hands only" on the line above: the panel's second page (the user,
2027-01-01). `wearers()` writes the lit ones in full, or the few that cannot when most can.
The list knows the nineteen ordinary jobs only, one list a family of items.

FID3: magic, u16 items, u16 abilities, then six tables of u16 offsets (0: no text, offsets
from the bank's start): 256 items' descriptions, 512 abilities', 256 items' effects, 160
jobs' (section 12, by job id), 188 command sets' (section 19, by skillset id) and 256 items'
wearers; then the
NUL-terminated strings, shared between the tables. Read in place, never unpacked.
"""
import re
from pathlib import Path
import struct
import sys

import extract
import management_data as md
import management_research as mr

SECTION = 13                      # the item descriptions
ABILITY_SECTION = 15              # the ability descriptions
JOB_SECTION, SET_SECTION = 12, 19 # the job and command set descriptions
ITEMS, ABILITIES, JOBS, SETS = 256, 512, 160, 188
# three page glyphs the stat blocks use that management_data's table does not map
GLYPHS = {**md.PAGED, 238: '+', 2056: '%', 2060: '/'}
SPLIT = re.compile(r"\s{2,}|\s(?=(?:Add|Cancel|Always|Absorb|Half|Weakness|Strengthen|Magic):)")
EFFECT = re.compile(r"^((Add|Cancel|Always|Absorb|Half|Weakness|Strengthen|Magic):|\w+ elemental$|Petrify$|Transparent$|Range:\d+$|Evade:Physical)")


def decode(b, codes=False):
    """FFT's text encoding; `codes` keeps the stat block (0xF8 as a new line)."""
    out, i = [], 0
    while i < len(b):
        c = b[i]; i += 1
        if 0xE0 <= c <= 0xEF:
            if not codes: break   # the stat block opens with a format code
            i += 1; continue      # one argument byte (E3 08: a lit label)
        if c < 10: out.append(chr(48 + c))
        elif c < 36: out.append(chr(55 + c))
        elif c < 62: out.append(chr(c - 36 + 97))
        elif c == 0xFA: out.append(' ')
        elif c == 0xF8: out.append('\n' if codes else ' ')
        elif 0xD0 <= c <= 0xDF and i < len(b):
            g = (c & 15) * 208 + b[i]; i += 1
            out.append(GLYPHS.get(g, '?'))
        elif c in md.SIGNS: out.append(md.SIGNS[c])
    return ''.join(out)


def effects(b):
    """The effect segments of one item entry's stat block, one per line, a label's repeats
    merged (Ribbon prints Cancel: twice)."""
    text = decode(b, True)
    if b.find(bytes([0xE3])) < 0:
        return ''
    lines = []
    for line in text.split('\n')[1:]:
        if line.startswith('   ') and lines:            # the source's indented continuation
            more = line.strip()
            if more:
                lines[-1] += (' ' if ' - ' not in lines[-1] else ' - ') + more
        else:
            lines.append(line)
    out = []
    for line in lines:
        for seg in SPLIT.split(line.strip()):
            seg = re.sub('^[SA]/EV:', 'Evade:', ' '.join(seg.split()))
            if not EFFECT.match(seg):
                continue
            label, _, rest = seg.partition(':')
            for k, done in enumerate(out):
                if rest and done.startswith(label + ':'):
                    out[k] = done + ' - ' + rest; break
            else:
                out.append(seg)
    return '\n'.join(out)


HANDS = re.compile(r'2-swords|2 hands only|2 hands')
CODES = 'Sq Ch Kn Ar Mk Pr Wi TM Su Th Me Or Ge Ln Sm Nj Cl Bd Dc'.split()
JOB_NAMES = ('Squire Chemist Knight Archer Monk Priest Wizard Time@Mage Summoner Thief Mediator Oracle '
             'Geomancer Lancer Samurai Ninja Calculator Bard Dancer').split()
JOB_NAMES = [n.replace('@', ' ') for n in JOB_NAMES]


def wearers(b):
    """How one item is held and who may equip it: the panel's second page, '' for what is not worn."""
    lit, text, marks = True, '', []
    i = 0
    while i < len(b):
        n = 2 if 0xD0 <= b[i] <= 0xEF else 1
        if b[i] == 0xE3: lit = b[i + 1] != 4
        part = '' if 0xE0 <= b[i] <= 0xEF else decode(b[i:i + n], True)
        text += part; marks += [lit] * len(part); i += n
    hold = '  '.join(HANDS.findall(text))
    jobs = re.search(r'Sq Ch .*Dc', text, re.S)
    if jobs:
        can = [marks[jobs.start() + m.start()] for m in re.finditer(r'[A-Z][A-Za-z]', jobs.group())]
        if [m.group() for m in re.finditer(r'[A-Z][A-Za-z]', jobs.group())] != CODES:
            raise ValueError('job list: %r' % jobs.group())
        yes = [n for n, c in zip(JOB_NAMES, can) if c]
        no = [n for n, c in zip(JOB_NAMES, can) if not c] + ['Mime']     # a Mime wears nothing
        who = 'Jobs: ' + ', '.join(yes) if len(yes) < 13 else 'Every job but ' + ', '.join(no)
    elif "Women's " in text: who = 'Women only'
    else: return ''
    return hold + '\n' + who if hold else who


def prose(b):
    """One entry's description, without the stat block."""
    return ' '.join(decode(b).split())


def packed_entries(raw, start, end):
    """The starts of EVENT/HELP.LZW's entries: 0xF0..0xF3 is a three-byte back-reference, so
    only a byte read as itself can end one."""
    pos, i = [start], start
    while i < end:
        c = raw[i]
        if 0xF0 <= c <= 0xF3:
            i += 3; continue
        i += 1
        if c >= 254 and i < end: pos.append(i)
    return pos


# What the source prints under an ability before its MP, speed, element and statuses: how far it
# reaches and how many panels it takes ("Range:4  Effect:2/Vertical 1", "Range2(4 directions)").
REACH = re.compile(r'Range:?\s*(.+?)\s+Effect:\s*(.+?)(?=\s{2,}|\n|$)')


def ability_text(b):
    """One ability's description, then behind \x01 its reach, a line of its own (the user, 2027-01-01)."""
    text, m = prose(b), REACH.search(decode(b, True))
    return text + '\x01Range:%s  Effect:%s' % m.groups() if m else text


def ability_texts(cue):
    """The 512 ability descriptions. ATCHELP leaves every action blank; HELP.LZW holds them
    all, in the same encoding behind the source's own byte-counted back-references
    (management_research.expanded, the retail cursor)."""
    disc, files = extract.disc_files(cue)
    raw = disc.read(*files['EVENT/HELP.LZW'])
    offs = struct.unpack_from('<32I', raw, 0)
    start, end = 128 + offs[ABILITY_SECTION], 128 + offs[ABILITY_SECTION + 1]
    pos = packed_entries(raw, start, end)
    if len(pos) != ABILITIES:
        raise ValueError('HELP.LZW section %d holds %d entries' % (ABILITY_SECTION, len(pos)))
    return [ability_text(bytes(mr.expanded(raw, at)[:-1])) for at in pos]


def section_texts(raw, offs, section, count, read=prose):
    seg = raw[128 + offs[section]:128 + offs[section + 1]]
    texts, at = [], 0
    while len(texts) < count:
        j = seg.find(0xFE, at)
        if j < 0:
            break
        texts.append(read(seg[at:j])); at = j + 1
    if len(texts) != count:
        raise ValueError('ATCHELP section %d holds %d entries' % (section, len(texts)))
    return texts


def build(cue):
    disc, files = extract.disc_files(cue)
    raw = disc.read(*files['EVENT/ATCHELP.LZW'])
    offs = struct.unpack_from('<32I', raw, 0)
    texts = section_texts(raw, offs, SECTION, ITEMS)
    abilities = ability_texts(cue)
    effect = section_texts(raw, offs, SECTION, ITEMS, effects)
    jobs = section_texts(raw, offs, JOB_SECTION, JOBS)
    sets = section_texts(raw, offs, SET_SECTION, SETS)
    worn = section_texts(raw, offs, SECTION, ITEMS, wearers)
    every = texts + abilities + effect + jobs + sets + worn
    body, where = bytearray(), {}
    head = 4 + 4 + 2 * len(every)
    table = bytearray(2 * len(every))
    tails = {}                                  # the reaches, each once, after every text
    for i, t in enumerate(every):
        if not t:
            continue
        if t not in where:
            where[t] = head + len(body)
            said, more, tail = t.partition('\x01')
            body += said.encode('ascii')
            if more:                            # byte 1, then how far its reach is from it
                tails.setdefault(tail, []).append(len(body)); body += b'\1\0\0'
            body += b'\0'
        struct.pack_into('>H', table, 2 * i, where[t])
    for tail, uses in tails.items():
        for at in uses:
            struct.pack_into('>H', body, at + 1, len(body) - at)
        body += tail.encode('ascii') + b'\0'
    assert head + len(body) <= 65500, head + len(body)
    out = b'FID3' + struct.pack('>HH', ITEMS, ABILITIES) + bytes(table) + bytes(body)
    return out, dict(bytes=len(out), described=sum(1 for t in texts if t),
                     abilities=sum(1 for t in abilities if t), effects=sum(1 for t in effect if t),
                     jobs=sum(1 for t in jobs if t), sets=sum(1 for t in sets if t), unique=len(where))


def main():
    cue, out = sys.argv[1], Path(sys.argv[2])
    raw, info = build(cue)
    out.write_bytes(raw)
    print('%s: %d bytes, %d items, %d abilities, %d item effects, %d jobs and %d command sets '
          'described, %d distinct' % (out.name, info['bytes'], info['described'], info['abilities'],
                                      info['effects'], info['jobs'], info['sets'], info['unique']))


if __name__ == '__main__':
    main()
