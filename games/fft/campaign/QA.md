# Campaign playtest, 2026-10-22

**The present status of every ID is in [current/qa.md](../current/qa.md)** (the 2026-10-24 audit,
[history/campaign/QA_STATUS.md](../history/campaign/QA_STATUS.md), gave the status then
of every checklist ID and later title/package report). Not all QA is
closed: B06/B07 are unreproduced, the shared font is implemented as a visual
candidate pending approval/integration, title selection remains open, and a
full current-group playthrough is pending. B01 retains the full-resolution
renderer accepted by the user, with expanded two-chapter input/geometry checks
and no new LCD timing claim. The sections below are chronological history,
including superseded "not implemented" and "not packaged" statements.

Superseded: the Edges (1px/2px) row exists only in the `FFT_EDGE_WIDTH_REVIEW` build
(`config.inc`, set by no Makefile) and `edge-width-check` is gone; kept as the 2026-10-23 record.
**Latest scope —2026-10-23:** perspective is retired to experiments. Both
Gariland scenery widths are now selectable in MODE for the user's actual
test; Orbonne retains its current scenery. See [history/campaign/EDGE_WIDTH.md](../history/campaign/EDGE_WIDTH.md)
for the completed native checks, controls and472686-byte test group. This is
not a final width choice or a claim that all QA reports are closed.

**Title A/B and QA follow-up —2026-10-23:** [history/campaign/QA_TITLE_FOLLOWUP.md](../history/campaign/QA_TITLE_FOLLOWUP.md) records the normal-start memory failure reproduced on private Titanium and the corrected packed path reaching Agrias, plus native Continue/Data2. Academy pan clamping, shortcut99 joining the full Gariland/map route, and the first-frame premature-victory fix are implemented. Serif title/result reveals and1px/2px scenery are marked review candidates. A/B remain isolated; campaign perspective is explicitly still absent and B06/B07 remain open.29 campaign +18 opening/chapel native replays,18 current/A and29 B title cases and split native flow checks pass.

**Package memory check —2026-10-23:** [history/campaign/PACKAGE_CHECK.md](../history/campaign/PACKAGE_CHECK.md) records an isolated Titanium run. Plain archived map/management retained36550bytes under the supervisor; packed stubs reduce that pair to2020bytes. Deployment → battle → map/management twice → battle passes, with repeated returns stable at186980bytes free and the second battle visibly playable. The pre-title candidate group is452879bytes. Title-enabled full packaging/presentation and B06/B07 remain open; no live session or real save was changed.

**Title/three-save candidate —2026-10-23:** see [TITLE.md](TITLE.md). Source PS1 title art, New Game/Continue, shared animated hand and three isolated slots are implemented. Legacy saves are preserved/imported explicitly; overwrite defaults to Return.18 title PC/68000 cases and the88-assertion battle flow on slot2 pass.29 campaign +18 opening/scene replays retain all139 reference PNGs. Requested work order is2(package),1(QA/title),4(core mechanisms). Review images are under `x/qa/title/review-1`; final title packaging/presentation awaits the visual verdict.

**User approval —2026-10-23:** deployment review-11 is accepted, including A's2px arrow with horizontal lower edge. The decision marker is cleared. This closes that visual review; full native campaign packaging/heap/presentation checks and B06/B07 ghost reports remain open.

**Arrow A selected:** the doubled2px contour is now active, with both lower vertices at y87 to make its bottom edge horizontal. Tip/placement/menu remain unchanged. Review-11 supersedes review-10's A/B decision marker. Deployment unit and15 PC/68000 replay checks pass; see CHOICE_MENU.md.

**Arrow A/B pending:** `review_deploy_arrow.py` generates isolated current/A/B builds: A doubles the contour, B reduces height12->10px. Active deployment stays unchanged. Six PC/68000 cases pass; changes stay within the arrow region. Marked `x/qa/flow/review-10/deployment-arrow-ab.png` (planche supprimée le 2026-12-01) supersedes review-9; see CHOICE_MENU.md.

**Placement triangle shape:** review-9 increases the arrow height8->12px, preserving its accepted tip position and making the hollow triangle clearer. Vertices(56,75),(61,86),(84,87). Only its silhouette changes. Review-9 supersedes review-8's decision marker; see CHOICE_MENU.md.

**Placement arrow height:** raised11px from review-7, leaving the tip about2px below the grid; left offset and shape retained. Footer separator is continuous again. Review-8 supersedes review-7's decision marker. See CHOICE_MENU.md.

**Placement arrow offset:** moved30px left following the annotated screenshot, keeping shape/height and hand/menu unchanged. Footer gap/help follow the arrow. Review-7 supersedes review-6's decision markers; see CHOICE_MENU.md.

**Source-photo deployment refinement:** the straight-down indicator was rejected. A long inclined ground-plane wedge now sits below the grid, as in the user photo. The shared animated hand is closer to text; confirmation height33->27px. Existing geometry/stats/placement are unchanged. See [CHOICE_MENU.md](CHOICE_MENU.md). Review-6 PNG and actual-frame GIF supersede review-5; other decisions remain pending. Scoped unit/native checks are recorded there.

**Deployment direction/menu follow-up:** [CHOICE_MENU.md](CHOICE_MENU.md). The orientation indicator now points south, centered below the grid. Start Battle / Return uses the shared tabbed menu and white hand. Layout, frame/rows, selector and wrapping navigation are shared with battle, management and world map; owners retain validation and caches. Review-5 supersedes review-4; other pending visual decisions remain. Campaign/root/opening unit suites pass, including648 walking poses.29 campaign +18 opening/scene +8 deployment PC/68000 replays pass, with all139 preserved reference PNGs byte-identical. Gariland/Orbonne flow retains74+14 assertions and matching saved bytes/payout guards. PC entries build; no live emulator or shipping bundle changes.

User evidence is local in repository-root `fft_bugs/`. This checklist supersedes
the previous management/world-map presentation choices where the new requests
conflict. A rotating job carousel is now explicitly requested. Do not treat the
older static management layout or world-map motifs as approved.

