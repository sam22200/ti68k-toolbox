# CLAUDE.md -- Final Fantasy Tactics (games/fft): where every document is

The repository's `CLAUDE.md` holds the rules for every game. This file is the map of FFT's
own documents: each file below carries one subject, so read the one the task names before
touching that part. **Grep this index rather than the tree.**

## Start here

- [README.md](README.md): what the port is and does today. [ROADMAP.md](ROADMAP.md): what comes next.
- [campaign/README.md](campaign/README.md): the shipped campaign (core + chapter packages).
- Packaging, saves and the debug page: [campaign/CORE_PACKAGES.md](campaign/CORE_PACKAGES.md).
- Budgets:
  - archive per chapter: [campaign/BUDGET_LEDGER.md](campaign/BUDGET_LEDGER.md);
  - the resident program: [campaign/RESIDENT_BUDGET.md](campaign/RESIDENT_BUDGET.md);
  - reuse rules: [campaign/CORE_RESOURCES.md](campaign/CORE_RESOURCES.md);
  - measured gains to keep: [campaign/CORE_OPTIMIZATION.md](campaign/CORE_OPTIMIZATION.md).
- Menus and screens:
  - the menu rules: [campaign/CHOICE_MENU.md](campaign/CHOICE_MENU.md);
  - the shared unit sheet: [UNIT_SHEET.md](UNIT_SHEET.md).
- Effects:
  - combat effects: [campaign/COMBAT_FX.md](campaign/COMBAT_FX.md);
  - which ones to rip next: [campaign/EFFECT_PLAN.md](campaign/EFFECT_PLAN.md);
  - surface and weather effects: [campaign/SURFACE_FX.md](campaign/SURFACE_FX.md).
- Skills: `fft-debug` for a bug seen on the calculator, `fft-combat-checks` before shipping
  a battle change, `fft-assets` and `fft-map-extraction` for anything ripped from the disc,
  and `fft-studio` for the map Studio.

## Keeping it current

The index below is generated from each file's first heading. When a document is added,
removed, renamed or retitled, run `games/fft/tools/doc_index.py`.
`/ti-commit` runs `doc_index.py --check` and refuses a stale index. A new document's
first heading is its entry here, so make it say what the file is for.

<!-- doc-index:begin (tools/doc_index.py writes this part: do not edit it by hand) -->

## Skills

- [fft-assets](../../.claude/skills/fft-assets/SKILL.md) -- FFT assets: where they are, how to convert them
  - [disc-map.md](../../.claude/skills/fft-assets/references/disc-map.md) -- The FFT disc, file by file
  - [effect-catalog.md](../../.claude/skills/fft-assets/references/effect-catalog.md) -- The disc's effects: which are pictures and which are generators
  - [effect-to-ti.md](../../.claude/skills/fft-assets/references/effect-to-ti.md) -- Putting an FFT effect on the TI, end to end
  - [effects-on-ti.md](../../.claude/skills/fft-assets/references/effects-on-ti.md) -- Putting an original effect on the TI-89
  - [effects.md](../../.claude/skills/fft-assets/references/effects.md) -- Reading an original effect, and rebuilding it in four greys
- [fft-combat-checks](../../.claude/skills/fft-combat-checks/SKILL.md) -- FFT combat checks — a battle's actions, and above all: THE EFFECT MUST FIRE
- [fft-debug](../../.claude/skills/fft-debug/SKILL.md) -- FFT debugging — find why the calculator shows something the PC does not
- [fft-map-extraction](../../.claude/skills/fft-map-extraction/SKILL.md) -- FFT map extraction
  - [c2-pipeline.md](../../.claude/skills/fft-map-extraction/references/c2-pipeline.md) -- C2 recipe and measured Zeklaus control
  - [water-and-falls.md](../../.claude/skills/fft-map-extraction/references/water-and-falls.md) -- Water, still or falling: detecting it on a map and the approved looks
  - [weather.md](../../.claude/skills/fft-map-extraction/references/weather.md) -- Weather and ambient effects: what is already coded, and where
- [fft-studio](../../.claude/skills/fft-studio/SKILL.md) -- fft-studio (maps, v1)

