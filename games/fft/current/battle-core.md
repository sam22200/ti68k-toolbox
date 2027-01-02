# Battle core: the current state

The shared battle engine: one program (`fftbat`) plus its module images, running every
chapter's battles from data. This doc covers its rules: actions, statuses, reactions, the
scheduler, magic, weapons, job command sets, monster techniques, movement geometry and AI.
Read this first, then the one `CORE_*` file of the mechanic you touch. As of 2026-12-15.
RAM, archive and resident-program budgets belong to the campaign domain ([campaign.md](campaign.md),
[../campaign/BUDGET_LEDGER.md](../campaign/BUDGET_LEDGER.md)); effects to [effects.md](effects.md).

## Coverage today

- **All 201 generic action entries** of the 20 generic jobs are executable, and all **78 generic
  R/S/M** (30 reactions, 28 supports, 20 movement) have a native consumer (2026-11-07). Entries
  are not effects: upgrades and categories count as entries.
- **Chapter I: 155 of 155 abilities executable** (2026-11-11), monster techniques included.
- No mount/rider completion is required and there is no open "next family" queue.
- Every mechanic ships with a source oracle (the original MIPS or disc, run headless; the
  decompilation `sources/fft_decomp` is read first) and a check whose results agree on PC,
  ASan/UBSan and the 68000 (`ti-cycles`). Families ship grouped, one milestone per family,
  never one per ability.

## Architecture (reference: [../campaign/ENGINE.md](../campaign/ENGINE.md), "Target")

- One battle program `fftbat` (`campaign/battle.c`, TTPack-packed) plays every chapter; the
  chapter is data (descriptor FCD5, views R4/R5, encounters, scripts, pooled resources).
  Titanium + HW3Patch only.
- Cold code lives in position-independent module images (`-mpcrel`, `tools/module.py`, archived
  banks), copied one at a time into the execution zone (`MOD_ZONE` = largest image, **9,900 B**,
  `campaign/zone_baseline.json`). Images reach the core through the `ModCtx` table (`module.h`).
  A module never calls another module: the core dispatches. PC builds link everything, so PC = TI
  replays check the modules.
- `MOD_ABI` **103** (`module.h`, 2026-12-31); `MOD_SIG` hashes the State/Work/ModCtx/Save/BattleBag sizes, and
  a bank built for another ABI is refused before it runs. Changing any of those sizes, or a layout at the same size, bumps the ABI.
- 37 module ids (`fft.h`, `MOD_COUNT` 37, the numbers there; STAGE 35 and EQUIP_UI 36 came last): TURN 1, SCREENS 2, BEATS 3, SAVE 4, FORMULA 5,
  AREA_UI 6, RESULTS 7, ORDER 8, ACTION 9, COMMAND 10, RESPONSE 11, TARGETS 12, AREA_AI 13,
  AI_SETUP 14, SCENARIO 15, PARTY 16, PERFORMANCE 17, MOVEMENT 18, EQUIPMENT 19, COMBAT 20,
  NATURE 21, WEAPON 22, STATUS 23, PLANNER 24, AI_PREP 25, RESOURCES 26, COMPANION 27,
  SAVE_READER 28, FX 29, BODY 17, MASTERY 31, SURF 32, CONFIG 33, NUMBERS 34. COMPANION, BODY
  and SAVE_READER share the companion block (`FFT_CORE_COMPANION_MAX` 9,512 B), not the zone.
