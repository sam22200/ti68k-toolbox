# FFT combat checks — a battle's actions, and above all: THE EFFECT MUST FIRE

What to run, and in what order, to be sure a Final Fantasy Tactics battle still
does what it is supposed to do when a unit acts. The list grows; **add a check
here whenever a combat failure is found and fixed**, with the evidence that
proved it (`**Build checks with the shipping flags** (`-DFFT_COMBAT_FX -DFFT_FX_KEEP -DFFT_FX_BAKED
-DFFT_FX_BANKS`): B16 hid behind `FFT_FX_KEEP` while flag-less films agreed pixel for
pixel. Debugging techniques: skill `fft-debug`.

## Adding a check`, at the bottom).

**The rule this skill exists for.** An effect that is a PICTURE must be seen on
the battlefield. The layer fails silently by design — a missing binding, a block
too small, an ability absent from the index all end in `return 0` — so "the
battle did not crash" and "the damage landed" prove **nothing** about the
picture. Only a measured frame does.

---

## 1. Offline, no build (seconds)

```sh
make -C games/fft/campaign effect-pool-test
```

Every shipped bank must fit the pool the **smallest map** can offer. Block 0 is
the companion's block (`FFT_CORE_COMPANION_MAX`), block 1 is the **pathfinding
buffer**, and `nav_reserve` sizes that one from the loaded map: `MAP_N * 20`
bytes. A map smaller than the one the banks were exported against offers less
than `campaign/Makefile`'s `FX_POOL` promised the exporter, `fx_bank_borrow`
takes its `raw > cap` exit, `fxb_frames` goes to zero and the bank stands down —
the wash still runs, the map dims, the damage lands, **no picture is ever
drawn**. That is QA.md B10: Orbonne's 140 nodes gave 2,800 bytes against Stasis
Sword's 2,841. `NAV_FLOOR` (`fft.c`) makes the promise real and this check keeps
it real.

## 2. On the PC, headless (a minute)

```sh
make -C games/fft/campaign test          # the whole suite
```

The combat ones inside it: `combat-fx-test`, `fx-parade-test` (every indexed
effect is reachable and costs no second hit), `catalog-fx-test` (the layer
switched off plays exactly what a build with no `ffex` plays), `debug-cast-test`
(the hidden page reaches any unit and any of its actions).

**Banks on the PC: `fx-navbuf-test` only.** Only the TI package and this one
check define `FFT_FX_BANKS`. The PC's block 1 is the live `navbuf` (it was a
static `pc1[3000]`, which hid QA.md B10 and B11), so a two-part bank really lands
on the terrain graph. The check casts every indexed effect at Orbonne and
compares Ramza's reach after each wash that wrote into `navbuf` with a graph
built from scratch. **Whatever borrows a buffer must invalidate what lived in
it**: the graph key (`edge_sig`, `ej`) outlived the graph and every reach after
the wash spread over the effect's bytes.

**Cast the same ability twice.** A bank state cleared on return but resolved
once per ability (QA.md B13: `fxb_parts`) draws the first cast only. A probe
that casts each effect once proves nothing about the second.

## 3. The film: the TI binary, headless (seconds per effect)

The decisive check, and the one to reach for first when "the effect does not
play". `ti-cycles` runs the real 68000 program with no emulator and writes one
PNG a frame.

```sh
# a) the key script, written by the game itself -- never by hand
make -C games/fft/campaign gen-cast-keys
cd games/fft/campaign/x/qa/fxdata
../gen-cast-keys 9 /path/keys.txt 101        # ENTRY, OUT, SCENARIO (101 Orbonne, 261 Gariland)
#   -> prints the ability, the frame the action starts on, and exits non-zero
#      if the cast never fired. Loop over the entries to find the ability you want.

# b) the film: ONE run writes the whole thing
FILES=$(... --file per data file ...)
ti-cycles --arg 101 --keys /path/keys.txt --frames N --png 'film/%03d.png' $FILES fxfilm.89z
```

