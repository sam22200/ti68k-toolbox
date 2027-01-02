# Effects: the current state

Combat (ability) effects, surface effects (water and weather), the companion image,
Igros's waterfalls and Chapter I's event poses. Read this first; open the live docs
below only at the section named. As of 2026-12-15.

## Live docs

| doc | what it is the reference for |
|---|---|
| [../campaign/COMBAT_FX.md](../campaign/COMBAT_FX.md) | combat-effect layer, dated journal (2,100 lines): read by section, never whole |
| [../campaign/EFFECT_CHOICES.md](../campaign/EFFECT_CHOICES.md) | the human verdict per effect (trim, variant, why); "Decided" table |
| [../campaign/EFFECT_PLAN.md](../campaign/EFFECT_PLAN.md) | plan V3: what to rip next, by tier, with the factoring table |
| [../campaign/effects.json](../campaign/effects.json) | THE manifest: one entry per shipped effect, its command and SHA-256 |
| [../studio/EFFECT_STUDIO.md](../studio/EFFECT_STUDIO.md) | the Effects Studio, a review tool (never changes what ships): each plan V3 effect's PS1 original beside its TI battle film, on the web (8095) and the 3DS |
| [../campaign/COMPANION.md](../campaign/COMPANION.md) | companion block (MOD_COMPANION / MOD_BODY / MOD_SAVE_READER) and its rules |
| [../campaign/SURFACE_FX.md](../campaign/SURFACE_FX.md) | surface layer, dated sections (819 lines): read by section |
| [../campaign/SURFACE_FX_REPORT.md](../campaign/SURFACE_FX_REPORT.md) | generated (`surface_report.py`): every surface effect, combo, price, fps, storage |
| [../WATERFALL.md](../WATERFALL.md) | Igros falls and still water (scene set `ffs3`), formulas, pace |
| [../campaign/CHAPTER1_EVENT_POSES_FX.md](../campaign/CHAPTER1_EVENT_POSES_FX.md) | EVTCHR event-pose format and census (its effects part is superseded, below) |

Skill references (not FFT docs, do not duplicate them): `.claude/skills/fft-assets/references/`
`effect-to-ti.md` (the end-to-end recipe: §0 budget, §0a verdict gate, §0b bake or draw,
§10 pool/FFZ5, §11k primitives, §11m manifest and "adding the fifty-first effect"),
`effect-catalog.md` (PICTURE vs GENERATOR for all 512 files), `effects.md` and
`effects-on-ti.md` (reading and rebuilding an effect); `.claude/skills/fft-map-extraction/references/weather.md`
(weather/water effects already coded) and `water-and-falls.md` (water and falls masks);
skill `fft-combat-checks` (proving an effect fires); `fft-studio` `references/effects.md`.

## The casting lights (2026-12-31)

What the original plays round a caster before a spell's or a summon's effect, the same for all of
them (`battle_effect_spell_charge` / `_summon_charge_secondary_handler.c`): at the **execution**, not
when the command is given. The user's picks, on films beside the PS1's:

| | spell | summon |
|---|---|---|
| look | 1-pixel white streaks with a black shadow, converging on the middle of the body | three white orbs ringed in black, the original's flame in light grey, turning round the caster |
| length | 50 ticks (1.65 s) | 61 ticks (2.03 s), both measured on the original |
| sound (3DS app) | 0x1F | 0x21 |

