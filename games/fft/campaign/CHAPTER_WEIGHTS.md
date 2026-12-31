# What Chapters I to IV weigh, and the room for random fields and effects (2026-12-31)

Study only: nothing here is built. The numbers live in [BUDGET_LEDGER.md](BUDGET_LEDGER.md)
(generated); this file holds what they mean and the proposals the user has not decided.

## Method

- **Measured**: every battle map and random field of the four chapters, four views each, through
  the Studio's builder (the maps already shipped with that look come out to the byte); every named
  character's battle body; the demons' bodies; the Chapter I package, dissected.
- **Derived**: who fights in which pack, from the disc's unit tables (ENTD of the story battles).
- **Estimated**: scenes, scene poses, battle and field descriptors, flow, at Chapter I's rates.
- **Control**: Chapter I by the same method gives 713,556 against 729,134 counted, 2 % under. Its
  rates come from that same chapter, so this checks the sum, not each rate. The "High" column
  takes every rate at its upper end.

## Is Chapter I the biggest?

As a **pack**, yes: 729 KB against 604 KB for the heaviest later one (IV-C). As a **chapter**, no:
IV weighs 1,403 KB, nearly twice I; II (745) and III (734) equal it. The old claim compared packs.

- IV does not fit in one pack (146 KB too much); the three packs of 2026-11-24 leave 650 to 750 KB
  each. IV-A and IV-B together would weigh 924 KB and also fit.
- II and III each fit in **one** pack today (margins 512 and 523 KB); their cuts are no longer needed.

## Characters

A played character is paid again in every later pack (all gestures, bytes):

| Story | Bytes | From | Optional | Bytes |
|---|---:|---|---|---:|
| Mustadio | 5,175 | II | Beowulf | 5,423 |
| Agrias | 5,448 | II | Reis, human | 5,171 |
| Rafa | 4,832 | III-B | Reis, dragon | 9,816 |
| Malak | 5,491 | III-B | Cloud | 5,594 |
| Orlandu | 5,229 | IV-A | Worker 8 | 9,872 |
| Meliadoul | 5,147 | IV-B | Byblos (already fought in IV-B) | 9,296 |

The six of the story: 31 KB together, counted in the ledger. The optional ones: 45 KB, not
counted (36 without Byblos). A person who only appears in scenes has no battle body, only scene poses.

**Monsters**: the 48 ordinary ones (16 families) are all in the core, so recruiting or meeting
them costs a pack nothing. Only the unique bodies are paid: Queklain in II, Velius and the
Ultima Demon in III, Zalera, Adramelk, Byblos and the demon in IV-B, Hashmalum, Altima's two forms
and the demon in IV-C (65 KB measured, 72 counted).

## Random fields (proposal)

Rule asked by the user: the fields where the chapter takes place, then one to three neighbours.
A field that is already a story map costs 8.6 KB (4 formations); a new one 34 to 45 KB.

| Pack | Where the story passes | Neighbours | Cost |
|---|---|---|---:|
| I | Mandalia, Sweegy, Zeklaus, Lenalia, Fovoham | - | 35 KB left to add |
| II | Araguay, Zirekile, Bariaus Hill, Zigolis, Bariaus Valley | Sweegy, Zeklaus, Mandalia | 175 KB |
| III | Grog Hill, Yuguo | Araguay, Zeklaus, Fovoham, Sweegy | 185 KB |
| IV-A | Doguola, Bed Desert, Finath | Yuguo, Grog Hill, Zirekile | 138 KB |
| IV-B | Germinas, Poeskas | Finath, Bed Desert, Doguola, Mandalia | 173 KB |
| IV-C | none | Bed Desert, Mandalia, Poeskas, Germinas, Finath | 208 KB |

## Effects left after those fields

100 KB are kept aside for the core's growth (an assumption, not a measure). [EFFECT_PLAN.md](EFFECT_PLAN.md)
has 68 effects left (28 + 20 + 20).

| Pack | Likely, 6 KB each | Everything high, 7 KB each |
|---|---:|---:|
| I | 65 | 54 |
| II in one | 61 | 39 |
| III in one | 56 | 33 |
| IV-A | 95 | 70 |
| IV-B | 92 | 68 |
| IV-C | 63 | 42 |

An effect in the core is paid once but takes its room from every pack: the smallest margin then
rules. Dropping one new field gives about 7 effects.

## For the user to decide

1. II and III in one pack each, or cut in two as accepted (more room, one more install each).
2. The fields above. 3. The optional characters. 4. How many effects, and whether they sit in the core.
