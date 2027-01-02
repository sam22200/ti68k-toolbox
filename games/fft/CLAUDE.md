# CLAUDE.md -- Final Fantasy Tactics (games/fft): where every document is

The repository's `CLAUDE.md` holds the rules for every game. This file is the map of FFT's
own documents: each file below carries one subject, so read the one the task names before
touching that part. **Grep this index rather than the tree.**

## Start here

Read the **current-state doc of the domain** first: what is true today, its budgets, checks
and open problems, with a pointer to each subject doc and to the dated reports it replaced.

| Domain | Current state |
|---|---|
| Battle engine: mechanics, abilities, AI, limits | [current/battle-core.md](current/battle-core.md) |
| Campaign: core + chapter packages, archive/RAM/resident budgets, saves | [current/campaign.md](current/campaign.md) |
| Screens: menus, towns, unit sheet, dialogue, story, monsters' bodies | [current/scenes-and-menus.md](current/scenes-and-menus.md) |
| Combat, surface and weather effects | [current/effects.md](current/effects.md) |
| Battle-map rendering, camera, turns, reach display | [current/maps.md](current/maps.md) |
| Original music and sound effects, 3DS emulator only | [current/audio.md](current/audio.md) |
| Extractor, map Studio, disc-to-TI pipeline | [current/studio.md](current/studio.md) |
| Bug ledger, checks, playtests | [current/qa.md](current/qa.md) |

Then [README.md](README.md) (what the port does) and [ROADMAP.md](ROADMAP.md) (what comes
next). Skills: `fft-debug` for a bug seen on the calculator, `fft-combat-checks` before
shipping a battle change, `fft-assets` and `fft-map-extraction` for anything ripped from the
disc, `fft-studio` for the map Studio.

`history/` keeps dated reports, journals, reviews and superseded plans (same sub-paths as
before their move). They are not true today unless a current doc says so: never take a
number from them without checking it there.

## Keeping it current

The index below is generated from each file's first heading. A report that stops being
true moves to `history/` (`git mv`, same sub-path), its still-true numbers into the current
doc of its domain, which points to it in one line. `doc_index.py --check` warns on a live doc
over 400 lines and a skill over 300. When a document is added,
removed, renamed or retitled, run `games/fft/tools/doc_index.py`.
`/ti-commit` runs `doc_index.py --check` and refuses a stale index. A new document's
first heading is its entry here, so make it say what the file is for.

<!-- doc-index:begin (tools/doc_index.py writes this part: do not edit it by hand) -->

## Skills

- [fft-abilities](../../.claude/skills/fft-abilities/SKILL.md) -- FFT techniques: what the core plays, what is left
  - [missing.md](../../.claude/skills/fft-abilities/references/missing.md) -- Techniques the core does not play yet
- [fft-assets](../../.claude/skills/fft-assets/SKILL.md) -- FFT assets: where they are, how to convert them
  - [disc-map.md](../../.claude/skills/fft-assets/references/disc-map.md) -- The FFT disc, file by file
  - [effect-catalog.md](../../.claude/skills/fft-assets/references/effect-catalog.md) -- The disc's effects: which are pictures and which are generators
  - [effect-to-ti.md](../../.claude/skills/fft-assets/references/effect-to-ti.md) -- Putting an FFT effect on the TI, end to end
  - [effects-on-ti.md](../../.claude/skills/fft-assets/references/effects-on-ti.md) -- Putting an original effect on the TI-89
  - [effects.md](../../.claude/skills/fft-assets/references/effects.md) -- Reading an original effect, and rebuilding it in four greys
  - [faces-and-eyes.md](../../.claude/skills/fft-assets/references/faces-and-eyes.md) -- FFT faces and eyes on the TI
- [fft-battle-dialogues](../../.claude/skills/fft-battle-dialogues/SKILL.md) -- FFT battle dialogues: fixed positions or the fight's, and the dynamic VS
  - [battle-talks.md](../../.claude/skills/fft-battle-dialogues/references/battle-talks.md) -- Dialogues on a battlefield: who decides where the speakers stand
