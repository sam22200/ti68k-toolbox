#!/usr/bin/env python3
"""A town's services and a field's encounters: shop prices, stock tiers and
categories, which town sells what, the Soldier Office's two recruit generators,
and the random formations of each field location (FSH3).

usage: shop_assets.py DISC.cue OUT.bin

OBSERVED on the disc (battle.py ITEMS, 12 bytes an item): the price is a
little-endian u16 at offset 8 (the PlayStation's order; the bank stores it
big-endian like every other record we ship), the shop stock tier a byte at offset 10 (0: never
sold, 20: the rare items no shop carries), and the item's category the byte at
offset 5. The location record's flag byte (world_assets.py DOTS) is the kind of
place: 0 a castle, 1 a town, 2 a battle site -- only the first two have shops.

OBSERVED as well (battle.py gen, GEN_BASE/GEN_VAR): the out-of-battle unit
generator's rows. Row 0 (male) and row 1 (female) carry the five raw-stat seeds,
their five variances and the seven equipment slots the Soldier Office hands a
recruit: Leather Hat, Clothes and a Broad Sword for a man, a Dagger for a
woman. campaign/breeding.h already runs that generator for monster row 3; the
runtime reuses it unchanged for these two.

OBSERVED in WORLD/WORLD.BIN (loaded at 0x800e0000): the source's own shop
table, g_world_shop_item_availability at 0x8018d844, 256 two-byte masks stored
most significant byte first. world_shop_build_item_list sells item id (< 0xfe)
in town t (location ids 0..14 are the towns, and a town's id is its shop id)
when the mask holds bit 0x8000 >> t and the item's stock tier is no higher than
story variable 0x6f. The bank carries the table verbatim. It replaced the Shop
Guide's per-type category lists on 2026-12-06: they agreed on every town up to
tier 3 and disagreed at tier 4, where the guide sells a Healing Staff the disc
sells nowhere.

OBSERVED in EVENT/TEST.EVT (chapter_census.py): variable 0x6f is written by the
story -- 1 by event 0x00C (the end of Gariland), 2 by 0x01D, 3 by 0x02B and 4 by
0x043 in Chapter I. The world map opens only after event 0x00C, so tier 1 is
open whenever the map runs; the later tiers wait for their battles.

INTERPRETATION (Final Fantasy Wiki, "Warriors' Guild"): a recruit costs 1,500
gil, 100 less for a woman. We have not located that price on the disc.

AUTHORED, like world_assets.py STORY: the random formations a field location
offers. Each is a battle program door (0: not ripped yet), so a field without
an authored battle still answers "Not ripped yet" as it does today. A place of
manifest/encounters.json "fields" has the disc's own random battles instead: after
the formations, per road to it, the place, the road, the chance in a hundred and
the door (story_encounter.py fields()).
"""
import json
from pathlib import Path
import struct
import sys
import battle
import extract
import management_data
import story_encounter
import world_assets

ITEMS = 256
WORLD_BASE = 0x800e0000
AVAILABILITY = 0x8018d844            # g_world_shop_item_availability, 256 big-endian u16
TOWNS = 15                           # world_location_id: 0 Lesalia .. 14 Zarghidas
SOLD = 0xfe                          # world_shop_build_item_list walks ids below this
TIERS = 16
# The story flag (packages/chapter-*.json, from 1) that stands for each value of variable 0x6f: 0
# from the start, 255 not in this build. Tier 1 is set by event 0x00C, before the world map ever
# opens; tier 2 by 0x01D, Igros's citadel (flag 7), tier 3 by 0x02B, the room under the cellar (flag 14), tier 4
# by 0x043, the end of Lenalia Plateau's battle (flag 22), tier 5 by 0x05A, the chapter's last scene (flag 25). Whoever adds the next scene adds its flag here.
TIER_FLAG = {1: 0, 2: 7, 3: 14, 4: 22, 5: 25}
# The two generator rows the Soldier Office hires from, and what a recruit costs.
OFFICE_ROWS = (0, 1)                 # battle.py gen(): 0 male, 1 female
OFFICE_PRICE = (1500, 1400)
OFFICE_JOBS = (0x4A, 0x4B)           # Squire, Chemist: FFT's two hireable jobs
ENCOUNTERS_MAX = 3
ROLLS = 10                           # shop_stock.h FSH_ROLLS: the roads whose end may be a battle
# Chapter I's five field locations and the battle doors their random formations
# enter. Authored exactly like world_assets.py STORY: 0 is "not ripped yet".
ENCOUNTERS = {
    24: (0, 0, 0),                   # Mandalia Plains
    25: (0, 0, 0),                   # Fovoham Plains
    26: (0, 0, 0),                   # Sweegy Woods
    28: (0, 0, 0),                   # Zeklaus Desert
    29: (0, 0, 0),                   # Lenalia Plateau
}
FIELD_NAMES = {24: 'Mandalia Plains', 25: 'Fovoham Plains', 26: 'Sweegy Woods', 28: 'Zeklaus Desert',
               29: 'Lenalia Plateau'}   # the catalog's field names (studio/ship.py field_of)
