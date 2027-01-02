# The shared item detail

2026-11-21. One panel describes an item wherever the cursor can rest on one,
and one bank carries FFT's own words for it.

## FFT's descriptions are on the disc, uncompressed

OBSERVED: **`EVENT/ATCHELP.LZW` is not compressed despite its name.** It opens
with 32 little-endian u32 section offsets into the text that starts at 0x80,
and each section is a run of 0xFE-terminated strings in FFT's ordinary text
encoding:

| section | strings | what |
| --- | --- | --- |
| 11 | 40 | — |
| 12 | 160 | job descriptions |
| **13** | **256** | **item descriptions** |
| 15 | 512 | ability descriptions |
| 19 | 188 | — |

A format code in 0xE0..0xEF takes **exactly one** argument byte. Reading it as
two swallowed the following letter and produced "~ttack power"; with one, the
whole file decodes cleanly, which is also what shows that nothing in it is
compressed.

Inside an entry the prose comes first, then a format code opens the stat block
the original prints under it ("Attack power 3  Evade 5%", the list of jobs that
may equip it). Those numbers are already in `ffmg`'s item record, so
`tools/item_help.py` keeps the prose (**253 of the 256 items have one**) and,
from the stat block, **only the effects**, which nothing else derives
(2026-12-06, 3DS report KCK_08: Antidote said nothing of Poison). They are the
lines the source labels `Add:`, `Cancel:`, `Always:`, `Absorb:`, `Half:`,
`Weakness:`, `Strengthen:`, `Magic:`, `<Element> elemental`, plus two bare
words (Stone Gun's Petrify, Vanish Mantle's Transparent): **86 items**, and a weapon's
`Range:` (47 items, 2027-01-01: equal to the weapon table's range on all of them), always
its first line -- the battle's page prints it beside the power and the evade; a shield's or a
cloak's two evades (`Evade:Physical 10%/Magic 3%`, 23 items). **Abilities** end with their
reach the same day (`Range:4  Effect:2/Vertical 1`, 366 of 512: how far, how many panels):
the reaches are kept once each, behind a byte 1 and a u16 distance in the description, which
`item_detail_line` follows, so every screen that wraps a description shows it; one
effect per line, a label printed twice merged (Ribbon's eighteen immunities).
"Cancel" is the source's word for a consumable's cure and for a piece's
immunity alike. Page glyphs 238, 2056 and 2060 are `+`, `%` and `/`.

**Who may wear it** (2027-01-01, asked by the user): the stat block ends with one list of nineteen
two-letter jobs per family of items, those that cannot dimmed (`E3 04`), after a weapon's
`2-swords`, `2 hands` or `2 hands only`. `wearers()` writes it in full as the panel's **second
page** ("2-swords / Jobs: Squire, Chemist, Thief..."; "Every job but ..." when most can; "Women
only" for the bags, ribbons and perfumes): 24 distinct texts, 1.4 KB. [left] / [right] or
[F2] / [F4] turn the page in the shop, Formation, the battle's Status and Equip Change.

`ffid` is **FID3**: the magic, the item and ability counts, then six tables of
u16 offsets -- 256 item descriptions, 512 ability descriptions, 256 item
effects, 160 job descriptions (section 12, by FFT job id), 188 command set
descriptions (section 19, by skillset id) and 256 items' wearers -- and the strings, shared between
them: 60 KB, read in place from the archive -- no RAM, no decompression.

`EVENT/HELP.LZW` and `EVENT/WLDHELP.LZW` are the menu and tutorial help, and
those two *are* compressed: their literals are the same text encoding but
3-byte codes in 0xF0..0xF7 stand for strings emitted earlier ("Maximum~ of
allies is 16." against ATCHELP's "Maximum number of allies is 16."). Nothing
needs them, so that encoding is not cracked.

## The panel

`games/fft/item_detail.inc` draws it: the item's icon, its name, its family,
a weapon's power, FFT's description wrapped over three lines on the caller's
own font, its effects (the label black, the values grey, as the source lights
its labels), and every non-zero bonus. The frame keeps its 74 rows unless the
text needs more (Ribbon, 108 Gems): it then reaches the screen's foot and drops
its "MODE or SHIFT closes" hint. The battle's Status page prints the effects on
whatever of its three description rows the prose leaves free. The caller fills an `ItemDetail` from its
own banks and supplies four macros (`ID_TEXT`, `ID_NUM`, `ID_ICON`, `ID_ADV`),
so the panel itself needs no bank, no allocation and no state of its own.

**[MODE] opens it, [MODE] or SHIFT closes it**, and it is modal: while it is up
its owner draws no live cursor over it.

## Who calls it

- **The shop** (`worldmap.c`), on the Buy and Sell lists.
- **Management** (`manage.c`), on the Equip screen's slot and on the item
  picker's rows.
- **The battle** (`fft.c`), on the Status screen's equipment column -- it
  already had its own per-item detail, built a line a frame so that entering it
  stays inside the frame budget. That renderer stays; what it gains is FFT's
  description, through the same `item_detail_line` the panel wraps with, and
  one line's worth of room: the slot's label and the item's name now share a
  line, and its bonuses two instead of three. The module reaches `ffid` through
  `M.rt_file`, so no context field and no ABI change.
- **Deployment** (`deploy.c`) has no item or equipment view -- it picks party
  slots and positions -- so there is nothing to attach it to.

`item_detail_draw` and `item_detail_wrap` compile only where `ID_ICON` is
defined; the battle, which has no icon bank in its resident, takes the wrap
alone.