- **No dimming**: the action is held one tick before the blow, where the effects' wash starts.
- Which ability has one: its charge set on the disc, in the gesture table (`tools/action_anims.py`,
  `GK_SPELL`, `GK_SUMMON`, `GK_RUIN` for the sword skills that have the spell's). Once an action (an
  area's next victims do not replay it), none for a reaction, none for a monster yet.
- Code: `gesture_start.inc` starts it (`W->charge`, `W->gest[1]`), `monster_body_hold` (`fft.c`) holds the action,
  `fx_charge.inc` draws it from MOD_STAGE's image: MOD_FX has no room under the execution zone.
  Tables: `fx_charge.h`, computed by `tools/charge_tables.py`.
- Pace: they keep real time (`rt_catch_up`), so a crowded view, which draws 21 pictures a second when
  the ability has no effect bank (~490k cycles without the lights, ~60k more with a summon's), still
  lasts what the original does: 2.0 s for Moogle at Orbonne.
- Check: `campaign/check_human_gestures.py` (length, light, never past the blow).

## Weapons and shots (2026-12-31)

- Every family of weapons draws its own weapon in hand (skill `fft-unit-gestures`, `../BLADE_CACHE.md`). Before, an axe, a
  flail, a rod, a staff and a bag showed a sword, and everything that reaches past the next tile showed nothing.
- A crossbow, a bow and a gun shoot one projectile (`bolt.inc`, `charge_shot`): straight, or in an arc for a bow. The old bar
  that flew for every ranged weapon is gone, a spear's, a book's and an instrument's too: the original has none there.

## Combat effects: what ships

The battle program `fftbat` is built with `-DFFT_SURFACE -DFFT_COMBAT_FX -DFFT_FX_KEEP
-DFFT_FX_BAKED -DFFT_FX_BANKS -DFFT_FX_IMAGE` (campaign Makefile): the layer is on and the
battle starts with it on. 60 abilities have an effect: 30 of
their own, 30 playing another's bank (`shared` rows of `effects.json`; measured bytes):

| ability | kind | bytes | images kept | ticks |
|---|---|---:|---|---:|
| 0x00f Holy | native program `ffpz_holy` | 1,629 | -- | 77 |
| 0x02c Meteor | native program `ffpz_meteor` | 1,301 | -- | 150 |
| 0x09f Holy Explosion | native program `ffpz_ring` (ring stack) | 241 | -- | 41 |
| 0x002 Cure 2 (also Cure) | bank ffe002 | 3,965 | 22/22 | 44 |
| 0x00e Esuna (columns of light turning round the body) | bank ffe014 | 3,839 | 23/29 | 58 |
| 0x011 Fire 2 (also Fire) | bank ffe017, gain pool | 2,666 | 17/38 | 42 |
| 0x01f Flare | bank ffe031, gain pool | 1,612 | 6/36 | 72 |
| 0x020 Haste | bank ffe032 | 4,857 | 28/28 | 56 |
| 0x09b Stasis Sword | ffe163 | 4,736 | 22/26 | 52 |
| 0x09c Split Punch | ffe164 | 5,189 | 21/32 | 64 |
| 0x09d Crush Punch | ffe165 | 3,988 | 21/21 | 42 |
| 0x09e Lightning Stab | ffe166 | 2,084 | 13/13 | 26 |
| 0x0a0 Shellbust Stab | ffe168 | 4,135 | 11/11 | 22 |
| 0x0a1 Blastar Punch | ffe169 | 4,421 | 15/15 | 30 |
| 0x0a2 Hellcry Punch | ffe170 | 4,723 | 15/15 | 30 |
| 0x0a3 Icewolf Bite | ffe171 | 1,756 | 9/9 | 18 |
| 0x0a4 Dark Sword | ffe172 | 3,008 | 22/22 | 44 |
| 0x0a5 Night Sword | ffe173 | 4,032 | 18/32 | 64 |
| 0x109 Choco Attack (one image a tick, 30 fps) | ffe316 | 2,722 | 19/19 | 19 |
| 0x10a Choco Ball | ffe317 | 4,880 | 21/21 | 42 |
| 0x10b Choco Meteor (the camera climbs, then follows it down) | ffe318 | 5,390 | 16/22 | 66 |
| 0x10f Goblin Punch (also 0x10e Tackle, 0x093 Dash, 0x110 Turn Punch, 0x111 Eye Gouge, 0x12e Look of Fright; one image a tick, on the blow) | ffe322 | 2,570 | 12/12 | 12 |
| 0x114 Small Bomb (also 0x0e1 the Grenade's, 0x0e2 the Explosive's; five bombs leap from the caster, moved by the engine, and burst on the victim) | ffe327 | 4,186 | 37/37 | 74 |
| 0x115 Self Destruct (one explosion on the caster, `once`) | ffe328 | 6,205 | 11/22 | 44 |
| 0x11d Tentacle (also 0x113 Bite, 0x122 Knife Hand, 0x145 Morbol's Tentacle, 0x150 Tail Swing; one image a tick, cut after the burst) | ffe336 | 3,919 | 14/14 | 14 |
| 0x11e Black Ink (`once`: a jet from the caster's mouth along its line of two tiles, moved by the engine) | ffe337 | 3,078 | 27/27 | 54 |
| 0x131 Scratch Up (also 0x118 Scratch, 0x11b Poison Nail; the streaks alone, one image a tick) | ffe356 | 883 | 10/10 | 10 |
| 0x134 Feather Bomb (the feather spins down on the victim, then bursts) | ffe359 | 1,647 | 20/20 | 40 |
| 0x123 Thunder Soul (also 0x124-0x126: Aqua, Ice, Wind Soul; a ball moved by the engine, then the strike) | ffe342 | 5,174 | 44/44 | 88 |
| 0x170 Potion (also 0x171-0x17c: every consumable but Phoenix Down) | ffe260 | 1,588 | 16/16 | 32 |

Total 100,424 bytes: 27 banks 97,253 (3.6 KB mean), 3 recorded programs 3,171. All are core
resources (`FX_BANKS`, index `ffex`), not chapter data. They are installed by the hundred
(`ffeb0`..`ffeb3`, `tools/effect_group.py`, 2027-01-02): a variable takes ~47 bytes of every battle's
RAM, and 18 in 4 gave back 280. `packages/core.json` names the groups: a new hundred is a line there.

**How it works** (code: `fx_focus.inc`, `fx_play.inc`, `fx_baked.inc`, `fx_keep.h`, `fxdark.s`):
- An effect is either a **bank** (FFZ5, decoded images of the original, a PICTURE) or a
  **recorded program** (a list of shape calls per tick in `ffex`, for GENERATORS that fail
  the bake tests: Holy, Meteor, Holy Explosion). A picture always ships as a bank
  (`effect-to-ti.md` §0b).
- The shapes, the program player, the kept picture's blits, the dimming and the wash
  preparation run from **MOD_FX**, a module image installed once per wash into the
  execution zone (`MOD_ZONE` 9,900 today, `zone_baseline.json`), reached by
  `fx_zone_image`, not `mod_call`. Built `-mpcrel`: +16 % cycles against the same code
  resident (COMBAT_FX, "The +16 % is NOT the install").
- Scratch pool for a bank's parts: block 0 = the companion block (9,512), block 1 = the
  nav buffer (floored at 3,000 by `NAV_FLOOR` when banks are compiled in). Contract:
  `FX_POOL := 9512,3000`, `FX_GAIN_POOL := 4756,1500`; the list length is the engine's block
  count. A bank unpacked into the nav buffer invalidates the terrain graph, rebuilt in
  `movement_poll` slices of ~38k (whole graph at Orbonne 2,661,048 cycles; QA.md B11).
- Block 0 is also where a wide monster's drawing code runs (MOD_BODY). The bank marks it lost as soon
  as it unpacks there (`fx_bank_borrow`), and unpacks part 0 again before drawing when a wide monster
  took it back (`FX_LOST`). Until 2027-01-02 the mark came too late: a Potion beside a Red Panther
  ran the pictures as code (Illegal Instruction). Cost: an effect aimed at a wide monster is slower
  (Stasis Sword 46 -> 67, in units of 6 frames).
- Staging is a fact per ability (`fx_staged`/`fx_known` bitmaps, 128 bytes): it cannot be
  derived from effect kind or flags. One focus dim (one level; **the sky stays white**:
  `d' = d|l, l' = d`), `fx_dark_asm` 42,010 cycles vs 46,638 in C. The focus state is
  ONE byte of `Work` (a bigger `Work` changes `MOD_SIG` and refuses every module image).
- A staged action lasts its wash (`fx_act_end`); the victim's pain starts at mid-wash; an
  effect taller than `FX_TALL` (28) or a cut-away action drops the kept picture; Meteor's
  cut-away covers the whole wash; the index entry outlives the bank (no procedural tail).
- Presentation never touches battle state (single impact at `ACT_HIT`, checked).

## Combat effects: budgets and measures

- **Frame**: 360,000 cycles for every frame, **except** frames drawing an effect, accepted
  up to **418,810** (Meteor, user 2026-12-01; ~26 fps for 1-2 s). A NEW effect is authored
  against **~310,000** (`effect-to-ti.md` §0). Gate: `check_capacity_render.py --fx-image
  --fx-abil <id> --report-only` (13 actors); without `--fx-image` it asserts 360,000.
- Peaks, 13 actors, shipped configuration: Flare **489,024** (over, open), Night Sword
  421,516, Fire 2 404,764, Haste 394,342 (2026-12-02); Icewolf Bite 419,534 (accepted
  2026-12-03, 724 over), Shellbust 418,086, Hellcry 406,084, Blastar 404,648, Lightning Stab
  329,264, Stasis Sword 322,626 (2026-12-03, `--fx-abil`). Natives with the full cut-away:
  Meteor 300,034, Holy 316,624, Holy Explosion 334,914 (2026-12-01). Older figures in
  COMBAT_FX used other configurations: do not compare across them.
- **Archive rate for planning: 6 KB an effect** (5-7 KB, user 2026-12-11; ledger rate
  `effect`). The "~1.2 KB" figure is a recorded program alone, not a ripped effect.
- Resident: the battle program must stay under AMS's 65,514 bytes AND leave the heap room
  to start; a byte of heap costs exactly a byte of program (COMBAT_FX, "The ceiling moves
  with the RAM, 1:1"). Code motion into the zone is exhausted for this layer.
- Target per bank: under 10 KB (EFFECT_CHOICES intro).
- **Bank codec: ZX0, kept** (2026-12-19). A bank's part unpacks when the effect starts:
  ~80 cycles a byte (E164, `ti68k-performance.md`), up to ~760k for a full 9.5 KB part,
  the 643-799k decode peaks of the AI's casts. Repacking the 13 shipped banks (107,939
  raw bytes, 46,963 in ZX0): LZSA1 50 % faster (~41 cycles a byte) for **+13,968 bytes
  (+30 %)**, LZSA2 30 % faster (~55) for +4,030 (+8.6 %). LZSA1's rate on 50-75 effects
  is ~55-80 KB of Chapter I's 180 KB effect earmark (18.9 KB free beside it); LZSA2's
  decoder is not resident (+its code in the heap). One slow frame a cast does not pay
  that while effects are frozen.

## Combat effects: plan, workflow, checks

- **Plan V3** (EFFECT_PLAN.md, user 2026-12-14): the 16 shipped are tier 0; then 30
  nominal (monster techniques first: 151 of Chapter I's 156 random-battle units are
  monsters), 20 secondary, 20 optional. No Geomancer, no summons, no Draw Out. Ledger
  earmark 100,856 bytes in every pack for the 28 still to rip (nominal + secondary of the 48 of the user, 2027-01-01); Chapter I margin 406,136, free 305,280
  (`BUDGET_LEDGER.md`, 2027-01-02; effects per pack: `CHAPTER_WEIGHTS.md`). When an effect ships: move its row to tier 0, record
  its bytes, update the earmark in `budget_ledger.json`.
- **Adding one**: `effect-to-ti.md` §11m "Adding the fifty-first effect" (catalogue kind,
  `effect_anim.py --ti-roles`, `effect_review.py` sheet + `swordart_gif.py` reel, human
  verdict at x1, `effects.json` entry, `FX_BANKS`, `effect_manifest.py
  record`, gate, EFFECT_CHOICES row). `effect_manifest.py check` rebuilds every bank from
  the ISO and compares hashes (deterministic export).
- **Checks** (`make -C games/fft/campaign`): `combat-fx-test`, `catalog-fx-test`,
  `fx-parade-test`, `debug-cast-test`, `effect-pool-test` (every bank part fits its block),
  `fx-navbuf-test`, `fx-twice-test`, `effects-check`, `gen-cast-keys` (cast key scripts for
  `ti-cycles` films). The DEBUG page's Cast action forces any unit's action.
- **P5 tooling bilan** (2026-12-22, effects frozen: proposals only, nothing approved;
  `studio/EFFECT_STUDIO.md` § P5, `experiments/fft-ringstack/`):
  - *Per-family verdicts*: 384 effects, 136 families. 135 heads to judge cover 347
    effects: 212 members inherit (74 high, 89 medium, 49 low confidence); the 37
    `nothing-visible` stay one by one. With the batch approval (high = a block judged on
    a 10 % sample) that is 135 + 8 + 138 + 37 = 318 gestures instead of 384, 238 if the
    medium ones also go in the block; the 20 biggest families' heads alone cover 128.
  - *Plan V3, at its 6 KB rate*: a colour twin (same drawing, 0.99) saves 6,000 bytes:
    Death Sentence plays Accumulate (tier 3). Families with the same shapes colour-blind
    (0.80+) add Eye Gouge -> Goblin Punch (tier 1), Fire / Thunder Breath -> Ice Breath
    (tier 2): 24,000 bytes in all (tier 1: 6,000). Whole families would merge 22 planned
    banks (132,000; tier 1: 42,000), but their shapes read 0.49-0.79 apart: the user's call.
  - *Ring stack routine* (not wired): Raise, Reflect, Dark Holy as data, 859 bytes instead
    of ~18,000, for 4,028 bytes of resident code and tables plus 696 of work RAM: a gain
    from three effects on, not for Raise alone. Blade Beam and Finish Touch exceed the
    ~310k author budget.
- **Open**: Flare over the ceiling (7,623 px wide at its largest); composing frames at the
  focus transitions (`act_t` 16 and 46) collide with peaks; effects draw over the scenery
  (no depth test that survives the water bank); the thinner cuts of Stasis, Split Punch,
  Night Sword, Fire 2, Flare after the 2-block pool await a verdict (EFFECT_CHOICES,
  as of 2026-12-02, unverified since).

## Companion image

One heap block, `FFT_CORE_COMPANION_MAX` 9,512 (`core_limits.h`), preloaded at battle start
and shared one image at a time: `MOD_COMPANION` 27 (damage maths, knockback, `window_blit`,
9,412), `MOD_BODY` 17 (wide monster bodies, their KO pose, op 252, and the menu window's blit, 7,928),
`MOD_SAVE_READER` 28 (cold Save reads, 3,576). 9,512 not 9,412 because the block is also
combat-effect pool block 0. Calls: first 5,682 cycles, then 962 (`check_banks.c`); native
first call 7,424, next 1,078. Rules: compute and return, never load a zone image (an image
may not load an image), never duplicate a core formula (variants go into the core: 0x4E is
formula 0x08 without Faith). Chapter I: 155 of 155 abilities executable. Open: a direct
original-function oracle for 0x4E and its area/line shapes.

## Surface effects (water and weather)

- **The water under them** (user 2026-12-18, "il n'y a pas de sous-couche"): water tiles are
  baked one flat grey (`water_tone` light or dark; the PS1 texture and the scales retired),
  so the water shows only its effects and glints, at no added cost. The stones and sand the
  PS1 paints inside water tiles keep the look (`look.water_stones`); the battle's plane still
  covers whole tiles (white effects cross white sand unseen). Fovoham's 5b was invisible
  white on the scales' white base: `campaign/x/qa/flatwater/`. Since 2026-12-27 a chosen 2, 8,
  30 or 32 bakes its bottom again (`studio/bottoms.py`), 1 and 11 draw Lenalia's real scales,
  and blue inside a marsh is water, not stone: sheet of the effects redrawn, their true costs
  and what is left in the skill `fft-studio`, `references/water-rework.md`.
- **Shape**: `MOD_SURF` (32) base + parts. The base (4,562 bytes in the heap; its setup
  runs in the zone) and per-effect parts in archived banks `ffsurf1` 64,676 + `ffsurf2`
  13,310 (core); base image 7,882; core total **85,868 bytes** (user ceiling 100 KB). One
  shared sprite part (`SURF_PART_SPR` 6) and one shared data blob. The resident door
  (`surface_door.inc`) copies parts in only for the effects the draw keeps.
- **Per map**: a `SURF_FX` block in the chapter descriptor (110-502 bytes): the Studio's
  picks plus weighted candidates (`tools/surface_fx.py`, `studio/fxpick.py pool`): the
  places' weight times the user's rating (top 4, medium 2, poor 1; useless out) times 4 for
  an effect the user put on that map in the Studio (2026-12-16).
- **The draw**, at every battle entry (`surface_pick.inc` = `studio/fxpick.py pick`, same
  generator): seeded by the 256 Hz clock (`SURF_SEED_TAKE`; PC and checks keep `rt_seed`);
  weather auto draws a dry one (sun x3 `SUN_WEIGHT`), and one battle in 8 (`WET_IN`, user
  2026-12-17) rain, storm or snow among those the pool has (snow on cold maps only; three looks since 2026-12-31,
  48, 48b, 48c: white on the map, light grey in the void, `fft-map-extraction`'s `references/weather.md`): rain and
  storm ~6 % each on Gariland; the scenario's rain and the Settings still force theirs; night one battle in 4 (`SURF_NIGHT_IN`) or forced; 1-4 effects, set total
  **<= 96k cycles a frame** (90k when it rains; 77k until the prices were measured in the
  battle, 2026-12-16, `fx-costs-check`). Settings: Weather, Design, Scroll, Moment, and a
  read-only "Effects shown: N" row (inverted): ENTER lists the battle's weather, night,
  original rain and each effect by its Studio name (3DS report b4c9d6a4, 2026-12-17).
  The DEBUG page's Surface row forces any effect.
  **Cores** (2026-12-16): the effects needing open water (frog, fish, hot springs, 29c...)
  draw on wide tiles only (inside a 2x2 of water). A map carries 1 core
  per stretch of 4 wide tiles, 2 from 16, 3 from 36. A map without a 2x2
  draws no core-only effect (SURFACE_FX.md "Wide water: the cores").
- **Removed** (user 2026-12-17): 12 (waving weeds), 17 (moon and stars) and 18 (setting
  sun), the dearest while the camera pans (425-432k a frame on Gariland).
  Then 28c/28d (lily pads) and 54 (water striders): the heaviest draw's frames dropped in
  the player's part (fluidity, Gariland: +4 and +3 over the 11 without a layer; with them
  19, the tolerance 18), with their duos and trios.
  Then every effect that slid the water plane on a pan (3, 3b, 3c, 7, 10, 10b, 10c, 10e,
  10f, 19b, 26, 31, 34, 35, 57, 73): Gariland's glide fell to ~22 fps with any of them
  (3 21.5, 57/10f/26 22.0; none 29.0, ~70k effects 23-26.5), the slide alone 95k. The
  night has no clouds or moon now: it draws its own effects (fireflies, fogs, bats) and
  the any-light ones; the shore and near-water masks (`SURF_HAS_EDGE`/`NEAR`) are 0.
  Then (2026-12-18, "tous les effets qui dépopent pendant un pan, vire-les"; "le vent,
  désactive-le") every effect a pan hid: the wind 45, 47, 47b, 47c, the mists 38, 39, 40,
  46, the golden dust 42, the heat haze 43 and the falls 59c, 59e. The zone plane and the
  falls code are compiled out (`SURF_HAS_ZONE`, `SURF_HAS_FALLS` 0). The rippling shore
  29 and 29b went the same day (a mirror carrying the map's old water texture, ugly on
  Zirekile) and came back as **baked mirrors** (below). Then (2026-12-19, "trop complexe à
  placer bien automatiquement") the banners 70 and their set "Ville au vent".
  Catalogue: 53 (35 water, 18 weather).
- **Mirrors** (2026-12-18, "le miroir cuit sur Gariland et Orbonne"): choosing 29, 29b or
  29c (`effects.MIRRORS`) bakes the shore's reflection into the map's views at build time
  (`look.water_mirror`, `build.planes`): 22 rows down from each wet run's top, the source
  row's tone (dark on a light/dark checker), half faded past 16. Static, on every water
  tile (canals too), per map, not dynamic. So the engine's draw offers a mirror only on a map
  whose choice baked one (`fxpick.pool`, 2027-01-01: on eleven maps it rippled flat grey, the
  user's "on ne voit pas du tout l'aspect miroir agité" at Orbonne). The battle only ripples it (`k_rowshift`, a row
  shifted 1 px at its sine's crests): 29 calm and 29b discreet on the top 22 wet rows
  (18.7k, 14.2k a still frame on Gariland), **29c agitated** a core: the rows of the 2x2
  water only (`fx_core_ripple`, the wide tiles' rows merged into at most 8 runs; a canal
  crossing those rows ripples with them; a second plane would cost ~2 KB of RAM), twice as
  fast, 25.3k still / 78.3k panning (every wet row: 46.8k / 98.5k). 29 and 29c top the
  rated water list. The Studio's preview films a mirrored route of its own
  (`fxprev.route(mirror=True)`, `x/fxprev/NNN/ti-miroir`); the 3DS preview push does not
  bake it yet.
- **Budgets**: every effect is 68000 asm; measured in the battle (2026-12-16) most cost 5-88k
  on Gariland, 67 201k (its spot cells price it). Drawn
  as optional work from `W->left`; held while a plate/menu is being made or the view
  turns, during a spell (`W->fx_sel`, no RAM lending). Water effects keep drawing on pans (the wet plane slides with the scene,
  `surf_slide`, or is cut again when that costs less: Gariland's canal ~25k cheaper; left
  alone while no draw reads it: the lightened ones go by their tiles, 27 133 -> 49k), and a pan draws EVERY effect of the set whatever the estimate: none
  hidden while scrolling (2026-12-18; the first only since 2026-12-15). The battle-start
  draw keeps a set's pan price (`SURF_PAN_COSTS`) within `SURF_PICK_PAN_LIMIT` = 80k
  (`fxpick.PAN_LIMIT_K`, minus the rain's on a wet battle): crows + reeds (95k) no longer
  come together.
  "The game first": walk, cursor, menus never wait for an effect.
- **Masks are never stored**: water = each water tile's top diamond where the depth says
  the pixel is that tile's (`ring_into_scene`-style); zones = a per (byte column,
  diagonal) table merged with the depth's two pairs (`zone_fill21_asm`), no wet plane; no effect draws a zone plane since 2026-12-18 and
  `check_surface_masks.py` checks the water only.
  Accuracy vs the Studio: water <= 16 wrong pixels in 826-1,271, zones <= 44 in
  2,042-2,738 (`check_surface_masks.py`). Tiles with < 15/144 top pixels shown are
  dropped (`SURF_TILE_MIN`). Water tiles can borrow up to 12 pose-cache entries
  (`SURF_AC_LEND`).
- **State today** (SURFACE_FX_REPORT, 2026-12-15): 87 effects, 35 whole, 52 degraded, 0
  over budget; 27 combos, all degraded while scrolling, 5 impossible pairs; stress fps
  ~24-27 Gariland / ~23-26 Finath. RAM at Gariland: 81 of 87 run alone (2026-12-14; out:
  the 4 baked bottoms and the falls 59c/59e on a map without falls); free at start 13,112
  (Orbonne 14,112).
- The glints are half the old lattice (one even column in 16, `fft.c make_glints`, user
  2026-12-18: the water mock-ups' density). An effect drawn on plain water takes them off
  (`SURF_NOGLINT`, `effects.GLINTLESS`: rings, sparkles, star glints, rain, bubbles, steam,
  smoke, hot spring, caustics, marsh, slabs); the others, the bottoms included, play over
  them. Orbonne's depth-four pools are not walked (`extract.deep_pool`), so their glints sit
  on the surface; 77
  "straight rain" is the core's
  `rain.inc` (24 drops, 6k asm); 74 was removed (2026-12-15).
- **The map's, not the view's** (2026-12-19, 3DS a240b666 and 2bfbc13d): the bank reeds 55b
  are the `most` bank tiles of lowest hash over the whole map (`fx_reeds`, `reed_tile`), so a
  turned camera keeps the clumps on the banks two views share and no view holds more than
  `most`; the cloud shadow 63 crosses the map in scene space along its middle (the camera
  pans past it). `surface-fx-test` checks both (the old code: 12 tiles changed, 48k shadow
  pixels moving with the camera).
- **A shadow falls on the map's own pixels only** (user 2026-12-28, « une règle qui fonctionne partout »):
  `SPAN_DARKEN` is cut by the view's depth masks (`surf_land_row`), which hold the pixels the map drew whatever
  its shape, view or camera. The ground diamond lifted to the centre tile (2026-12-19) was a guess, wrong at the
  windmill, whose centre stands on a wall. +8 to 10k cycles a frame while a cloud passes. A new effect that
  darkens the ground calls `surf_land_row` first; `surface-fx-test` counts every shaded pixel off the map, the
  board as it is and with its centre raised (the old code: 1,583).
  The birds 62 / 62b too (2026-12-20, 3DS 3aa78d4f): their V crosses the map in scene space,
  40 px above the middle of its ground, from left of its left corner to right of its right
  one; 62b's shadow follows the same rule (old code: 4,080 pixels moving).
- **Checks**: `fx-pan-test` (~22 s: every effect alone and every drawn set draws on every
  panning frame of Gariland's board), `surface-fx-test` (~20 s), `fxpick-test` (C = Python, 32,400 cases),
  `fx-limits-check` (Finath, 13 units), `fx-limits-bench`, `fx-costs-check` (every effect's
  `TI_K`/`PAN_K` and `SURF_SLIDE_K` against the engine, ~1.5 min), `ram-check`, `fluidity-check`
  (at most 10 % slower than 22fa453, run before every commit), then regenerate the report
  (`check_fx_limits.py --each` + `surface_report.py`). Measure on the shipped banks: the
  old per-effect image bench (`x/surf-bench/fx.sh`) no longer measures anything.
- **Open**: a pan frame with a water layer costs the scene's ~345k, the plane's slide ~95k and
  the draw (`PAN_K`): 440-570k on Gariland's diagonal glide (check_fx_costs.py, 2026-12-16), the
  first effect drawing whatever the estimate (never hidden); 14 Studio sets impossible for CPU (sum over the budget, 2026-12-15); a per-map offline tile maximum
  would save ~640 bytes at Gariland; effects suiting no ripped map yet.

## Waterfalls and still water (Igros, scene set `ffs3`)

Milestone 1 built (WATERFALL.md): falls as swaying white ropes (C), tops with the shipped
glints (A), scenery C2. Under `ti-cycles` (`fftscn(3)`, 300 frames): ropes 18.8k on moving
frames (9.6k mean), glints 17.5k, frame peak 121k; PC = TI at frame 300. Pace is a per-record
speed (ropes 1 px / 2 frames, glints a phase / 16 frames at Igros). Falls mask from palette
animation finds 927 of 980 hand-circled pixels. In the campaign since 2026-12-26 with its people
and dialogue (01C, `fftscn(19)`). Checks: `water-scene-test`.

## Chapter I event poses (census 2026-12-11)

Scene poses (Teta's greeting, Alma kneeling...) are EVTCHR frames (`EVENT/EVTCHR.BIN`,
0x7800-byte banks, ids 500+), not battle-sheet frames. Chapter I's 90 events show 601
distinct EVTCHR frames (26 banks) + 26 battle frames beyond the 30 poses: **100,947 bytes**
at 161 a frame, now a ledger line. Upper variant (77 frames wider than 27 px doubled)
113,344; directional stands of 28 bodies not counted (140 frames, 22,540 bytes). Not
ripped yet. Details per body: CHAPTER1_EVENT_POSES_FX.md §1 (its §2-3 are marked superseded).

## History

- [../history/campaign/WATER_MASK_DEPTH.md](../history/campaign/WATER_MASK_DEPTH.md):
  the 2026-12-11 study that chose depth-derived masks (bench figures, the dropped
  RAM-lending plan); its method and accuracy are above, its decisions in SURFACE_FX.