- [fft-battle-ui](../../.claude/skills/fft-battle-ui/SKILL.md) -- FFT battle screens, the player's turn, jobs and JP
- [fft-combat-checks](../../.claude/skills/fft-combat-checks/SKILL.md) -- FFT combat checks — a battle's actions, and above all: THE EFFECT MUST FIRE
- [fft-debug](../../.claude/skills/fft-debug/SKILL.md) -- FFT debugging — find why the calculator shows something the PC does not
- [fft-map-extraction](../../.claude/skills/fft-map-extraction/SKILL.md) -- FFT map extraction
  - [c2-pipeline.md](../../.claude/skills/fft-map-extraction/references/c2-pipeline.md) -- C2 recipe and measured Zeklaus control
  - [tall-maps.md](../../.claude/skills/fft-map-extraction/references/tall-maps.md) -- Maps too tall for the engine: what to do when some heights do not fit
  - [water-and-falls.md](../../.claude/skills/fft-map-extraction/references/water-and-falls.md) -- Water, still or falling: detecting it on a map and the approved looks
  - [weather.md](../../.claude/skills/fft-map-extraction/references/weather.md) -- Weather and ambient effects: what is already coded, and where
- [fft-monsters](../../.claude/skills/fft-monsters/SKILL.md) -- FFT monsters: sizes, cost, and how to keep them fast
- [fft-next-chapters](../../.claude/skills/fft-next-chapters/SKILL.md) -- FFT: what Chapters II to IV still need
  - [battles.md](../../.claude/skills/fft-next-chapters/references/battles.md) -- Chapters II to IV, battle by battle
- [fft-recruits](../../.claude/skills/fft-recruits/SKILL.md) -- FFT recruits: who joins, when, and whether the game asks
- [fft-scenes](../../.claude/skills/fft-scenes/SKILL.md) -- FFT story scenes
  - [column-storage.md](../../.claude/skills/fft-scenes/references/column-storage.md) -- Pictures stored by columns (scenes and battle views, 2026-12-23)
  - [film-checks.md](../../.claude/skills/fft-scenes/references/film-checks.md) -- Checks on a scene's film, before showing it to the user
  - [scene-to-game.md](../../.claude/skills/fft-scenes/references/scene-to-game.md) -- One scene, from the approved film to the game
  - [story-triggers.md](../../.claude/skills/fft-scenes/references/story-triggers.md) -- When every scene and story battle starts, chapters I to IV
- [fft-sound](../../.claude/skills/fft-sound/SKILL.md) -- FFT sound: every new screen gets its music
- [fft-story-battle](../../.claude/skills/fft-story-battle/SKILL.md) -- FFT story battle: from the disc to the chapter
- [fft-studio](../../.claude/skills/fft-studio/SKILL.md) -- fft-studio (maps, v1)
  - [3ds-client.md](../../.claude/skills/fft-studio/references/3ds-client.md) -- The 3DS client: sync, keys, pages, the Effets page, pushes, voice and QA in Azahar
  - [catalogue.md](../../.claude/skills/fft-studio/references/catalogue.md) -- The rip catalogue: its three files, the filters, the rip states and the loupe
  - [decisions.md](../../.claude/skills/fft-studio/references/decisions.md) -- Map decisions in detail: the look knobs in brief, proposed looks, the blind duel, kept views, notes, water animation, defaults
  - [effects.md](../../.claude/skills/fft-studio/references/effects.md) -- Water and weather effects: the Effets tab, their prices, masks, proposals and categories
  - [look-knobs.md](../../.claude/skills/fft-studio/references/look-knobs.md) -- How a TI look is computed: the kit shared by the PC, the web and the 3DS, every look knob, auto lighting, centring and water
  - [trial-and-ship.md](../../.claude/skills/fft-studio/references/trial-and-ship.md) -- Rip + test and Livrer: trying a map in the real game, then shipping it into its chapter
  - [water-rework.md](../../.claude/skills/fft-studio/references/water-rework.md) -- Water effects redrawn: what was wrong, what was redone, what is left
- [fft-unit-gestures](../../.claude/skills/fft-unit-gestures/SKILL.md) -- FFT combat gestures: the minimal set, humans and monsters
- [fft-visual-design](../../.claude/skills/fft-visual-design/SKILL.md) -- FFT visual design: the rules of every picture

## current/

- [audio.md](current/audio.md) -- Audio: the original music and sound effects, on the 3DS emulator only
- [battle-core.md](current/battle-core.md) -- Battle core: the current state
- [campaign.md](current/campaign.md) -- Campaign: the current state
- [effects.md](current/effects.md) -- Effects: the current state
- [maps.md](current/maps.md) -- Maps: the current state
- [qa.md](current/qa.md) -- QA: the current state
- [scenes-and-menus.md](current/scenes-and-menus.md) -- Scenes and menus: the current state
- [studio.md](current/studio.md) -- Studio: the current state

