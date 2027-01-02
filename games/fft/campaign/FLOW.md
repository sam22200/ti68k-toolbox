# Campaign flow candidates: V01, S01, S02, V02

**Source-photo deployment refinement:** the straight-down indicator was rejected. A long inclined ground-plane wedge now sits below the grid, as in the user photo. The shared animated hand is closer to text; confirmation height33->27px. Existing geometry/stats/placement are unchanged. See [CHOICE_MENU.md](CHOICE_MENU.md). Review-6 PNG and actual-frame GIF supersede review-5; other decisions remain pending. Scoped unit/native checks are recorded there.

**Latest deployment presentation:** [CHOICE_MENU.md](CHOICE_MENU.md). The orientation indicator now points south, centered below the grid. Start Battle / Return uses the shared tabbed menu and white hand. Layout, frame/rows, selector and wrapping navigation are shared with battle, management and world map; owners retain validation and caches. Review-5 supersedes review-4; other pending visual decisions remain. Campaign/root/opening unit suites pass, including648 walking poses.29 campaign +18 opening/scene +8 deployment PC/68000 replays pass, with all139 preserved reference PNGs byte-identical. Gariland/Orbonne flow retains74+14 assertions and matching saved bytes/payout guards. PC entries build; no live emulator or shipping bundle changes.

2026-10-23. The user explicitly reactivated V02. These are implemented review
candidates, not a replacement of the live FCJ4 group. Visual approval, complete
native packaging/heap checks and hardware presentation remain separate gates.

**Latest shared UI/placement follow-up:** [history/campaign/UNIT_CARD.md](../history/campaign/UNIT_CARD.md). One
configurable renderer serves deployment/management and battle HUD/Status,
preserving existing cache schedules.29 campaign +18 opening/scene native replays
retain every reference picture byte-for-byte. The overlay context signature now
includes its own size because it gains the shared-renderer callback. Placement
adds the depth0 outline-only5x5 grid, bottom-left orientation arrow and complete
white rims with a dark outer keyline. Five deployment replays and all88 flow
assertions/save checks agree PC/68000. Latest marked comparison:
`x/qa/flow/review-4/new/deployment-slabs-review.png` (planche supprimée le 2026-12-01); review-3 is superseded.

**Latest placement refinement:** hide the light-gray nondeployable slabs; only
the eight legal Gariland cells are drawn. Their side depth is four pixels rather
than two, with dark sides and white rims. Cursor movement and legal-cell checks
are unchanged. `review_flow.py --deployment-only --out x/qa/flow/review-3
--before x/qa/flow/review-3/before` publishes the three-state before/after sheet.
`check_flow_menus.py --deployment-only --out x/qa/flow/review-3` passes all five
native/PC input/pixel/state/save replays, including invalid input and confirmation.
Deployment unit tests pass. The new `deployment-slabs-review.png` is marked as
a gallery decision; the previous placement sheet/GIF markers are superseded.

**Review follow-up:** Gariland's title now uses a black background. Deployment
calls the very same portrait/name/Lv/EXP/job/HP/MP/Brave/Faith renderer as Formation,
and uses separate raised slabs with white rims. Tiles and actors are painted
back-to-front so later grid cells cannot erase actors' feet. F1/F5 previous/next
selection is exercised in both directions and through the roster wrap boundary.
Each trophy row centres its icon and proportional-width name together.
The replacement comparisons and actual-input GIF were in `x/qa/flow/review-2/new` (planches supprimées le 2026-12-01);
their gallery decisions supersede the first four sheets.

## Sequence and state

The active supervisor sequence is:

1. `fftscn(0)`: existing Orbonne white title and chapel.
2. `fftbat(100)`: outside dialogue, battle and Orbonne aftermath; no results pages.
3. `fftscn(1)`: original Academy narration on dark scenery, dark chapter and
   location titles, then normal Academy dialogue with identified portraits.
   Then **the Save screen**, as the source asks at the end of the Academy (TEST.EVT
   event 0x008, CallFunction 0x43 function 6): the step's `save_prompt` in
   `packages/chapter-01.json` makes `fftstory` call `ffttitle(3)` once it completes;
   SHIFT/ESC declines. The slot is written by the title's own save, archived; the
   Academy has already written flow 1, so Continue resumes at the deployment.
4. `fftdep(200)`: playable Gariland deployment. As in the source's deployment
   screen, no Formation or equipment there: they are the world map's.
5. `fftscn(2)`: Gariland location title.
6. `fftbat(200)`: pre-battle dialogue, battle, post-battle dialogue,
   congratulations, bonus money, war trophies with item icons, then world map.