**Latest common UI/placement revision —2026-10-23:** [history/campaign/UNIT_CARD.md](../history/campaign/UNIT_CARD.md).
A shared configurable renderer now serves management/deployment, battle HUD
and Status. Existing pictures remain byte-identical through29 campaign and18
opening/scene native replays. Five deployment replays and88 flow assertions/save
checks pass PC/68000. Placement adds the requested depth0 outline-only5x5 grid,
bottom-left orientation arrow and complete left/right slab rims (white edge,
dark outer keyline on white ground). The marked review-4 placement sheet
supersedes review-3. No full package/hardware update; the new callback requires
matching `ffbm` and core, with context-size validation in the module signature.

**Previous placement revision —2026-10-23:** the user requested no light-gray cells
and thicker slabs. Nondeployable cells are now omitted; eight legal cells remain,
with four-pixel side depth instead of two. Rules, cursor navigation and saves are
unchanged. Deployment tests and five actual68000/PC UI/save replays pass. The
new marked comparison is `x/qa/flow/review-3/new/deployment-slabs-review.png` (planche supprimée le 2026-12-01);
the review-2 placement sheet/GIF markers are cleared, other decisions retained.

**Previous review follow-up —2026-10-23:** Gariland title on black; actual Formation
detail layout shared by deployment; raised white-rimmed tiles and corrected
tile/actor paint order; F1/F5 previous/next, including wrap; trophy icon/name rows
centred together.88 battle-flow checks and10 flow UI/save replays agree PC/68000.
New before/after sheets and actual-key GIF are marked gallery decisions under
`x/qa/flow/review-2/new` (planches supprimées le 2026-12-01), replacing the first flow markers. White-priority edges
have four isolated Gariland comparison views; source depth/masks stay unchanged
and active scenery banks are untouched. See FLOW.md for the outstanding verdict.
Original multi-squad deployment is confirmed: Gariland has one area; event39/
MAP034 has two2-unit groups. Future native maps must preserve distinct grids,
per-group capacity, upper level and unique roster assignments, without cloning
Gariland's grid. Source pyramids/arrows are also cursor/orientation indicators.

**Previous flow batch —2026-10-23:** the user requested V01/S01/S02 and reactivated
V02. All four now have actual runtime candidates; see [FLOW.md](FLOW.md).
The four `x/qa/flow/new/flow-*.png` sheets (planches supprimées le 2026-12-01) were the initial marked gallery decisions
(superseded above).74 Gariland +14 Orbonne native/PC checks
and10 flow-menu input/pixel/state/save replays pass, as do campaign unit tests.
FSV3 preserves FSV2 parties while adding funds and deployment. Approval, complete
new package/heap checks and hardware presentation remain pending. B06/B07 remain
open; these scene changes do not establish a ghost-silhouette fix.
The subsequent regression run passes29 campaign and18 opening/scene native
replays without refreshing historical title references. See FLOW.md for scope.

## Battle regressions