`gen_cast_keys.c` drives the PC build to the DEBUG page's Cast action, **walks
the cursor onto a target the battle itself says is legal** and presses
confirmations only while the action has not started. Hand-counted scripts do not
work: a reach may want one confirmation or three, and a single-target ability
refuses every tile until a unit the reach accepts is under the cursor — six of
eleven Sword Arts never fired from a hand-written script, and the empty films
were blamed on the effects.

The carrier is the battle built with `-DRT_CYCLES -DRT_CYCLES_FILM` plus the
shipping flags (`-DFFT_COMBAT_FX -DFFT_FX_KEEP -DFFT_FX_BAKED -DFFT_FX_BANKS
-DFFT_FX_IMAGE`). **Do not `-pack` it**: the packed loader calls a ROM entry
`ti-cycles` does not emulate and the run stops at 646 cycles. `#undef off` after
`tigcclib.h` (its power-off macro eats `u16 off` in `fx_bank.h`).

### Reading a film — the measurement, not the impression

**Never conclude from watching a GIF.** The first Stasis Sword capture was
reported as "the effect plays" and was thirteen consecutive pixel-identical
frames. Measure:

```python
d = [abs(frame[i] - frame[i-1]).sum() for i in range(1, n)]   # crop 160x100 first
```

* a run of `d == 0` across the dark period = **the wash ran empty**, the bank
  stood down (go to step 1);
* a bright shape distinct from the scenery, changing every frame = the picture
  is drawn.

Assemble with ffmpeg, never PIL — PIL silently drops a frame identical to the
one before, so every still moment runs short:

```sh
ffmpeg -y -framerate 15 -i film/%04d.png -vf palettegen=max_colors=5 pal.png
ffmpeg -y -framerate 15 -i film/%04d.png -i pal.png -lavfi paletteuse=dither=none -loop 0 out.gif
```

`max_colors=5`, not 4: `palettegen` reserves its last slot for transparency and
four leaves three colours, merging the two greys.

## 4. The calculator, last of all

Only for what the PC and `ti-cycles` cannot run: the real grayscale driver, the
real AMS heap, the archive. One pass, at a milestone.

```sh
ti-emu restart tools/patches/hw3patch/hw3patch.89z \
    games/fft/campaign/x/build-packages/fft-core.89g \
    games/fft/campaign/x/build-packages/chapter-01.89g   # TI_WINDOW_WAIT=500, ~75 s
ti-key HOME CLEAR 'hw3patch()' ENTER        # once per fresh state
ti-key CLEAR 'fftbat(101)' ENTER            # the battle door, no story to walk
ti-mem heap                                 # the blocks: nav, companion, zone, scene
python3 games/fft/tools/fftmem.py battle    # mode, units, and the DEBUG page's cast
```

Drive the cast from RAM, not from screenshots: `fftmem.py battle` prints
`PAGE 4 row 1 cast uN entry E abil 0xXXX`, so a loop can press RIGHT until the
ability it wants is standing there. Reach it with `CATALOG`, `ALPHA`, `DOWN`,
`DOWN`, `ENTER`, `DOWN`, then RIGHT per entry.

Take a capture only for the picture itself, and start `ti-gif` **before** the
last confirmation — once the action has started it is too late, and
`ti-shot` afterwards catches only the damage numbers.

### Traps on the calculator

* **`ti-gif` swallows `ti-key` presses** while recording: use `--hold 2.0`.
* **An ENTER too many re-fires the cast** from `M_AREA` and can leave the battle
  in `M_ACT` with no way back; press one at a time and read the mode between.
* **Never `ti-emu save`** — it opens the GTK file chooser, which breaks TiEmu's
  keyboard handling until a restart.
* The core changes whenever `fft.c` does, so a `TI_STATE` holding an installed
  core is stale after any battle change: send the groups again.