7. The world map draws what the story just opened, road by road, as the original (skill `fft-scenes`): `worldmap.c`
   `road_step`. Story flags 128 + n remember that step n's roads were shown.

The native wrapper and `flow_battle.c` enable `FFT_CAMPAIGN_FLOW`. Historical
direct Gariland/opening controls do not enable it; their old results are not a
preview of this flow. `fftstory(99)` remains a historical diagnostic shortcut,
not a complete deployment/sequence test.

The PC `play.py` uses the same six steps, one process per program. This releases
the software backend's bounded file cache between chapters. It keeps a private
save in `x/play-data`; `--new` explicitly resets that save. `make pc` builds all
entries. No window or TiEmu session is opened by a check script.

## Deployment

`deployment.inc` shares rules between the renderer and tests. Seven observed
source party records supply Ramza, four Squires and two Chemists. Their names,
stats, JP, learned bits and starting inventory are fixed from one unmodified
source recruitment state; native random recruitment is not implemented here.
Funds start at the observed 2,000 gil. The existing portrait/neutral actor and
equipment banks are reused.

The source-oriented 5x5 squad bitmap permits eight tiles and up to five units.
Ramza starts at the observed cell8 (row1, column3), world(4,11). Confirmation
requires Ramza; the player can field fewer than five. Invalid/occupied cells,
duplicate units and exceeding capacity are rejected. Reserve records survive
unchanged. The battle validates deployment again before loading selected slots.

Controls: arrows move the grid cursor using source handedness; F1/F5 changes the
roster member; ENTER places/moves; SHIFT removes; ALPHA opens confirmation;
ENTER confirms, SHIFT cancels that prompt. ESC exits without committing edits.
Saved placements can be reopened. A per-unit stat cache avoids recalculating
equipment-derived statistics every frame.

`tools/deployment_research.py DISC STATE` verifies the original squad variables
and both squad fields in disc scenario records. Gariland has count1, ID256.
There are85 scenario records with two squads (not85 distinct maps); the first
is event39/MAP034, IDs260/261, capacity2+2. The original controller advances with
Start and returns with Cross; L1/R1 selects roster members. Cursor pyramids and
the orientation arrow also appear with a single squad, so they must not be
treated as proof of a second area. The original has four25-cell squad buffers.

The active native deployments are the staged battles' (below). How many zones each has, their tiles and their
limits are read from that table at each build (`tools/story_encounter.py`, `squads`; `--zones` prints them): nothing
is written in the manifest. The Cellar of Sand Mouse (027) and Fort Zeakden (04E) have two:
[ALPHA] on the first's panel goes to the second, [ESC] comes back, the grids sliding up or down
(the original slides them sideways). Two stacked boxes, 1 over 2, show which is on screen, the arrow which way
the other lies (`deploy_squads`, `deploy_swap_slide`; `make deploy-test`); one squad alone shows none of it. Skill
`fft-story-battle`. A zone on an upper level (byte 6) is not handled yet.

## Results and aftermath

Gariland captures live trophy and money-modifier fields before hiding enemies.
The first money page pays the initial enemy-level sum times100. The trophies
page shows live money modifiers times100 and source item IDs. Removed/picked-up
holders no longer contribute their trophies/modifiers. Present KO, crystal and
chest records are retained. Initial Gariland metadata includes Mythril Knife,
Potion and Phoenix Down; the review fixture deliberately removes the Potion
holder, so its two-item picture is not a universal battle outcome.

Items reuse `ffmg` icons and FCJ5 names. Four trophy rows fit; arrows scroll a
longer list. ENTER/2nd advances three pages; ESC closes the results. Save credit
is guarded by the existing story-win flag, so reloading/replaying this story
receipt does not pay twice. This is not a random-encounter reward system.
Stock including equipped copies is capped at99; excess trophies pay the source
quarter price. Gil is capped at99,999,999. Ordinary KO party members return;
actual crystal/chest losses follow the existing party rules.

At map aftermath entry a visibility bitmask hides enemy bodies/crystals/chests
without destroying their tactical/reward state. Living allies face the scene;
unrepresented allies use fixed neutral poses and KO allies retain KO poses.
Scripted plot actors keep existing choreography. Orbonne retains the monastery
abduction staging. This is adapted choreography, not an assertion of all PS1
camera movements. It does not establish a fix for the separate B06/B07 ghosts.

## Formats and storage

- Current format: FSV9, 4,684 bytes (`save_types.h`; tigcc `sizeof(Save)`, 2026-12-15);
  FSV2..8 migrate on load. The FSV3 entry below is its introduction's record.