| ID | Report / evidence | Investigation / acceptance |
|---|---|---|
| B01 | F1/F5 flicker / angular reversal | Campaign lacks `FFT_TURN_LOWPOLY_NATIVE` and uses buffer flipping, unlike the reviewed native 160x100 fixed-address presenter. Restore the selected renderer; independently check displayed1/2/3 order, both keys, all views. Historical1.2–1.5s is not a measurement of a changed build. |
| B02 | Lavian: Bronze Helme | FCJ4 stores only12 name characters. Preserve complete source item names, including Bronze Helmet; verify Status and equipment detail. |
| B03 | Move/attack selected tile lacks immediate hidden pattern | `cursor_mask` skips AI and can postpone player masking; selected-tile opacity must use the same depth/dash rule from its first visible frame. Evidence: Move_case_on_hover_is_not_masked_Checkered.png, Select_attack_case_not_masked_checkered.png. User priority: low. |
| B04 | Top-edge actors/diamonds/damage clipped | Camera clamps at scene row 0, preventing headroom. Review safe virtual blank rows; audit copy/cache/patch clipping rather than reading before the scene. Evidence: orbonne_screen_too_short_cant_see_on_top.png. |
| B05 | Wait direction arrows90degrees off | Arrow selection still uses the historical unreflected projection. Validate arrow direction, sprite facing and left/right input in all 16 facing/view combinations. Evidence: wait_arrows_wrong_orientation.png. |
| B06 | Old silhouette after knockback | Reproduce Throw Stone, Dash and critical attack, including recoil, final position, covers and cache reuse. A screenshot alone does not establish which cache is stale. Evidence: bug_throw_stone_elle_recule_et_ensuite_son_mask_reste_ancienne_case.png. |
| B07 | Misplaced/hidden Delita and active actor -- very likely B16 (2026-12-03: the last attacker and target were never drawn between actions; the guard `units-drawn` now holds it) | Check B06 plus terrain cover, intentionally highlighted target, draw order and grayscale presentation history across all views. Evidence: masked_weird*.png. Keep unresolved until reproduced or native capture demonstrates the fix. |
| B09 | ~~Orbonne's battle dies: `Error: Protected memory` at the first AI turn~~ **FIXED 2026-12-03** (Titanium + HW3Patch) | A flight recorder in the battle program gave the last events before the fault: `band_reserve FAILED` then `band_get (buf NULL)`, inside `scene_rows()`, on the first frame the reach rings are dropped -- the first AI move of the battle. **The banded colour cache (`FFT_BAND_SLOTS` x `BAND_BYTES` = 5,632 bytes) is allocated lazily and was counted nowhere in `BATTLE_RAM_BYTES`**, so the "need N KB, free N KB" guard let Orbonne start with 2,524 bytes free; the `malloc` then failed and `lzsa1_asm` decompressed into address 0 -- the 68000 vectors. `unpack_view()` had the only guard; `scene_rows()` and `unpack_colours()` called `band_get()` unguarded. Fix (`fft.c`): the cache halves down to what is free (Orbonne runs on two slots, heap block 2,818 seen on hardware), `band_get()` returns `RT_NULL` instead of writing, its two readers keep their rows, and one slot is counted in the RAM guard. Verified on the Titanium: the shipping build played eight full rounds of Orbonne to a DEFEAT end screen, Night Sword cast and all. The effect layer was never involved (an empty `ffex` crashed identically). |
| B10 | Combat effects draw nothing at Orbonne, while Gariland draws them -- CLOSED 2026-12-03 | **Cause: the nav buffer is pool block 1, and it is sized by the MAP.** A bank's second part is unpacked into the pathfinding buffer (`fx_baked.inc`, `fx_pool_block(1)` -> `navbuf`/`nav_capacity`), and `nav_reserve` gives the loaded map exactly `MAP_N * 20` bytes: Gariland's 150 nodes make 3,000, Orbonne's 140 make **2,800**. Stasis Sword's second part is **2,841** raw, so `fx_bank_borrow` took its `raw > cap` exit, set `fxb_frames = 0` and stood the bank down -- while the wash had already been scheduled from the header. Hence the exact symptom: the map dims, the damage lands, no picture is ever drawn. The heap listing said so from the start (`nav 2,802`); 3,000 is also what `campaign/Makefile`'s `FX_POOL := 9512,3000` promises the exporter, so the contract was simply not guaranteed. **Why nothing caught it**: only the TI package defines `FFT_FX_BANKS`, and the PC's `fx_pool_block` hands back a static `pc1[3000]` instead of the live buffer, so no PC check exercises a two-part bank. **Fix**: `NAV_FLOOR` (`fft.c`), a floor of 3,000 bytes on `nav_reserve` and on `NAV_ENVELOPE` whenever `FFT_FX_BANKS` is compiled in -- 200 bytes on a map smaller than Gariland's, nothing on Gariland. **Proof**: the same TI binary filmed under `ti-cycles` at Orbonne (`--arg 101`, the cast driven from the DEBUG page), before: the map darkens and nothing is drawn; after: the pale column descends and spreads, frame by frame, as at Gariland. Two banks were over the Orbonne ceiling, `ffe163` (2,841) and `ffe164` (2,923). **Confirmed on the calculator** (Titanium + HW3Patch, the shipping packages installed, `fftbat(101)`): the Orbonne battle heap now carries `nav 3002` where it carried `2802`, the battle starts, and Stasis Sword cast from the DEBUG page plays the pale column descending and spreading over the cathedral before the damage (-54 HP), EXP+9, JP+10. |
| B11 | Orbonne, after a combat effect: Ramza could only move to 2-3 tiles, a monastery roof tile was in every unit's reach (everyone hid behind the monastery), Ramza had no tile left after moving there, the AI stalled, Ramza and Lavian vanished -- FIXED 2026-12-03 | **Cause: a bank's second part is unpacked into `navbuf` (pool block 1, `fx_baked.inc`), and `navbuf` holds the terrain graph** (`W->eg`, `W->via`, `nav_reserve`). Nothing told the movement code: `W->edge_sig` and `W->ej` still named the graph, `edges()` and `movement_poll()` skipped the rebuild (every Orbonne unit has Jump 3, so the key never changed), and every reach after the wash spread over the effect's bytes. Reproduced on the PC with the graph overwritten by hand: Ramza 35 tiles -> 2 (cells 86, 90), and the guest at cell 85 25 -> 2 with the same cell 90. B10's fix made it visible at Orbonne: the banks drew there from that build on. **Fix**: `fx_bank_borrow` forgets the graph (`ej = 255`, `edge_sig = 0`, `edge_phase = 0`) the moment it unpacks into block 1; the AI rebuilds it in slices, the player's Move at its opening. **Why nothing caught it**: the PC's block 1 was a static `pc1[3000]`, not `navbuf`. It is `navbuf` now, and `make fx-navbuf-test` builds the PC with banks, casts every indexed effect at Orbonne from the DEBUG page and compares Ramza's reach after each wash that wrote into `navbuf` with a graph built from scratch: 4 effects (0x09B, 0x09C, 0x09D, 0x0A5); without the fix Ramza reaches 2-7 tiles instead of 35. **The rebuild's cost** (measured with `ti-cycles` on the 68000 battle, Orbonne): the whole graph is 2,661,048 cycles, more than seven frames, and paid at once it made Ramza's Move after Gafgarion's Night Sword one 3,034k frame (the user saw the tiles appear about a second late). It is now rebuilt in `movement_poll` slices (~38k each, 70 for Orbonne) from the action's tail on (`M_ACT` once the pool is back) and over the turn menu's idle frames; a plain unit with the same jump carries on another unit's slices, and `movement_ready` finishes a rebuild in progress instead of starting over. On the PC built with banks, for all four effects, the graph is whole 16 frames after the menu comes back. |
| B12 | [F2]/[F4] did nothing; [CATALOG] and [MODE] opened the settings instead of the turn order and the over-scenery tiles -- FIXED 2026-12-03 | [F2]/[F4] were read only by the cursor branch, never from the turn menu, where a player's turn spends most of its time; they now look around (as [ESC]) and step to the unit in the same frame. [CATALOG]/[MODE] -> settings is the campaign's mapping since 2026-10-24 (`history/CONFIGURATION.md`; tiles over the scenery is a settings row, the turn order is [APPS]); README.md's Controls table still described the tech demo and was corrected. `make battle-keys-test`. |
| B13 | Gafgarion's Night Sword drawn the first time only -- FIXED 2026-12-03 | `fx_bank_return` cleared `fxb_parts`, which describes the effect FILE; `fx_baked_for` does not reopen the file while the same ability comes back (`fxb_resolved`, `fxb_for`), so the next cast found no part to borrow and drew nothing until another ability was resolved in between. Reproduced on the PC built with banks: three Night Swords in a row borrowed 73, 0, 0 frames; after the fix 73, 73, 73. `fxb_bank` alone says the pictures are there. |
| B14 | An area cast with a per-victim effect never ended (Stasis Sword on two knights: the battle stood still in `M_ACT`) -- FIXED 2026-12-03 | `fx_parade_next` rewinds the clock to ACT_WIND for each further victim, the clock passes ACT_HIT again, and `attack_step` calls `fx_parade_arm` there: re-armed, the parade took the victim on screen as its new home and presented the other one again, forever (traced: home 2, 1, 2, 1...). HP were not applied twice. `fx_parade_arm` now returns while a parade runs (`batch_prepare` zeroes it per cast). `check_fx_parade.c` passes the clock through ACT_HIT after each rewind; without the fix it fails. Not specific to the DEBUG page: any AI casting such an ability on two units stalls the battle. |
| B15 | The place name ("Orbonne Monastery") was cut off after its reveal; the user asked for a left-to-right wipe out, like the reveal -- DONE 2026-12-03, to be reviewed | `campaign/scene.c` `title_erase`: from clock 120 a front sweeps left to right at 6 px a frame, light grey, dark grey, then black (the reveal's three steps in reverse), and the title leaves at 150 as before; [2nd]/[ENTER] from 110 starts the wipe instead of cutting. `test_scene.c` follows. There was never a wipe in the history (`git log -S draw_title`). |
| B16 | Units invisible in battle: Ramza at Gafgarion's first turn (back on his own turn), then the last attacker and target (Ramza and Lavian after Ramza's attack) -- FIXED 2026-12-03 | **Cause (`fft.c`, the unit pass): with `FFT_FX_KEEP` the pass left out `FX_KEEP_LIVE` units -- `st.atk` and `st.tgt` -- on EVERY frame**, expecting `fx_keep_draw` to draw them, and that only runs during an action. Between actions the last attacker and target were never drawn; at the battle's start both are 0, Ramza. **How it was found** (skill `fft-debug`): the 22-11 build drew him (user), PC and 68000 films matched each other -- but were built WITHOUT the effect flags, so they ran other code; TiEmu reproduced by script and read by RAM (`fftwork.py`): ten units with a composed blit cache, Ramza with none and his pose slot pointing at another unit's frame, i.e. never reaching the drawing. The PC probe rebuilt with the shipping flags showed it at once. **Fix**: the pass skips those units only when `fx_keep_wants() && !fx_tall()`, the very test under which `fx_keep_draw` draws them. **Guard**: `make units-drawn-test` (`check_units_drawn.c`, shipping flags, PC-only counters in `fft.c`): Orbonne from the story start and from its door, both sides on Auto-battle, 16,340 frames, every unit on screen must reach `draw_unit_covered` unless the frame serves a kept picture or a cut-away. Without the fix: 16,038 failures. Confirmed in TiEmu: Ramza drawn at the door on Gafgarion's turn, his blit cache valid. The BATTLE START white silhouettes are `unit_flash`, by design. |
| B17 | "Walking is slower" -- FIXED 2026-12-04: a walk keeps real time on the calculator | MEASURED first (ti3ds-pc, datasheet cycles, shipped packages): WALK ~20-25 fps against FFT's 32 asked, the same in the 2026-11-22 build -- neither the effects nor the LZSA1 bands. PROFILED (`make walk-prof`, ti3ds-pc's new per-address profiler + the linker's symbol dump): ~406k cycles of work a frame, and the grayscale sync (`GrayWaitNSwitches`, a switch every 3 ticks of 256 Hz) makes a frame 9 ticks or 12: 19 frames of 9, 4 of 12, 4 of 15 in one walk; the slow ones are the frames where the camera follows (`copy_view`, ~100k). FIXED: (1) the runtime runs a late frame's update without its picture while FFT is in `M_WALK` (`rt_catch_up`), so the walk lasts FFT's time whatever drawing costs: the same walk 1.35 s -> 1.05 s, 32.7 updates a second in real-check (32 asked); (2) cheaper frames: the kept scene copied by ExtGraph's `FastCopyScreen160to240_R` (40k -> 22k), the present copy only the 20 visible bytes of a row (37k -> 25-29k). Dropping the sync would add ~3 fps but can tear: kept. Guarded by `make real-check` (a walk under 29 updates a second fails). Not done: AI turns and effects still draw at ~22 fps (`ti3ds_baseline.json`); the heap's lowest largest free block went 422 -> 298 bytes over two minutes (floor 256). |
| B18 | Rotation: units put behind, then in front, with a wrong projection (reported many times) -- FIXED, confirmed by the user 2026-12-04 on `campaign/x/rotation_ramza.gif`. Left as a known minor point, accepted: during the low-poly turn itself units are drawn normally, never as white silhouettes | Filmed on the shipped packages (ti3ds-pc, F5 at Ramza's first menu): the low-poly turn (`draw_turn`, MOD_TURN) draws every unit on top, "no occlusion while turning"; when the view settles, covers are computed once (4 frames after the switch, then stable) and the units at the door become white silhouettes behind the monastery. PC probe `rot.c`: on all 8 turns the first frame's covers equal fresh ones, with 4 or 2 band slots -- no stale cover. A quarter turn lasts ~75 emulated frames (1.25 s) with datasheet cycles in BOTH the current and the 2026-11-22 builds: three turn frames, each unpacking the next view. Review picture: `campaign/x/rotation_review.png`; GIF of four quarter turns (shipped build, real-TI cycles, 12 s to record on ti3ds-pc): `campaign/x/rotation_ramza.gif`. Guarded by `make rotation-covers-test` (in `make guard`). |
| B19 | Stasis Sword's ice fell on its caster (Agrias) instead of the target -- display only, FIXED 2026-12-04 | `batch_prepare` starts an area cast's action on the caster (`act_start(a,a)`) and `batch_commit` only walks `st.tgt` over the victims at `ACT_HIT`, after the first wash, which plays before it. The drawing (`fx_play`), the light (`fx_schedule`) and the effect camera (`camera_target.inc`) read `st.tgt`: the first presentation was drawn, lit and framed on the caster; the parade's further victims were right. Traced on the PC (Orbonne, DEBUG cast of 0x09b: `tgt 0` for the 33 wash ticks, then `tgt 2` at the commit). **Fix**: `fx_victim()` (`area_impact_rules.inc`): before the commit, the victim the commit will leave in `st.tgt` -- the last of the mask, the parade's home, so the order is unchanged. Damage was always right. Cost: 92 bytes of resident code, so 92 of heap (largest free block 382 -> 290 on `real-check`; inlined it was 140 and failed the 256 floor). `check_fx_parade.c` fails without it. |
| B08 | Missing scenery black/white edges | Existing generators contain offline ledge contours for both maps; audit shipping banks against those generators. Distinguish map structural edges from actor outlines. Restore reviewed edges, no invented terrain geometry. |

## Victory and scene sequence

| ID | Request | Acceptance |
|---|---|---|
| V01 | Original-style three victory screens — **runtime candidate ready** | Scenery-backed congratulations, bonus money, then live war trophies with source item icons. Native/PC rewards and confirmation/save paths agree. **No such screens after Orbonne**. Visual/package review pending; see FLOW.md. |
| V02 | After-victory map staging — **reactivated by user, candidate ready** | At cutscene entry hide enemies/bodies/crystals/chests, preserve battle/reward data, face surviving allies toward the scene and keep bystanders still; KO allies remain KO. Existing Orbonne choreography retained. Actual-renderer review and packaging remain pending; see FLOW.md. |
| S01 | Source cinematic order | White Orbonne title → chapel scene → fade → outside/dialogue → battle → Orbonne aftermath → dark Academy narration → ChapterI title → location title → normal Academy dialogue → fade → deployment → Gariland title → map/dialogue → battle → dialogue → victory screens → world map. Evidence: military_1..4.png, gariland_presenation_title.png. |
| S02 | Missing deployment — **runtime candidate ready** | `fftdep(200)` now precedes Gariland: five of seven, source legal tiles and automatic mandatory Ramza, explicit confirmation/save, selected battle positions and reserves preserved. Visual/package review pending. Evidence: miss_placement_screen_right_after_orbonne_victory.png; see FLOW.md. |

## World map

| ID | Request | Acceptance |
|---|---|---|
| W01 | Alternative map designs | Present same-scaleA/B/C proposals before replacing scenery. Current motifs are rejected. |
| W02 | Animated Ramza | Ordinary idle/walk poses from the source, current position preserved; management remains neutral/still. |
| W03 | Circular locations | Replace square markers with readable circles, distinct town/battle states. |
| W04 | Main menu | Source-style Move / Formation / Brave Story / Tutorial / Data / Option menu, fitted to160x100. Unsupported entries need an honest defined behavior. Evidence: map_miss_main_menu.png. |
| W05 | Free hand with magnetic location selection | Source behavior is the user's recollection: verify locally. Move hand freely, attract near visible nodes, confirm explicitly before travel/interaction. Never start travel on hover. |

## Management

| ID | Request | Acceptance |
|---|---|---|
| M01 | Neutral standing poses | Current generator extracts SHP frame9. Identify the actual neutral source pose; do not substitute a walking extreme. |
| M02 | Compact Formation/Status title bar | Recover space while retaining readable title and fitted margins. |
| M03 | Five-column roster, diamond selector, details | Remove per-cell level labels/hand, show five characters across, selected portrait/name/HP/MP/details as in managemnt_home.png; support dense rosters and last page. |
| M04 | Rotating job carousel / discovery | Review managemnt_jobs.png adaptation. Hide undiscovered jobs; Source rule found: show jobs unlocked by another party member in gray; hide jobs locked for everyone. Existing unlock eligibility is not proof of discovery. Unknown jobs must not leak names. |

## Review and completion boundary

Every changed picture needs a same-view before/after or alternative preview,
marked `ti-view --decision`. Keep review artifacts under ignored `campaign/x/qa`.
No replacement of the user's live TiEmu or shipping bundle until review. Native
memory correctness and logical checks precede any hardware presentation test.
No whole-core completion claim follows from these QA fixes: history/campaign/CORE_STATUS.md still
tracks the missing rule families, capacity and ChapterI content.

## First candidate batch

Source corrections, not yet repackaged or launched into the user's session:

- B01: native 160x100 terrain turns are enabled in the campaign, with live height
  contours. The native wrapper selects the existing fixed-address copy presenter
  used by the previous ordered-frame control. 40 actual68000/PC source, three-angle
  and destination pictures agree for both keys/all views (`A3E5393D`). The new
  campaign presenter still needs an isolated LCD capture to establish displayed
  order and elapsed duration; the review GIF uses an illustrative PC cadence.
- B02: FCJ5 expands only the shared Item record 26→30 bytes, retaining all source
  names (longest 15 characters) in 17-byte fields. Both chapters/management reject
  incompatible FCJ4 banks. 256 item names match the disc; native catalogue hash
  `164ABDB3`. Archive data grows 1024 bytes, to 39,610 bytes. No save layout changes.
- B03: cursor masks are mandatory from the first frame for player and AI,
  regardless of optional budget. Aiming highlights retain terrain cover when
  redrawn over other units. 15,902 native/PC checks include an independent
  per-pixel oracle, 16 sprite-facing/Wait-arrow pairs and fresh post-knockback covers
  through view changes; screen digest `BBAA1186`. The cursor comparison explicitly
  recreates the old full-marker fallback on the same tile, rather than claiming
  a second live-emulator capture.
- B04: up to 39 virtual blank top rows permit camera headroom. Copying clips to
  actual source row 0 and clears the padded rows; the screen cache and patches
  continue to agree. No larger scene/framebuffer allocation is introduced.
- B05: arrow selection reflects screenX just like the source camera; sprite
  facings and independently projected world directions agree in all 16 cases.
- B06/B07: tested knockbacks do not reproduce a stale cover or feet cache.
  These reports remain open. Target highlighting now preserves terrain masking,
  but that alone does not establish the cause of persistent shifted silhouettes.
- B08: confirmed Gariland packaging regression: `campaign_assets.py` mirrored the
  old unstyled root views. `campaign_scenery.py` restores the already selected
  contrast/edge colour planes, verifies original depth/mask bytes before the shared
  reflection/crop, and the Makefile makes them real bank prerequisites. All 27
  campaign replays pass with the restored colours. Orbonne already had contours.

The shared engine's unit suite, 27 campaign  + 12 opening + 6 scene native replays
pass. The extended PC QA harness also passes ASan/UBSan (excluding established
fixed-point shift idioms), including all 39-row camera padding and cursor fixtures.
No regression references were refreshed. Full program TTPack margin, live heap
and changed presentation costs must be checked after the visual verdict; older
size/timing figures are historical, not current measurements.

Isolated design candidates from `tools/qa_designs.py` / `preview_management.c`:

- `x/qa/map-designs-review.png`: three same-scale maps with circles, a menu layout
  and a free-hand example; `map-ramza-review.gif` shows source idle poses. Free
  movement, magnetism and menu commands are not implemented by these pictures.
- `x/qa/management-review.png`: neutral SHP 11 instead of walking extreme 9,
  five-column roster/diamond/selected portrait and 7 px Formation/Status titles.
  `carousel-review.gif` illustrates rotation/selection. Discovery gray previews
  remain provisional until the original discovery rule is observed. Shipping
  management code/banks are unchanged.
- `x/qa/victory-review.png`: three scenery-backed title/reward layout sketches,
  with source-reference example amounts explicitly labelled outside the LCD.
  No reward calculation or scene sequencing is changed by the mockups.
- `x/qa/battle-review.png`, `rotation-review.gif`, `scenery-review.png`: concrete
  candidate corrections and same-view controls. Derived artwork stays ignored.

S01/S02 (cinematic order, titles and real deployment) remain implementation work;
V02 remains explicitly deferred. The current 33-variable FCJ4 group and the user's
running TiEmu have not been replaced. Rebuild a complete matching FCJ5 group after
review; never send new individual catalogue/module banks into that old session.


## User verdict and second candidate batch

The user approved battle/scenery/rotation pictures, animated map Ramza, selected
world texture **C** (source relief and old lettering), and the three victory layouts.
Requested refinements: a hollow floor diamond around the selected actor's feet,
HP/MP bars like battle, a better level position, outlined roads and source trophy
icons. There must be **no rewards sequence after Orbonne**. The new refinements
remain a visual review; the subsequent clarification removes the carousel diamond while retaining
and thickening the Formation floor diamond. See the third batch below.

- B03/B04 remain active fixes, not deferred reports. In addition to39 virtual top
  rows and mandatory first-frame terrain dashes, long-range action framing now
  preserves both bodies' headroom when they fit and prioritizes the target when
  they cannot. `action-headroom-review.png` shows the same injected Orbonne view
  before/after the midpoint-framing correction. This extra framing picture is new.
- B06/B07: `check_qa_motion.c` primes feet, terrain covers and the scenery cache
  **before** the knockback. It checks every impact/recoil phase for weapon,
  Dash and Throw Stone across all four source views, including a one-decode
  animation budget.5724 checks agree PC/68000, screen hash `A22F5484`; ASan/UBSan
  passes. These fixtures still do not reproduce persistent ghosts. Do not claim
  the presentation-layer fix cures those user screenshots without an LCD check.
- M01/M02/M03/M04 candidates now use actual `manage.c` behavior: neutralSHP11
  banks (unchanged bank size), five columns with dense16-member navigation,
  selected portrait/details, compact7px titles, HP/MP bars and level beside name,
  floor diamond and a controllable animated job wheel. Confirmation changes the
  selected job and saves it. Discovery matches local reference
  `world_job_build_unit_list(mode2)` / `world_job_is_locked_for_all_units`: jobs
  known by another roster member appear gray, jobs unknown to everyone are absent;
  gender restrictions still apply. The preview sets up a second-unit discovery
  solely to demonstrate gray entries; it does not modify the campaign save.
- W01/W02/W03/W04/W05 candidates use FWM2:51,416 bytes versus19,616 previous
  bytes (+31,800). Of these,47,616 are the exact two source texture planes and
  1,248 the eight Ramza poses. The texture is read directly in archive; no complete
  decoded world-map heap block, tile merging or lettering loss. Circular nodes,
  free-held hand movement, a12px magnetic radius on release and explicit ENTER
  before travel/interaction are implemented. The source feel is an adaptation;
  precise original cursor timing/magnetism has not been measured. ALPHA/DIAMOND
  opens the source-style menu; Formation and Data/save work. Brave Story, Tutorial
  and Option are visibly unavailable. Outlined roads now use the actual candidate renderer; all five map PC/68000 replays pass again.
- V01: `victory-icons-review.png` adds the real Mythril Knife/Phoenix Down icons,
  outlined for the dark scenery. It remains a layout sketch with example rewards,
  not implemented result accounting. Do not show it after Orbonne.

`manage-test` checks discovery, payment/equipment/save rules and16-member paging.
`map-test` checks free movement, no travel on hover, magnetism, committed travel,
arrival, Formation and location persistence.13 menu/map PC/68000 replays pass, plus three moving/settled job-wheel pictures. Dense paging also restores the visible page after switching units in Status.
Battle QA remains15902 checks (`BBAA1186`) and40 turn frames (`A3E5393D`).
Current package/heap/presentation timings are still unmeasured, and the live
FCJ4 group/TiEmu have not been touched.

### Source checks for the remaining scene/deployment/reward work

`tools/qa_source_audit.py DISC.cue campaign/x/mandalia/gariland-deployment.state`
reads the original ATTACK overlay without inputs. It confirms Gariland event9,
MAP022, ENTD0x184, squad256, bitmap0x00c61086, center(5,12), **five** player slots
and **seven** initial roster recruits. The existing fixed selection must not be
mistaken for the complete roster. Implement roster creation before deployment,
legal placements and reserve preservation together; never discard two recruits
to fit a fixed battle fixture. The source result routine reads current present
units' trophy/money fields, not the native demo's picked chest list. The audit
exports initial reward inputs but deliberately does not claim they are final
awards. Money persistence, real deployment, source cinematic order/titles and
Gariland pre/post-battle dialogue remain implementation work. V02 remains the
previous explicitly deferred request.


## Third candidate batch —2026-10-23

The user clarified Change Job: **no carousel diamond**; the front/central choice
already identifies selection. Formation keeps its floor diamond, with twice the
stroke thickness, and removes the gray floor lines under each roster actor.
The world-map command menu now follows the combat command panel (raised black
label, light-gray framed body), with its glove outside the text columns; the map
cursor glove is hidden while that menu is open. Routes have a two-pixel white
clearance. `x/qa/review-3/new` contains actual-renderer same-view comparisons and
new contrastA/B proposals. None of these is a new shipping-package launch.

### Compression without changing approved pixels

The active source-texture bank is **FWM3,33,218bytes** versus FWM2's51,416:
**18,198bytes /35.4% saved**. The full43-node/48-route map, metadata and animated
Ramza remain present. Comparison variants: strong contrast30,906bytes; light
paper32,316bytes. Both are pending visual selection; the active data remains
source contrast. Do not use a changed quantizer as evidence of lossless savings.

- Texture: independent8-row ZX0 streams, with a16-slot strip cache. This uses
  15,872 decoded bytes, not a47,616-byte whole map. Five shared neutral/walk poses
  reproduce the eight original idle steps byte-for-byte: the sprite section
  shrinks from1248 to519 archived bytes (including the pose sequence).
- Total map cache/sprite heap:16,652bytes. Map and battle are separate programs;
  this is still a real additional allocation versus FWM2's direct archive reads.
- Existing verified `zx0_asm` is used on TI; no new assembly. Every native map
  build/check now links `lib/unpack68k.s`. FWM2 banks are rejected by the new reader;
  do not mix banks into the user's old live group.
- Exact8x8 tile dedup found2661 distinct tiles out of2976; compressed atlas plus
  cell indices costs31,400bytes before other metadata.16x16 gives733/744 tiles
  and28,436 packed bytes, only68 fewer than one compressed full bitmap, with
  cell indirection/full-atlas decoding. The chosen small-strip representation
  prioritizes bounded decoded storage and scroll locality. ZX0 reuses identical
  portions of related patterns without replacing slightly different pixels.
- `make world-storage-check` compares every visible byte in240 camera windows,
  all bit shifts, all map edges, forward/reverse cache eviction and eight idle
  poses: **248 checks, hashE65DF071, PC/68000 equal**. The reference comes from the
  uncompressed source picture. This is not a full live-calculator budget claim.

Background-only performance (MC68000 datasheet timings, no grayscale/interrupts):
the former byte-copy loop averaged477,482 cycles for a warm viewport, peak576,482.
Reusing battle's word/long copy shifts reduces this to98,322 average /112,140 peak,
with all248 source-pixel/cache checks unchanged. Calls including cache misses peak
at792,030 cycles when jumping to uncached areas. These are isolated texture-copy
measurements; new road/menu rendering and the complete native map still need their
full-frame budget audit after visual review. No new assembly was written.

### Cursor reactivity checked through actual updates

`check_cursor_frames.c` exercises **32** first-visible-frame transitions: four
views × Move/Attack/Throw Stone/Charge × player/AI. Player cases send the real
arrow input through `game_update`; AI cases advance the ordinary cursor-glide
state. Reach artwork is already present and the former cursor/mask are cached.
The first new rendered frame is compared to an independent depth/pattern oracle,
then checked again after eight updates. **1088 PC/68000 checks, hash81047F76**,
pass. This proves immediate framebuffer masking, not the elapsed response of the
old TiEmu session. Battle sources were not changed further by this follow-up;
the existing mandatory-mask fix is the code under test. Persistent actor ghosts
remain a separate open report.

### Honest image dates

The old all-in-one review script rewrote historical sheets/GIFs and made their
file modification dates look new even when the picture was identical. This
follow-up uses `qa_refinements.py` with versioned output and temporary native
captures. `review_files.py` publishes only changed bytes; `check.py` and
`check_qa.py` also avoid rewriting identical test captures. The historical broad
`qa_designs.py` regeneration now requires explicit `--all`. Dates are not forged
or used for gallery priority. A repeat of the new review retained exact bytes
and nanosecond modification times on **247 existing images**. A changed picture
still gets its real new modification time. Gallery decision markers remain
separate from image timestamps. The listing now explicitly says "Fichier modifié
le" with a full day/month/year and time; previously the clock alone could make an
old capture look like today's. The listing version refreshes already-open clients
without touching any capture date or decision priority.

Current checks additionally pass management/map rules,15 menu/map PC/68000
replays and3 moving-carousel pictures. New decisions supersede the earlier
management/map/carousel markers; unseen victory-icons/headroom/scroll-indicator
reviews stay pending. Source cinematic order, true pre-Gariland roster/deployment,
real reward accounting and the whole-core scope remain as recorded above.

## Fourth candidate batch —2026-10-23

User verdict: retain **the same source texture with stronger road contours**.
The strong/light contrast alternatives are superseded. Remove the remaining
gray floor bars from Change Job; its diamond stays absent. `make manage-test`
passes after removing that single draw call. New still/animation comparisons
are under `x/qa/review-4/new` and replace the former carousel review.

The user requested more world-map context from Gariland: the road north of
Mandalia otherwise reaches the top edge. Source coordinates confirm Gariland
(131,174), Mandalia(89,163), Igros(75,125). With the camera centered on Gariland,
Igros's marker center is at screenY1, cutting its top half. Isolated75% and67%
offline-scaled FWM3 candidates put that center atY13/Y17. The same road contour,
circular marker size, font and command/cursor renderer stay readable in LCD
pixels. The source palette is unchanged; nearest resampling changes spatial
detail and therefore requires a new visual verdict.

`tools/world_zoom_review.py` decodes the existing bank, reduces the texture,
locations and all route points with one scale convention, and reduces the same
five existing idle frames around their(8,22) feet anchor. It restores a one-pixel
white rim after reduction, preserves all eight pose indices, and pads the small
poses to the existing16x26 bank layout. No new sprite rip, runtime scaling, new
assembly, format migration or shipping asset replacement. Candidate banks are
21,622bytes at75% and18,066bytes at67%; these are preview files, not a package or
native cycle/heap claim.75% is recommended for readability, pending user review.

The comparison has two explicitly labeled rows: current campaign locations,
then a **context-only** fixture additionally showing Igros and its northbound
road. Igros is not unlocked by the active campaign or written to the save.
The actual C renderer supplies every image; `map-zoom-native.png` also gives
the160x100 pictures at native size, and `ramza-zoom-review.gif` compares the
reduced existing idle animation. GIF cadence is a review cadence, not measured
calculator FPS. Original bank/save/live TiEmu stay unchanged. Zoom integration,
native checks and benchmarks wait for the user's visual selection.
Repeated generation preserved exact bytes and nanosecond modification dates of
all312 existing QA images. The gallery lists the new comparisons with decision
markers; the previous contrast/road/carousel decisions have been cleared.

## Selected67% integration —2026-10-23

User verdict: **"go67"**. `world_assets.py` now defaults to2/3 offline scale for
texture, every source location/route point and the same existing idle poses.
The production bank is **18,066bytes**, byte-for-byte identical to the selected
review-4/67 candidate. Gariland's actual PC picture is pixel-identical to its
approved preview. Source contrast and the stronger road contour stay selected;
no runtime scaling, new sprite rip or new assembly. Igros's extra visibility
exists only in comparison/test fixtures, not in campaign progression.

The map is336x256 (padded as before). Strip/sprite heap falls from16,652 to
11,532bytes; the bank falls from33,218 to18,066bytes, or64.9% below the original
51,416-byte FWM2. This reduction includes the approved spatial resampling; only
ZX0 packing is lossless relative to that selected image.

Full-frame profiling exposed the repeated immediate-mode roads/markers as
unnecessary work. They now paint once into a decoded strip, before the ordinary
background copy. This uses the existing strip allocation plus a43-byte visibility
table and small cache-state fields. Story flags are fixed during the map module;
arrival recomputes visibility and preserves strips when that set is unchanged.
An unchanged already-shown destination no longer causes a full cache rebuild.

Validation:

- World navigation/arrival/menu/save unit tests pass.
- **696 PC/68000 checks**, hashDA3A7C1C, zero failures:432 raw viewport comparisons
  (all16 word shifts, edges and cache eviction),8 idle poses, and256 cold/warm
  decorated viewport comparisons against the retained original line/marker
  renderer. The latter cover128 views with current progression and an isolated
  all43-location/48-route fixture. Every visible byte is compared directly;
  the aggregate hash alone is not the pixel oracle. ASan/UBSan also passes.
- **7 map replays** match PC/68000 screens, state and final save. Their7 pictures
  are pixel-identical before/after decoration caching. No reference was refreshed.
- Native map program/archive rebuilt separately. No new hardware code; no keys,
  restart, individual bank transfer, complete group rebuild or push.

Full-map MC68000 datasheet CPU evidence, in `x/world-storage/*native.log`:

| Case | Update average / peak | Render average / peak |
|---|---:|---:|
| Before decoration cache,120 idle frames |440 /440|470,237 /464,742|
| Cached,120 idle frames (includes entry)|440 /440|190,977 /177,586|
| Gariland-Mandalia trip,428 updates|2,907 /53,334|109,297 /207,992|
| Free pan through map limits,624 frames|52,298 /52,850|145,021 /415,666|

The runner's peak excludes the initial warm-up; its average includes it. A
separate one-frame entry measures **1,808,576 render cycles** (about151ms CPU at
12MHz), total boot/check wrapper2,354,654 cycles. Free-pan strip-cache misses
still produce isolated frames above the360k target. These are complete map
render/update zones, but exclude grayscale, interrupt/presentation waits and
real Flash/LCD effects. No claim of measured calculator FPS or a universal30fps
frame budget. The live oldFCJ4 campaign group remains untouched. Remaining
visual decisions and full native campaign packaging are independent of this
approved map integration.

## P0.1 QA pass -- 2026-12-04 (STUDIO_PLAN.md)

Every suite of the campaign and the opening, run on main `60d8a20` plus this branch, in
the worktree. Guard, real-check, test-states and tiemu-vs-ti3ds had passed the same morning
(card a260b0f). The game itself showed no failure; the failures were the check harnesses.

| Suite | Result | Cause / fix |
|---|---|---|
| campaign `make test` (all unit tests) | pass | |
| `common-check`, `charge-check`, `world-storage-check` | **failed, fixed** | `ld-tigcc` cuts the `-o` path at its FIRST dot: under `.claude/worktrees/...` (or `../x/...`) the program is written as `/home/.../ti/.89z`, the requested file never appears and `ti-cc` still exits 0. The checks then ran ti-cycles on a missing file. `tools/bin/ti-cc` now links such a path as NAME in a dot-free temporary folder and moves the outputs; all three pass (catalogue B9686645, charge 276A2090, storage 03DDD563). Any check run from a worktree before this fix may have read a stale binary. |
| `packages-check` | **failed, fixed** | the PC harness cached at most 64 variables; core + chapter are 77 since the effect banks, so the preflight saw files "missing" and 64 of 1193 checks failed. Cache raised to 128: 1193 checks, PC/sanitizers/68000 agree (76DB6DB6). |
| `chapter2-packages handoff-check` | pass | |
| `pilot-e2e-check` | pass | run on `x/build-packages` (`PILOT_PACKAGE_DIR`): the default `x/core-abi99-1125` exists only in the main checkout. New Game / scenes / deployment / results / world Save / Continue / defeat / retry, PC and sanitizers. |
| `save-transfer-check` | pass | seeded from that run's save (`SAVE_TRANSFER_FLAGS=--seed x/pilot-e2e/latest/...`). |
| `qa-check` | **open** | `check_qa.c` calls `depth_byte()` (PC-only since the ragged depth rows) and `wait_arrow()` in its 68000 build: the harness predates both changes. |
| opening `make check` | **open, 3 items** | (1) `visual_checks.c:45` calls `PAN_MAKE` with one argument, the macro takes two: stale test. (2) `make cycles`: `HeapAvail` unresolved in the opening's RT_CYCLES build (`fft.c:8189`), needs the bench stub. (3) `regressions.c:31`: the delayed Charge replacement-occupant case expects damage from ONE `attack_step` at ACT_HIT; the action now runs through context phases. Campaign `charge-check` (48 original cases) passes on the same code, so a stale assumption is likely -- not yet proven. |
| golden (`tools/golden.py check`) after every rebuild above | 230/230 identical | the generated data did not move. |

Open `QA.md` items above (B01-B08, V/S/W/M rows) still carry their candidate state; this
pass did not re-review them on screen.