* **A script that moves the world map's hand waits for the map first** (2027-01-01): since the roads are unveiled one by one,
  keys sent at once are eaten by the unveiling (`check_audio.py` waits 800 frames), and a hand travelling past a place is
  drawn to it: count a few frames more than the exact distance (`HAND` in `tools/ti3ds_ram.py`).
* **`check_audio.py` red after an unrelated change: try the phase before blaming the build** (2027-01-01). Any change moves
  the frame on which a key or a poke lands. Play it on the previous build's state too, and with `gap=29/31/33` in
  `story()`: that day the build before failed at all three and the new one passed at 33. The weak step is the hand from
  Igros to Mandalia for the reed flute (`HAND`), still to be made robust; this check is not in the gate.
* **`check_equipment_ui.py` on the 68000 is not in the gate and its harness is stale** (18 failures that the shipped build
  has not): judge Equip Change on the packages under ti3ds-pc.

---

## The checklist

| # | Check | Where |
|---|---|---|
| 1 | Every bank fits the smallest map's pool | `make effect-pool-test` |
| 2 | Every indexed effect is reachable, costs no second hit | `make fx-parade-test` |
| 3 | CATALOG off plays exactly a no-`ffex` build | `make catalog-fx-test` |
| 4 | The DEBUG page reaches any unit and any of its actions | `make debug-cast-test` |
| 4b | A two-part bank leaves the terrain graph rebuilt, not stale | `make fx-navbuf-test` |
| 4c | An area cast's victim parade ends (re-arming at ACT_HIT, QA.md B14) | `make fx-parade-test` |
| 4d | Every unit on screen is drawn on every frame, with the SHIPPING flags (QA.md B16) | `make units-drawn-test` |
| 4e | Every effect with pictures draws on its second cast too (QA.md B13) | `make fx-twice-test` |
| 4f | A monster's technique of the index plays its effect when the AI casts it (0.6 s) | `make monster-fx-test` |
| 4f | Whole battles, AI on both sides: each turn's reach = a fresh graph's (B11), no stalled turn, the battle ends (B14), every walk step lasts WALK_FRAMES/CLIMB_FRAMES, every AI area cast marks exactly the tiles it hits while it aims (3DS bugs 49726c77/0076c2d7) and Orbonne has one | `make battle-live-test` |
| 4f2 | After every camera turn (8, both ways, 2 band slots) each unit's cover is the new view's from the first frame (QA.md B18) | `make rotation-covers-test` |
| 4f3 | The water glints shine on every frame the cursor pans the camera (Gariland, 3DS bug 6651b142) | `make glints-pan-test` |
| 4f4 | **The Move's dots read on the finished screen** (the user, 2026-12-14, Orbonne): in every view of Orbonne and Gariland, every pixel a reach dot owns (the nearest dot of a screen column) shows the dot, plain or inverted, outside the plate, the cursor and the active pointer; inverted where the scenery hides it (`ring_most_hidden`), plain in sight with no unit over it. Caught: dots lost under Agrias's and Gafgarion's heads (units drawn after the scene: redrawn over them), a terrace's dots inverted by hidden tiles in the same column (map order). Rain and glints off | `make move-dots-test` |
| 4f5 | **The redrawn dots' 68000 = their C** (2026-12-15): `dots_blit.inc`'s asm, which draws the Move's dots again over the units on the TI, against the C the PC (and `move-dots-test`) runs: 500 random lists, every shift, plain and inverted, across every screen edge, both planes compared, under ti-cycles. ~2 s | `make -C games/fft dots-asm-test` |
| 4g | The SHIPPED packages on the real AMS (ti3ds-pc, datasheet cycles): Orbonne as reported, a walk at real time (≥ 29 game updates per emulated second, B17), two minutes of AI battle under the costliest surface draw a fixed Design makes on Orbonne (forced from RAM, `campaign/fx_worst.py`) against `ti3ds_baseline.json`, no AMS error, no stalled turn | `make real-check` |
| 4h | **The HUD answers at once** (the user, 2026-12-04: "dès les premières frames"): the Move rings on screen ≤ `RING_MAX` 16 emulated frames after ENTER (10-14; 26-36 when they waited for the scene), and the plate of the unit under the cursor whole, portrait and all, ≤ `PLATE_MAX` 8 frames after the cursor lands on it (3-5; ~40 when it was a part a frame). Both are read from RAM, never the LCD: the rings from Work's `ring_style`/`ring_y0`/`ring_y1` (set once the pass is patched to the screen), the plate from `pan_ok`/`pan_fk`. The cursor is set by RAM (`cx`/`cz`/`cursor_cell`), since the emulated keyboard drops a first arrow at times; a dropped ENTER is pressed again | `make real-check` (`ti3ds_check.py`: `ring_frames`, `plate_frames`) |
| 4i | **Every battle map starts and plays in the calculator's RAM** (3DS report e0365ca8: the margin is the map's -- Orbonne starts with ~290 bytes of AMS heap free, Gariland ~900 -- so a change that fits one map stops another at "Not enough RAM"). The shipped packages walk the story through every battle the chapter's steps list (scenes skipped with [shift], deployment confirmed, each victory set in State), then each battle plays 20 emulated seconds AI against AI in its own server: heap at the first frame and lowest block in play against `campaign/ram_baseline.json` (over 512 bytes lost fails), no block under 128, no AMS error. RAM only: no screen, no log. **A new map needs nothing**: listed in its chapter's steps, it is walked. Each battle plays under the biggest surface draw in RAM that a fixed Design makes, forced from RAM; its layer must keep that set whole. A deliberate RAM change rewrites the baseline (`--save-baseline`). Proved: 900 bytes taken from the heap and Gariland never starts | `make ram-check` (`ti3ds_ram.py`, ~2 min after packages) |
| 4i1 | **Every battle is left with its water layer in** (2026-12-27: Dorter's layer had a part in the pose cache, which the exit freed first: an Address Error after the rewards. ram-check left each battle before the layer came) | in `ram-check`: won after its 20 s of play, then keys until its State is gone | "the battle never returns after its end" |
| 4i2 | **Every surface draw installs whole** (2026-12-15: Gariland drew 11+58+68b, and 68b's part never came in, 1,394 bytes free for 1,314 + 256; no check saw it). `campaign/fx_worst.py` enumerates every set the engine can draw on each chapter battle: `surface_pick.inc` compiled for the PC, every option and seed. Each set must fit the battle's measured hole, the RAM counted as the draw counts it (`fxpick.ram_bytes`). The draw keeps to what fits (`SurfPickRam`), so a failure here means the engine and the Studio no longer share a model: the water tiles, a part's size, the block's layout. The PC model is not the engine: the draw's part once saw an older `surface_parts.h` (no sprite part counted) and C = Python still held, so `fx-limits-check` holds the calculator's own draw to fxpick's with the free block the engine read (`surf_job.avail`) | `make ram-check` (rule `install`); `make fxpick-test` (C = Python under the RAM rule); `make fx-limits-check` (engine = model on ti3ds-pc) |
| 4i3 | **The draw's cost model is the engine's** (2026-12-16, piste 8: every weather and creature effect cost 10-37 % more than `TI_K` -- 67 201k for 149k --, a diagonal pan slid the water plane for ~95k against `SURF_SLIDE_K` 55, and a pan draw differs from its still frame both ways (55: 5k still, 56k panning); no check compared them). `campaign/check_fx_costs.py` forces each effect alone on Gariland's shipped battle (ti3ds-pc, the interrupts and the idle loop out) standing and over 30 game frames of a camera glide, and fails when `TI_K`, `PAN_K` or `SURF_SLIDE_K` is cheaper than the measure (10 % and 3k, 6k panning) | `make fx-costs-check` (~1.5 min after packages; cached per build) |
| 4i4 | **The battle-start draw's part fits beside the base** (2026-12-16: the wide water's tile test grew MOD_SURF's heap copy by 308 bytes; on Gariland the draw's 4,908-byte part no longer fitted in the 4,760 the base left, so the battle drew no effect at all, and ram-check only said "keeps nothing"). The door copies that part after the base with no air (`surface_door.inc` `surf_load`): `fx_worst.pick_room` compares it to the hole minus the base's heap copy. Any growth of the base's hot code or of `surface_pick.inc` eats this margin (4,976 for 4,908 on Gariland after the fix) | `make ram-check` ("the draw's part (N bytes) does not fit what the base leaves") |
| 4i5 | **The battle-start draw's frame has its own floor** (the user, 2026-12-20, "Plancher dédié au tirage": ram-check walked the heap every 30 emulated frames, and the draw's part, taken with no air and given back within its game frame, was seen or missed by phase: Gariland 34-46 bytes, main as well). The heap is walked on every emulated frame; FLOOR (128) holds between two game frames (`State.tick` moved) once the layer is in; the walks that find the part (by its block size, the bank's own) hold `DRAW_FLOOR` (> 0), must exist where a forced set draws and fits (every Chapter I battle today; a battle without one is walked every 30 frames as before), form one window, and must all count the same blocks: nothing else allocates in that frame (`ti3ds_ram.py` gives the proof by the code and pins the engine's no-air malloc) | `make ram-check` ("the battle-start draw's frame ... was never walked", "... during the battle-start draw") |
| 4h2 | **No slower than the committed speed** (the user, 2026-12-14: first "la même réactivité que le build avant tous les effets", then that speed as the guard, "pas une baisse de plus de 5 ou 10 %"): Gariland on the shipped packages without a surface layer and with the catalogue's costliest draw a fixed Design makes (`campaign/fx_worst.py`, forced from RAM), each against its own numbers in `campaign/fluidity_baseline.json` (the committed code, saved 2026-12-15; 6a2b431 then 22fa453 before it, the latter played on uncommitted changes), at most 10 % slower (three frames at least: moving the code's bytes alone moves a short count by up to three, `JITTER`, 2026-12-17) and 5 % fewer frames a second: the cursor over four enemies (plates), two quarter turns and the cursor right after each, the turn menu, the reach tiles, the walk, the next unit's plate after Wait, two AI turns and each action's start, the player's frames a second and dropped frames. Read from RAM. ~3 min, required before an FFT commit (ti-commit) | `make -C games/fft/campaign fluidity-check` |
| 4j | **Three whole Sweegy battles play exactly as before** (2026-12-11: a tile lookup left reading zeros in the PC builds sent every arc and direct shot through tile 0, and every check still passed -- the battles ended, just differently). Real MAP074 terrain (11x12, not Gariland's width), ENTD180 monsters, a victory and a defeat, with and without sanitizers; each battle's state digest, frame count and final save against `campaign/monster_battle_baseline.json`. The check had been stopping before the battle since FSV9 (its raw load wanted the new save size): it loads the FSV8 fixture through `save_load` now. Proved: the zero lookup restored, the baseline fails. A deliberate behaviour change rewrites it (`--save-baseline`) | `make chapter1-monster-battle-check` (`check_monster_battle.py`, ~80 s) |
| 4j2 | **No blank frame in an opening, once landed** (the user, 2027-01-01, Mandalia): nine battles, every frame | `never_blank`, in `check_flow.py` |
| 4j3 | **The openings are the same on the calculator as on the PC**, pixel for pixel, launch included | `make opening-check` |
| 4k | **Who gets the JP of an action, and when** (2026-12-31: the quarter shared with the side was dropped for every unit of another job): the actor's job for each living human, whatever theirs; none for a KO ally, a monster, the other sex's Bard or Dancer; 9,999 at most; written by a victory, nothing after a defeat or a new try; the job mastery's live level and unlocks; a new unit's 100-199 JP in every job | `make job-share-test` |
| 4l | **An effect beside a wide monster, and on one** (2027-01-02, 3DS crash: a Potion beside a Red Panther; 6 effects crashed both ways): both use pool block 0. The PC cannot see it (no module swap there) | the TI binary on ti3ds-pc at Mandalia, every bank cast beside a panther and on it, read from RAM: no crash, the battle goes on; then one film of a cast ON the monster, its pictures must be there |
| ALL | **Before every commit that changes what the calculator runs** (C, asm, generated banks, build flags). Not run when no TI code changed: docs, plans, ledgers, PC-only tools (the user, 2026-12-04) | `make test-guard-j` (test + guard, 52 checks, each once, in parallel: ~4-6 min after a code change on a loaded machine, inputs ~2 min then checks ~2-4 min) or `make guard` (serial, ~4 min; includes real-check and ram-check) |
| 5 | The picture is really drawn, per ability | the film, step 3 |
| 6 | The battle still allocates and draws on hardware | step 4 |

## When the surface catalogue changes

`fluidity-check`, `real-check` and `ram-check` force the catalogue's worst case (`campaign/fx_worst.py`).
They save their targets under the forced set. When a change of the catalogue (an effect added or
repriced, a pool or a block) makes that set **another one**, `fluidity-check` and `real-check` say
**STALE** (exit 3) instead of comparing the pace of two draws, and `ram-check` compares the heap at
the start only. The same set under a new key is compared as usual (2026-12-27: more than half of
the re-records had been asked for nothing). After review, regenerate a stale target with `--save-baseline`
(`check_fluidity.py`, `ti3ds_check.py --worst`, `ti3ds_ram.py`), and show the before and after
in the ti-card. `make fx-worst` prints what each battle is forced to.

The three targets also have a history, `campaign/baseline_history.jsonl` (the user, 2026-12-16: no
accumulated drift): every run logs its numbers once per packages, every `--save-baseline` its before
and after. A new target more than its check's tolerance away from the **anchor** (7af9610's numbers,
22fa453's speed) is refused, whatever the draw, unless the user accepts it in words:
`--accept-drift "their reason"`, logged, which makes those numbers the anchor. On 2026-12-16 the
combo's player rate is 11 % under the anchor's: the next fluidity re-record needs that speed back or
the user's acceptance. `baseline_history.py` prints the anchor, each record and its drift; commit the
log's new lines with the change that made them (a merge keeps both sides' lines: `merge=union`).