- `FSV3`: 3,138 bytes, `SaveUnit` still176 bytes. The old 3,110-byte prefix is
  unchanged except for the magic. The 28-byte tail contains big-endian gil,
  flow phase, encounter ID and up to five roster/world-coordinate/facing records.
  Story flags remain at offset4. FSV2 loads preserve the entire old roster/bag/
  flags, default the newly introduced balance to2,000 and do not reconstruct
  historical earnings. Phase1/2/3/4 means Academy/deployment/title/Gariland done.
- `ffflow`, FQF1: 13,126 bytes; seven big-endian u16 section offsets for source
  roster, deployment, rewards, compact title strips, prices, dialogue and script.
- `ffs1`: 4,116 bytes; repeated Academy pictures are deduplicated. `ffs2`:
  35 bytes; black replaces the previous3,107-byte world crop. Serif strips adapt the already
  reviewed typeface; no full runtime font or new source sprite rip.
- `ffs9`, 4,433 bytes: Alazlam's introduction, before Orbonne (2026-12-25). Four pictures, eleven
  pages, NARRATE steps with arg bit 1 (the text under the picture, its lines cut by the builder,
  one letter a frame). `tools/prologue.py` reads it from the title program's own files; its last
  page, the name and birthday, is left out (the user).
- `fftdep` has a separate packed core `ffpccore`. Complete new bundle size,
  TTPack margin, combined live heap and changed frame costs are not yet measured.

## Validation and review

`make test` passes campaign Status, KO/save/stats, abilities, management, map,
scene/dialogue and deployment checks. All dialogue words survive37 fitted pages
across35 beats, including the formerly separate Academy narration.

`python3 check_flow.py --native` checks actual battle update/render and 68000
modules:74 Gariland checks (`8B4BB22B`, centred trophies) and14 Orbonne checks (`2CD70391`),
identical selected world tiles, Ramza52HP, stopped CT during dialogue, live loot,
KO staging, production victory/fade/result confirmation and saved bytes.
Separate native/PC runs also verify no duplicate payout and saturated-stock
quarter-price credit. These are controlled fixtures, not a full manual campaign.

`python3 check_flow_menus.py` passes20 native/PC input/pixel/state/save replays:
fifteen deployment, three Academy and two Gariland-title cases. The scene cases
read their contour art from a package-shaped `ffcu`
(`check.shared_contour_banks`); loose `data/` keeps that tail in `ffgv0`, where
`scene.c` does not look, and every set was refused. `make pc` builds
the supervisor entries. The bounded battle fixtures pass ASan/UBSan with legacy
fixed-point shifts and leak accounting excluded.

The shared-layout regression run also passes29 campaign replays plus12 opening
battle and6 original title/chapel checks. The latter keep their historical screen
references. The five active PC entries execute headless; every supervisor resume
checkpoint is checked and the isolated native supervisor compiles. Repeated
opening captures now also skip byte-identical writes, preserving their dates.

`python3 review_flow.py` publishes actual-renderer sheets under `x/qa/flow/new`,
skipping byte-identical image writes. Before requesting review, mark these four
files with `ti-view --decision`: `flow-scene-order.png`,
`flow-deployment-review.png`, `flow-victory-runtime.png`, `flow-aftermath.png`.
The gallery serves them first with a Decision badge. Their markers do not imply
approval. Full packaging and any hardware launch wait for the visual verdict;
the user's running TiEmu and its keyboard remain untouched.

The follow-up uses `--out x/qa/flow/review-2` on the three flow scripts, and
`--before x/qa/flow/review-2/before` on `review_flow.py`. The source Academy
narration/title/dialogue screens stay identical; Gariland's black title and the
new deployment screens pass all10 updated PC/68000 UI/save replays. The original
review pictures are preserved rather than republished with newer dates.

`review_white_edges.py` is an isolated Gariland colour proposal using the exact
existing geometric edge mask. It turns an edge white on any nonwhite face,
retaining black on white faces. Four actual C-rendered before/after views are
published in `white-edges-review.png`; original depth/cover bytes and all pixels
outside the edge mask are unchanged. Generated banks are isolated under
`review-2/white-edges`; neither active chapter's scenery is replaced. White
edges increase from4,587 to7,618 across10,621 source edge pixels. The shared
colour helper supports this policy, with the reviewed adaptive default retained
until a verdict. Orbonne regeneration/native packaging remains after review.

## A staged battle (2026-12-26)