## games/fft

- [AUTO_BATTLE.md](AUTO_BATTLE.md) -- Auto-battle — 2026-10-18
- [BLADE_CACHE.md](BLADE_CACHE.md) -- Single-facing portraits and bounded blade cache — 2026-10-17
- [GAME_DESIGN.md](GAME_DESIGN.md) -- FFT interaction rules — required before UI or rendering work
- [MANAGEMENT.md](MANAGEMENT.md) -- Management and dialogue prototypes — 2026-10-18
- [NICE_TO_HAVE.md](NICE_TO_HAVE.md) -- Nice to have
- [PIPELINE.md](PIPELINE.md) -- Du disque PS1 à la TI : le pipeline, étage par étage
- [REACH_CONTOUR.md](REACH_CONTOUR.md) -- Exterior-only movement reach: native comparison
- [README.md](README.md) -- Final Fantasy Tactics: Magic City Gariland (tech demo)
- [RE_NOTES.md](RE_NOTES.md) -- Final Fantasy Tactics (PS1): study notes
- [ROADMAP.md](ROADMAP.md) -- Roadmap
- [STUDIO_PLAN.md](STUDIO_PLAN.md) -- FFT on the TI-89: the ISO extractor, the Studio and the budget ledger (plan, 2026-12-04)
- [TURN_EDGES.md](TURN_EDGES.md) -- Live height contours during low-poly rotation
- [UNIT_SHEET.md](UNIT_SHEET.md) -- The shared unit sheet
- [WATERFALL.md](WATERFALL.md) -- Waterfalls and still water (E5)

## campaign/

