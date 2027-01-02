---
name: fft-battle-ui
description: The user's rules for everything a player reads or touches in an FFT battle on the TI (games/fft) - the turn (camera, cursor, facing, clear view), the Status sheet and its Jobs tab, Equip Change, messages and how long they stay, settings that are saved - and the original's job and JP rules (who earns what, which jobs Learn lists, what a recruit starts with). Read it before adding or changing a battle screen, a menu, a message, a setting, or anything about jobs, abilities and JP, in battle or in Formation.
---

# FFT battle screens, the player's turn, jobs and JP

Decided by the user on 2027-01-01 while playing Chapter I on the real 3DS, or read in the original. They hold for
every chapter. The layout rules of menus (one renderer, a screen replaces the one it opens from, [MODE] describes)
are `games/fft/campaign/CHOICE_MENU.md`; the end of a battle is the skill `fft-story-battle`.

## The player's turn

- **The view never turns by itself on the player's own turn**: not when the turn opens, not on Move, not on an
  action. Only [F1] / [F5] (L / R) turn it. The automatic camera is for turns the AI plays.
- **The black tile cursor does not follow a walk**: it shows where the walk ends.
- **The cursor never leaves the tiles one can enter** (as the original; 2027-01-02, Mandalia's edge).
- **A target out of reach reads "Too far"** in the forecast box, never an empty place (2027-01-02).
- **Diamonds, charge and statuses are drawn in front of the Move's dots**, enemies' too (2027-01-02).
- **Moved and acted: the facing opens by itself**, once a turn (`face_t`); [shift] from it still reads the menu. A
  Settings row turns it off (`FACE_BY_HAND`). Its first `FACE_HOLD` frames ignore [ENTER], so that a key meant for the
  message before does not end the turn. Its keys are `face_keys.inc`, in MOD_EQUIP_UI.
- **[alpha] (the 3DS's Y) held on the player's turn, whatever is open (menus, Move, an attack's tiles, the free cursor; not
  while an action plays): the clear view** (`CLEAR_VIEW`, `clear_view`): enemies and the one who moves whole, the
  others as white shapes, KO bodies not drawn; crystals and chests stay.
- **Tiles marked for an action**: a treetop (`walk` 2, the disc's untargetable bit) is never one of a weapon's, a Jump's or a
  single target's tiles; an area ability may be centred on it, as the original (`battle_target_set_ability_panels`).
- **Status signs above the head**: Undead and Float by nature show none (the page says Normal); inflicted ones do.

## Mandatory on every screen of the game, in battle or out of it

Checked on each new screen, menu or list before it is shown (the user, 2027-01-01):

- **Held up / down scrolls fast, everywhere.** One call, `list_repeat(arrows)` at the top of the program's `game_update`
  (`list_repeat.h`): a held arrow comes back as a fresh press after 8 frames, then every 3. Never a repeat of a
  screen's own. Yes / No windows do not flicker under it (`choice_move`), nor does the glove between two places.
- **Left / right do what the tabs' F keys do**: [F2] / [F4] on the unit sheets, [F1] / [F5] on the shop's categories, and
  the banner names both. Left / right never do something else on a screen with tabs (Buy / Sell is the store's menu).
- **A piece of equipment is described by one panel** (`detail_panel.inc`: icon, name, numbers, text, then the page of
  who may wear it), the same in the shop, Formation, the battle's Status and Equip Change. Never a second one.
- **Nothing that costs or loses something happens on one key.** A purchase (Best fit included: every piece, old > new
  numbers, each price, the total, the gil left), Best, Remove all, skipping a scene, quitting, loading, overwriting a
  save: a window asks first. `scene_skip.h` (`no_yes_keys`, `no_yes_draw`) is that window.
- **When something would be lost, No comes first and is selected, Yes is under it** (Quit?, Skip scene?, Load, Overwrite),
  and the line that says what is lost is on screen.
- **[ESC] never leaves a program at once**: it closes what is open, else it asks "Quit?" (map, title, deployment, battle).
- The world map's Data offers Save and Load: nobody has to leave the game to load.

## The sheets: Formation's, never a battle-only design

- Any screen that exists in Formation has the same design in battle, through the same shared file: the unit sheet
  (`unit_sheet.inc`), the gear page (`gear_page.inc`: Status and Equip Change), the job pages (`job_mastery.inc`).
- **Status has four tabs, the last one Jobs**: Learn, read only, with the JP cost of every ability not learned. Who
  has it: every human of the party and the guests; not the enemies, and no monster, even an ally (the original's rule).
- Status shows the level and the EXP.
- **Left / right and [F2] / [F4] change tab on every sheet** (Status, Formation), and the kind of ability once inside a
  job of Learn; [shift] goes back to the jobs.
- **A piece of equipment has two pages**: the second (left / right, [F2] / [F4]; `item_jobs`) says how it is held
  ("2-swords", "2 hands", "2 hands only") and the jobs that may wear it, from the original's own help box. In the shop,
  Formation and the battle alike.
- **Formation's Best and Remove all show the new pieces and the changed numbers, then ask**: nothing is done before Yes.
- A description always gives the range, the area of effect and the evade of what it describes.

## Messages

- **Anything to read stays two seconds at least** (`PICK_FRAMES`). Only a movement ability's small gain keeps one.
- A found item: in the top bar, who found it, its name **and its icon** (`loot_bar.inc`).

- **A drain, or any action that gives back to its user, plays in two steps** (the user, 2026-12-31): the effect, the
  victim's number, the screen back on the user, a short rest (about 1.5 s between the two), their "+N" falling from above
  digit by digit, then EXP and JP. One shared stage, `NUM_SELF` (`campaign/CORE_PERCENT.md`), never a timing of its own.

## Settings

- **A setting that is saved must be in `SAVE_PREF_MASK`** (or the reserved byte its reader accepts), with a test that
  saves and reads it back. "Camera: still" was not: every save made with it was refused and the progress lost.

## Jobs and JP: the original's rules (read in `sources/fft_decomp`, do not guess)

- **Learn lists only the jobs the unit unlocked itself** (`jm_job_entry`; `world_menu_run_learn_job_list`, list mode 0;
  in battle `bunit_job_build_unit_job_list`). **Only Formation's Job wheel also shows, greyed, the jobs another member
  unlocked** (`job_visible`, mode 2). The secondary command set lists the unit's own unlocked jobs too (mode 1).
  Mixing the two put the Wizard in a level 2 Squire's Learn list because a Chemist of the party had opened it.
- A generated unit (a recruit, an academy squire) starts with 100 to 199 JP **in every job**, locked ones included:
  JP in a job never fought in is normal.
- **Those JP then buy, before the first battle, the abilities the unit starts with**: what is left can be under 100
  (Delita at Gariland: 100 to 199 drawn, 80 spent on two Squire abilities). Nobody starts at 0, in the job they hold
  either. The Job level counts what was earned in total, spent or not.
- An action gives 8 + 2 x job level + level / 4 JP (so about +10 at the start), and a quarter of it to every living
  human of its side, **in the actor's job**, whatever theirs (`rewards.inc`; kept until the victory, `job_share.inc`).
- Ramza may have Guts as his first command and the Squire's Battle Skill as his second: normal.
- Equip Change is in Act for whoever has that support, worn or innate: seeing it on most allies at Gariland is normal.

## Before shipping a change here

- `make -C games/fft/campaign battle-keys-test job-mastery-test manage-test order-browse-test cam-dynamic-test
  move-seen-test` and `check_equipment_ui.py`; then `packages`: these screens live in module images of 9,900 bytes at
  most, and the resident program must stay under 65,395.
- A new or changed screen is shown to the user from a real battle, one picture at a time.