A battle the player deploys for, with lines around and during it. Its data is one entry of
`manifest/encounters.json` (door, route, the shipped map it is fought on, ENTD, squads, location,
the flag it sets, the view it opens on, the unit watched, its sequences); `tools/story_encounter.py`
builds the route's descriptor and reuses the shipped map's banks, `tools/flow_assets.py` adds one
`Q_STAGED` record to `ffflow` (door, location, flag, deployment cells, beats, title). Nothing in
the engine names a battle: `STAGED` (`fft.c`) is the descriptor's PARTY bit 2.

- **Sequences** (`MAP_SCRIPT`, `map_cue.inc`): 8 bytes each. When: before, after (`MS_AFTER`), or
  during (`MS_CUE`, once each, as the watched unit's turn starts or once it is KO). Conditions:
  the answer given, the watched unit standing or KO. The words are the disc's own events.
- **Down from the sky** (2026-12-31): `MS_SKY`, bit 7 of the fourth byte of a sequence before the battle, set by the
  builders where the disc's camera comes down (`tools/sky_openings.py`; skill `fft-story-battle`). After the battle the
  same bit is `MS_TURNS`.
- **A cue's own condition** (the Windmill Shed, 2026-12-28; the sequence's fifth byte): `turn`, the slot whose
  turn it waits for (absent: the watched unit's); `after`, the events of the cues it follows
  (one to four back; `next`, the one before it), seven cues at most; `hp`, the `look` unit's
  share of HP or less, in quarters (absent: any; 4 x HP <= 3 x max for 75 %: within 2 % of the source's rounding). `who` names
  its speakers' slots: they must stand, and the camera goes to each; with `split`, one still camera when the
  speaker and the one he answers are on the screen together, the split when they are not
  ([face to face](FACE_TO_FACE.md)). Checked by `check_flow.py` (`windmill`).
- **The view of a cue, and of the lines after the battle**, is chosen as they start: the one that shows the most of the
  speakers ([face to face](FACE_TO_FACE.md)). `view` is only where that one starts from.
- **The word after the victory**: the enemies leave the field, but the watched one still standing (Wiegraf at 25 %)
  stays to speak, back on his feet with 1 HP if one blow took him to 0; `who` and `split` as in a cue.
  `falls` (Lenalia Plateau, 2026-12-31): the beaten enemy says the first line on one knee, then lies there, on the
  rewards screen too.
- **A view per line** before the battle (2027-01-01): the original's, with its scrolls and gazes, read from the disc
  (`tools/event_staging.py`); the map turns in three low-poly steps while the camera glides to who will talk. No black
  between two groups, none before BATTLE START. `view` is only for a split opening (the Windmill).
- **Gariland's three moments** (2026-12-27, `chapter_desc.SCRIPT`), as the disc's events: the thief's
  line before the battle (10), the quarrel as Ramza's first turn starts (11, a cue: Delita and the
  thief must stand, the slots of the cue's last word), Ramza's word after it (12). All six lines were
  said before the battle until then.
- **Who speaks** (`BEAT_WHO`, an unplaced beat's high nibble of the count): the speaker's slot + 1.
  The camera glides to them, and who answers turns to the one who spoke before, for the scene only
  (`cue_line`, `mapcold.inc`, once a line; `map_resume` gives the battle's own facings
  back). A test door (201, 261...) plays no cue. Checked by `check_flow.py` (`quarrel`): once, at
  Ramza's first turn, the facings back after it, nothing when Delita is KO.
- **A choice** (`MS_CHOICE`): its last beat holds the two answers, drawn as the shared menu.
  Skipping the scene stops at the question. The answers are ours (the original asks with a
  full-screen page): short, one line each.
- **The objective** (`manifest/objectives.json`, `ffgo`): Mandalia's second answer protects Algus,
  his KO is then the defeat, said after his last words; the first answer drops it.
- **The view** a sequence with `look` opens on is the entry's `view`: the one that hides nobody
  who speaks (`fft-studio visibility N`). Mandalia's view 0 hid Algus behind a rock (78 %).
- **`never`**: items left out of an enemy's random draw. A slot holds two candidates, and the Windmill's
  knight has three accessories in the source (the third, id 201, is left out). Read only for a draw of
  more than two items (`story_encounter.candidates`).
- The choice lives in the battle (`st.cue` bit 0); Mandalia's second answer (Algus saved first) is kept by the save,
  story flag 24 (`SAVE_ANSWER`, `save.inc`), and Fort Zeakden's battle has a line for each. A save made after Mandalia
  before 2026-12-31 reads as the first answer.