## Running the suites in parallel

`make test-j`, `make guard-j`, `make test-guard-j` (campaign Makefile, `../tools/run_checks.py`)
run what `make test` / `make guard` run, in ~1 min instead of ~6 + ~4. The Makefile stays
`.NOTPARALLEL` (the mixed-bank hazard); the driver reads the checks and their inputs from
make's own database, builds the inputs SERIALLY, then runs only the checks with
`make -j -k -Otarget CHECKS_PARALLEL=1` and every input as `-o` (never remade there). The
checks' binaries run one at a time under `$(RUN_LOCK)` (`flock`: they share
`data/ffsave.sav`); the battle checks' data links are the shared `fxdata` target. In that
mode the checks compile at `-O0` (with section garbage collection): 6 s instead of 15 s each,
same verdicts, line for line (checked 2026-12-04).

**The battle is compiled once per flag set** (2026-12-15, `../tools/probe_build.py`): the
seventeen checks that `#include` battle.c or gariland.c with the same flags and no hook of
their own share one build of it, `x/probe/SET/` (PROBES in the Makefile: `ship` = SHIP_FX,
`keep` = no `FFT_FX_BANKS`, `garfx` and `gar` for
gariland.c). Each `probe-SET` builds `battle.a` (the game at those flags, every file-scope
static made global by objcopy) and `battle.h` (the same translation unit as declarations: no
bodies, no initializers, the macros after it); the check compiles against the header with the
same flags and links the archive, ~0.2 s instead of ~6. Same code: the seventeen outputs were
compared byte for byte, checksums included, with the old builds. The probes are built in the
parallel phase (`PARALLEL_INPUTS`), after every input whose headers they read, and only when
the battle's preprocessed text or the flags changed. A check whose `#define`s change the battle
before its include (`GLINTS_HOOK`, `malloc`, `FFT_SURFACE`, `STATUS_BLIT`) keeps its own build.
Measured on 17 checks, same load: 140 s of CPU -> 41 s (probes rebuilt), ~10 s -> ~8 s of wall
time; the whole `test-guard-j` after a change to fft.c, 1,210 -> 1,034 s of CPU (load 12-35
from other sessions). The parallel phase's wall time is no longer the compiles': it is
`chapter1-monster-battle-check` (two ASan builds at `-O1`, 110-225 s, its 180 s compile timeout
reached under load 35) and `fft-studio-test` (115-265 s).