## games/fft

- [ATTACK_CAMERA.md](ATTACK_CAMERA.md) -- Target-centered attack camera and textured PC transitions
- [AUTO_BATTLE.md](AUTO_BATTLE.md) -- Auto-battle — 2026-10-18
- [BLADE_CACHE.md](BLADE_CACHE.md) -- Single-facing portraits and bounded blade cache — 2026-10-17
- [CAMERA_AUDIT.md](CAMERA_AUDIT.md) -- Native calculator camera audit
- [CAMERA_CUTS.md](CAMERA_CUTS.md) -- Accepted camera policy: direct fixed inspection
- [CONFIGURATION.md](CONFIGURATION.md) -- Camera configuration
- [EVENTS.md](EVENTS.md) -- Battle banners and loot animation — 2026-10-17
- [FIXED_SHOULDER.md](FIXED_SHOULDER.md) -- Refined close shoulder view
- [GAME_DESIGN.md](GAME_DESIGN.md) -- FFT interaction rules — required before UI or rendering work
- [HORIZONTAL_TURNS.md](HORIZONTAL_TURNS.md) -- Textured turns at 40x100
- [ISOMETRIC_STYLE.md](ISOMETRIC_STYLE.md) -- Isometric scenery: contrast and readable height boundaries
- [MANAGEMENT.md](MANAGEMENT.md) -- Management and dialogue prototypes — 2026-10-18
- [MAP_COSTS.md](MAP_COSTS.md) -- Orbonne and Gariland: separate steady rendering from UI creation
- [NATIVE_TEXTURED_TURNS.md](NATIVE_TEXTURED_TURNS.md) -- Native affine-textured F1/F5 experiment
- [NICE_TO_HAVE.md](NICE_TO_HAVE.md) -- Nice to have
- [PERSPECTIVE.md](PERSPECTIVE.md) -- Ramza shoulder-camera exploration
- [PERSPECTIVE_CAMERA.md](PERSPECTIVE_CAMERA.md) -- Elevated overview and camera cutaway
- [PERSPECTIVE_DASHED.md](PERSPECTIVE_DASHED.md) -- Near-camera removal and dotted cutaway edges
- [PERSPECTIVE_MOTION.md](PERSPECTIVE_MOTION.md) -- Textured grey canal, smooth camera modes and scenery comparison
- [PERSPECTIVE_REVIEW.md](PERSPECTIVE_REVIEW.md) -- Perspective visibility: PC visual review
- [PERSPECTIVE_SPRITES.md](PERSPECTIVE_SPRITES.md) -- Original-resolution sprites: PC-only visual experiment
- [PERSPECTIVE_TEXTURES.md](PERSPECTIVE_TEXTURES.md) -- Scenery textures on perspective geometry: PC review
- [PERSPECTIVE_WATER.md](PERSPECTIVE_WATER.md) -- Fixed perspective: water, zoom and original placements
- [PIPELINE.md](PIPELINE.md) -- Du disque PS1 à la TI : le pipeline, étage par étage
- [PREFETCH.md](PREFETCH.md) -- Cooperative perspective preparation
- [REACH_CACHE.md](REACH_CACHE.md) -- Reach cache and grouped background patches
- [REACH_CONTOUR.md](REACH_CONTOUR.md) -- Exterior-only movement reach: native comparison
- [README.md](README.md) -- Final Fantasy Tactics: Magic City Gariland (tech demo)
- [RE_NOTES.md](RE_NOTES.md) -- Final Fantasy Tactics (PS1): study notes
- [ROADMAP.md](ROADMAP.md) -- Roadmap
- [ROTATION_LOWPOLY.md](ROTATION_LOWPOLY.md) -- Native low-poly F1/F5 rotation
- [ROTATION_TEXTURES.md](ROTATION_TEXTURES.md) -- Textured F1/F5 turns: original offline feasibility study
- [SCENERY_FPS.md](SCENERY_FPS.md) -- Flat versus textured perspective: actual TiEmu FPS
- [STORAGE_AUDIT.md](STORAGE_AUDIT.md) -- FFT archive and RAM audit — 2026-10-17
- [STORAGE_CLEANUP.md](STORAGE_CLEANUP.md) -- Applied archive cleanup — 2026-10-17
- [STUDIO_PLAN.md](STUDIO_PLAN.md) -- FFT on the TI-89: the ISO extractor, the Studio and the budget ledger (plan, 2026-12-04)
- [SURFACE_TURNS.md](SURFACE_TURNS.md) -- Native textured rotation: merged surfaces and angle visibility
- [TIEMU_CAMERA_DEMO.md](TIEMU_CAMERA_DEMO.md) -- Bounded Titanium camera demonstration
- [TURN_COMPARISON.md](TURN_COMPARISON.md) -- 80x25 textures versus native 160x100 low-poly turns
- [TURN_EDGES.md](TURN_EDGES.md) -- Live height contours during low-poly rotation
- [ULTRA_TRANSITION.md](ULTRA_TRANSITION.md) -- Coarse geometry for camera transitions
- [UNIT_SHEET.md](UNIT_SHEET.md) -- The shared unit sheet
- [WATERFALL.md](WATERFALL.md) -- Waterfalls and still water (E5)
- [WIDE_PLAY.md](WIDE_PLAY.md) -- Retired experiment