- [ABILITIES.md](campaign/ABILITIES.md) -- Shared abilities: source IDs and modular evaluation
- [BAR_SERVICE.md](campaign/BAR_SERVICE.md) -- Playable Bar and Chapter I rumor rules
- [BATTLES.md](campaign/BATTLES.md) -- Story battles: what ends them, what they pay, who joins (from the disc)
- [BREEDING.md](campaign/BREEDING.md) -- World calendar and breeding backend (2026-11-14)
- [BUDGET_LEDGER.md](campaign/BUDGET_LEDGER.md) -- Archive budget ledger, per content pack
- [CAMPAIGN_PACK_REPORT.md](campaign/CAMPAIGN_PACK_REPORT.md) -- FFT campaign: measured storage and accepted pack plan
- [CHAINS.md](campaign/CHAINS.md) -- Consecutive battles and intermediate Save checkpoints
- [CHAPTER1_EVENT_POSES_FX.md](campaign/CHAPTER1_EVENT_POSES_FX.md) -- Chapter I: event poses and missing combat effects (census, 2026-12-11)
- [CHAPTER_WEIGHTS.md](campaign/CHAPTER_WEIGHTS.md) -- What Chapters I to IV weigh, and the room for random fields and effects (2026-12-31)
- [CHARGE.md](campaign/CHARGE.md) -- Archer Charge family and bounded action lists
- [CHOICE_MENU.md](campaign/CHOICE_MENU.md) -- Shared choice menus
- [COMBAT_FX.md](campaign/COMBAT_FX.md) -- Combat effects: what the spec costs, measured
- [COMPANION.md](campaign/COMPANION.md) -- Companion image: specials shared by every chapter
- [EFFECT_CHOICES.md](campaign/EFFECT_CHOICES.md) -- Which extraction was chosen for each effect, and why
- [EFFECT_PLAN.md](campaign/EFFECT_PLAN.md) -- Combat effects to rip, by priority (plan V3, 2026-12-14)
- [ENGINE.md](campaign/ENGINE.md) -- One engine for every chapter
- [FACE_TO_FACE.md](campaign/FACE_TO_FACE.md) -- Face-to-face split for distant speakers (a per-scene option, implemented)
- [FLOW.md](campaign/FLOW.md) -- Campaign flow candidates: V01, S01, S02, V02
- [GUESTS.md](campaign/GUESTS.md) -- Persistent story guests
- [HOLY_SWORD.md](campaign/HOLY_SWORD.md) -- Holy Sword (0x2D), Mighty Sword (0x2E) and Dark Sword (0x2F)
- [ITEM_DETAIL.md](campaign/ITEM_DETAIL.md) -- The shared item detail
- [MERGE_GATE.md](campaign/MERGE_GATE.md) -- The merge gate: one keeper, a queue, three lanes, a nightly from-iso
- [MONSTER_BODY.md](campaign/MONSTER_BODY.md) -- Wide monster bodies in battle (FMB1, `ffmb`)
- [MONSTER_FORMATION.md](campaign/MONSTER_FORMATION.md) -- Integrated monster Formation and Status (2026-11-14)
- [MONSTER_KO.md](campaign/MONSTER_KO.md) -- Source-specific monster KO poses (2026-11-13)
- [MONSTER_STATUS_STRIKES.md](campaign/MONSTER_STATUS_STRIKES.md) -- Monster status strikes (formula 0x50, evadeable)
- [OBJECTIVES.md](campaign/OBJECTIVES.md) -- Named-target and protection objectives
- [ORIGINAL_RULES.md](campaign/ORIGINAL_RULES.md) -- The original's rules, read against the decompilation (2027-01-01)
- [PACK1_INVENTORY.md](campaign/PACK1_INVENTORY.md) -- Chapter I as one pack: the measured inventory (2026-11-25)
- [PORT_LIMITS.md](campaign/PORT_LIMITS.md) -- Accepted reduced TI core envelope
- [PROPOSITIONS.md](campaign/PROPOSITIONS.md) -- Propositions: source study and worker-picker review
- [QA.md](campaign/QA.md) -- Campaign playtest, 2026-10-22
- [README.md](campaign/README.md) -- Opening -> Academy -> Gariland
- [RENDER_OPTIMIZATION.md](campaign/RENDER_OPTIMIZATION.md) -- Human rendering and bounded HUD work
- [RESIDENT_BUDGET.md](campaign/RESIDENT_BUDGET.md) -- The battle executable's resident budget
- [RUINS.md](campaign/RUINS.md) -- Ruins (formulas 0x1A, 0x1B): the Arc Knight's sword set
- [SAVE_TRANSFER.md](campaign/SAVE_TRANSFER.md) -- PC / TI campaign save exchange
- [SHOP_SCENE.md](campaign/SHOP_SCENE.md) -- The town's screens: the source's own arrangement
- [STORY_CHOICES.md](campaign/STORY_CHOICES.md) -- Story choices, branches and persistent effects
- [SURFACE_FX.md](campaign/SURFACE_FX.md) -- Surface effects in the battle: water and terrain (plan, 2026-12-12)
- [SURFACE_FX_REPORT.md](campaign/SURFACE_FX_REPORT.md) -- Surface effects: the report
- [TITLE.md](campaign/TITLE.md) -- Title and three save files
- [TOWN_SERVICES.md](campaign/TOWN_SERVICES.md) -- A town's services and a field's encounters
- [TRAPS.md](campaign/TRAPS.md) -- Four traps and persistent level-down (2026-11-13)

## campaign/ CORE_* (the core engine, one rule or measure per file)