The inputs stay serial: the core banks' rule is grouped (`&:`), but `lzsa1-data` and
`contour-assets` rewrite banks in place behind make's back and several inputs run sub-makes in
`../opening` and `..` that would race. After a change to fft.c they take ~2 min (module.py and
the opening banks the longest); the monster reviews, which rewrite their files only when they
change, are touched after their recipe (they ran on every guard, ~60 s).

**Every new check (test, guard or check target) is written to run in parallel** (the user,
2026-12-04):
- its inputs are its prerequisites (banks, headers, `| fxdata`), so the serial phase builds
  them; it never generates or rewrites a shared file in its recipe;
- a battle check on a probe set's flags links that set (`probe-SET` as a prerequisite,
  `$(call probe_cc,SET,x/qa/<name>,check_<name>.c)`, the `#ifdef FFT_PROBE` include of
  check_fx_twice.c) rather than compiling the battle again;
- its outputs are its own: a binary name and files no other check writes (`x/qa/<name>`);
- its binary runs as `$(RUN_LOCK) ./x/qa/<name>` or `cd DIR && $(RUN_LOCK) ../x` when it
  reads or writes a shared directory (`data/`, `x/qa/fxdata`, saves);
- it depends on no other check's output or order, and its verdict holds at `-O0` and `-O1`
  (no undefined behaviour, no timing);