- Layout frozen in `campaign/packages/core-contract.json` (ABI99, 2026-11-25): Unit 116, State
  2,278, Work 37,790, ModCtx 400, Save 4,684 (FSV9), 42 actor frames, 6 actor banks.
  The code has moved on: `module.h` is at ABI101 (ABI100: MOD_SURF, State keeps the DEBUG
  page's forcing; ABI101: AREA_UI and AI_SETUP swap ids), State is 2,282 (tigcc `sizeof`)
  and the actor cache is back to 32 frames (`AC_N`, `actors.h`, 2026-12-11), so the
  contract is stale until refrozen: check `sizeof` before quoting a size.
- Job, item and ability tables are shared archived banks (FCJ catalogue `ffcj`, reference:
  [../campaign/ABILITIES.md](../campaign/ABILITIES.md)): 512 primary ability IDs, 16-bit `AbId`.

## Limits in force ([../campaign/PORT_LIMITS.md](../campaign/PORT_LIMITS.md), `core_limits.h`)

| Limit | Value | Note |
|---|---|---|
| battle actors | 13 (`FFT_CORE_UNIT_MAX`) | each FCD encounter declares its own count; content above 13 is refused; the eleven-Monk random encounter is excluded |
| tiles | 256 compact `u8` node IDs over 2 floors | tile 255 is valid; absence is a flag, never a reserved ID; counts are `u16` |
| map axis / layers | 18 / 2 | 18 is the largest observed source extent (MAP026, 039, 076) |
| scene colours | 16,544 B (320x202 or 352x188) | `FFT_CORE_SCENE_MAX` |
| ragged depth of one view | 18,520 B, no slack | raised 2026-11-25 for map 67; a bigger view is refused at packaging and load |
| roster | Formation 16 + 4 guests, kept apart | guests never take a recruit's identity |
| path storage | `PATH_MAX` 16 | a storage limit, not a game rule |
| ordinary Jump | 7 (up to 3 intervening cells in the source) | shipped movement jumps over one intervening cell only |

## Mechanic families and their reference files

All files under `../campaign/`. Check: `make -C games/fft/campaign core-<name>-check`
(names in the last column). A file listed in two rows owns both aspects.

| Family | Reference files | Engine today | Check names |
|---|---|---|---|
| Envelope, cells, topology | PORT_LIMITS, [CORE_FULL_GRID](../campaign/CORE_FULL_GRID.md), [CORE_CELL_STATE](../campaign/CORE_CELL_STATE.md), [CORE_COMPACT](../campaign/CORE_COMPACT.md) | 13 actors, 256 nodes, compact link rows (36 B one floor / 68 B two floors), merge-sorted AI origins | full-grid, cell, grid, compact |
| Movement geometry | [CORE_STEPS](../campaign/CORE_STEPS.md), [CORE_SURFACES](../campaign/CORE_SURFACES.md), [CORE_JUMPS](../campaign/CORE_JUMPS.md), [CORE_KNOCKBACK](../campaign/CORE_KNOCKBACK.md) | source edge heights, headroom, solid spans (FGS1), one-gap jump clearance, recoil landing floor; cached graph | step, step-cache, surface, jump, knockback |
| Equipped movement (R/S/M block A) | [CORE_MOVEMENT](../campaign/CORE_MOVEMENT.md), [CORE_FLOAT](../campaign/CORE_FLOAT.md) | Move/Jump +1..3, Ignore Height, water/lava, Float, Fly, Teleport; graph cache keyed by `edge_signature` | movement, float |
| Long-jump prototypes (not shipped) | [CORE_LONG_JUMPS](../campaign/CORE_LONG_JUMPS.md), [CORE_SPAN_SEARCH](../campaign/CORE_SPAN_SEARCH.md), [CORE_JUMP_COSTS](../campaign/CORE_JUMP_COSTS.md) | wider-cost search (costs 1..5, `FFT_NAV_SPANS`) is resident; long-link geometry and cost propagation are checker-only | long-jump, span-search, jump-cost |
| Action pipeline | [CORE_ACTIONS](../campaign/CORE_ACTIONS.md), [CORE_CONTEXT](../campaign/CORE_CONTEXT.md), [CORE_STRIKES](../campaign/CORE_STRIKES.md), [ABILITIES](../campaign/ABILITIES.md) | one evaluator for preview, commit and AI; impact committed once; root action + bounded response queue (12); 1..2 strikes before reactions | actions, context, strikes, `common-check` |
| Scheduler, CT, casting | [CORE_SCHEDULER](../campaign/CORE_SCHEDULER.md), [CORE_HASTE_SLOW](../campaign/CORE_HASTE_SLOW.md), [CORE_DEFERRED](../campaign/CORE_DEFERRED.md), [CORE_CASTING](../campaign/CORE_CASTING.md), [CORE_INCANTATION](../campaign/CORE_INCANTATION.md) | Quick/CT 255, idle clocks, Haste/Slow AT forecast (ORDER), equal-tick due waves without recursion, MP pay-once, tile vs unit binding, interruption | scheduler, haste-slow, deferred, casting, incantation |
| Status | [CORE_STATUS_STATE](../campaign/CORE_STATUS_STATE.md), [CORE_STATUS_RULES](../campaign/CORE_STATUS_RULES.md), [CORE_STATUS_LIFETIME](../campaign/CORE_STATUS_LIFETIME.md), [CORE_CONTROL](../campaign/CORE_CONTROL.md), [CORE_CONTROL_STATUS](../campaign/CORE_CONTROL_STATUS.md), [CORE_SLEEP](../campaign/CORE_SLEEP.md), [CORE_TERMINAL](../campaign/CORE_TERMINAL.md), [CORE_INCAPACITY](../campaign/CORE_INCAPACITY.md), [CORE_PROTECT](../campaign/CORE_PROTECT.md), [CORE_ALLEGIANCE](../campaign/CORE_ALLEGIANCE.md) | 40 statuses as three 5-byte bitmaps (inflicted/innate/immune), 16 timers, Poison/Regen upkeep, Stop/Don't Move/Act, Frog/Berserk/Confusion/Chicken, Sleep 3/2 vulnerability, Death/Quick/Zombie/Petrify, Reraise/Golem, Charm/Invitation camps | status-state, status-rules, status-lifetime, control, control-status, sleep, terminal, incapacity, protect, allegiance |
| Buffs, cures, healing, items | [CORE_BUFFS](../campaign/CORE_BUFFS.md), [CORE_CLEANSE](../campaign/CORE_CLEANSE.md), [CORE_HEALING](../campaign/CORE_HEALING.md), [CORE_RESTORATION](../campaign/CORE_RESTORATION.md), [CORE_PERCENT](../campaign/CORE_PERCENT.md) | 22 timed-status producers, Esuna/Dispel/cure items, Cure/Raise/Moogle/Fairy, all 14 ordinary Item records, Demi/Lich/drains | buffs, cleanse, healing, restoration, percent |
| Magic (formula08) and areas | [CORE_MAGIC](../campaign/CORE_MAGIC.md), [CORE_AFFINITY](../campaign/CORE_AFFINITY.md), [CORE_ELEMENTS](../campaign/CORE_ELEMENTS.md), [CORE_MAGIC_EVASION](../campaign/CORE_MAGIC_EVASION.md), [CORE_WEATHER](../campaign/CORE_WEATHER.md), [CORE_REFLECT](../campaign/CORE_REFLECT.md), [CORE_TARGETS](../campaign/CORE_TARGETS.md), [CORE_BATCH](../campaign/CORE_BATCH.md), [CORE_AREA_CT](../campaign/CORE_AREA_CT.md), [CORE_AREA_FORECAST](../campaign/CORE_AREA_FORECAST.md), [CORE_AREA_UI](../campaign/CORE_AREA_UI.md), [CORE_AREA_IMPACT](../campaign/CORE_AREA_IMPACT.md) | scalar, traits (FEA1), signed elemental results (999 cap), magic evasion, weather/Oil/Float, Reflect endpoint, all 25 offensive casts, radial footprints, prepare-all-then-commit batches (13 victims), area AI/UI/impact | magic, affinity, elements, magic-evasion, weather, reflect, offensive-magic, targets, batch, area-ct, area-forecast, area-ui, area-impact |
| Weapons and Charge | [CORE_WEAPONS](../campaign/CORE_WEAPONS.md), [CORE_WEAPON_REACH](../campaign/CORE_WEAPON_REACH.md), [CORE_HANDS](../campaign/CORE_HANDS.md), [CORE_CHARGE_HANDS](../campaign/CORE_CHARGE_HANDS.md), [CHARGE](../campaign/CHARGE.md), [CORE_ARCS](../campaign/CORE_ARCS.md), [CORE_MELEE_COLLISION](../campaign/CORE_MELEE_COLLISION.md), [CORE_PANEL_VICTIMS](../campaign/CORE_PANEL_VICTIMS.md), [CORE_DIRECT_INTERCEPTION](../campaign/CORE_DIRECT_INTERCEPTION.md) | per-type XA, elements, heal/drain, magical guns, 19% procs, four reach shapes (max range 8), Two Swords, 8 Archer Charges per hand, native 64-step arcs, lunge collision, every occupant of a panel a victim, first body intercepts direct shots | weapons, weapon-reach, weapon-formulas, hands, charge-hands, `charge-check`, arcs, melee-collision, panel-victims, direct-interception |
| Reactions (R/S/M block C) | [CORE_REACTIONS](../campaign/CORE_REACTIONS.md), [CORE_COMBAT](../campaign/CORE_COMBAT.md), [CORE_HAMEDO](../campaign/CORE_HAMEDO.md), [CORE_COUNTER_REACTIONS](../campaign/CORE_COUNTER_REACTIONS.md), [CORE_CRITICAL_REACTIONS](../campaign/CORE_CRITICAL_REACTIONS.md), [CORE_STAT_SAVE](../campaign/CORE_STAT_SAVE.md), [CORE_STATUS_REACTIONS](../campaign/CORE_STATUS_REACTIONS.md), [CORE_BRAVE_FAITH_REACTIONS](../campaign/CORE_BRAVE_FAITH_REACTIONS.md), [CORE_MIME](../campaign/CORE_MIME.md) | Counter, Auto-Potion, Blade Grasp...Damage Split, ranged Hamedo preflight, Counter Tackle/Flood, HP/MP Restore, PA/MA/Speed Save, Caution/Dragon Spirit/Regenerator, Brave/Faith Up, automatic Mime | reactions, combat, hamedo, counter-reactions, critical-reactions, stat-save, status-reactions, brave-faith-reactions, mime |
| R/S/M index, supports (blocks B, D) | [CORE_RSM_REMAINING](../campaign/CORE_RSM_REMAINING.md), [CORE_EQUIPMENT](../campaign/CORE_EQUIPMENT.md), [CORE_DISCOVERY](../campaign/CORE_DISCOVERY.md) | 78/78 inventory; Equip categories, Equip Change, Two Hands, EXP/JP Up; poaching, Train, Secret Hunt, Move-Find Item | equipment, discovery |
| Job command sets | [CORE_PUNCH_ART](../campaign/CORE_PUNCH_ART.md), [CORE_SECRET_FIST](../campaign/CORE_SECRET_FIST.md), [CORE_LINE](../campaign/CORE_LINE.md), [CORE_BREAKS](../campaign/CORE_BREAKS.md), [CORE_EQUIP_BREAKS](../campaign/CORE_EQUIP_BREAKS.md), [CORE_MP_BREAK](../campaign/CORE_MP_BREAK.md), [CORE_STEAL_EQUIP](../campaign/CORE_STEAL_EQUIP.md), [CORE_STEAL_EXP](../campaign/CORE_STEAL_EXP.md), [CORE_GIL](../campaign/CORE_GIL.md), [CORE_TALK_SKILL](../campaign/CORE_TALK_SKILL.md), [CORE_GUTS](../campaign/CORE_GUTS.md), [CORE_GEOMANCY](../campaign/CORE_GEOMANCY.md), [CORE_DRAW_OUT](../campaign/CORE_DRAW_OUT.md), [CORE_THROW](../campaign/CORE_THROW.md), [CORE_LANCER_JUMP](../campaign/CORE_LANCER_JUMP.md), [CORE_MATH](../campaign/CORE_MATH.md), [CORE_PERFORMANCE](../campaign/CORE_PERFORMANCE.md), [HOLY_SWORD](../campaign/HOLY_SWORD.md), [RUINS](../campaign/RUINS.md) | Monk, Knight breaks, Thief steals and Gil Taking (funds in `BattleBag`), Mediator talk, Ramza's Guts (set read from the job record), Geomancy (64-entry terrain map), Draw Out (katana counts in `BattleBag`), Throw (80 items), Lancer Jump (same layer), Arithmeticks, 14 songs/dances, Holy/Mighty/Dark Sword, Ruins | punch-art, punch-strikes, secret-fist, line, breaks, equip-breaks, mp-break, steal-equip, steal-exp, gil, talk-skill, guts, geomancy, draw-out, throw, lancer-jump, math, performance, holy-sword, ruin |
| Monster techniques | [MONSTER_STATUS_STRIKES](../campaign/MONSTER_STATUS_STRIKES.md), CORE_DISCOVERY | evadeable status strikes (0x50), Mind Blast, Beaking, Goblin Punch, Self Destruct, direct-targeting Black Ink/Looks; monster AI techniques | status-strike, ai-techniques, discovery |
| AI | [CORE_AI_PACING](../campaign/CORE_AI_PACING.md), [CORE_AREA_AI](../campaign/CORE_AREA_AI.md), [CORE_AI_INTERACTIONS](../campaign/CORE_AI_INTERACTIONS.md), [CORE_FINAL_COMBAT](../campaign/CORE_FINAL_COMBAT.md) | the evaluator's own scores; cached area AI; next-turn estimate; weapon utility planner (PLANNER24); shared target heights; panel collateral and Reflect utility; work sliced over frames | ai-pause, area-ai, ai-interactions, final-combat |

## Rules and decisions in force

- One evaluator: preview, commit and AI read the same description; previews draw no RNG
  (midpoint 16,384 for variable draws). A blocked blow consumes no formula RNG.
- Effects commit once per root action; reactions run after the last strike; victory is
  checked only at a stable boundary, never mid-chain. Mime copies never chain and spend no
  second stock; Reflect has a single endpoint (2 x reflector - caster), no recursion; Hamedo
  cancels the unpaid root and cannot chain.
- Event-queue capacity comes from worst-case strike x target x reaction fixtures, never from a
  decreed 32/64 bound; overflow is a diagnosed bug, never a silent drop.
- Source quirks kept: the Oil double-damage bug; Teleport rolls once and cannot be undone;
  Transparent bypasses evasion; Secret Fist and Earth Slash ignore evasion (flags4 = 0);
  Holy/Mighty/Dark Sword and Ruins are never evaded; Death Sentence counts the target's own turns.
- TI adaptations, labelled as such: arcs use a native 64-step ballistic model (not retail-exact);
  Lancer Jump lands on the same layer; Hamedo is a native preflight; monsters recruited by Train
  stay in reserve (no art); Secret Hunt fills the party inventory directly (no Fur Shop).
- Aiming shows the recipient's live reaction as a black tag under the forecast (2026-12-22,
  not the original's layout); the reaction that fires is named by the same tag (2026-12-31): [../campaign/CORE_PANEL_VICTIMS.md](../campaign/CORE_PANEL_VICTIMS.md).
- AI: about 1 s of thinking is accepted inside the frozen 1.5 s pause (384 ticks at 256 Hz),
  counted from the first think step; do not optimise the frozen setup peak only for 30 fps.
- Unsupported learned IDs survive saves, menus and AI but stay unavailable. A catalogue entry
  or learned bit never makes an action executable; new content needing a missing family gets
  the mechanic and its fixture first, never a per-map exception.
- Physical XA by weapon type (source item type): PA, (PA+Speed)/2, PA x Brave/100 (min 1), MA,
  variable PA, (PA+MA)/2; axes, flails and bags draw their base before the critical; guns 71..73
  start at WP x WP and skip the four evade stages; Jump keeps its own PA/polearm rule.
- Keep the source world-to-screen handedness in every view; geometry fixes go in the shared
  projection, never in per-unit offsets.

## Measurements still true

Costs in 68000 cycles (`ti-cycles`, datasheet timings). Per-mechanic costs and oracle counts
are in each reference file; the ones below come from history docs or span several files.

| Measure | Value | Source, date |
|---|---|---|
| ordinary 13-actor frame peaks | 337,170 / 330,278 / 354,050 (< 360k) | CORE_FINAL_COMBAT, 2026-11-07 |
| sliced AI planner quanta | 294,798 / 342,716 | CORE_FINAL_COMBAT, 2026-11-07 |
| general AI setup (frozen, inside the pause) | about 12.1-12.3 M | CORE_AI_PACING / CORE_AI_INTERACTIONS, 2026-10-28..11-07 |
| Move+3 reach update peak / Move 7 update | 357,218 / 474,046 (over budget) | CORE_MOVEMENT, 2026-12-02 |
| AI origin merge sort vs old order | 561,409 vs 5,191,343 (9.25x) | CORE_FULL_GRID, 2026-10-24 |
| cold graph Jump 1..4, source-step cache | Gariland -30.77 %, Orbonne -28.18 % | CORE_STEPS, 2026-10-25 |
| 13-victim area impact, empty status bytes skipped | 441,270 -> 296,906 | CORE_BUFFS, 2026-10-29 |
| compact search overhead | 5,000-6,400 per search | CORE_GEOMETRY (history), 2026-10-24 |
| compact-kernel / movement / boundary checks | 13,887 (D1F77B11) / 91,186 / 1,837 | CORE_GEOMETRY (history), 2026-10-24 |
| weapon formulas oracle | 288 profiles, 2,421 assertions FEEA07E7, 1,024 facing cases | CORE_WEAPON_FORMULAS (history), 2026-11-05 |
| first 14 offensive casts | 1,290 checks 08E75784 (`core-offensive-magic-check`) | CORE_OFFENSIVE_MAGIC (history), 2026-10-29 |
| area-impact review candidate | 11,800 scoped checks 6EE77E42, 832 frames | CORE_AREA_IMPACT_REVIEW (history), 2026-10-28 |
| Charge long-list menu pixels | `charge-check` hash 276A2090; 48 original Charge cases | CORE_STATUS (history), 2026-10-31 |
| focused carriers, PC = sanitizers = 68000 | 6,605 checks; 99 campaign suites green | CORE_FINAL_COMBAT, 2026-11-07 |

Source facts (OBSERVED on the disc or STATIC in the decompilation; CORE_AUDIT, 2026-10-24):

- Battle: 21 simulation records (16 ENTD + 5 deployed); ENTD = 4 files x 128 encounters x 16
  records of 40 B, at most 16 populated. 480 scenario records, 85 with two squad IDs
  (capacities 2+2, 3+2; event 445/MAP050's 5+2 is an unresolved outlier). Mandalia squad 257
  deploys 4 players, its ENTD 0x185 has 8 populated records (declared maximum 12).
- Terrain: 2 layers x 256 records x 8 B per tile; 121 GNS files, 228 terrain meshes; largest
  grid MAP125 16x16; 47 map IDs / 80 resources have unblocked upper cells; highest unblocked
  corner 31. Census of the 109 campaign maps (214 variants): 77 have no upper stop cell, 66 can
  skip upper movement queries, 64 upper ray queries (3,234,825 equivalence checks). MAP100 has
  198 stoppable / 225 candidate nodes, the most.
- Tables: 160 internal job records, 20 generic careers; 512 ability IDs, 368 range/formula
  records (193 with an area, 144 with CT, 117 with MP); 176 human sets x 22 and 48 monster
  sets x 4; 16 action + 6 R/S/M positions; 40 status policies (5-byte masks), 16 timed slots;
  7 equipment fields (independent hands).
- Scalar bounds: level 99 (100 EXP per level), HP/MP 999 (eggs 65,535), Speed 50, PA/MA 99, JP
  9,999, 99 copies per item, war funds 99,999,999.

## Open gaps (next)

- Chapter I as data (maps, actors, deployment, scenes), run one command end to end; tracked in
  the campaign domain (CHAPTER1_READINESS). Deployment is five positions today; real per-zone
  grids/capacities and Mandalia/Zirekile conditional activation need an original trace first
  (`tools/mandalia_preflight.py`).
- Layered gameplay: source upper-floor traversal, LoS and cover; long jumps (> 1 gap) hooked
  to the resident wider-cost search; actor/body span records; mounted/co-occupant heights.
- Over 360k: cold menu/overlay renders (Math, Throw, Lancer Jump, Equip Change), Move 7 reach
  update, cold loads and rotations (documented latency). No blanket 30 fps claim; no
  whole-frame/stack/fragmentation certificate yet.
- Fidelity: exact PS1 AI (future-turn, Calculator, economic choices; the AI never picks
  Ruins; what was realigned and what still differs: ../campaign/ORIGINAL_RULES.md), exact ballistics, full action RNG parity, proc/summon animations, status art
  (frog, stone, sleep), base/effective stat split.
- Formats and tools: FCD5/FSV9/R4-R5 are current formats, none is a frozen map/scene v1;
  minimum map/scene editors open. Content then goes in batches of 5 maps with feature
  checks and per-batch size/RAM/CPU reports. "Core complete" is said only when that gate is
  met, never for a slice, a test count or a pilot.

## Commands

```sh
make -C games/fft/campaign core-<name>-check     # one mechanic (names in the family table)
python3 games/fft/campaign/closure.py            # every core suite, parallel, cached (--all: the 66 targets, --force)
python3 games/fft/campaign/check_flow.py --native  # campaign flow replays
make -C games/fft/campaign common-check suites-check core-contract-check
make -C games/fft/campaign port-limits core-audit core-audit-test core-boundaries-check
```

## History

- [../history/campaign/CORE_AUDIT.md](../history/campaign/CORE_AUDIT.md),
  [../history/campaign/CORE_ROADMAP.md](../history/campaign/CORE_ROADMAP.md),
  [../history/campaign/CORE_STATUS.md](../history/campaign/CORE_STATUS.md): the 2026-10/11
  audit, roadmap (L0-L4 gates) and checklist with their checkpoint logs; facts kept above.
- [../history/campaign/CORE_GEOMETRY.md](../history/campaign/CORE_GEOMETRY.md): first compact
  geometry checkpoint, superseded by CORE_FULL_GRID / CORE_CELL_STATE.
- [../history/campaign/CORE_WEAPON_FORMULAS.md](../history/campaign/CORE_WEAPON_FORMULAS.md),
  [../history/campaign/CORE_OFFENSIVE_MAGIC.md](../history/campaign/CORE_OFFENSIVE_MAGIC.md):
  milestones superseded by CORE_WEAPONS and CORE_REFLECT.
- [../history/campaign/CORE_AREA_IMPACT_REVIEW.md](../history/campaign/CORE_AREA_IMPACT_REVIEW.md):
  the approved review candidate of CORE_AREA_IMPACT.