- [CORE_ACTIONS.md](campaign/CORE_ACTIONS.md) -- Shared primary effects and impact ownership
- [CORE_AFFINITY.md](campaign/CORE_AFFINITY.md) -- Source elemental traits, derived cache and stat residency
- [CORE_AI_INTERACTIONS.md](campaign/CORE_AI_INTERACTIONS.md) -- Temporal and weapon-planner interactions
- [CORE_AI_PACING.md](campaign/CORE_AI_PACING.md) -- AI turn pause includes computation
- [CORE_ALLEGIANCE.md](campaign/CORE_ALLEGIANCE.md) -- Charm and Invitation: current camp and permanent ownership
- [CORE_ARCS.md](campaign/CORE_ARCS.md) -- Native ballistic weapon interactions
- [CORE_AREA_AI.md](campaign/CORE_AREA_AI.md) -- Cached current-world area AI
- [CORE_AREA_CT.md](campaign/CORE_AREA_CT.md) -- Owned area casts through commands, CT and impact
- [CORE_AREA_FORECAST.md](campaign/CORE_AREA_FORECAST.md) -- Pure compound formula08 forecasts
- [CORE_AREA_IMPACT.md](campaign/CORE_AREA_IMPACT.md) -- Approved area impacts in the shared engine
- [CORE_AREA_UI.md](campaign/CORE_AREA_UI.md) -- Approved area targeting in the shared engine
- [CORE_BATCH.md](campaign/CORE_BATCH.md) -- Formula08 compound preparation and impact
- [CORE_BRAVE_FAITH_REACTIONS.md](campaign/CORE_BRAVE_FAITH_REACTIONS.md) -- Brave Up, Faith Up and Sunken State
- [CORE_BREAKS.md](campaign/CORE_BREAKS.md) -- Stat breaks: Speed Break, Power Break, Mind Break
- [CORE_BUFFS.md](campaign/CORE_BUFFS.md) -- Buffs and timed status spells: 22 retail producers together
- [CORE_CASTING.md](campaign/CORE_CASTING.md) -- Casting contract: MP eligibility, payment and preparation policy
- [CORE_CELL_STATE.md](campaign/CORE_CELL_STATE.md) -- Canonical battle cells and module boundaries
- [CORE_CHARGE_HANDS.md](campaign/CORE_CHARGE_HANDS.md) -- Dual Charge: per-hand power, delayed validation and criticals
- [CORE_CLEANSE.md](campaign/CORE_CLEANSE.md) -- Cleansing family: cancellation spells and restorative status items
- [CORE_COMBAT.md](campaign/CORE_COMBAT.md) -- Combat reactions and protections — delivery block C
- [CORE_COMPACT.md](campaign/CORE_COMPACT.md) -- Compact common topology and six-point search costs
- [CORE_CONTEXT.md](campaign/CORE_CONTEXT.md) -- Root actions, impact ownership and bounded response contexts
- [CORE_CONTROL.md](campaign/CORE_CONTROL.md) -- Stop and shared command restrictions
- [CORE_CONTROL_STATUS.md](campaign/CORE_CONTROL_STATUS.md) -- Control statuses: Frog, Berserk, Confusion and Foxbird/Chicken
- [CORE_COUNTER_REACTIONS.md](campaign/CORE_COUNTER_REACTIONS.md) -- Counter Tackle, Counter Flood and Absorb Used MP
- [CORE_CRITICAL_REACTIONS.md](campaign/CORE_CRITICAL_REACTIONS.md) -- HP Restore, MP Restore and Critical Quick
- [CORE_DEFERRED.md](campaign/CORE_DEFERRED.md) -- Equal-tick deferred dispatch and the next casting boundary
- [CORE_DIRECT_INTERCEPTION.md](campaign/CORE_DIRECT_INTERCEPTION.md) -- Direct projectile interception
- [CORE_DISCOVERY.md](campaign/CORE_DISCOVERY.md) -- Discovery, poaching and monster capabilities — delivery block D
- [CORE_DRAW_OUT.md](campaign/CORE_DRAW_OUT.md) -- Draw Out: all ten Samurai techniques
- [CORE_ELEMENTS.md](campaign/CORE_ELEMENTS.md) -- Typed elemental results, signed quantities and response ownership
- [CORE_EQUIPMENT.md](campaign/CORE_EQUIPMENT.md) -- Equipment and progression — delivery block B
- [CORE_EQUIP_BREAKS.md](campaign/CORE_EQUIP_BREAKS.md) -- Equipment breaks: Head, Armor, Shield and Weapon Break
- [CORE_FINAL_COMBAT.md](campaign/CORE_FINAL_COMBAT.md) -- Shared heights, AI evaluations and combat stabilization
- [CORE_FLOAT.md](campaign/CORE_FLOAT.md) -- Float: the final ordinary generic spell
- [CORE_FULL_GRID.md](campaign/CORE_FULL_GRID.md) -- Full256-node battle adapters
- [CORE_GEOMANCY.md](campaign/CORE_GEOMANCY.md) -- Geomancy: terrain selection, HP damage and conditional statuses
- [CORE_GIL.md](campaign/CORE_GIL.md) -- Gil Taking and Negotiate: shared battle funds
- [CORE_GUTS.md](campaign/CORE_GUTS.md) -- Guts: Yell, Cheer Up and Scream
- [CORE_HAMEDO.md](campaign/CORE_HAMEDO.md) -- Ranged Hamedo integration
- [CORE_HANDS.md](campaign/CORE_HANDS.md) -- Ordinary Two Swords: independent hands and shared prediction
- [CORE_HASTE_SLOW.md](campaign/CORE_HASTE_SLOW.md) -- Haste/Slow clocks and finite AT forecasts
- [CORE_HEALING.md](campaign/CORE_HEALING.md) -- Healing and resurrection: eight retail producers together
- [CORE_INCANTATION.md](campaign/CORE_INCANTATION.md) -- Vulnerable incantations: binding, interruption and paid execution
- [CORE_INCAPACITY.md](campaign/CORE_INCAPACITY.md) -- Ordinary elimination and Petrify target validity
- [CORE_JUMPS.md](campaign/CORE_JUMPS.md) -- Intermediate horizontal-jump clearance candidate
- [CORE_JUMP_COSTS.md](campaign/CORE_JUMP_COSTS.md) -- Long-span costs: source propagation and the six-point boundary
- [CORE_KNOCKBACK.md](campaign/CORE_KNOCKBACK.md) -- Source recoil landing milestone
- [CORE_LANCER_JUMP.md](campaign/CORE_LANCER_JUMP.md) -- Lancer Jump
- [CORE_LINE.md](campaign/CORE_LINE.md) -- Linear attacks: Earth Slash
- [CORE_LONG_JUMPS.md](campaign/CORE_LONG_JUMPS.md) -- Long horizontal jumps: source-checked geometry prototype
- [CORE_MAGIC.md](campaign/CORE_MAGIC.md) -- Magical damage scalar and private Holy integration
- [CORE_MAGIC_EVASION.md](campaign/CORE_MAGIC_EVASION.md) -- Magical evasion and ordinary formula08 target eligibility
- [CORE_MAP_PROFILE.md](campaign/CORE_MAP_PROFILE.md) -- Per-map layer specialization
- [CORE_MATH.md](campaign/CORE_MATH.md) -- Arithmeticks / Math Skill
- [CORE_MELEE_COLLISION.md](campaign/CORE_MELEE_COLLISION.md) -- Strike and lunge collision integration
- [CORE_MIME.md](campaign/CORE_MIME.md) -- Automatic Mime imitation
- [CORE_MOVEMENT.md](campaign/CORE_MOVEMENT.md) -- Equipped movement and terrain: delivery block A
- [CORE_MP_BREAK.md](campaign/CORE_MP_BREAK.md) -- Magic Break
- [CORE_OPTIMIZATION.md](campaign/CORE_OPTIMIZATION.md) -- Final core/campaign optimization pass
- [CORE_PACKAGES.md](campaign/CORE_PACKAGES.md) -- Shared core and replaceable chapter packages
- [CORE_PANEL_VICTIMS.md](campaign/CORE_PANEL_VICTIMS.md) -- Weapon panel victims and recipient previews
- [CORE_PERCENT.md](campaign/CORE_PERCENT.md) -- Percentage HP and resource transfer: five retail producers together
- [CORE_PERFORMANCE.md](campaign/CORE_PERFORMANCE.md) -- Songs and Dances: all fourteen persistent performances
- [CORE_PROTECT.md](campaign/CORE_PROTECT.md) -- Protections: Reraise and Golem
- [CORE_PUNCH_ART.md](campaign/CORE_PUNCH_ART.md) -- Punch Art: Stigma Magic, Chakra, Revive, Wave Fist and Repeating Fist
- [CORE_REACH_ARCHIVE.md](campaign/CORE_REACH_ARCHIVE.md) -- Banded colours in the archive (2026-12-01, by columns since 2026-12-23)
- [CORE_REACTIONS.md](campaign/CORE_REACTIONS.md) -- Counter and Auto-Potion execution
- [CORE_REFLECT.md](campaign/CORE_REFLECT.md) -- Reflect and the remaining offensive magic batch
- [CORE_RESOURCES.md](campaign/CORE_RESOURCES.md) -- Shared campaign resources and shipping deduplication
- [CORE_RESTORATION.md](campaign/CORE_RESTORATION.md) -- Resource restoration: seven source item producers together
- [CORE_RSM_REMAINING.md](campaign/CORE_RSM_REMAINING.md) -- Generic R/S/M inventory and remaining integration
- [CORE_SCHEDULER.md](campaign/CORE_SCHEDULER.md) -- Quick priority and bounded idle clocks
- [CORE_SECRET_FIST.md](campaign/CORE_SECRET_FIST.md) -- Physical status family: Secret Fist
- [CORE_SLEEP.md](campaign/CORE_SLEEP.md) -- Sleep and source physical vulnerability
- [CORE_SPAN_SEARCH.md](campaign/CORE_SPAN_SEARCH.md) -- Long-jump prerequisite: bounded wider-cost search
- [CORE_STATUS_LIFETIME.md](campaign/CORE_STATUS_LIFETIME.md) -- Status lifetime and Poison/Regen upkeep
- [CORE_STATUS_REACTIONS.md](campaign/CORE_STATUS_REACTIONS.md) -- Self-status reactions
- [CORE_STATUS_RULES.md](campaign/CORE_STATUS_RULES.md) -- Darkness and Silence hooks
- [CORE_STATUS_STATE.md](campaign/CORE_STATUS_STATE.md) -- Canonical status state and protected cures
- [CORE_STAT_SAVE.md](campaign/CORE_STAT_SAVE.md) -- PA Save, MA Save and Speed Save reactions
- [CORE_STEAL_EQUIP.md](campaign/CORE_STEAL_EQUIP.md) -- Equipment steals: Steal Helmet, Armor, Shield, Weapon, Accessory
- [CORE_STEAL_EXP.md](campaign/CORE_STEAL_EXP.md) -- Steal Exp
- [CORE_STEPS.md](campaign/CORE_STEPS.md) -- Source movement endpoints and cached graph
- [CORE_STRIKES.md](campaign/CORE_STRIKES.md) -- Consecutive primary strikes before reactions
- [CORE_SURFACES.md](campaign/CORE_SURFACES.md) -- Source solid spans and ordinary headroom
- [CORE_TALK_SKILL.md](campaign/CORE_TALK_SKILL.md) -- Talk Skill: Persuade, Praise, Threaten, Preach, Solution, Death Sentence, Insult, Mimic Daravon
- [CORE_TARGETS.md](campaign/CORE_TARGETS.md) -- Ordinary radial formula08 target sets
- [CORE_TERMINAL.md](campaign/CORE_TERMINAL.md) -- Decisive effects: Death, Quick, Zombie and Petrify
- [CORE_TESTING.md](campaign/CORE_TESTING.md) -- Validation by affected dependency
- [CORE_THROW.md](campaign/CORE_THROW.md) -- Throw: selected inventory weapons
- [CORE_WEAPONS.md](campaign/CORE_WEAPONS.md) -- Complete native weapon effects
- [CORE_WEAPON_REACH.md](campaign/CORE_WEAPON_REACH.md) -- Resident headroom and source weapon reach
- [CORE_WEATHER.md](campaign/CORE_WEATHER.md) -- Formula08 weather, Oil and Float