## campaign/

- [ABILITIES.md](campaign/ABILITIES.md) -- Shared abilities: source IDs and modular evaluation
- [BAR_SERVICE.md](campaign/BAR_SERVICE.md) -- Playable Bar and Chapter I rumor rules
- [BREEDING.md](campaign/BREEDING.md) -- World calendar and breeding backend (2026-11-14)
- [BUDGET_LEDGER.md](campaign/BUDGET_LEDGER.md) -- Archive budget ledger, per content pack
- [CAMPAIGN_PACK_REPORT.md](campaign/CAMPAIGN_PACK_REPORT.md) -- FFT campaign: measured storage and accepted pack plan
- [CAMPAIGN_PREREQUISITES.md](campaign/CAMPAIGN_PREREQUISITES.md) -- User campaign prerequisites (2026-11-13)
- [CAMPAIGN_SIDE_SYSTEMS.md](campaign/CAMPAIGN_SIDE_SYSTEMS.md) -- Pre-extraction requirements: breeding, Bars and poaching
- [CHAINS.md](campaign/CHAINS.md) -- Consecutive battles and intermediate Save checkpoints
- [CHAPTER1_ARCHIVE_PLAN.md](campaign/CHAPTER1_ARCHIVE_PLAN.md) -- Chapter I archive planning checkpoint (2026-11-24)
- [CHAPTER1_EVENT_POSES_FX.md](campaign/CHAPTER1_EVENT_POSES_FX.md) -- Chapter I: event poses and missing combat effects (census, 2026-12-11)
- [CHAPTER1_MONSTER_BATTLE.md](campaign/CHAPTER1_MONSTER_BATTLE.md) -- Chapter I monster battle: Sweegy rules and campaign persistence
- [CHAPTER1_READINESS.md](campaign/CHAPTER1_READINESS.md) -- Chapter I readiness (2026-11-24)
- [CHARGE.md](campaign/CHARGE.md) -- Archer Charge family and bounded action lists
- [CHOICE_MENU.md](campaign/CHOICE_MENU.md) -- Shared choice menus
- [COMBAT_FX.md](campaign/COMBAT_FX.md) -- Combat effects: what the spec costs, measured
- [COMPANION.md](campaign/COMPANION.md) -- Companion image: specials shared by every chapter
- [EDGE_WIDTH.md](campaign/EDGE_WIDTH.md) -- Temporary selectable scenery width
- [EFFECT_CHOICES.md](campaign/EFFECT_CHOICES.md) -- Which extraction was chosen for each effect, and why
- [EFFECT_PLAN.md](campaign/EFFECT_PLAN.md) -- Combat effects to rip, by priority (plan V3, 2026-12-14)
- [EGG_REVIEW.md](campaign/EGG_REVIEW.md) -- Egg and calendar presentation review (2026-11-14)
- [ENGINE.md](campaign/ENGINE.md) -- One engine for every chapter
- [FACE_TO_FACE.md](campaign/FACE_TO_FACE.md) -- Face-to-face split for distant speakers (decided, not implemented)
- [FLOW.md](campaign/FLOW.md) -- Campaign flow candidates: V01, S01, S02, V02
- [GUESTS.md](campaign/GUESTS.md) -- Persistent story guests
- [HANDOVER.md](campaign/HANDOVER.md) -- Handover: FFT core milestone (for Codex or any agent taking over)
- [HOLY_SWORD.md](campaign/HOLY_SWORD.md) -- Holy Sword (0x2D), Mighty Sword (0x2E) and Dark Sword (0x2F)
- [HW3PATCH_USES.md](campaign/HW3PATCH_USES.md) -- What HW3Patch allows, and what FFT does with it
- [INSTALLED_RAM_ABI99.md](campaign/INSTALLED_RAM_ABI99.md) -- Installed RAM and ABI99 promotion
- [ITEM_DETAIL.md](campaign/ITEM_DETAIL.md) -- The shared item detail
- [MONSTER_BODY.md](campaign/MONSTER_BODY.md) -- Wide monster bodies in battle (FMB1, `ffmb`)
- [MONSTER_COMBAT_REVIEW.md](campaign/MONSTER_COMBAT_REVIEW.md) -- Monster combat body review (2026-11-14)
- [MONSTER_FORMATION.md](campaign/MONSTER_FORMATION.md) -- Integrated monster Formation and Status (2026-11-14)
- [MONSTER_FORMATION_REVIEW.md](campaign/MONSTER_FORMATION_REVIEW.md) -- Standing monsters: one appearance per family (2026-11-14)
- [MONSTER_KO.md](campaign/MONSTER_KO.md) -- Source-specific monster KO poses (2026-11-13)
- [MONSTER_STATUS_STRIKES.md](campaign/MONSTER_STATUS_STRIKES.md) -- Monster status strikes (formula 0x50, evadeable)
- [OBJECTIVES.md](campaign/OBJECTIVES.md) -- Named-target and protection objectives
- [PACK1_INVENTORY.md](campaign/PACK1_INVENTORY.md) -- Chapter I as one pack: the measured inventory (2026-11-25)
- [PACKAGE_CHECK.md](campaign/PACKAGE_CHECK.md) -- Native campaign package checks
- [PORT_LIMITS.md](campaign/PORT_LIMITS.md) -- Accepted reduced TI core envelope
- [PROPOSITIONS.md](campaign/PROPOSITIONS.md) -- Propositions: source study and worker-picker review
- [QA.md](campaign/QA.md) -- Campaign playtest, 2026-10-22
- [QA_FOLLOWUP_2026-10-24.md](campaign/QA_FOLLOWUP_2026-10-24.md) -- Hardware QA follow-up,2026-10-24
- [QA_STATUS.md](campaign/QA_STATUS.md) -- Current QA status
- [QA_TITLE_FOLLOWUP.md](campaign/QA_TITLE_FOLLOWUP.md) -- Title A/B and campaign QA follow-up
- [README.md](campaign/README.md) -- Opening -> Academy -> Gariland
- [RENDER_OPTIMIZATION.md](campaign/RENDER_OPTIMIZATION.md) -- Human rendering and bounded HUD work
- [RESIDENT_BUDGET.md](campaign/RESIDENT_BUDGET.md) -- The battle executable's resident budget
- [RUINS.md](campaign/RUINS.md) -- Ruins (formulas 0x1A, 0x1B): the Arc Knight's sword set
- [SAVE_TRANSFER.md](campaign/SAVE_TRANSFER.md) -- PC / TI campaign save exchange
- [SCENE_SAVE_FIXES.md](campaign/SCENE_SAVE_FIXES.md) -- Scene controls and permanent battle stats (2026-11-13)
- [SHARED_FONT.md](campaign/SHARED_FONT.md) -- Shared white font
- [SHOP_SCENE.md](campaign/SHOP_SCENE.md) -- The town's screens: the source's own arrangement
- [STORY_CHOICES.md](campaign/STORY_CHOICES.md) -- Story choices, branches and persistent effects
- [SURFACE_FX.md](campaign/SURFACE_FX.md) -- Surface effects in the battle: water and terrain (plan, 2026-12-12)
- [SURFACE_FX_REPORT.md](campaign/SURFACE_FX_REPORT.md) -- Surface effects: the report
- [TITLE.md](campaign/TITLE.md) -- Title and three save files
- [TOWN_SERVICES.md](campaign/TOWN_SERVICES.md) -- A town's services and a field's encounters
- [TOWN_SERVICES_REVIEW.md](campaign/TOWN_SERVICES_REVIEW.md) -- Town services: source portraits and Bar proposals
- [TRAPS.md](campaign/TRAPS.md) -- Four traps and persistent level-down (2026-11-13)
- [UI_SIZE_STUDY.md](campaign/UI_SIZE_STUDY.md) -- Dynamic lettering, optional edge widths and perspective size study
- [UNIT_CARD.md](campaign/UNIT_CARD.md) -- Shared portrait/stat presentation
- [WATER_MASK_DEPTH.md](campaign/WATER_MASK_DEPTH.md) -- The water mask rebuilt from the depth (study, 2026-12-11)
- [WIDE_SCENES.md](campaign/WIDE_SCENES.md) -- Per-map scene width: promoted ABI99 core
- [ZEKLAUS_REVIEW.md](campaign/ZEKLAUS_REVIEW.md) -- Zeklaus Desert: largest planned Chapter I view asset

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
- [CORE_AREA_IMPACT_REVIEW.md](campaign/CORE_AREA_IMPACT_REVIEW.md) -- Area impact: private visual candidate
- [CORE_AREA_UI.md](campaign/CORE_AREA_UI.md) -- Approved area targeting in the shared engine
- [CORE_AUDIT.md](campaign/CORE_AUDIT.md) -- FFT PS1 to TI-89: core audit before content production
- [CORE_BANKS.md](campaign/CORE_BANKS.md) -- Split executable archive banks
- [CORE_BATCH.md](campaign/CORE_BATCH.md) -- Formula08 compound preparation and impact
- [CORE_BRAVE_FAITH_REACTIONS.md](campaign/CORE_BRAVE_FAITH_REACTIONS.md) -- Brave Up, Faith Up and Sunken State
- [CORE_BREAKS.md](campaign/CORE_BREAKS.md) -- Stat breaks: Speed Break, Power Break, Mind Break
- [CORE_BUFFS.md](campaign/CORE_BUFFS.md) -- Buffs and timed status spells: 22 retail producers together
- [CORE_CAPACITY.md](campaign/CORE_CAPACITY.md) -- Descriptor-driven thirteen-actor core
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
- [CORE_FACTORIZATION.md](campaign/CORE_FACTORIZATION.md) -- Shared identity data and compiled-overlay factorization
- [CORE_FINAL_COMBAT.md](campaign/CORE_FINAL_COMBAT.md) -- Shared heights, AI evaluations and combat stabilization
- [CORE_FLOAT.md](campaign/CORE_FLOAT.md) -- Float: the final ordinary generic spell
- [CORE_FULL_GRID.md](campaign/CORE_FULL_GRID.md) -- Full256-node battle adapters
- [CORE_GEOMANCY.md](campaign/CORE_GEOMANCY.md) -- Geomancy: terrain selection, HP damage and conditional statuses
- [CORE_GEOMETRY.md](campaign/CORE_GEOMETRY.md) -- Compact geometry and movement kernel
- [CORE_GIL.md](campaign/CORE_GIL.md) -- Gil Taking and Negotiate: shared battle funds
- [CORE_GUTS.md](campaign/CORE_GUTS.md) -- Guts: Yell, Cheer Up and Scream
- [CORE_HAMEDO.md](campaign/CORE_HAMEDO.md) -- Ranged Hamedo integration
- [CORE_HANDS.md](campaign/CORE_HANDS.md) -- Ordinary Two Swords: independent hands and shared prediction
- [CORE_HASTE_SLOW.md](campaign/CORE_HASTE_SLOW.md) -- Haste/Slow clocks and finite AT forecasts
- [CORE_HEADROOM.md](campaign/CORE_HEADROOM.md) -- Resident headroom before area forecasting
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
- [CORE_OFFENSIVE_MAGIC.md](campaign/CORE_OFFENSIVE_MAGIC.md) -- Production offensive magic batch
- [CORE_OPTIMIZATION.md](campaign/CORE_OPTIMIZATION.md) -- Final core/campaign optimization pass
- [CORE_PACKAGES.md](campaign/CORE_PACKAGES.md) -- Shared core and replaceable chapter packages
- [CORE_PANEL_VICTIMS.md](campaign/CORE_PANEL_VICTIMS.md) -- Weapon panel victims and recipient previews
- [CORE_PERCENT.md](campaign/CORE_PERCENT.md) -- Percentage HP and resource transfer: five retail producers together
- [CORE_PERFORMANCE.md](campaign/CORE_PERFORMANCE.md) -- Songs and Dances: all fourteen persistent performances
- [CORE_PROTECT.md](campaign/CORE_PROTECT.md) -- Protections: Reraise and Golem
- [CORE_PUNCH_ART.md](campaign/CORE_PUNCH_ART.md) -- Punch Art: Stigma Magic, Chakra, Revive, Wave Fist and Repeating Fist
- [CORE_RAM_MARGIN.md](campaign/CORE_RAM_MARGIN.md) -- Battle RAM: bounded grayscale target (2026-11-12)
- [CORE_REACH_ARCHIVE.md](campaign/CORE_REACH_ARCHIVE.md) -- Banded colours in the archive (2026-12-01)
- [CORE_REACTIONS.md](campaign/CORE_REACTIONS.md) -- Counter and Auto-Potion execution
- [CORE_REFLECT.md](campaign/CORE_REFLECT.md) -- Reflect and the remaining offensive magic batch
- [CORE_RESIDENT.md](campaign/CORE_RESIDENT.md) -- Resident code capacity and actor-column evidence
- [CORE_RESOURCES.md](campaign/CORE_RESOURCES.md) -- Shared campaign resources and shipping deduplication
- [CORE_RESTORATION.md](campaign/CORE_RESTORATION.md) -- Resource restoration: seven source item producers together
- [CORE_ROADMAP.md](campaign/CORE_ROADMAP.md) -- Core roadmap: current state and content-production gate
- [CORE_RSM_REMAINING.md](campaign/CORE_RSM_REMAINING.md) -- Generic R/S/M inventory and remaining integration
- [CORE_SCHEDULER.md](campaign/CORE_SCHEDULER.md) -- Quick priority and bounded idle clocks
- [CORE_SECRET_FIST.md](campaign/CORE_SECRET_FIST.md) -- Physical status family: Secret Fist
- [CORE_SLEEP.md](campaign/CORE_SLEEP.md) -- Sleep and source physical vulnerability
- [CORE_SPAN_SEARCH.md](campaign/CORE_SPAN_SEARCH.md) -- Long-jump prerequisite: bounded wider-cost search
- [CORE_STATUS.md](campaign/CORE_STATUS.md) -- Core completion checklist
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
- [CORE_WEAPON_FORMULAS.md](campaign/CORE_WEAPON_FORMULAS.md) -- Physical weapon formulas and strike preparation
- [CORE_WEAPON_REACH.md](campaign/CORE_WEAPON_REACH.md) -- Resident headroom and source weapon reach
- [CORE_WEATHER.md](campaign/CORE_WEATHER.md) -- Formula08 weather, Oil and Float

## opening/

- [BENCHMARK.md](opening/BENCHMARK.md) -- Orbonne opening: native audit
- [BUGFIXES.md](opening/BUGFIXES.md) -- Orbonne review corrections
- [README.md](opening/README.md) -- FFT opening: Orbonne

## scenery/

- [README.md](scenery/README.md) -- Shared scenery and orientation-cache experiment

## studio/

- [SCENE_FORMAT_AUDIT.md](studio/SCENE_FORMAT_AUDIT.md) -- Scene script format: what the engine does today (P0.6 audit, 2026-12-04)
- [THIRD_PARTY_AUDIT.md](studio/THIRD_PARTY_AUDIT.md) -- Third-party FFT tools: what they could bring (P0.5, 2026-12-04)

<!-- doc-index:end -->