- it is proved by `make test-guard-j` passing, and failing when the fix is broken.

**Every check runs in a suite or says why not** (2026-12-06): `suites-check` (in `test`,
0.2 s, `../tools/check_suites.py`) fails on a `*-test` / `*-check` target of the campaign's
or games/fft's Makefile that neither `test`/`guard` reaches nor `checks_outside.txt` lists
with its reason. Outside a suite a check rots unseen: games/fft's own `make test` stopped
compiling for three days, `check_town_complete.py` for longer. games/fft's targets enter the
campaign as `fft-NAME` (one check each, so they run in parallel). `zone-check` holds
`MOD_ZONE` to `zone_baseline.json` (a deliberate growth: `check_zone.py ... --save-baseline`).
`story-check` (optional, ~30 s, `../tools/ti3ds_story.py`) walks chapter 1's story on the
shipped packages by RAM, the save variables read from the VAT (D3: no slot before the
Academy). A slow check is made cheap before it joins (compiles in parallel, `-O0` for a program that
only boots the battle): `check_town_complete.py` 106 -> 5 s, `check_package_routing.py`
81 -> 22 s.

## Adding a check

A combat failure that was found and fixed leaves two things behind: the smallest
automatic check that would have caught it, and the row above. Prefer, in order:
offline over PC, PC over film, film over emulator, and **state over pixels**: assert on
`st`/`W` fields or a PC-only hook counter before reading the screen (skill `ti89-c-dev`,
"Checks assert on state, not pixels"); a picture only where the look is the rule, such as
an effect's frame drawn. Prove a new check by breaking
the thing on purpose and watching it fail — `effect-pool-test` was proved by
lowering `NAV_FLOOR` back to 2,800 and seeing it name `ffe163` and `ffe164`.