SHIPPED = Path(__file__).resolve().parents[1] / 'campaign/packages/shipped.json'


def field_doors():
    """ENCOUNTERS with the maps the Studio shipped (studio/ship.py, packages/shipped.json):
    a field's three formation doors enter its shipped maps in turn (door band * 100)."""
    out = dict(ENCOUNTERS)
    maps = json.loads(SHIPPED.read_text())['maps'] if SHIPPED.exists() else []
    rolled = {f['location'] - 1 for f in story_encounter.fields()}      # on the way, as the source
    for loc in out:
        if loc in rolled:
            continue
        doors = [100 * e['band'] for e in maps if e.get('location') == loc]
        if doors:
            out[loc] = tuple(doors[k % len(doors)] for k in range(ENCOUNTERS_MAX))
    return out


def build(cue):
    disc, files = extract.disc_files(cue)
    d = battle.Disc(cue)
    core = disc.read(*files['WORLD/WLDCORE.BIN'])
    world = disc.read(*files['WORLD/WORLD.BIN'])
    names = management_data.names(world, world_assets.NAMES, 43)
    at = AVAILABILITY - WORLD_BASE
    avail = bytearray(world[at:at + 2 * ITEMS])     # kept big-endian, as the source stores it
    avail[2 * SOLD:] = bytes(2 * (ITEMS - SOLD))    # never offered: not walked by the source
    price = bytearray(2 * ITEMS)
    tier = bytearray(ITEMS)
    kind = bytearray(ITEMS)
    for i in range(ITEMS):
        r = d.at(battle.ITEMS + 12 * i, 12)
        struct.pack_into('>H', price, 2 * i, r[8] | r[9] << 8)
        tier[i], kind[i] = r[10], r[5]
    loc = bytearray(43)
    place = bytearray(43)
    for i in range(43):
        a, _ = struct.unpack_from('<II', core, world_assets.DOTS + 8 * i)
        place[i] = (a >> 16) & 255
        if i < TOWNS and place[i] > 1:
            raise ValueError('%s is a battle site: its id is no shop id' % names[i])
        if place[i] < 2 and i in ENCOUNTERS:
            raise ValueError('%s is a town, not a field' % names[i])
        loc[i] = 1 if i < TOWNS else 0
    flags = bytearray(255 for _ in range(TIERS))
    for t, f in TIER_FLAG.items():
        flags[t] = f
    office = bytearray()
    for row, gil in zip(OFFICE_ROWS, OFFICE_PRICE):
        base, var, equipment = d.gen(row)
        office += bytes(base) + bytes(var)
        office += bytes(0 if e == 0xFF else e for e in equipment[:5])
        office += struct.pack('>H', gil)
    encounters = bytearray(2 * ENCOUNTERS_MAX * 43)
    for i, doors in field_doors().items():
        for k, door in enumerate(doors[:ENCOUNTERS_MAX]):
            struct.pack_into('>H', encounters, 2 * (ENCOUNTERS_MAX * i + k), door)
    out = (b'FSH3' + bytes((ITEMS - 1, TOWNS)) + bytes(price) + bytes(tier)
           + bytes(kind) + bytes(avail) + bytes(loc) + bytes(flags)
           + bytes(place) + bytes(office) + bytes(OFFICE_JOBS) + bytes(encounters))
    rolls = []                          # a road's second formation (door + 10) goes with its first
    for f in story_encounter.fields(disc, files):
        since = {e['road']: e['since'] for e in f['formations']}
        rolls += [(f['location'] - 1, e['road'], e['chance'], since[e['road']], e['door']) for e in f['formations'] if not e['since']]
    assert len(rolls) <= ROLLS
    for r in rolls + [(255, 255, 0, 0, 0)] * (ROLLS - len(rolls)):
        out += struct.pack('>4BH', *r)
    sold = sum(1 for t in tier if t and t < 20)
    return out, dict(bytes=len(out), sold=sold, fields=len(ENCOUNTERS),
                     early=sum(1 for t in tier if 0 < t <= 4))


def main():
    cue, out = sys.argv[1], Path(sys.argv[2])
    raw, info = build(cue)
    out.write_bytes(raw)
    print('%s: %d bytes, %d items ever sold, %d by stock tier 4, %d fields' %
          (out.name, info['bytes'], info['sold'], info['early'], info['fields']))


if __name__ == '__main__':
    main()