## opening/

- [BUGFIXES.md](opening/BUGFIXES.md) -- Orbonne review corrections
- [README.md](opening/README.md) -- FFT opening: Orbonne

## scenery/

- [README.md](scenery/README.md) -- Shared scenery and orientation-cache experiment

## studio/

- [DECISION_LEDGER.md](studio/DECISION_LEDGER.md) -- The decision ledger: every user choice in the FFT Studios, to learn their taste
- [EFFECT_STUDIO.md](studio/EFFECT_STUDIO.md) -- The Effects Studio: combat effects, PS1 original against the TI battle (plan and state)
- [SCENE_FORMAT_AUDIT.md](studio/SCENE_FORMAT_AUDIT.md) -- Scene script format: what the engine does today (P0.6 audit, 2026-12-04)
- [SCENE_STUDIO.md](studio/SCENE_STUDIO.md) -- The Scene Studio: ripping story scenes, PS1 against TI on one timeline (plan and state)
- [SPRITE_STUDIO.md](studio/SPRITE_STUDIO.md) -- Sprite Studio: ripping FFT's sprites and poses, PS1 and TI side by side (plan, 2026-12-19)
- [STUDIO_CORE.md](studio/STUDIO_CORE.md) -- The Studios' shared core: plan and progress
- [THIRD_PARTY_AUDIT.md](studio/THIRD_PARTY_AUDIT.md) -- Third-party FFT tools: what they could bring (P0.5, 2026-12-04)

## studio/review/

- [README.md](studio/review/README.md) -- Review tools: the user's look duels and scene remarks

## history/

- 68 dated reports, journals and superseded plans, not listed here: the current/ doc of their domain points to each.

<!-- doc-index:end -->
