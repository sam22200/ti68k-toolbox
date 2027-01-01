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

As a **chapter**, no: IV weighs 1,403 KB, nearly twice I (729); II (745) and III (734) equal it. The
old claim compared packs, when IV was cut in three.

- IV does not fit in one pack (146 KB too much). **Decided by the user, 2026-12-31: two packs, cut
  after Limberry** (it was three, after Bethla and after Igros). IV-A runs to story progress 49 and
  weighs 716 KB without random fields; IV-B starts at 50 and weighs 654 KB.
- The exact place: on the world map once Limberry's cemetery is over. Leaving Limberry starts scene
  1AC (Zeltennia), 1AF follows at once: both open IV-B, so the hand-over must come before leaving.
- The other cuts are less even: after Bethla leaves the second half about 24 effects, after Igros
  leaves the first about 33 (same counting as below).
- II and III each fit in one pack (margins 512 and 523 KB). **Decided by the user, 2026-12-31: one
  pack each**, so five main packs: I, II, III, IV-A, IV-B.

## Characters

A played character is paid again in every later pack (all gestures, bytes):

| Story | Bytes | From | Optional | Bytes |
|---|---:|---|---|---:|
| Mustadio | 5,175 | II | Beowulf | 5,423 |
| Agrias | 5,448 | II | Reis, human | 5,171 |
| Rafa | 4,832 | III | Reis, dragon | 9,816 |
| Malak | 5,491 | III | Cloud | 5,594 |
| Orlandu | 5,229 | IV-A | Worker 8 | 9,872 |
| Meliadoul | 5,147 | IV-A | Byblos (already fought in IV-A) | 9,296 |

The six of the story: 31 KB together, counted in the ledger. The optional ones: 45 KB, not
counted (36 without Byblos). A person who only appears in scenes has no battle body, only scene poses.

**Monsters**: the 48 ordinary ones (16 families) are all in the core, so recruiting or meeting
them costs a pack nothing. Only the unique bodies are paid: Queklain in II, Velius and the
Ultima Demon in III, Zalera, Byblos and the demon in IV-A, Adramelk, Hashmalum, Altima's two
forms and the demon in IV-B.

## Random fields (proposal)

Rule asked by the user: the fields where the chapter takes place, then one to three neighbours.
A field that is already a story map costs 8.6 KB (4 formations); a new one 34 to 45 KB.

| Pack | Where the story passes | Neighbours | Cost |
|---|---|---|---:|
| I | Mandalia, Sweegy, Zeklaus, Lenalia, Fovoham | - | 0, in the game |
| II | Araguay, Zirekile, Bariaus Hill, Zigolis, Bariaus Valley | Sweegy, Zeklaus, Mandalia | 175 KB |
| III | Grog Hill, Yuguo | Araguay, Zeklaus, Fovoham, Sweegy | 185 KB |
| IV-A | Doguola, Bed Desert, Finath, Germinas, Poeskas | none (light), or Yuguo, Grog Hill, Zirekile | 43 KB, or 155 KB |
| IV-B | none | Germinas, Poeskas, Bed Desert, Mandalia | 163 KB |

## Effects left after those fields

**Decided by the user, 2027-01-01: 48 more effects** ([EFFECT_PLAN.md](EFFECT_PLAN.md), nominal + secondary).
An effect in the core is paid once but takes its room from every pack, so the smallest margin rules:
IV-A with its eight fields. Core 1,203,840 bytes; 100 KB kept for its growth (an assumption; it took
36 KB on 2026-12-31 alone) and 45 KB for the optional characters.

| Pack | Margin with its fields | Left for effects | At 3.6 KB | At 6 KB |
|---|---:|---:|---:|---:|
| I | 474 KB | 329 KB | 91 | 54 |
| II | 434 KB | 289 KB | 80 | 48 |
| III | 405 KB | 260 KB | 72 | 43 |
| IV-A, light fields | 462 KB | 317 KB | 87 | 52 |
| **IV-A, all eight fields** | **350 KB** | **205 KB** | **56** | **34** |
| IV-B | 404 KB | 259 KB | 71 | 43 |

The 15 effects shipped with their own bank average 3,613 bytes (1.7 to 5.3 KB): the 48 weigh about
173 KB. With every rate high, IV-A keeps 85 KB, about 23 effects: count again after the first monster
techniques. What only one chapter uses (the dragons' breaths) can go in its pack. Each installed variable
also costs about 20 bytes of battle RAM, and the tightest battle has 276 left (`ram_baseline.json`, band 1):
group the new banks in a few variables before adding many. Dropping one new field gives about 10 effects.

## For the user to decide

1. The fields above. 2. The optional characters. 3. Whether all 48 effects sit in the core.
