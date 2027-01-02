# Putting an FFT effect on the TI, end to end

The recipe. Every number in it is measured; where one came from is in
[effects-on-ti.md](effects-on-ti.md), which is the evidence and not the
procedure. Read [effects.md](effects.md) for the file format itself.

The short version: **decode it, keep the object and drop the light, check the
kept set still covers the action, read the camera, decide how the big shape is
filled, cost it against a measured budget, and render it on the real
battlefield.** Two of the steps need a human.

---

## 00. BEFORE RIPPING ANYTHING: five questions, in this order  (user, 2027-01-01)

Every effect, and above all every monster technique (monsters have almost no plain attack:
their techniques are what the player sees most). The answers go in the effect's row of
`campaign/EFFECT_PLAN.md` before its bank exists.

1. **Does a shipped effect already look like it?** Read the factoring table of `EFFECT_PLAN.md`,
   then compare the two on a sheet of the original's pictures. Two techniques that read the
   same at 160x100 in four greys are ONE asset and an index row (Fire plays Fire 2; the Guts
   family plays Yell). Do not rip twins one by one. The user confirms a grouping on pictures.
2. **Which packs meet it?** `tools/chapter_census.py`, then `tools/monster_census.py`, never a
   guess: the plain Goblin comes back in every chapter's random battles, the dragons do not
   come before IV. An archive holds the core and ONE pack, so an effect weighs the same in
   either for a chapter that uses it; in the core it also weighs on the chapters that never
   show it. Hence: **every pack meets it: core. Only some: in each of those packs, and nowhere
   else. None: not ripped.**
3. **What does the body do before and during it?** The gesture is part of the technique: wing
   beat, two pecks, recoil (skill `fft-unit-gestures`, "The monsters"). Film it with the effect.
   A short blow starts on the contact (`at_hit`), and a burst that drifts off the body is exported
   `--on-body` (every image centred on the victim's column: the user, 2027-01-02, Goblin Punch).
   **A monster's effect starts with the attack animation, never after it**: its own empty lead
   (`lead` in `effects.json`, recorded from the disc) says on which tick of the gesture the
   first picture comes, and the gesture goes on underneath.
   **Where does it start from?** Read each emitter's placement word (record + 2): origin
   `0x400` caster, `0x600` target; homing `0x80` towards the target. An effect that leaves the
   caster needs no more pictures: bake it on the target and give its `flight` in `effects.json`,
   the ticks of its life: the engine slides the same pictures from one to the other (Choco Ball).
   A ball that rises from the caster then flies to the target (the Souls): `--ball ID:EMITTER:SCALE`
   puts two steady pictures of it before the effect, `flight` 64 + 44; the engine moves it on every
   frame. Baked frames of a small ball jump about: never ship them. Film both sides with the target
   three tiles away, at 30 images/s.
   **Does it fall from the sky?** Export with `--fall N --sky M`: `land`, the tick it lands on, is
   recorded, and the engine gives the fall and the camera from it (`fx_sky_high`, Choco Meteor): the
   camera climbs to fetch it, then comes down with it, at 30 a second. Read the original's move first
   (`effect_anim.py N --camera`); never leave such an effect on a still map (the user, 2027-01-01).
   **Is it centred on the body?** The engine draws from a point 6 rows above the sprite's last
   one, so check the burst against the victim on the film and correct with `--shift X,Y`.
   **Film the original first and write down where it starts, where it goes and where it ends**
   (user, 2027-01-02, Black Ink: a cloud centred on the victim was refused, the original is a jet
   from the squid's mouth through the victim to the tile behind). A caster origin without homing
   is a jet: `flight` 64 + its ticks / 4 (24 at most) with `--on-body` and `once`, the engine
   throws it along the line of two tiles, in the four directions (`fx_play.inc`). Show the GIF
   with the same direction of fire on both sides.
   **Does it go from the victim to the caster?** A drain does: `flight` 64 + 16 + N, the pictures stay on
   the victim, arch over in 16 ticks and land on the caster at tick 8 x N, where they end (Drain Touch:
   N 4). Never let an effect jump from one unit to the other (the user, 2027-01-02).
4. **Are its sprites already in the bank?** List the family's shipped pictures FIRST
   (`ffmb`..`ffmd`, `ffme`) and build the gesture from them. A picture is never ripped twice; a
   new one is ripped only when the sheet shows that none does the job, and only that one.
5. **Is anything of the old drawing left?** A placeholder is removed, never hidden.

Only then the steps below, and the user picks among the versions.

## 0a. NO EFFECT SHIPS WITHOUT A HUMAN VERDICT. This is the gate.

    effect_review.py <effect id> --abil <ability> --name "Fire 2" --keep 0,1
    ti-view --decision x/fx-review/review-eNNN.gif

Everything else in this recipe is a measurement -- the bytes, the cycles, the
staging, the hold -- and **not one of them says whether the thing reads** on a
160x100 screen in four greys. That is a judgement, it is a person's, and it is
made on one artefact, **four panels, left to right**:

    1. ORIGINAL      le disque, decode par effect_anim.py
    2. TI normale    ce que la recette livrerait
    3. TI gain       moins d'images, pour le budget disque
    4. TI contraste  seuil plus serre, coeur plus blanc

**Always offer the three.** A verdict on one picture is a verdict with nothing
to compare it against; the person is choosing a point on a trade, so show them
the trade. Each caption carries **that panel's own size and frame rate**,
because the disk saving is bought in frames per second and in nothing else:
Fire 2's gain variant is 3.9 KB against 7.0, and it is 4.3 fps against 15.0.
And the contrast variant is often *bigger* than the normal one -- a tighter
threshold drops fringe pixels but compresses slightly worse -- so **contrast is
a legibility choice and never a budget one.**

**AIM FOR UNDER 10 KB.** The target is **30 nominal, then 20 secondary, then
20 optional ripped effects** (user, 2026-12-14; the list and its factoring are
`campaign/EFFECT_PLAN.md`; rip in that order), not every ability: a shipped
effect weighs **5-7 KB**. Pack I has room for about 65 of the 68 left, the tightest
later packs for 45 to 65 (`campaign/CHAPTER_WEIGHTS.md`, 2026-12-31), so every
kilobyte saved on a bank is an effect more. Anything much above ten kilobytes is
spending somebody else's budget. If a bank will not come down to that, the lever
is the frame count (`--ram N`), not the scale -- see §11h.

**Why panels 2 to 4 have to be the real battle,** and not a preview of the bank.
A bank rendered on a flat background has lied twice already, and both cost a day:

* about the **framing** -- an effect taller than the camera's reach runs off the
  top of the screen for its whole length, and a contact sheet never shows it
  (§11a);
* about the **contrast** -- a white core over a white sky is invisible, and only
  the real scenery says so (§11e, and the grey body RS_BEAM had to be invented
  for exactly this).

Pin it with `ti-view --decision`: it lands in the gallery's red "À décider"
batch, which is what the person is being asked about right now.

**AN EFFECT §0b ROUTES TO A PRIMITIVE GETS A DIFFERENT SHEET.** The four-panel
one is a bake sheet, and for Holy and Meteor its three TI panels came back as
an empty sky -- which is true and useless: it says the bake fails, not what the
effect should look like. When the primitive is the answer, the artefact is a
film of THAT, on the same board. Both of those already have one in the
session's scratchpad and they read perfectly well. **Do not ask a person to
judge a picture of a method you have already ruled out.**

### THE PS1-vs-TI REEL: NAME IT AFTER THE EFFECT, AND PRINT THE TI's fps

Once a bank is under 10 KB the artefact to pin alongside the sheet is
`swordart_gif.py`'s reel -- the original on Gariland on the left, the carrier's
own framebuffer on the right:

    swordart_gif.py 170 --abil 0x0a2 --keep 5,9 \
        --ps1 x/swordarts/e170/ps1 --out-dir x/swordarts
    # -> x/swordarts/hellcry-punch-ps1-vs-ti.gif

**`--out-dir`, never `--out e170-....gif`.** The file is named after the
effect, from `effect_names.json` (the disc's `g_battle_effect_ability_ids`
inverted, §1), slugified: `hellcry-punch`, `icewolf-bite`, `shellbust-stab`.
A gallery of thirty `eNNN-ps1-vs-ti.gif` is unreadable to the person giving the
verdict, who knows the blow by its name and not by its file number -- and the
number is already on the sheet, in `EFFECT_CHOICES.md` and in the export line.
Only an effect `effect_names.json` does not name falls back to `e%03d`.

**Both panels carry their frame rate**, because the two sides do not run at the
same one. The PlayStation plays an effect at a fixed 30 fps; the TI bank holds
each kept image for several of the original's ticks, so it plays
`30 * images / ticks` -- 15.0 fps for all four Sword Arts, which is the same
figure `effect_review.py` prints on the sheet. Without it the reel reads as
"the TI is slower", when what it says is "ten images over the original's
twenty ticks". The caption is `<nom>  -  PS1 Gariland  30.0 fps` on the left
and `TI Gariland   <octets> o   <fps> fps   <N> img` on the right.

### AND IT PLAYS AT x1, OR IT SAYS NOTHING ABOUT THE PACE

**The two sides do not share a clock.** The PS1 film is one libretro frame a
picture at **59.5 fps**; the carrier writes one picture an **engine frame, 30
fps**. Those are `effect_review.PS1_FPS` and `TI_FPS`, and a reel that ignores
them is a lie about the one thing half the verdict is made of.

Two ways to get it wrong, both found on 2026-12-02 on reels that had already
been pinned:

* **pairing the windows frame for frame.** `max(len(ps), len(ti))` frames and
  each side indexed proportionally stretches the SHORTER window over the
  longer one's length. Icewolf Bite's TI window is 0.70 s against the
  original's 1.75 s, so the calculator was played 2.5x slow -- and the slower
  it looked the more it looked like the bank's fault;
* **a flat `duration=` on the GIF.** 90 ms a frame on top of that slowed both
  sides again by 2.7. The calculator ended up about **6x** slow and the
  PlayStation **2.7x**, and nothing on the picture said so.

The fix is one real-time timeline, not two frame counts: span =
`max(len(ps)/59.5, len(ti)/30)`, one frame every **50 ms** (20 fps -- a GIF
counts in hundredths, browsers turn anything under 20 ms into 100 and nothing
under ~50 plays evenly), each side indexed by **its own** rate at that instant
and holding its last picture once its own window ends. Uniform 50 ms, so x1
and no stretch factor to declare.

**Both panels print their own length** (`2.29 s` / `0.77 s`), because they are
not the same: the original's staged ability carries the dim, the approach and
the camera's return, the bank only the drawn images. Without the figures the
short panel's freeze reads as the capture having died.

**And check the frame count after writing**, because PIL drops a frame
identical to the one before it -- with a uniform duration that silently
shortens the reel's real time. `swordart_gif.py` nudges one corner pixel per
frame so no two are ever byte-equal, then counts what landed in the file and
fails rather than ship a reel that is quietly short.

**One honest caveat on the TI's 30.** It is the engine's nominal rate and what
the carrier's film assumes. A frame that DRAWS an effect is over the 360,000
budget (the four Sword Arts peak 351k-409k, Meteor 418,810), so on hardware
those particular frames run up to ~15 % long. The reel is therefore the
engine's intended pace, not a stopwatch on a Titanium; when the pace itself is
the question, film it in TiEmu with `ti-gif`.

### THE REEL'S BOARD IS A DUEL. THE SHEET'S IS THE CAPACITY WORST CASE.

`effect_review.film()` installs `descriptor13`, the thirteen-actor board the
cycle gate prices -- right for a SHEET, which is also a price tag. A reel is
only a picture, and Gariland's nine bystanders stand in it. One of them, a
black silhouette with a white rim at the left edge, read as a vertical bar
somebody had forgotten to erase and cost a whole round of "is the bank drawing
that?" It was not: the same shape is in frame 0, before the effect, and in a
film made with an EMPTY bank.

**That empty-bank film is the test to run** whenever something on a TI panel
cannot be placed. Export any emitter that draws nothing (`E170 --keep 0` gives
a 29-byte bank, one image, head 0), stage it on the ability, film: whatever is
still on the screen belongs to the board, the map or the UI, and no amount of
`--keep` will move it.

`swordart_gif.py` therefore films a **duel board**: the carrier stages
`act_start(8, 10)`, so units 8 and 10 are the blow and every other unit is
walked onto the walkable tiles FARTHEST from the victim. They cannot simply be
removed -- `st.atk`/`st.tgt` are indices and the harness asserts `NUNIT > 10`
-- so they are parked out of shot instead. The sheet keeps the thirteen.

### BOTH PANELS ARE ON THE MAP. There is no decision tile without `--set`.

A tile whose left panel is `effect_anim.py`'s quads on black is **not a
comparison and must never be pinned**. It puts a shape next to a scene and asks
a person to judge a transcription from it, which cannot be done: it carries no
scale, no background, no framing and no contrast -- and those four are the
whole of what goes wrong between the disc and the calculator.

    # LA tuile de decision, les deux panneaux sur le terrain
    effect_review.py 47 --abil 0x02c --prim 3 --ticks 64 --head 66 --global \
                        --set 0x0c --index 12      # <- Meteor
    effect_review.py 15 --abil 0x00f --prim 2 --ticks 77 --head 66 \
                        --set 0x0a --index 15      # <- Holy

`--set SET --index N` is what switches the left panel to `battle_frames()`: the
original playing the ability in a real Gariland battle, whole screen, cached
under `x/fx-review/ps1-eNNN/`. `effect_film_ps1.py --help` carries the pairs
(`0x0c 12` Meteor, `0x0a 15` Holy, `0x0b 1` Fire 2, `0x0b 15` Flare,
`0x0c 0` Haste, `0x1d 0` Stasis Sword). The emulator run takes minutes and is
cached, so there is no excuse for skipping it after the first time.

**The quads-on-black view is a DEBUG view and it is yours alone.** Use it to
check a decode, to find an emitter, to see a shape without a background. Never
put it in front of a person as the thing to compare against.

And the omissions it hides are not small: pinned without the map, Meteor's
sheet showed a left panel that ends in darkness and a right panel in which
nothing happens at all. With the map, the same two panels say in one look that
the original's climax is a mass of fire over three quarters of the screen and
that ours was a five-pixel pebble.

**AND WHEN THE VERDICT IS IN, WRITE IT DOWN.** The chosen variant's
`effect_export.py` line goes into `campaign/Makefile`, and its row into
`campaign/EFFECT_CHOICES.md` with what the other two cost and what was being
weighed. The disc is the source of truth and the bank is a derivative: the only
way to make the same picture again in a year is the exact command that made it,
and **a bank in `data/` whose command was never recorded is a dead end**. Clear
the `ti-view` marker once the row is written.

---

## 0. The budget you are spending

**LE PLAFOND N'EST PLUS 360,000 MAIS ENVIRON 310,000** (2026-12-01). Les formes
tournent depuis une image de module, MOD_FX, que `module.py` construit
`-mpcrel`: mesuré, +16,3 % sur les frames qui dessinent (Meteor 418,810 contre
356,520 en resident). C'est une propriete de l'image, pas d'un effet, et elle
s'applique a tout ce qui sera ajoute. Le depassement actuel est accepte
(`campaign/COMBAT_FX.md`), mais un effet neuf se dessine contre 310,000.

La grille qui le voit est `check_capacity_render.py --fx-image`; sans le
drapeau le porteur garde les deux moities et mesure l'ancien chiffre.

                              13 acteurs      11 acteurs (le vrai Gariland)
    la frame                     360,000           360,000
    une frame servie            -139,106          -121,782
    = pour l'effet               220,894           238,218   <- ce que vous depensez
    sur une frame de compo.       22,070            28,822   <- 4 frames par action

Spend against the **13-actor** figure: it is the capacity worst case and the one
the gate is set on. The real Gariland board leaves 8 % more, which is margin and
not budget. Measured on both (`check_capacity_render.py --case battle-fx
--combat-fx --fx-keep [--actors 11]`); on the real board the kept picture takes
the median from 242,276 to 179,950 and the floor from 139,668 to 121,782, with
27 frames of 90 served and 3 compositions.

An effect is shown at **15 fps**, so one of its frames is spread over two
display frames: the figure to compare against `220,894 * 2 = 441,788`.

**The composing frames are not avoidable yet.** They land at the focus
transitions (measured: `act_t` 16 and 46, four frames each) and every effect's
own peak sits 39 to 68 % through its window -- so the one at ACT_HIT collides.
Four of the seven have a narrow hot zone and can be scheduled around it; Flare
and Meteor cannot. Nothing in this recipe fixes that; it is the open problem.

## 0a-bis. PRE-VERIFICATION: look at both, yourself, before showing anything

**Switch: `PRE_CHECK` — on by default. The user turns it off by saying so, and
it is then skipped entirely. Say which it was in the report.**

§0a says no effect ships without a human verdict. This is what happens BEFORE
that verdict is asked for, and it exists because asking for it too early cost
ten round trips on Meteor alone: each one was me guessing a number, showing a
sheet, and being told it was wrong. The human is the judge of the LOOK. They
are not the debugger of the transcription, and must not be used as one.

So, up to **three** passes, and you do all three yourself:

**THIS IS DONE BY LOOKING AT IMAGES. Not by reading numbers, not by writing
a summary and comparing summaries.** A sentence hides everything that matters:
"a cloud rises" is true of a bell, of a band and of a blob twice the width of
the screen. Build the contact sheets, OPEN them, and look.

1. **Build a contact sheet of the original and look at it.** Not the decoder's
   quad dump -- the effect playing in a real battle (`effect_film_ps1.py`).
   Twelve frames spread across the window, laid out six by two, and then a
   SECOND sheet densely sampled wherever the first one jumps. Open both.
2. **Build the same sheet of yours and look at it.** Same frame count, same
   layout, from the TI panel of the review sheet -- which is the real engine
   (`build_carrier` compiles `check_capacity_render.c`, which includes
   `gariland.c`), not a preview of a bank.
3. **Put the two sheets one above the other and look at THAT.** One image,
   the original's row on top and yours underneath, frame for frame. The
   question is never "is it pretty", it is **"is it the same thing"** -- and
   the answer is visible in a second when the rows are stacked and invisible
   when they are described.
4. **Fix and repeat, at most three times.** If the third pass still disagrees,
   STOP and say what disagrees and why you could not close it. Three rounds of
   your own are cheap; ten of the user's are not.

What stacking the rows caught that nothing else did: Holy's whole closing
phase was missing (**a column of white balls rising out of the ground**, a
third of its running time); Meteor's camera chase was invisible; Holy's bell
was a band glued to the bottom edge. None of those is findable in a number.

**AND WHEN IT DOES NOT FIT, §2 DECIDES WHAT GOES -- keep the object, drop
the light.** That rule is not only about which emitters to bake: it is the
budget rule too. Meteor's chosen trim is `0,2`, *le rocher*; Holy's is
`mesh,0,1,2`, *le pilier et le faisceau*. So when a primitive is over the
frame budget, what gives is the BLOOM -- the enormous white sheet is the
light -- and never the rock, the pillar or the camera move that carries the
idea. Spending four hundred thousand cycles on a 160x94 blob while the thing
the effect is named after is four pixels wide is the rule applied backwards.

**A STRAY FRAME IS A BUG IN THE SHEET UNTIL YOU HAVE FILMED THE ENGINE.** Two
images at the head of every TI panel showed the effect before the effect
started, and the guesses were all about the engine: a leftover clock, a static
that survived, the GIF's loop. Filming the carrier directly and looking at its
first eight frames took one minute and they were clean. The fault was in the
sheet: the carrier ends with `sw_write_png(argv[4])`, which with a `%d` in the
path writes a file literally called `f%03d.png` holding the LAST screen of the
run -- and `%` sorts before `0`, so `sorted(glob('f*.png'))` handed that ending
back as the panel's first frame. Every panel ever filmed opened on its own end.

**And verify on the ARTEFACT YOU ARE ABOUT TO SEND, not on the engine.** The
single most expensive mistake in this whole file: Meteor's camera pan was
traced in the engine at 46 rows and reported as working, ten times, while the
review sheet showed zero -- the sheet's window started at the blast and cut the
climb off. The user judges the sheet. Measure the sheet.

    # ce que ca donne, mesure et pas devine
    decalage de la carte, image par image, sur la PLANCHE -- pas sur le film

## 0a-ter. THE PIVOT DESCRIPTION: write the effect down before you draw it

**Nothing is coded until this exists.** It is half a page, it lives in
`campaign/EFFECT_CHOICES.md` beside the effect's row, and every line of it is
either a measurement or a quotation -- never a recollection.

It exists because the two effects that cost the most round trips failed the
same way, and it was never a coding mistake: **the thing the effect is named
after was drawn at a tenth of its real size, and the loudest second of it was
drawn as a blank screen.** Both were a failure to understand the effect, and
you cannot debug an understanding that was never written down.

### The form

    EFFET    <nom>   E<NNN> / 0x<abil>
    SOURCES  film   effect_film_ps1.py <set> <index>   -> x/fx-review/ps1-eNNN
             phases effect_phases.py x/fx-review/ps1-eNNN --rows <N>
             table  effect_shape.py <id> --name <nom>   -> fx_shape_<nom>.h
             code   sources/fft_decomp/<fichier>:<fonction>
             texte  <une description exterieure, si tu en trouves une>

    SUJET    <l'objet que l'effet EST>          <- §2 : ce qu'on garde
    LUMIERE  <ce qui l'entoure>                 <- §2 : ce qui saute en premier

    PHASES   une ligne par phase, sortie d'effect_phases.py, avec
             les images, la duree, la luminosite et le % d'ecran couvert

    FOND     l'original : <noir / clair>        la TI : <blanc (§11e)>
             -> <ce que l'inversion impose aux niveaux>

    CAMERA   <ce que la camera fait, en lignes d'ecran>

    TABLE    ligne a..b   -> <phase>
             lignes VIDES -> <ce qu'elles sont vraiment>

### The four questions it forces, and why each one has already been got wrong

1. **WHAT IS THE SUBJECT, AND HOW BIG IS IT?** `effect_phases.py` prints the
   share of the screen the effect covers, frame by frame. Meteor's mass reaches
   **82 % of the screen**; it was drawn five pixels across. That single number
   is the difference between a fireball and a pebble, and it is free to read.

2. **WHAT DO THE EMPTY ROWS OF THE TABLE MEAN?** `effect_shape.py` writes the
   largest blob per frame, and **a frame with no largest blob is almost always
   the frame the effect is BIGGEST on** -- when every pixel is lit there is no
   blob to find. Meteor's rows 16 to 27 are empty, and rows 16 to 27 are its
   climax. Reading them as "nothing happens here" drew a blank screen over a
   fifth of the effect. Line the phases up against the table *once*, in the
   pivot description, and the empty rows get a name.

3. **WHICH WAY ROUND IS THE BACKGROUND?** The original casts a bright effect on
   a sky it DARKENS to a mean of 7. The TI's sky is white and `fx_dark()`
   cannot darken white -- the dim is defined to preserve it. So a bright mass
   transposed faithfully becomes **invisible**, and the honest transposition is
   the photographic negative: a dark body with a bright heart. Write down which
   way round the original is; it decides every level you pick afterwards.

4. **IS IT ANCHORED TO A VICTIM OR TO THE SCREEN?** An effect whose index entry
   carries `*` is global, and the decoder's frame is already a screen with the
   effect file's own camera applied. Converting it to feet-relative through
   `FX_KEY_FEET_X/Y` counts the pan twice: Meteor's camera climbs ninety-five
   rows, so the victim's feet sit a hundred and fifty rows down and the mass
   lands off the bottom of the screen. And `fx_play` returned early whenever
   the victim was off screen at all, which during that climb is **the whole of
   the effect's loudest phase**.

### The outside sources, and what they are good for

**`finalfantasy.fandom.com` is the one to try first** and it answers without a
captcha. On Meteor it corrected a premise in one line -- it is TIME magick and
not black, cast over twenty-five tiles, "warping space-time to bring an
enormous meteor down on the battlefield". *Enormous* and *twenty-five tiles*
are the vocabulary that made the impact wide and flat instead of a disc, and
the shape table's own row 28 (57 wide, 18 tall) says the same thing in numbers.

Look the ability up -- a FAQ, a mechanics list, a wiki, the decompilation's own
function name. What it buys you is **the vocabulary**, not the numbers: that
Meteor is "a meteor called down on the area", that Holy is "a pillar of light".
That is what names the phases and tells you which one is the SUBJECT when §2
asks. **Never take a size, a duration or a colour from a description.** Those
come from the film, and only from the film; a page that says "a huge explosion"
and a measurement that says 82 % of the screen are not the same fact, and only
one of them can be drawn.

`sources/fft_decomp` is the third source and the most precise one: it names the
generator and carries its geometry in a comment. Use it to settle what the
effect IS made of when the film and the table disagree.

### WHAT A PRIMITIVE WEIGHS, AND IT IS NOT "0 BYTES OF ARCHIVE"

A drawn effect costs no archive, and saying only that hides the space it does
take, which is the most expensive space in the project: the PROGRAM. Measured
by building the 68000 binary with and without each one:

    programme complet                    63 385 o
    sans fx_meteor                       61 790 o   ->  Meteor  1 595 o
    sans fx_holy                         61 137 o   ->  Holy    2 248 o
    sans les deux                        58 803 o   ->  ensemble 4 582 o
      dont tables   fx_shape_holy.h  77 x 5 = 385 o
                    fx_shape_meteor.h 64 x 5 = 320 o

The 739 bytes between `1,595 + 2,248` and `4,582` are the drawing primitives
the two share, which the linker only drops when both go.

Against a bank: Meteor's measured 11.5 KB of archive for 64 images at 11 fps --
and §0b refuses it anyway. **Both primitives together are 4.6 KB of program,
less than half of one bank, for two effects that fit in none.** Quote that
line, and `prim_bytes()` puts it on the sheet.

### THE WASH'S LENGTH IS A MEASUREMENT, NOT THE TABLE'S ROW COUNT

The two bytes after the head in an `ffex` row are how many engine TICKS the
wash lasts, and for both primitives they were set to the number of rows in the
shape table -- 64 for Meteor -- because one tick a row is the obvious reading.
It is the wrong one, and it makes the whole effect play **three and a half
times too fast**:

    l'original, mesure sur le film   effect_phases.py   8.64 s
    la TI, 64 ticks a 30 fps                            2.13 s

Nobody sees that as "the effect is fast". They see it as whatever part of it
they were watching being too short -- *"le scroll qui va vers le bas doit durer
beaucoup plus longtemps"* -- and every attempt to fix that one part by moving
its own numbers is chasing a symptom. **Take the duration from
`effect_phases.py` and set the ticks to it: `ticks = duree x 30`.**

The table does not have to grow with it. Sixty-four rows over a hundred and
fifty ticks is a shape that steps at 12.8 fps, which is about what the
original's own art runs at. **But the CAMERA must be interpolated** between the
rows: a framing that jumps three rows and then waits reads as a stutter where
the whole point is a long, even fall. The shape may step; the framing may not.

And watch the budget when you do it: a longer wash does not change the cost of
a frame, but an interpolated camera moves on EVERY frame instead of every
third, so every frame of the pan now pays the slide (`fx_keep.inc`) instead of
one in three.

### What a level ladder costs, which decides how many levels you get

Four greys read better than two -- a dark body against a white sky and a white
heart against the body are both a full step of contrast, where a black rim
round a white centre is a RING. But the levels are not free and the price is
not where it looks:

    4 ellipses imbriquees, taille de l'impact       fx_play  281,386
    les memes 4 niveaux en BANDES concentriques     fx_play  404,690   <- pire
    2 niveaux : corps gris fonce + coeur blanc      fx_play  153,680

**The cost is the CALL to `fx_wide_row`, not the bytes it writes.** Bands write
every pixel once instead of four times and are still worse, because four long
spans a row beat seven short ones. So the lever is the NUMBER OF LEVELS, never
the overdraw -- and two of them, chosen for contrast, is what fits.

And past about seven tenths of the screen a shape stops being a shape:

    une ellipse quasi plein ecran                            127,000
    deux memsets couvrant les memes pixels                     5,000

A frame has roughly **148,000 cycles** for `fx_play` once the board, the kept
picture and the dimming are paid for. Price the primitive against that number
and not against the budget, which is already spent.

**And when you have to trim, trim the HEIGHT.** A filled shape costs its ROWS,
not its area: every row is a loop turn and a `fx_wide_row` call, and the span
inside that call is nearly free by comparison. Measured on Meteor's impact:

    45 large x 28 haut     366,672        48 x 24     ~356,000
    42 large x 28 haut     365,892   <- 3 px de moins en largeur : -800
    52 large x 24 haut     355,384   <- 10 px de PLUS en largeur, 4 de moins
                                        en hauteur : -11,000

Which is luck as well as arithmetic here: the original's impact IS wide and
flat, so the cheap direction and the faithful one are the same one. Check that
before taking it -- an effect whose subject is a column pays its height, and
then the height is not what gives.

### Then, and only then, §0a-bis -- and it is not optional

The pivot description says what to draw. **It does not say whether you drew
it**, and the gap between those two has been the whole cost of this file. So
the image check of §0a-bis runs on every iteration, against the same artefact
the person will be shown: the original on the map above, yours on the map
below, stacked, looked at. Three passes of your own; never ten of theirs.

---

## 0b. BAKE OR DRAW? Decide this BEFORE you trim anything.

Two roads leave the disc and only one of them suits a given effect.

* **A BANK.** The composite picture, one bitmap a displayed frame, cropped to
  its own box and blitted. What the sword arts and Fire 2 take.
* **A PRIMITIVE.** An `@N` entry in `ffex` naming one of the engine's own
  renderers, which draws the shape from numbers. No archive, no pool, no
  unpack, and **zero bytes**. What Holy Explosion takes.

### WHICH KIND IS IT? `references/effect-catalog.md` SAYS, FOR ALL 512.

Look it up before anything else. It is generated by
`games/fft/tools/effect_catalog.py` from the decompilation
(`sources/fft_decomp/src/effect/effect_eNNN_<generator>.c`, which names every
MIPS overlay by the routine it runs) and from the disc:

    401 slots used of 512     291 PICTURES     110 GENERATORS

A PICTURE has no overlay -- it is a cast of quads and it ships as a bank, full
stop. A GENERATOR is a routine on the PlayStation and is the ONLY kind that may
ship drawn; even then it is a candidate, not a verdict, because an overlay
carries a complete data file behind its code and can be ripped as pictures when
that reads better. Twenty-five routines cover the 110, four of them
(`ring_mesh`, `ring_stack_mesh`, `textured_quad_grid_4x4`, `polar_mesh`) more
than a hundred.

All nine of the abilities below are PICTURES in that table. Had it existed on
the morning of 2026-12-02 it would have ended the question in one look.

### THE RESIDENT RUNNING OUT OF ROOM IS NOT A REASON TO DRAW IT  (2026-12-02)

The three tests below are the **only** grounds for routing an effect to a
primitive. Not the archive, not the pool, and above all **not the battle
resident's 65,514-byte ceiling**. This was got wrong on the day the nine ripped
effects came back: restoring their banks put the resident at 66,128 bytes, 614
over, and the answer taken was to re-extract all nine as shapes and draw them.

**That trade does not exist.** A bank holds the disc's own pixels; the shape
table holds five bytes a tick -- `dy, cx, cy, rx, ry`, the bounding box of the
largest blob -- and the program on top of it is a list of `cone` and `dot`
calls. **The picture is not degraded, it is discarded at extraction**: Stasis
Sword came out a white crenellated spike standing still in the middle of the
board where the original is a blue flame that leaps and twists. Nobody asked
for that, and no amount of texture work on a cone brings it back.

And the arithmetic says what the mistake really was: the nine banks cost
~5,600 bytes of ARCHIVE each, which was never scarce, and the shortfall was
**614 bytes of resident RAM**. The picture was sold to pay a debt owed in
another currency.

**When the resident is full, move code out of it, not pictures.** The bank path
-- ZX0 unpacker plus blitter, measured at 1,387 bytes -- runs at drawing time,
and drawing already lives in the module image (`FX_DRAW_HALF`). It is resident
out of habit. Pool conflicts are an allocation problem and are solved by
re-allocating. The effect that ships is the one the person said yes to.

**Procedural is the exception, and it is a small one.** Roughly thirty
parametrised generators cover the disc's hundred and ten "code" files (§10b);
Holy and Meteor are of that family and were accepted on their own merits. Every
other effect -- all six sword arts, Fire 2, Flare, Haste -- is a picture, and
ships as a bank.

### AN EFFECT THAT IS A PICTURE STAYS A PICTURE. There is no later.

Not for the resident, not for the archive, not for the pool, not to hit a
deadline. If a bank will not fit TODAY, the thing that moves is the code, the
allocation or the export budget -- never the format. A bank converted to a
primitive is a decision that cannot be undone by a measurement, because the
pixels are gone from the build.

**And the bank road scales, which is the whole point of refusing the trade.**
Measured 2026-12-02 on the nine, re-exported against the pool that exists
(`--pool 12816,3000,416`) and packed even when they take a single part:

    ffe172 Dark Sword      3,012      ffe163 Stasis Sword    5,223
    ffe166 Lightning Stab  3,557      ffe032 Haste           5,354
    ffe165 Crush Punch     3,870      ffe164 Split Punch     5,540
    ffe173 Night Sword     4,423      ffe017 Fire 2          6,935
    ffe031 Flare           4,588
                                      nine banks: 42,502  -> 4,722 each

    50 effects   236 KB      70 effects   331 KB      target 350 KB

What does NOT grow with the count:

    the battle resident   0 bytes an effect. The unpacker and the blitter are
                          paid once, and since 2026-12-02 the blitter is in
                          MOD_FX with the rest of the pixel work.
    the pool              bounded by ONE effect, never by their number: a bank
                          is borrowed for its wash and given back.
    `ffex`                about 12 bytes an entry. Seventy of them is 840.

So the cost of the fiftieth effect is its own archive and nothing else. That is
what "scalable" means here, and it is why the picture never has to be sold.

**A big effect wants the primitive, and the bigger it is the more it wants it.**
A bank pays per drawn byte, so its cost grows with the AREA of the picture: a
thin blade is cheap at any height and a disc that fills the screen is ruinous.
A primitive pays for the shape's description, which does not grow at all --
Holy Explosion's ring stack covers the screen for 41 ticks and costs nothing on
disc, where the same thing baked would not fit the pool for a single frame.

**Three mechanical tests, any one of which routes it to the primitive.** Run
the export once and read them off; none needs a judgement:

    hauteur au-dessus des pieds > 82      the camera cannot frame it
    boite max  >  roughly 100x80          the box is most of the screen
    N images sur M  with N/M < 1/2        the pool cannot hold it

Measured, on the three that failed this way:

    Holy    E015   boite 125x143   128 px   16 images sur 77 (21%)   echelle 0.282
    Meteor  E047   boite  34x115   167 px   64 sur 64 mais echelle 0.080
    Meteor  E047   boite 142x236   120 px    1 image sur 70 (1%)     --fit 400

Read the Meteor rows together: at the scale that fits the camera's height
budget the rock is an eighth of its size and invisible, and at its real size
the pool holds **one frame of seventy**. There is no setting between those two
that works, and hunting for one is the day this section exists to save.

Both of those **now ship drawn**, which is how this section's advice was paid
for: Holy is `fx_holy` (`@2`), a wide white column with dark seams coming down
out of the sky and a dome that opens over the map, and Meteor is `fx_meteor`
(`@3`), a lit rock crossing the picture and the same dome with its edge dented.
Zero bytes of archive between them, 348,780 and 342,652 cycles on the 13-actor
gate. **What they cost is cycles, not disc**, and §11k is the whole of what
that costs, how to not spend it, and -- first -- where to find the look that
was already accepted instead of inventing one.

**The tell before you even export:** `--ti-plan` prints `played` and the cost,
and `effect_rip.py`'s header says which files are MIPS overlays. An effect that
is a routine on the PlayStation is usually a routine here too (§10b, where
thirty generators cover a hundred and ten files).

## 0c. HOW BIG? Only the original playing a real battle can tell you.

    effect_film_ps1.py SET INDEX OUT        then measure the effect against a unit

`effect_anim.py` draws the quads on black. That answers *what shape is it* and
says **nothing whatever** about *how big is it next to a soldier* -- and the
second question is the one `--scale` answers. Guessing it from the decoded
shape got Haste exported at nearly twice the size the original plays it, and
the error was invisible until the real battle was filmed beside it.

So: stage the ability on the PlayStation, film the battle, and measure. The
unit in frame is the ruler.

    Haste on the PS1    effect 58x64 px, a soldier about 35 -> x1.6 a unit
    on the TI           a unit is ~26 px -> aim for ~34 px above the feet
                        which is --scale 0.55, and 0.9 was twice too big

**Do this before choosing a scale, not after a sheet looks wrong.** It costs
one emulator run and it is the only measurement in the whole recipe that the
decoded data cannot give you.

## 1. Find it and decode it

Ability to effect: `g_battle_effect_ability_ids`, and the "2" spells are
separate abilities with separate files (`effects.md` §"The 2 spells"). Then:

    effect_anim.py <id> --cast        les emetteurs
    effect_anim.py <id> --timeline    chaque dessin, en ticks
    effect_anim.py <id> --render DIR  une PNG par frame, plus un GIF

`--map-centre x,y,z` is the one thing a preview cannot know (Gariland's roof
tile: `42,96,0`); an effect anchored to the map centre needs it.

### WHICH EFFECT IS THIS? `effect_names.json` SAYS, FOR 391 OF THEM  (2026-12-03)

**An effect file holds no name**, and no table on the disc maps a file to a
word. The disc holds the other direction, and inverting it is the whole trick:

    g_battle_effect_ability_ids  0x801b63f0 (BATTLE.BIN), 492 s16
        ability id -> effect id, masked 0x1ff; negative = this ability has none

and the effect id IS the file number. So E173 is named "the file Night Sword
plays", because ability `0x0a5` points at it. `effect_names.py` does this and
writes `effect_names.json`, which is committed: 391 of the 401 non-empty files
get a name, 10 are played by no ability at all (events, a summon's own stages),
and 20 are shared -- Cure and the nine Arithmeticks selectors all run E001.

The nine shipped banks, finally in words:

| file | ability | file | ability |
|---|---|---|---|
| E017 | Fire 2 | E164 | Split Punch |
| E031 | Flare | E165 | Crush Punch |
| E032 | Haste | E166 | Lightning Stab |
| E163 | Stasis Sword | E172 | Dark Sword |
| | | E173 | **Night Sword** |

**The ability names are not on the disc** in a form worth parsing; they come
from FFTPatcher's `EntryEdit/EntryData/PSX/AbilityEffectNames.xml`
(github.com/Glain/FFTPatcher). **Despite its name that file is indexed by
ABILITY id, not by effect id**, and reading it the other way is the trap: it
would call E163 "Icewolf Bite" and E173 "Space Storage", both wrong, and both
plausible enough to ship. The check is the disc's own table -- XML[0x09b] =
"Stasis Sword" and `g_battle_effect_ability_ids[0x09b]` = 163, the file this
project ripped and the user approved under that name. Ten of ten agree.

And **ffhacktics.com cannot be read by an agent**: every page returns 403
through Cloudflare, to a plain fetch and to a real browser alike, and
web.archive.org is refused as well. The wiki is still the right reference for a
human to open; it is not a source a tool run can rely on. FFTPatcher's
repository on GitHub is, and `gh api repos/Glain/FFTPatcher/...` reads it
without a browser.

## 2. Keep the object, drop the light  **(human)**

    effect_anim.py <id> --ti-roles

per emitter: its share of the cost, its share of the peak frame, and two
measurements of its texture --

* **rim**, the lit edge of the silhouette over the window's mean. An object
  stops at an edge that is still lit (1.30, 0.98, 0.92); a glow has faded by
  then (0.13, 0.11).
* **radial**, luminance against distance from the centre. A blob is bright in
  the middle (-0.92); a beam is not (-0.01).

**They rank, they do not decide.** Haste's roman numerals score like a glow and
Flare's halo like an object. Make a contact sheet of each emitter's cells and
look at it. Then `--keep 0,1,2` (and `mesh` for the native renderers).

**Haste is the same trap as Fire 2, in a different costume.** Its identity is
the green roman numerals rising around the unit -- and they are emitter 2, six
hundred sprites of them, which the chosen trim `1,3,4` threw away for the two
rings. With `1,2,3,4` at 0.55 it is 42x53, 34 px above the feet, 28 images and
5,600 bytes. **The emitter that carries the most sprites is usually the one
people would name the effect by.**

**And on an elemental spell the rule can invert outright.** Fire 2's emitter 0
is far the biggest -- 1,716 sprites, 424,726 of the 430,578 mean -- and emitter
1 carries **290 flat quads**, which is the signature of the light. Keeping 0 and
dropping 1 gave a clean 5,196-byte bank in which **the fireball did not exist**:
emitter 0 is only the trail that descends and curls, and the explosion everybody
means by "Fire 2" IS the flat-heavy emitter 1. A big flat quad is how an
elemental spell draws its BODY, not just its glow. The census ranks; the contact
sheet decides; and §0a decides again on the real board.

The sets that were chosen:

    Stasis Sword  0,2,3,4,5,6,9,10   les blocs de glace et la pointe
    Night Sword   0,1,2              la boule, la lame, la trainee
    Split Punch   0,1,8,11           la colonne, ses deux eclats, l'impact
    Crush Punch   0,3,5              la pointe, le nuage, les lames de sol
    Lightning Stab 0,1,2,7,8         la colonne, les deux eclairs, la gerbe
    Dark Sword    0,3,4              le croissant et ses deux gerbes
    Holy          mesh,0,1,2         le pilier et le faisceau
    Cure 4        12,13,mesh         le dome et ses motes
    Flare         4,5                la boule, ses deux instances
    Haste         1,3,4              les deux anneaux et leur queue
    Meteor        0,2                le rocher
    Fire 2        0,1                la trainee ET la boule (voir ci-dessous)

**What the trim is worth, measured on the four sword arts that had it last:**
Split Punch 7,345 -> 6,185 o, Crush Punch 4,489 -> 3,859, Lightning Stab
2,957 -> 2,614, Dark Sword 3,867 -> 3,521 -- between 9 and 16 %, not the third
that was hoped for. The per-row span encoding already drops the empty space and
ZX0 compresses a dozen near-identical puffs almost to nothing, so dropping them
buys little **in bytes**. It is still worth doing, for the picture: Dark Sword's
two haloes are a white disc that swallows the whole tile on a 160x100 screen,
and the crescent alone reads at a glance. **Trim for legibility; the bytes are a
bonus.**

## 3. Check the trim still covers the action

    ti_window(ims) -> (premiere, derniere, fraction vide)

A kept set that stops in the middle leaves a hole the action still sits
through: Haste's object-only set ended at frame 24 of 52 until its tail emitter
went back in. Both corrections that were needed cost **nothing at the peak**
frame -- check before paying for one.

Then **play only that window**: 33 to 57 % of every effect's length draws
nothing, and cutting it is free.

## 3b. Where an effect goes. Learn this once.

**`f[i].y - st.camy` IS the unit's feet row.** `draw_unit_covered` is handed the
same y and subtracts `UNIT_FOOT` itself before blitting its 26 rows. The
procedural primitives in `fx_play` are handed `by + UNIT_FOOT` instead, which is
**21 px lower** -- that is their own convention and not a general one. Copying it
put Stasis Sword's ice pillar in the river below its target.

**The anchor is NOT always the feet, and the file says which.**
`battle_effect_resolve_target_render_coords` copies the unit's **own screen
coordinate record** -- the point it is drawn about, its body -- and lowers Y to
the tile's surface **only** when the effect's flags section carries
`EFFECT_FLAG_TERRAIN_HEIGHT_ADJUST` (0x08), and then only if the tile is lower:

    if (height < out->vy) out->vy = height;

Section 6 is that flags section (the header's `flags_section` at 0x18); its
first word carries the bits. `--ti-plan` prints the verdict. Read over the
seven:

    Stasis Sword  0x0b  au sol      Flare   0x41  sur le corps
    Night Sword   0x0b  au sol      Haste   0x00  sur le corps
    Holy          0x6b  au sol      Meteor  0x31  sur le corps
    Cure 4        0x0b  au sol

**Both sword arts are ground-anchored**, which is what the original shows and
what the whole family does. The others sit on the body. Horizontally it is
always the unit's own x: measured, the lit centroid lands within **1 px** of the
victim for every effect that targets one (Meteor's -10 px is anchored to the map
centre, not to a victim).

**The anchor also decides how many times it plays**: `target` replays once per
victim (Fire, Stasis Sword), `map centre` and `cursor tile` play once (Meteor).
`--ti-plan` prints which.

**The victim is drawn again after the effect.** A baked effect is a solid shape
that covers the unit it is happening to; Stasis Sword's pillar left a
one-pixel sliver of the soldier showing beside it, which reads as a stray rod.
Measured: one more cached blit, **10,860 cycles** on the peak frame.

## 4. Read the camera

    effect_anim.py <id> --ti-plan

gives the pan in TI pixels, whether a half view is earned, and whether the
effect replays per victim (`target` anchor) or once (`map centre`, `cursor
tile`). An effect starts from zoom `ONE`, so four of the seven ask for nothing.

**The pan is not the battle camera moving.** With `cam_clamp` the camera stops
53 px above its base; without it the scene renderer segfaults past about 220,
and Meteor asks for 553. The pan is the **kept picture blitted at an offset**,
sky in the rows it no longer reaches -- and **clamped to the climb**: above a
map there is sky, below it there is ground, and sliding the picture up leaves a
white band where the street should be.

**The pull-out shows less, not more.** One screen of map is all that is kept, so
a half view is 80x50 of content in a 160x100 frame. Meteor was left at 1:1.

## 5. Decide how the big shape is filled

    ti_fill_rule(ims) -> frac, interior, fill, four_greys_worth_it

the largest **connected** lit region at its biggest frame, as a fraction of the
screen. Above `TI_FILL_SOLID_MAX = 0.15` one value reads as a hole. Measured
over the seven: Haste 5.5 %, Stasis 5.8, Night 7.4, Cure 4 7.7 against Flare
30.5, Meteor 50.5, Holy 90.2 -- the gap between 8 and 30 is where the threshold
went. **Measure it on the rendered frames**: from the quad boxes a pile of
overlapping quads reads two to three times smaller.

Above the threshold, the answer is **one disc**, not a dither: the blob replaced
by a span-filled ellipse from a half-width table.

    un disque 80x78     2 couleurs  56,670    4 gris   82,664
    un disque 110x98    2 couleurs  80,004    4 gris  127,670
    le meme, cabosse    2 couleurs  57,210              (+1 %)

Four greys costs **1.46x**, not 2x, because filling whole bytes beats masking a
checkerboard. **A rock is not a ball**: perturbing the table with three sines is
free and Meteor stops reading as a balloon. Give each effect its own profile --
Holy and Flare look alike once both are a clean ellipse.

Three ways to write that fill are wrong, and all three are rules this project
already had: pixel by pixel with a shift and a mask (**1,395,602** cycles), the
half-width solved per row with 32-bit multiplies (**848,238**), and the table
done right (**58,650**).

## 6. Cost it

    effect_anim.py <id> --ti-plan --keep ... [--mono]

Measured routine costs, draw and restore, from `effect_draw_bench.c`:

    sprite masque 16x16   4 gris 4,582   2 niveaux 2,512
    sprite masque 8x8     4 gris 2,141   2 niveaux 1,222
    aplat 32x32           4 gris 6,673   2 niveaux 3,202
    un pixel, a la main      201         via ExtGraph 1,293
    une boite 16x16 remise   2,489 (copie)  3,303 (remplissage)
    l'image entiere remise   34,130 (2 plans)  21,122 (1 plan)

**Putting the whole picture back costs less than fifteen 16x16 box restores**,
and every one of these effects draws far more than fifteen quads: at this screen
size boxing loses to blitting the kept picture whole.

What the seven ship as, all in four greys:

    effet          pic     13 act   fps    11 act   fps
    Flare       109,664      0.25   15.0     0.23   15.0   disque
    Meteor      161,670      0.37   15.0     0.34   15.0   rocher cabosse
    Holy        237,800      0.54   15.0     0.50   15.0   disque
    Cure 4      372,048      0.84   15.0     0.78   15.0
    Haste       424,420      0.96   15.0     0.89   15.0
    Stasis      528,855      1.20   12.5     1.11   13.5
    Night Sword 617,910      1.40   10.7     1.30   11.6

**A slower effect is slower, not shorter**: it holds each frame longer and the
whole thing takes longer. Truncating it is a bug -- the first comparison did it
and Meteor never showed its impact.

### THE PER-ABILITY GATE ONLY MEASURES ONCE THE INDEX LINE EXISTS  (2026-12-03)

`check_capacity_render.py --case battle-fx --fx-abil 0x0a1 --combat-fx
--fx-baked --fx-keep --report-only` is the number that decides whether an effect
is affordable. It stages THAT ability's bank on the thirteen-actor board and
prints `ordinary peak N/360000`.

**It answers even when the ability has no line in `ffex`, and the answer is
meaningless.** Icewolf Bite was measured at 351,064 for a day on the strength of
it; the chapter simply had no entry for 0x0a3, so the carrier drew no effect at
all and what got measured was the board. Put the index line in FIRST, rebuild
`data/ffex.bin`, then measure. The four Mighty Sword arts, measured properly:

    0x09b Stasis Sword     322,626      the cheap end of the shipped set
    0x09e Lightning Stab   329,264
    0x0a1 Blastar Punch    404,648
    0x0a2 Hellcry Punch    406,084
    0x0a0 Shellbust Stab   418,086
    0x0a3 Icewolf Bite     419,534      over Meteor's line, ACCEPTED

**The line is 418,810 and not 360,000.** 360,000 is the ordinary frame budget and
`check_capacity_render.py` asserts on it, which is why the per-ability
measurement is run with `--report-only`. The frames that DRAW an effect run from
the module image and were accepted at Meteor's 418,810 on 2026-12-01
(`campaign/COMBAT_FX.md`). Icewolf Bite's 419,534 is 724 cycles past it and was
accepted on 2026-12-03 on the reel: **at the real rate it plays at, it reads
fine.** A number that close to the line is settled by watching it at x1, not by
arithmetic -- which is the whole reason the reel exists.

### `ti-cycles` TOOK ONLY 64 `--file`, AND THE CHAPTER PASSED IT  (2026-12-03)

Adding the four Mighty Sword banks took the chapter run to 68 archived banks and
every capacity check died on `more than 64 --file` -- a message from the host
emulator, not from the game, so it reads like a tooling accident rather than a
budget. `NVAR` in `tools/m68kbench/ti-cycles.c` is the emulated VAT's capacity;
it is now 192, and the table has 32 KB before `FONT_ADDR`, so it costs nothing.
**Expect to meet it again** as the effect list grows: fifty effects is fifty
more banks.

## 7. What the engine has to provide

* **`FFT_FX_KEEP`** (`fx_keep.inc`). The finished picture -- dimmed scenery plus
  every unit but the two the action concerns -- kept once in `W->bg`, and the
  frames after it skip the unit pass and the dimming. 27 served frames of 90,
  and a served frame leaves 220,894 against the 22,070 the peak leaves without
  it. Its state is three **statics**, not `Work` members: `sizeof(Work)` feeds
  `MOD_SIG`.
  - the composition is spread over `FX_KEEP_SLICES = 4` frames. A partly kept
    picture is harmless because the units baked into it sit exactly where the
    ordinary pass draws them again; that is what brings the composing frame from
    375,770 back inside the budget.
  - **both acting units stay out of the bake**, so both go on animating and the
    focus switch does not force a second composition.
  - the concession: every other unit holds its pose, and the water stops. 14
    frames of 70 differ by at most 182 pixels.
* **`FFT_FX_PLAIN`**. Only the victim keeps its white outline; the others are
  drawn through the frame record's inner mask, which the 208 bytes already
  carry. It rides in the blit cache's own validity byte, so a unit recomposes
  once when its outline goes and once when it returns.
* **the disc primitive** and its half-width tables, one per effect.

## 8. Draw it

    campaign/fx_scene_preview.c   le vrai Gariland, la camera sur un soldat
                                  ennemi, une PNG par frame et sa position ecran

Build with `-DFFT_COMBAT_FX -DFFT_FX_PLAIN -DFFT_FX_KEEP`. A harness must set
**`st.effect_kind`** as well as `st.abil`: left at 0 it reads as `AB_DAMAGE`,
whose phase-3 primitive is the spike, and every frame comes back a cut-away.

Rules for the composition, all of them paid for:

* the scene quantised to four greys **once**, the effect over it;
* **the sky white**, by a flood fill from the top edge -- the picture is dimmed,
  so its sky sits at level 2 and nothing in it is pure white; a test on the
  level alone takes the walls with it;
* **the outline takes the opposite of what is under it** -- scene at 2-3 gives
  black, 0-1 gives white. It costs nothing: that pixel was being read anyway.
  This is what keeps the victim readable inside a white flash, and it is why the
  dither turned out to be unnecessary;
* **the units scroll with the ground.** Drawn at a fixed place over a scrolling
  map, Meteor's victim climbed out of the earth;
* **the two acting units are redrawn after the effect**, so the unit it is
  happening to is still there. 284 pixels, rows already in the blit cache.

---

## 9. It runs: both sword arts on the 68000

`tools/effect_export.py` bakes the decoder's picture and `fx_baked.inc` plays it.

    E163 Stasis Sword  24 images  boite 43x62   brut 14,225  ZX0 5,231
    E173 Night Sword   32 images  boite 44x73   brut 21,615  ZX0 5,330

**No dark plane, and the rows are spans.** The effect uses two of the four
levels only -- white core, light grey halo -- and both have their dark bit
clear, so a quarter of the bank was zeros; the blit clears the destination's
dark bit wherever it draws. And a bounding box is mostly empty: Night Sword's
blade is 73 rows tall and a handful of pixels wide over most of them, so each
row carries its own first byte and length. Together, 43,000 bytes down to
21,615 for Night Sword, and its frame from **368,888 -- over the budget -- to
342,886**.

**Baked, and read in place.** The picture is the thresholded sum of the effect's
quads -- 68 of them overlapping on the peak frame -- so stamping each quad
separately gives a different, much lighter picture: what reaches the calculator
is the composite, one bitmap a displayed frame, cropped to its box. And it stays
**unpacked in the archive**, blitted straight out of Flash: 16 KB of RAM do not
exist (426 bytes free, measured), 10 KB more of archive do.

**The x is snapped to the NEAREST byte.** A box 48 px wide shifted to an
arbitrary column needs a barrel shift per byte per plane; snapped, the blit is a
masked byte copy. At most 4 px of placement error on an effect 43 px wide --
`x = (x + 4) & ~7`, because `x &= ~7` biases every frame to the left.

Measured on the real board (`--case battle-fx --combat-fx --fx-keep --fx-baked`,
13 actors, the camera framing the action as the engine frames it), PC and 68000
agreeing:

    Stasis Sword  pic 344,444 / 360,000 PASS   (checksum 9E11)
    Night Sword   pic 350,448 / 360,000 PASS   (checksum D975)
    battle-fx tel qu'il ship  338,364 PASS     (checksum 38D4)

Night Sword costs 7,562 more than before the camera gave it its headroom: the
framing that makes the effect visible also puts more of it on screen. **9,552
cycles of margin is the thinnest in this layer** -- a third effect at this size
needs the margin measured again, not assumed.

Which ability has a bank is `fx_bank.h`, shared with the camera; a file that is
missing leaves the procedural primitive in place, so that table is the whole of
what "ported" means.

Against the 27 served frames the procedural spike leaves: a baked effect makes
`fx_tall()` false, so there is no cut-away and the picture is kept throughout.

### The outline is resolved at run time, not baked

Baked black it disappears on a dimmed map, and the dimmed map is what an effect
always plays over. So the rim is a **fourth plane** and the blit resolves it
byte-wise against what it covers -- a rim bit over a dark destination goes
white, over a light one goes black, with no per-pixel loop:

    white = rim & dark;  black = rim & ~dark;
    light = (light & ~white) | black;  dark = (dark & ~white) | black;

It costs the bank 5,427 bytes raw (21,908 against 16,481; ZX0 is *smaller*,
5,892 against 5,976, because a plane of mostly-zero rim packs well) and the
frame **216 cycles at its peak**, 15,658 on the mean.

### Three traps this cost

**The mask has to start transparent.** Built the other way round -- cleared, then
set where a pixel is drawn -- the bits past `w` in the last byte read as opaque
white and the effect came with a white bar down its right-hand side.

**`by` is already the victim's feet row.** `draw_unit_covered` takes the same y
and subtracts `UNIT_FOOT` before blitting its 26 rows, so the procedural
primitives' `by + UNIT_FOOT` sits 21 px lower -- which put the ice pillar in the
river below the target instead of on its tile.

**A baked effect replaces the whole action, not its last phase.** Left to run,
the gather and travel primitives still flashed their bars over the first frames.

**`fx_play` draws nothing unless BOTH units are on screen.** A preview camera
framing only the victim silently kills the whole effect layer, and the symptom
is an effect that never appears rather than an error.

### A ground-anchored effect ends at the tile surface -- at the MEDIAN row

The decoder's origin is the unit's own screen point, **not** the ground, so the
lowest drawn row sits below it and the pillar started in the river. The engine
does that lowering itself from the unit's record; an export has no unit, so
`effect_export.py` bakes the same shift in whenever `anchor_height(sec)` says
`ground`. Read from the file's flag, not guessed per effect.

**Take the median of the per-frame bottoms, not the deepest.** Using the deepest
let one frame define the ground for the whole animation: Stasis Sword's last
puff spreads 16 px below the pillar it leaves behind, so the other twenty-three
frames were lifted 16 px and the ice floated clear of the victim's tile. That is
what "it is still not on her feet, it is off to the top-left" looked like. The
ground is where the effect *rests*, so read it from the frames that rest on it.

And the **top-left** of that complaint was two bugs, not one: the blit snapped
`x` to the byte **below** (`x &= ~7`), which is 3.5 px of leftward bias on
average. Round to the nearest byte instead (`x = (x + 4) & ~7`).

### Filming is not measuring

The cycle gate walks `act_t` round and round so every frame of an action is
measured; a film wants it **played once, in order**. The carrier does the modulo
unless `RT_CYCLES_FILM` is set, and until it did, the films showed an effect
jumping about and the ice looked like a straight column that was never there.

### Holy does not fit in a bank, and that is the answer

Baking it takes **68,870 bytes for 45 of its 77 frames** -- about 118 KB whole,
against 14 for Stasis Sword and 21 for Night Sword -- because its flash covers
90 % of the screen and a bank stores pictures. `ti_fill_rule` says the same from
the other end: above 15 % of the screen a shape wants a primitive. The exporter
now refuses with that number rather than overflowing its u16 offset.

**An effect goes in a bank when its picture stays small** -- a pillar, a blade.
An effect whose shape covers the screen gets drawn instead, and since
2026-11-30 Holy is: `fx_holy`, `@2`, zero bytes (§11k).

### Fixed: the PC's invariant check against a half-baked copy

`screen_scene()`'s PC-only check calls `copy_view()` and **leaves what it drew**.
Guarding it on `fx_keep_on` was not enough: the copy stops being the plain scene
from the FIRST slice, and on those frames the PC ended holding the clean scene
and the 68000 the half-baked one. The guard is now `fx_keep_on || fx_keep_slice`.
That was the divergence behind two days of wrong hypotheses.

### The vertical rod beside an effect was a placeholder: removed 2027-01-01

A six-pixel vertical bar, light sides and a dark-grey core, growing four pixels a frame out
of the target as the damage lands: `weapon_effect()` in `rules.inc`, drawn for every
`AF_WEAPON` ability (the sword arts, the monsters' attacks) while none had a picture. A
guard hid it under a decoded effect, but the guard asked for the wash's length, which is
zero once the bank is returned: the bar came back on the effect's last ticks (Choco Attack,
seen by the user). The function is gone. **No generic shape is ever drawn for an ability
without its own effect**: it plays as a plain blow (flash, hit pose, number). Only Wish and
Phoenix Down still use the first `fx_table` primitives, until their rows of EFFECT_PLAN.md
(Cure 2, Raise). Anything left on the film that the disc's effect does not hold is a bug of the engine to remove,
never to hide.

**The method that found it the first time, after three wrong readings of the code**: film
the same action in several builds (`fx_play()` stubbed, the focused redraw removed) and diff
the same frame. **A film whose build flags you cannot name proves nothing.**

### The camera has to make room before the effect plays

`CAM_MT` keeps 39 px above a unit's feet. Stasis Sword's ice reaches 56 and
Night Sword's blade 70, so framed as usual the top of the effect -- Night
Sword's ball, which is half of what the effect *is* -- is off screen for its
whole length. The camera must centre the victim across and set it **low**:

```c
*tx = t.x - RT_W / 2;  *ty = t.y - (fxb_headroom(st.abil) + FXB_CAM_PAD);
```

`FXB_CAM_PAD` is 14 -- about half a unit's height. Six was the first value and
it read as the effect touching the edge: at 160x100 a few pixels are the whole
margin the eye gets. It is bounded at the other end by the victim, who goes down
by the same amount; the two HUD plates leave a free corridor down the middle so
she stays visible, but her feet must not reach the bottom row (Night Sword's
70 + 14 puts them at 84 of 100).

Two things make this more than a one-liner:

- **It has to engage from the first frame of the action**, not when the effect
  erupts fifteen ticks later: `ease()` needs those frames to arrive.
- **It has to be resident.** On the TI `cam_target` lives in the BEATS module,
  so a rule written only in `camera_target.inc` is compiled into a module image
  the test carrier never rebuilds -- the camera visibly does not move and the
  rule looks broken. The branch is in `fft.c`'s resident `cam_target` beside the
  command-window case, and in `camera_target.inc` for the module-less PC build,
  so both CPUs frame the action alike.

`fxb_head` is read from the bank: `effect_export.py` prints
`hauteur au-dessus des pieds` and `fx_bank.h` carries the list both readers use.

### The effect layer FITS now: the damage maths moved to the companion

It did not. Measured, the shipped battle program `fftbat`:

    resident before       65,433 bytes   (AMS refuses above 65,514: 81 to spare)
    the effect layer       5,101 bytes   COMBAT_FX 3,043, BAKED 940, KEEP 1,118

The way out was never to make the effect layer a module -- it draws every frame
and an install is 48,612 cycles. Cold code had to come out instead, and the
linker dump (`ti-cc --dump`, parsed per symbol) said which:

    fft.c              44,544
    magic_math.inc      3,298
    magic_evasion.inc   2,604

**`magic_math.inc` + `magic_evasion.inc` run once per action, never per frame**,
and sat in `#if MOD_CORE` purely so the MODULES could call them through the
context. They now live in the **companion image**: a second residence, installed
once and called through `comp_bind`/`comp_entry`, which is how monster bodies are
drawn every frame with no reinstall. In the zone each call would be an install.

    resident after        58,667 bytes
    with the whole effect layer  64,819   -- 695 bytes to spare

What it took, and what to copy when the next 5 KB are needed:

- **Keep the ModCtx entries and make them thunks.** `skill_kind`, `magic_amount`,
  `magic_heal`, `magic_hit`, `magic_target` stay in the context exactly as they
  were, so not one of the other twenty-eight modules changed. Arguments ride the
  union `special()` already uses -- actor, ref, ability -- plus the entry's own
  second byte for the one extra flag each takes, and one new `math_r` halfword
  for the one op that needed two.
- **Unmap the names in the companion build.** `module.h` turns them into context
  members for every image; the one that OWNS them `#undef`s them first.
- **Split what the resident still calls.** `magic_stages.inc` holds the few small
  stages `punch_strike` and `sword_skill_amount` use directly; a companion call
  per stage would cost more than the stages do.
- **Follow the unresolved references.** The module builder rejects them, which is
  how `attack_weapon_damage`, `attack_side` and `magic_status_value` surfaced:
  the first two became context entries, the third the companion compiles itself.
- **Then chase the last hundred bytes.** It landed 96 bytes over, and
  `punch_strike` fixed it: `magic_xa` alone is 470 bytes and that was its only
  resident caller, so the function and three stages left together.
- **`FFT_CORE_COMPANION_MAX` 4,132 -> 12,288.** The RAM nets out: the block grows
  by what the resident, which is unpacked into RAM, no longer carries.

Verified: `make test`, `make packages`, the capacity gate on the same checksums
as before the move (`0255`, `BFE3`, `311B`), and `check_flow.py --native` -- real
battles on the 68000, with every damage figure crossing into the companion and
back, agreeing with the PC.

`battle-act` costs 285,270 against 268,294 before: 17,000 cycles an action frame
for the crossings, on a 360,000 budget.

### The kept picture has two preconditions, and both were learned the hard way

1. **It may only be composed over a FINISHED scene copy.** The engine builds
   `W->bg` a quarter of the rows at a time; taking it over before it is whole
   bakes whatever was on screen, and the signature never changes afterwards, so
   that is then served for the entire wash. In a carrier where the action starts
   on frame 0 this means every effect plays over a blank grey field -- while the
   live battle, where the copy has been complete for seconds, looks perfect.
   `fx_keep_wants()` requires `bg_usable()`.
2. **Compose it during the WIND-UP, not over the effect.** `W->fx_sel` only goes
   up at ACT_BLOW, so the four composing frames used to land on the first frames
   of the effect, where they also pay the dimming and the first bank images. That
   was the whole scenario's peak: 366,448 of a 360,000 budget on the last slice
   against 264,000 on a served wash frame. Starting at ACT_WIND costs an ordinary
   battle frame and the wash's first frame is then served.

And a third thing that is the same class of mistake: **the unit plates are
composed, and `make_panel` is 49,508 cycles**. A portrait built behind an effect
nobody is reading was the single frame that put Night Sword over the budget.
Hide them for the wash.

### FIXED: FFT_FX_KEEP against a cut-away  (2026-12-01)

The hole was in WHEN the ban was decided. `fx_keep_serve` asked `fx_tall()`,
which is a per-FRAME question -- false while the wash winds up, true once the
effect is tall, false again past the ice pillar's 46-tick gate. An action whose
cut-away starts late therefore composed the kept picture first and threw it
away afterwards, and the two machines did not agree on what `W->bg` held across
that churn (reproduced twice on a Meteor cut-away, FBF8 against EEF0).

`fx_cutaway_action()` asks the same question of the ABILITY, so the answer is
the same on every frame of it: the keep is never taken over at all and there is
nothing left to disagree about. Three things it has to get right, each of which
cost a measurement:

* **ask `fx_washes()` first.** It is what resolves the index; without it
  `fxb_entry` is still clear on the action's first frames and the test falls
  through to the procedural rule;
* **`fx_baked_has`, not `fxb_entry`.** The entry flag is only set once the BANK
  has been resolved, and the pool is not borrowed yet on those first frames.
  Night Sword went from 62 frames served to 0, and from 358,150 cycles to
  425,142;
* **never read the archived index per frame.** `fx_index_find` on every frame
  of every ability cost about 40,000 cycles a frame to the whole catalogue;
  `fx_baked_for` is a no-op once the ability is resolved and is what to call.

**And the tick gate below `fx_washing()` is the ICE PILLAR's, not everyone's.**
It ends the cut-away at 46 ticks, which is right for a spike that is over by
then and wrong for a 64-tick wash.

### ...AND THEN THE CUT-AWAY WAS REMOVED ALTOGETHER  (2026-11-30)

The fix above made Meteor's cut-away cheap and sound. **Looking at the result
frame by frame said it should not exist.** Twelve images pulled out of the TI
panel of the review sheet: four the board, two the blast, and the rest an empty
grey rectangle with one silhouette standing in it. The map is what an effect
plays OVER, and the accepted four-grey mock-up keeps it.

So `fx_tall()` and `fx_cutaway_action()` return 0 for every baked effect. The
cost is the travelling, and it is `bg_usable()` that charges it: the kept
picture is a copy ALIGNED ON THE SCREEN, so `W->bg_y != st.camy` makes it
worthless and the frame repays the view copy (105k against 25k), the unit pass
(~200k) and the dimming (42k).

    cut-away + pan (the version above)    300,034   0 frames served
    the map + the pan                     384,348   25 served
    + poses held through the wash         371,772   25 served

The last line extends the concession the kept picture already makes -- during a
wash the units that are NOT in the action hold their pose -- to the frames where
the camera moves and the copy therefore cannot serve. It pays everywhere:
**Night Sword 344,074 -> 342,920**.

Meteor is then **3.3 % over the 360,000 budget**, on the peak frame only: 29
frames a second instead of 30 while the camera pans. PC and 68000 agree
(checksum 0051 both sides, asserted before the cycle gate) -- which was the real
risk, because the camera's HOLD was called safe precisely *because* Meteor took
the cut-away and had no kept picture to serve mid-wash. It has one now, and they
still agree.

### STOP FITTING CURVES BY EYE: the shape is in the decoder  (2026-11-30)

Holy's bell and Meteor's cloud were curves I fitted to a GIF -- `rx` 14 -> 154,
`ry` 6 -> 40, a camera rising 46 rows. Every number a guess, every guess a
round trip, and the loop could not converge because there was no source of
truth in it, only my eye on a picture someone else had to judge.

**The accepted four-grey mock-up was already using one.** `ship.py` does not
draw anything: it DECODES the original (`EFFECT/E015.BIN`), thresholds it into
four greys, and replaces only the largest blob with the ellipse the port would
draw; its camera comes from the effect file's own track. The mock-up IS the
original, quantised. So the primitive's job is to replay it, not to re-invent
it, and `tools/effect_shape.py` writes that out:

    typedef struct { u8 dy; u8 cx; s8 cy; u8 rx; u8 ry; } FxKey;

Five bytes a TI frame -- the camera offset, and the largest blob's centre and
radii in the decoder's frame (feet at 80,56 on 160x100). **77 rows for Holy,
64 for Meteor: 705 bytes for both**, against the 6 KB of a real bank. The
texture stays procedural (the sheaf of bars in Holy's column, Meteor's embers,
the outline): it costs nothing and it was never what was wrong.

What the table killed outright, because the decoder answers all of them:

* `MT_FALL`, `MT_PEAK`, `MT_GONE`, `HY_BLAST`, `HY_GONE` -- the phase marks.
  The rock and the cloud are the same table row told apart by its size (5x7
  while falling, forty to sixty across once it lands);
* `MT_RISE 46`, `MT_CLIMB`, `MT_HOLD` -- the pan. **The original climbs 551
  rows at its peak**: the screen is pure sky and stays pure sky while the rock
  falls through nothing. Forty-six was a tenth of it;
* the growth curves. Holy's bell is rx 29 -> 80 with ry pinned at 40 to 47,
  arriving at frame 34 of 77.

Three things that are NOT in the decoder and have to be decided:

* **a flat track is a flat track.** Holy's reads 24 throughout with a few
  20/21/22/23 in it -- decoder noise, four rows -- and feeding that to the
  camera cost **90,000 cycles a frame**, because every wobble invalidates the
  kept picture. Range under a tenth of the screen means return 0;
* **the saturation.** The pan is clamped to 110 in the table: past the screen
  height it says the same thing for a tenth of the room;
* **the climb only** (`max(0, dy)`), as the mock-up clamps it. Above a map
  there is sky to slide into; below it there is ground, and sliding up leaves
  a white band where the street should be.

**The honest cost: Holy 380,286 and Meteor 429,630 against 360,000.** The
real shape is bigger than the one I had fitted -- Holy's bell is 160x94 where
my guess was 160x80 -- and the real camera moves on far more frames. Flipping
`fx_tall()` on for the sky frames was tried and measured WORSE (48 frames
served fell to 33, peak 429,630 -> 440,774): it is the same churn the cut-away
was removed for.

### THE CAMERA HEAD IS PART OF THE PICTURE, not just of the framing

Holy's bell looked like a white band creeping up from the bottom edge. Half of
that was four numbers (below) and **half was `head 82`**, which puts the victim
at the very bottom of a hundred-row screen: the bell, centred ten rows above her
feet with a radius of forty, was then half off-screen and only its top arc
showed. At `head 66` the map fills the frame and the bell is a bell.

Measure the shape on the accepted mock-up before blaming the drawing: largest
white connected component, frame by frame, the sheet being the 160x100 screen at
x2. Holy's bell **opens at rx 24 / ry 35 -- TALLER than wide -- and grows to
rx 79 / ry 40**, ten rows above the feet throughout. What was shipped grew
`14 -> 154` wide by `6 -> 40` tall: a flat sliver on the ground that ended twice
as wide as the screen, and never read as a bell at all.

### Superseded: the note that said this was known and not fixed


## 10. Fifty effects: what has to be the same for all of them

Two are done. The shape of the work for the rest is settled, and these are the
parts that must NOT be re-invented per effect.

### The action's clock waits; the effect's clock runs

The engine's action is a fixed timeline -- ACT_WIND 5, ACT_BLOW 13, ACT_HIT 16,
ACT_END 44 -- and everything the impact owns hangs off ACT_HIT: the commit, the
damage number, the recoil, the victim's fall. An effect read off the disc needs
fifty more frames of picture than the three between the blow and the impact.

**Hold the action's clock one tick short of the impact and give the wash a clock
of its own** (`fx_wash_t`). Nothing downstream moves. Release it FX_RESULT_LEAD
ticks before the effect's last image, so the number and the fall land ON the end
of the effect instead of after it.

Do **not** move ACT_HIT instead. `numbers.inc` is compiled into MOD_AREA_UI and
measures its own rise from ACT_HIT, so with the impact pushed back the number
computes itself as thirty frames old and never appears. A module cannot be told
the new tick without changing the shared ABI and rebuilding every image.

It also pays for itself: **a module install costs 48,612 datasheet cycles**
(up to 58,252), measured on the live battle. Below ACT_HIT the core never calls
`draw_number()`, and a baked effect's camera branch is resident, so the whole
wash passes **without a single module install** -- against two a frame, 97,000
cycles, through the whole old second half.

### The pace is a ratio, never a shift

The bank header's second u16 is the ticks of the WHOLE wash. The image index is

    idx = (fx_wash_t - 1) * frames / ticks

Both factors are small (64 ticks by 32 images), the product stays in 16 bits, and
this is one `divu`, about 140 cycles. **Any fraction of the images then plays**:
27 of 32 reads as the same effect, 16 of 32 does not, and a shift could only ever
offer the second. The effect always lasts exactly as long whatever survives.

### Price it before you rip it

`games/fft/tools/effect_triage.py` renders an effect and prints the area of its
biggest drawn box, with no rip and no export. That number is the whole cost:
measured on the nine shipped banks,

    peak ~= 315,000 + 29.4 * (biggest drawn box, px)

least squares on nine points, worst residual 33,000. The accepted ceiling for a
frame that draws an effect is 418,810, i.e. about 3,500 px; the ordinary 360,000
budget is about 1,500. **Flare is why this exists**: it was ripped, shipped and
only then measured at 7,623 px and 557,072 cycles.

The figure is an UPPER BOUND -- the triage keeps every layer and does not scale,
where a rip keeps a few (`--keep`) and may shrink (`--scale`), so Holy reads
44,480 px and ships as a 316,624-cycle primitive. Over the ceiling means "needs a
cutting pass", not "cannot ship". A render averages 45 seconds, so the scan is
resumable and writes as it goes (`--resume --out FILE`).

Measured 2026-12-02, the whole disc:

    110 generators    median box 27,840 px (1.7 screens)
                      8 under 360,000, 8 under the ceiling, 93 over, 1 mute
    291 pictures      median box 2,156 px (a sprite)
                      99 under 360,000, 104 under the ceiling, 78 over, 10 mute

(Re-measured after the palette offset was corrected. **It moves almost
nothing**: the median goes 2,160 -> 2,156 and five effects of 391 change band,
three of them for the better. A shifted palette changes which texels clear the
halo threshold, not how big the sprite is.)

That is the catalogue's thesis in numbers: a generator is a full-frame halo the
PlayStation computes, and **the generators are not the banks' vivier**. The
pictures are, and the nine shipped banks are all pictures -- 202 of the 281 the
tool can render are under the ceiling untouched, so 50 to 70 banks is reachable
without a cutting pass on most of them.

Eleven slots still do not measure, down from seventy-one: eight have no cast the
reader can find, two no polygon record it reads (`effect_rip.animation` already
says the longer frame variants are skipped), and one renders every frame empty.
None of them is the atlas.

### Four bits a texel, and why sixty effects could not be rendered

`battle_effect_init_palette` uploads the image with `rect.w = 0x40` HALFWORDS --
128 bytes a row, 0x80 when `wide_image` is set -- and
`battle_effect_submit_sprite_to_ordering_table` hands the GPU the part's own
tpage unchanged. **A part whose tpage says 4 bits a texel therefore reads 256
texels out of those 128 bytes**, and its `u` runs to 255 where an 8-bit part's
stops at 127. 2,494 of the disc's 22,916 polygons are 4-bit.

Read as one byte a texel they raised `IndexError: index 128 is out of bounds for
axis 1 with size 128`, and 61 of the 401 used slots could not be rendered at all.
`effect_anim.Atlas4` reads them properly:

- a byte holds two texels and the **low nibble is the left one** (the file's
  bytes go to VRAM untouched and the GPU reads a halfword from its low end).
  Checked both ways on ten effects: the low-first decode has 30 to 60 per cent
  less horizontal variation, i.e. it is the one that makes smooth sprites.
- the CLUT comes from the part's **flags** word, not its tpage: `flags & 0xf` is
  the row of sixteen colours and `flags & 0x10` picks the second palette block.
  E321's first block is all zeros and every one of its parts sets that bit.
- index 0 of a row is transparent, as at 8 bits.

**Beware the two halfwords of a polygon record**: the decompilation has `flags`
first and `tpage` second, and `effect_anim` keys them `tpage` and `clut`, in
that order -- so the names are swapped and the uses are not. The depth is
`(p['clut'] >> 7) & 3`; the CLUT is in `p['tpage']`.

Two more were unblocked by clamping the sample inside the atlas: a generator's
own quads can name a texel past the effect's image (E065 asks for v = 275 of a
256-row atlas, E074 for 328) because on the console VRAM holds whatever was
uploaded beside it.

### The palette starts at offset 0 of its section

`battle_effect_init_palette` hands `battle_map_load_palette_data` the palette
section's own pointer, and the second 256-colour block is at
`EFFECT_FILE_PALETTE_SECOND_BLOCK_OFFSET` = 0x200; the image follows at 0x404.
`effect_rip.atlas` read the colours from offset **4** until 2026-12-02, so every
ripped sprite was shifted by two palette entries -- and the two it lost are the
darkest, which is why Flare's drop came out a solid white block instead of a
white core in a grey halo (8 % of its pixels; the other eight banks moved 1.7 %
or less, four not at all).

**The tell is index 0.** It is the transparent entry, so a correctly aligned
palette has exactly one zero where a shifted one has two. Check that before
trusting any palette offset.

Correcting it gave the nine banks back 2,600 archive bytes and one frame each to
three of them, because a graded sprite packs better than a saturated one.

### The scratch pool, and fitting every bank to it

A bank read in place out of the archive has no RAM ceiling and costs 35 KB for
two effects. Fifty effects cannot pay that. Compressed, the same banks are 25-37
per cent -- but **ZX0 must be decompressed in one go before the effect starts**,
because decoding during the wash does not fit:

    one bank image ~= 667 bytes
      ZX0   85 cycles/byte  ->  56,700 cycles
      LZ4   26 cycles/byte  ->  17,342 cycles
    margin on a wash frame, thirteen actors  ~12,400 cycles

Even LZ4, three times faster, misses at thirteen actors (it would fit at eleven).
**So the archive size is bounded by the contiguous RAM that can be borrowed, not
by the codec.** Price a codec by what one frame can decode, never by its ratio.

What is genuinely idle through a wash, measured on Gariland:

    comp_block   4,132   monster bodies, cold save reads -- FIRST, see below
    navbuf       3,000   pathfinding: no AI and no movement during an action
    acache tail  6,448   31 of the 42 decoded poses
    mod_zone     9,510   zero module installs during a wash (measured)
                ------
                23,090   in four separate blocks

**Two of those four were given back on 2026-12-02** (`fx_baked.inc`, `FXP_MAX 2`):
the pose cache's tail and the module zone, which the shapes now RUN from for the
whole of a wash. The pool is `comp_block` (9,512 since the companion block was
split, `campaign/COMPANION.md`) and `navbuf` (3,000): 12,512 bytes in two blocks.

**THE EXPORTER'S POOL AND `FXP_MAX` ARE ONE CONTRACT, AND BREAKING IT FAILS
SILENTLY.** `FX_POOL` kept quoting the four blocks for a week after the engine
dropped to two, so `effect_export.py` split every bank into three or four parts;
`fx_baked_open` refused all nine at `fxb_parts > FXP_MAX`, and the effects
shipped in the package and drew nothing -- no build error, no check failure,
just the procedural fallback everywhere. Two things keep it honest: the pool
list's LENGTH is the engine's block count, so the exporter cannot emit a part
with nowhere to go; and `data/.fxpool` is a stamp file holding the pool strings,
a prerequisite of every bank rule, so changing the pool re-exports the banks.

**The pose cache is lent by its tail, and the live poses are moved down first.**
`ac_live` is cut to 11 so the eviction scan cannot reach the lent entries. But
thirteen actors hold one decoded pose each, scattered over the forty-two, so
lending [11..41] blindly throws about nine of them away -- and the frame after
the wash then decodes them all at once, 19,083 cycles each. That is the visible
break, and it is avoidable: a pose is 208 bytes, so copying it down to a spare
low entry costs about 500 cycles against 19,083 to decode it again, and it
happens on the frame that is already a known stall. `fx_pool_pack_poses()`.

**`comp_block` goes first** and therefore holds the EARLIEST images, because it
is the one block that can be taken back mid-wash: the combat core may call
`special()` at the impact and `comp_bind` reinstalls the companion over it.

**`vbuf` (18,520) is NOT borrowable, and this cost a day.** It looks idle -- the
covers are cached, the camera is still, no unit moves -- but under
`FFT_VIEW_SPLIT` it holds the depth rows, which the scene composition reads line
by line (`DEPTH_ROW`, fft.c). Borrowing it takes the floor out from under the
map. The PC never showed it because a live battle serves the kept picture; **the
68000 film did, on the first frame**.

`comp_block` is only mostly idle: the combat core can call `special()` at the
impact and `comp_bind` reinstalls the companion image straight over it. Put the
EARLY images there and release it before the impact.

So: **one pool, fixed for every effect, and every bank fitted to it offline.**
`effect_export.py --ram OCTETS` drops images evenly until the unpacked bank fits
and stops there -- never one in two when one in eight would do. Measured:

    pool      Stasis Sword        Night Sword        archive, both
    13,642    23/24  13,567 o     20/32  13,253 o      8,793 o
    16,642    24/24  14,225 o     24/32  16,166 o      9,570 o

That is 4.4 to 4.8 KB an effect for these two; shipped effects run 5-7 KB
(user, 2026-12-11), so the 50 to 75 planned are 250-525 KB of archive -- and the
RAM cost is zero, because the pool is the same blocks every time.

### Plugging an effect in, and pulling it out

Fifty effects means fifty data changes, not fifty code changes. Three rules make
that true, and all three have a failure path that is the ordinary game:

- **The ability -> bank map is an archived index, `ffex`**, written by
  `tools/effect_index.py`: `'FXIX' | count u16 | abil u16, head u8, 0 u8, name[8]`.
  Adding an effect is a line plus its bank. Removing one is deleting the line.
  An ability absent from it simply has no bank, `fx_washes()` is false, and the
  action plays its ordinary timeline. 12 bytes an effect; fifty of them are 606.
- **A chapter that ships no `ffex` at all** behaves exactly the same way: the
  whole layer stands down. So a build with no effects ripped is not a special
  case, it is the default.
- **CATALOG switches them off at run time**: `SCENERY_NO_FX` in `st.scenery`,
  beside the status pictograms' bit, tested in `fxb_headroom()` and
  `fx_baked_has()` -- the two doors every other part of the layer goes through.
  The camera stops reserving headroom, no bank opens, nothing is borrowed.

Keep the index lookup behind those two functions and nothing else needs to know
whether an effect exists. The compiled table they replaced (`fxb_abil`,
`fxb_name`, `fxb_head`) was fine for two and would have been a rebuilt core for
each of the other forty-eight.

### The multi-part bank: FFZ5

    FFZ5 | parts u8 | 0 u8 | frames u16 | ticks u16
         | per part: first u16, raw u16, packed u16
         | one ZX0 stream per part

Each part unpacks to a **self-contained FFX4 image** -- its own header, table and
pixels -- so the blit needs nothing but the block the part was unpacked into.
`fx_baked_draw` scans `first` for the part holding the frame and indexes locally.

The unpack is one `zx0_unpack` per part at ACT_WIND, ten ticks before the first
image draws, on a frame marked like the camera rotation already is. Giving the
pool back costs two invalidations -- `mod_id = 0`, `comp_id = 0` -- and nothing
for `navbuf`, which the pathfinder rebuilds anyway. **No restore unpack**, which
is the whole reason the pool is these three blocks and not `vbuf`.

If any block is too small the bank stands down (`fxb_frames = 0`) and the
ability falls back to the procedural primitive, rather than drawing half an
effect or writing past a buffer. `nav_capacity` is the one that varies by map,
so it is the first and smallest part.

Shipped: `FX_POOL := 9512,3000` in `campaign/Makefile` (and `FX_GAIN_POOL :=
4756,1500` for the effects that keep half the pool so another can share the
wash). It read `3000,4132,9510` while the pool was still three blocks.

    Stasis Sword  24/24 (100%)  5+6+13 images   5,597 bytes in the archive
    Night Sword   23/32  (72%)  7+5+11 images   4,993 bytes
                                                ------
                                                10,590 against 35,840 raw

Measured, thirteen actors, PC and 68000 agreeing: 340,506 and 346,298 PASS,
`battle-fx` as it ships 350,106.

And a third lever, independent of compression: **the outline plane is 27-28 % of
a bank** (3,819 bytes of Stasis Sword, 5,925 of Night Sword) and it is derivable
-- it is the dilation of the mask. Dropping it would take the two banks from
35,840 to about 26,100 with no RAM, no decompression and no stall, but computing
it in the blit roughly doubles the per-byte work: 20-30k cycles on a frame with
12,400 free. It does not fit at thirteen actors either. It would at eleven.

## 10b. READ THE DECOMPILATION FIRST

`sources/fft_decomp` -- **github.com/adamrt/fft_decomp**, a matching, **100 %
complete, byte-exact** decompilation of SCUS-94221. Every game function is C that
compiles back to the original bytes. It is the single most valuable reference in
this work and it answers questions no amount of staring at bytes will.

What it settled here, in one `ls`:

**The 110 "MIPS" effect files are not 110 programs. They are 30 parametrised
generators.** `src/effect/` holds 199 routine files whose names are
`effect_eNNN_<routine>.c`, and stripping the number leaves **thirty distinct
routines**. The top four cover 113 of the 199:

    32  update_ring_mesh_state
    31  update_ring_stack_mesh_state
    27  update_textured_quad_grid_4x4
    23  update_polar_mesh_state
    12  update_summon_mesh_state
     8  update_wave_mesh_state
     8  update_particle_ribbons_short_state
     8  update_particle_ribbons_long_state

And each carries its geometry in a comment. `effect_e167` -- Holy Explosion --
is `update_ring_stack_mesh_state`:

> Builds and draws a spinning stack of 8 rings of 8 textured quads. Nine lattice
> rows of eight points (45 degrees apart, mirrored from two rsin/rcos pairs) grow
> in radius and height by per-row steps... each lattice row takes its brightness
> from `g_effect_ring_stack_mesh_brightness_table`.

So Holy Explosion wants a **ring-stack primitive**, not a bank -- and that one
primitive would serve **thirty-one effects**. The disc primitive this reference
keeps deferring is not one primitive: it is four or five, and between them they
cover more than half of the effects that are not sprite animations.

It also explains the RAM scan's five-way tie (section 11): E004, E005, E006,
E007 and E015 share `update_ring_stack_mesh_state` with E167, so their first
4,096 bytes are the same routine.

**Check the decompilation before measuring anything about an effect's
behaviour.** It is in the tree, read-only, and not in git.

### How a ring stack would be drawn here (Holy Explosion, planned)

The decompilation gives the whole shape, so this is design and not guesswork.
Per frame the original:

1. takes **two sines and two cosines** -- `rsin(spin)`, `rsin(spin + 45 deg)`
   and their cosines -- and mirrors them into the eight points of a row. On the
   TI that is a 256-entry table and **four 16-bit multiplies a row**, 36 for the
   whole lattice, because the other four points are negations;
2. walks **nine rows**, each one `growth.vy` higher and `growth.vz` wider than
   the last, with both increments themselves growing by a per-row step -- so the
   stack flares as it climbs. Two adds a row;
3. projects the 72 points. The battle camera is a fixed isometric transform
   here, shifts and adds, where the original pays the GTE;
4. draws 8 rings x 8 quads. **This is the part not to copy.** At 160x100 the
   mesh reads as a spinning cone of nine octagons: fill the eight bands between
   consecutive rings by scanline, each in the grey its row takes from
   `g_effect_ring_stack_mesh_brightness_table`, and the texture scroll becomes
   which of the four greys a band sits on.

**Built and measured (2026-12-22, `experiments/fft-ringstack/`, not wired):** one
routine for the 29 effects that reach a ring stack, their data 9,940 bytes in all
(103-1,054 an effect), the routine 2,986 bytes of code + 1,042 of tables. The
lattice is within 0.56 px of `effect_mesh.RingStack`, TI = PC. The estimate above
was optimistic: the lattice alone is 18k, and Holy Explosion's column peaks at
151k a frame in C with one asm loop (Reflect 78k, Raise 67k, Finish Touch's
full-screen rings 581k). Read its README before quoting a number.

What makes it worth building rather than baking: **thirty-one effects are this
routine**, its sibling `update_ring_mesh_state` is thirty-two more, and a
primitive costs no archive, no pool and no borrow. Baking E167 would cost 2,216
bytes for one effect whose shape the decoder has never been checked against.

## 11. Which effect an ability plays, and how to find out

**There is no ability-to-effect table on the disc** (disc-map.md): the 14-byte
ability record holds the element mask and nothing else, and the file numbers
track the ability numbers for the first thirty-five or so and then drift. The
mapping can only be OBSERVED, and guessing by position gets half of them wrong --
Lightning Stab was guessed E171 and is E166.

`tools/effect_of_ability.py` observes it. It stages the ability on the original
the way `oracle.py` does -- the caster's skill set poked, the set learned, the MP
held up every frame -- drives the menu to it, and scans the PlayStation's two
megabytes for the **first 44 bytes of every effect file**: the little-endian 0x28
and the ten-entry section offset table, which are unique per data file. One file
matches, on every sample.

    effect_of_ability.py 0x1d 0        # set, index: Holy Sword, Stasis Sword

**The 110 MIPS files need a deeper window.** They all open with the same
prologue, so 44 bytes -- and even 4,096 -- match five files at once. Compare at an
offset past the shared preamble instead (`HE_OFF=20480` in the variant), and the
match is unique again. Holy Explosion is one of these: a routine, not an atlas
plus a script, and it was invisible to the data-only scan.

Verified, all seven of Orlandu's sword arts:

    set  idx  abil   ability          file  kind   ech.  boite     .bin   .89y  pic 68000
    0x1d  0   0x09b  Stasis Sword     E163  bank   0.472  41x136   5,527  5,623   332,956
    0x1d  1   0x09c  Split Punch      E164  bank   0.550  32x175   6,677  6,773   333,826
    0x1d  2   0x09d  Crush Punch      E165  bank   0.550  32x83    4,186  4,282   321,454
    0x1d  3   0x09e  Lightning Stab   E166  bank   0.620  33x73    3,824  3,920   342,618
    0x1d  4   0x09f  Holy Explosion   E167  NATIF      -       -       0      0   323,532
    0x20  1   0x0a4  Dark Sword       E172  bank   0.496  31x70    3,108  3,204   335,398
    0x20  0   0x0a5  Night Sword      E173  bank   0.440  44x81    6,379  6,475   332,752
         index `ffex`                                                90    186
                                                              --------------
                                                        sept    29,791  30,463

**29.1 KB of banks, 29.7 KB once they are TI variables** (a `.89y` costs 96
bytes of header). Six are baked and Holy Explosion is the engine's own
ring-stack renderer (section 11d), which costs **no archive at all** -- which is
most of the argument for the thirty routine families.

Peaks are the `battle-fx` 13-actor worst case, PC and 68000 agreeing, against a
360,000 budget, with the white-sky dim (section 11e).

### What the READER costs, and it does not fit yet

Measured by building `fftbat` with and without the three flags
(`ti-cc -o fftbat native_battle.c ...`):

    la bataille livree                     58,993
    + FFT_COMBAT_FX                        62,377   +3,384  schedule, focus, dim, primitives
    + FFT_FX_KEEP                          63,405   +1,028  the kept picture
    + FFT_FX_BAKED                         66,174   +2,769  bank reader, pool, index, ring stack
                                           ------
                                           +7,181 for the whole layer

**AMS refuses a program above 65,514, so that was 660 over** -- `ld-tigcc`'s own
limit on a program variable, which `-pack` does not lift because it checks the
UNPACKED size.

**IT LINKS AND IT DOES NOT RUN, and that is the whole lesson.** The three flags
were switched on in the shipped chapter: 65,237 of the 65,514 AMS allows, every
check green, `make packages` happy. In TiEmu on a Titanium, walked from a new
game to Gariland:

    with the layer     "Not enough RAM: need 103 KB, free 66 KB"
    without it         "Not enough RAM: need 103 KB, free 101 KB"

`BATTLE_RAM_BYTES` is 102,784 either way, so the layer asks for nothing extra.
What it costs is the PROGRAM -- 58,993 -> 65,237 -- and the battle unpacks into
AMS's largest block, 65,520. The core then leaves no hole big enough for the
~53 KB scene allocation (heap block 137, there without the layer, gone with it).
**The resident limit the linker enforces is not the limit that matters: the
largest FREE BLOCK after the program is.** Without the layer that battle is
already only 2 KB clear.

The flags are commented out in `campaign/Makefile` with the measurement beside
them. CATALOG's "Effects: plain" row and `catalog-fx-test` stay, ready for the
day about 6 KB of cold code has left the resident.

**Found, and it was not in the effect layer.** `knockback` is 349 instructions
of resident for what a 4 % critical asks for, it already reached the damage
maths through `ModCtx`, and those maths moved into the companion image in this
same work. Moved with them (`knockback.inc`, companion op 246): **66,174 ->
65,251**, 923 bytes, 263 to spare.

The lesson is the one the project keeps relearning: when the resident is over,
look for the biggest COLD function, not for something to shave off the feature.
A per-function size list comes straight out of the compiler --

    tigcc -Os -S -ffunction-sections ... native_battle.c -o x.s

-- and counting the instruction lines between `.section .text.<name>` markers
ranks every function in the program. `game_render` and `update` are the two
giants and cannot move; after them it is `draw_monster_ko` (600),
`draw_hud` (596), `game_scenario` (553), `spread_go` (475),
`unit_card_battle` (409), `knockback` (349).

Shipped: `packages/core.json` owns the banks (an effect belongs to the ability,
not to the chapter the battle is in). The core group is 716.0 KB with the whole
layer in. Peaks are the `battle-fx` 13-actor worst case, PC and 68000 agreeing,
against the 360,000 budget.

The Holy Sword set is E163..E167, contiguous. The six data files have had the
human trim of step 2; E167 is code and is drawn natively instead (section 11d).

## 11a. THE CANVAS IS NOT THE SCREEN, AND THE SCREEN IS NOT THE SCALE

`effect_export.py` used to render onto a 160x100 canvas with the victim's feet
in the MIDDLE of it. An effect therefore had **fifty rows of headroom and
everything above them was cut**, silently: Split Punch came out with a flat top,
Lightning Stab with no beginning, and the "hauteur au-dessus des pieds" the
camera frames on was the canvas edge rather than the effect.

The canvas is three screens tall now and the feet sit near its bottom. What that
showed is the real problem: **the originals are far taller than the
calculator.** At TI_SCALE, above the victim's feet:

    Split Punch 185 px   Stasis Sword 162   Lightning Stab 124
    Crush Punch  82      Night Sword   79   Dark Sword      70

The screen has a hundred rows. The original zooms its camera right in; this
engine keeps the battlefield. So an effect taller than `--fit` is **scaled down,
never cropped**, and `cam_target` then puts the victim near the bottom with the
whole effect above her: a head of 79 leaves her feet at row 93 and the top at
row 14.

**A vertical squash does not work.** Keeping the width and giving only the
height is tempting -- it is the width that carries a shape at this size -- but a
tall thin pillar squashed to 0.38 is a lump and Lightning Stab's diagonal
becomes a smear. Tried, looked at, reverted. The scale is uniform.

**And then fitting every effect to the camera halved them.** Split Punch's
giant sword -- the whole point of the effect -- came out a white blob fifteen
pixels across. Two different things were being decided by one number:

    --fit   the height budget the SCALE is chosen for      (140)
    --cap   what the CAMERA can frame above the feet       (82)

`cam_target` uses `head + FXB_CAM_PAD` and the screen has a hundred rows, so a
head past 82 puts the victim off the bottom. An effect taller than that keeps
its SIZE and runs off the TOP instead -- which a column survives and a shrink
does not. Stasis Sword went 0.263 -> 0.472, Split Punch 0.237 -> 0.414.

**One effect cannot grow, and it is the bank format's fault.** A row of an
image is stored as ONE run, first drawn byte to last. Lightning Stab's bolt is
diagonal, so most rows run from the column to the streak and the blit pays the
gap between them: 43x78 measures 342,618, twice as tall is 69x121 and 415,622.
Two runs a row in FFX4 would fix it, and that is its own piece of work.

`--fit` is per effect where the cycles ask: Dark Sword takes 64 (at 82 its box
is 40x78 and it measured 358,530), Lightning Stab 80.

## 11b. AN EFFECT IS NOT FINISHED UNTIL ITS ABILITY IS MARKED STAGED

This cost four effects their budget and most of an afternoon.

`fx_play.inc`'s `fx_staged` holds, one bit an ability, whether the original
**dims and washes the picture** for it. The table defaults to "not staged",
deliberately -- the dimming is 55 kilocycles a frame and a guess is worse than a
blank. Baking an effect does not set that bit: `fx_washes()` is
`FX_STAGES || fx_baked_has`, so the wash plays either way and **the picture is
identical**. The checksum was `619D` with the bit and `619D` without it.

The cost was not. Measured on `battle-fx`, 13 actors, Lightning Stab:

    pas marque stage    262,165 moyen   425,094 pic    DEPASSE
    marque stage        196,547 moyen   351,846 pic    OK

Same picture, 72 kilocycles apart. The reason is the **reservation**: the frame
books what it expects to spend before it spends it, and an action the engine
believes is unstaged books no dimming. The frame then thinks it has room for the
optional work, does it, and pays the dim anyway. Four of the six sword arts were
over budget for want of one bit, and the bank, the trim and the pool were all
innocent.

**So: measure the staging, for every ability you bake.**

    effect_stage_set.py SET INDEX [NAME]       # tools/, new

It is `effect_watch.py`'s measurement -- the mean screen brightness against its
own first frames, the dim being everything under 60 % of it -- fed by
`capture_ability.py`'s staging, so it reaches any skill set instead of only the
ones Gariland's units carry. Measured on a 53.5-bright screen:

    Stasis Sword 21.3   Split Punch 1.0   Crush Punch 6.9
    Lightning Stab 10.2   Dark Sword 1.0   Night Sword 1.1

All six dim. A plain action never leaves the fifties.

**The absolute duration it prints is not comparable to the hold table's**: the
walk, the camera and the distance to the target move it, and Night Sword alone
has been measured at 1.07, 1.80, 1.83, 2.52 and 5.47 s. What it settles is the
bit. For the hold itself -- which only a CATALOG-off build ever reads, since
`fx_wash_len` returns the bank's `fxb_ticks` when there is one -- take the
**bank's own tick count**, what `effect_export.py` prints as "N ticks au total".
The frames and the hold are then the same length by construction.

Two invariants in `check_combat_fx.c` enforce the pair: every staged ability
carries a hold, and every staged bit is one `fx_known` covers.

**Pricing one effect:** `check_capacity_render.py --case battle-fx --combat-fx
--fx-keep --fx-baked --fx-abil 0x09c`. The old `--fx-stasis` is still there;
`--fx-abil` takes any entry of the `ffex` index, which is what fifty of them
will need.

## 11c. THE VICTIM HAS TO HURT WHILE THE EFFECT PLAYS

The held clock has a second consequence nobody asks about until they watch the
film: `st.act_t` sits at `ACT_HIT - 1` for the whole wash, so everything keyed
on `ACT_HIT` -- the hit pose, the flash, the damage number -- waits with it, and
the victim stands untouched while the effect goes through it.

The number is *supposed* to wait (that is `FX_RESULT_LEAD`). The pain is not.
`fx_pain_t()` starts it at the middle of the wash and `fx_pain(i)` says who:
damage, or a status landed on the other team. The two windows meet the ordinary
one at `ACT_HIT`, so the reaction outlasts a plain blow -- 48 ticks of Stasis
Sword give 24 + 12 + 24 frames against a blow's 24.

**The sprite does not shake.** Measured on the original, a plain Attack at
Gariland: the reaction is a white flash plus the damaged pose, and the victim's
bounding box is still to the pixel from the hit to the end of the window. So
there is nothing to reproduce there -- and it is just as well, because the unit
blit cache is keyed on `x & 15` and a one-pixel horizontal jitter would charge
`HUMAN_MISS_K` (16,000 cycles) on every frame of the wash. A VERTICAL jitter
would be free, the cache not being keyed on y; it is simply not what the
original does.

**It is one byte, set once a tick, and that is not a detail.** The first version
asked the question inside `unit_pose` and `hit_flash`, which run once a UNIT a
frame: 7,000 cycles a frame on a 13-actor board, measured, on frames where no
pain was drawn. The predicate is cheap; the call is not -- it is enough to stop
`unit_pose` being inlined into the unit pass. `fx_wash_hold` writes `fx_pain_on`
once a tick and the drawing sites read the byte. The cost went to +2,700, which
is the one recomposition the pose change really costs, and Lightning Stab keeps
5,450 of its 360,000.

**And the carrier has to make the blow LAND.** `battle-fx` set `st.effect_kind`
but never `st.hit`, so the walk had been pricing a miss all along -- no pain, no
number, a Miss plate. One line, and three of the six checksums moved.

## 11d. A NATIVE ROUTINE FAMILY: the ring stack

Holy Explosion is drawn by the engine, not baked, and it is the pattern for the
other twenty-nine families.

**The index carries it.** An `ffex` entry whose name starts with `@` is native:
the byte that used to be reserved holds the renderer's id and the first two of
the name hold the wash's length in ticks, which a bank would otherwise have
given. `0x09f:@1:72:41` is the whole of it -- no bank, no archive, no pool, no
borrow. Adding the next family is a line here and a case in `fx_native`.

**AND THE DIRECTION COMES FROM THE RENDER.** The first version grew a column
out of the ground. The original's beam hangs in the sky and comes DOWN -- read
off E167's own render, in pixels about the victim's feet:

    frame 29   top -121   bottom -39      it hangs
    frame 34   top -121   bottom   0      its foot reaches her
    frame 41   top -121   bottom  -3      it holds
    frame 57   top -120   bottom -27      it lifts away
    width      16 -> 14 -> 12 -> 10

The TOP never moves, and at 121 it is past the 82 the camera frames on, so the
beam enters from above the screen. **Read the geometry from the decompilation
and the MOTION from the frames**: the entry says the rows grow upward, and what
that produces on screen is a beam whose foot descends.

**The rings went too.** Eight quads around a sixteen-pixel circle are two
pixels each: what a spin shows at that size is not rotation but the SEAMS
between the segments travelling sideways. A pattern byte rotated a step a tick
is exactly that and costs nothing, `fx_rs_row` masking with it. Horizontal
rings drew a ladder.

**The shape comes from the decompilation, not from the decoder.** Nine lattice
rows of eight points, growing in radius and height by per-row steps, 8 x 8
textured quads, the texture scrolling in v. And E167's own geometry entry off
the disc (`tools/effect_mesh.py` already models it): radius 16 -> 10 world
units, rows 32 apart collapsing to 0, spin 48/4096 a frame slowing to a stop,
over 41 frames.

**Then throw most of it away.** Eight quads around a sixteen-pixel circle are
two pixels each: none of the rotation reads, and filling sixty-four of them
costs more than the layer has. What reads is the CYLINDER. So the lattice is not
computed at all -- a cylinder's silhouette is its radius, and the radius is the
one number the lattice would have given -- the quads become one span a screen
row, and the v scroll becomes the rings themselves, climbing it. Straight sides
and straight rings read as a LADDER: the column tapers three pixels over its
height and each ring is a three-row ellipse.

**The first version cost 409,278 of a 360,000 budget.** Not the geometry -- the
drawing calls. `fx_span` and `fx_dot` each work out `y * RT_PBYTES`, three
multiplies a row over seventy rows, and `fx_ring` adds a 32-bit divide ten times
more. Walking the plane pointers down the column and setting the two edge pixels
in place took it to **343,692 with the same checksum**. When a primitive is over
budget, look at the per-row calls before the maths.

## 11e. THE SKY STAYS WHITE. This one is a rule.

A 160x100 picture in four greys has exactly one white, and Gariland's sky is most
of the top of the screen. The focus dim was `v -> min(v + 1, 3)` over all four
levels, which takes white to light grey, so **every effect greyed the sky out**
for as long as it played.

White is left alone now and the other three still step down:

    blanc (0,0) -> blanc          gris clair (1,0) -> gris fonce
    gris fonce (0,1) -> noir      noir (1,1) -> noir

    d' = d | l        l' = d

It is also cheaper: no `not.l` at all, and since the new light plane IS the old
dark plane, `fxdark.s` ORs once a long word and writes each register file to the
OTHER plane's address. The swap is free.

**What it costs you, and you have to plan for it: a white effect on a white sky
is invisible.** Holy Explosion's beam was a solid white column and became two
black lines with nothing between them. Anything drawn natively needs a body in
LIGHT GREY with white kept for a core, which reads against the sky and against
dark scenery both. A baked bank already does this -- its interiors are light and
only its cores are white -- which is why the six banks were unaffected.

## 11f. AN EFFECT MAY BE RENDERED LARGER THAN THE ORIGINAL

`effect_export.py --scale` goes above TI_SCALE, and that is not an upscale: the
decoder draws the original's quads, so a bigger scale is a bigger RENDER at full
resolution.

It earns its place when the original keeps something small that a 160x100 screen
needs big. Lightning Stab's blade is 65 px above the feet at 0.55, two and a half
units; at 0.95 it is 116, which is the four and a half that Split Punch has and
the thing actually reads.

It is also what let that effect grow at all. Its diagonal bolts were what made
every row's run span from the blade to the streak (section 11a), so dropping them
-- they are not what the effect is about -- took the box from 69x121 to 42x111
AND let the blade be rendered half as large again.

**THE TRIM DECIDES THE SCALE.** Split Punch's sword had the same problem one step
removed: its shard chains reach 185 px above the feet, `--fit` scaled the whole
effect to 0.414 to pay for them, and the sword came out a fifteen-pixel sliver.
An emitter nobody will look at, reaching high, costs every other emitter its
size. Dropped, the sword fits at full TI_SCALE and is 32 px across -- the same
presence the blade has.

So step 2's question is not only "what is the object". It is **"what is this
effect's reach paying for"**: the export prints the height above the feet per
keep set, and an emitter that doubles it had better be worth half the scale.

## 11h. A SPELL IS NOT A BLADE: what the bytes actually buy  (2026-11-30)

The six sword arts cost 3,114 to 7,683 bytes and the first spell looked like a
disaster beside them. It was not, and three separate mistakes were in the way.

**One: the packed size is what ships, the raw size is what the pool must hold.**
`--pool $(FX_POOL)` writes **FFZ5** -- one ZX0 stream per pool block, each
unpacking into a self-contained FFX4 -- so the archive pays the COMPRESSED
figure and the borrowed pool pays the raw one. `--ram` and a bare export write
plain FFX4 and the two are then the same number. Read the `.bin` on disc, never
the "brut" line.

**Two: it is density, not scale.** At 0.55 Fire 2 stands **40 px** above the
victim's feet against Stasis Sword's **82** -- the spell was already half the
height of the sword arts. A blade's row is a run of one or two bytes and the
span encoding charges only those; a fireball's row is a solid six. Same frame
count, three times the bytes. Shrinking the picture is the wrong lever and it
costs legibility for very little.

**Three: the lever is the frame count,** and `--ram N` is how you pull it --
the exporter decimates until the set fits the budget and still writes one plain
FFX4. The wash keeps its ticks; each remaining image is simply held longer.

**And a fourth lever that costs NOTHING: `--speed`.** The engine shows image
`(wash_t - 1) * frames / ticks`, so the tick count *is* the duration -- shorten
it and the same animation plays faster with every image still shown, for the
same bytes. Fire 2's own timeline gives 76 ticks, which is 2.53 s against the
sword arts' 26 to 44; `--speed 1.8` puts it at 42 ticks and 1.40 s, and the
bank is byte for byte the same. **Check the pace against the sword arts before
blaming the trim**: an effect that feels slow is usually just long.

So there are three ways to change what a bank costs and they are not
interchangeable: **`--ram` is paid in frames per second, `--scale` in
legibility, and `--speed` in nothing at all.** Pull `--speed` first.

    Fire 2 (E017), keep 0,1, scale 0.55          images   octets
      tout, FFZ5 avec le pool                        38    7,126   <- livre
      tout, FFX4 brut                                38   13,814
      --ram 10000                                    27    9,709
      --ram 7000                                     19    6,934
      --ram 5000                                     13    4,715   (Lightning Stab en a 13)

So **Fire 2 complete costs 7,126 bytes, less than Split Punch's 7,677**, and the
plan's seventy-five effects fit a 400 KB envelope at roughly five to seven
kilobytes each. Measured on the real board: peak 320,354 of 360,000, PC and
68000 agreeing.

## 11g. WHAT THE WHOLE THING COSTS, and the two budgets it answers to

Two budgets, and they are not the same one.

**The archive.** 29.1 KB of banks for six effects, 4.9 KB each on average, plus
a 90-byte index. A `.89y` adds 96 bytes of header. Fifty effects at that rate is
245 KB, which the 2.7 MB budget carries -- the archive is not what limits this.

**The resident.** The reader is +7,181 bytes of the battle program and that is
660 over AMS's 65,514. Measured flag by flag:

    FFT_COMBAT_FX   +3,384   the schedule, the focus, the dim, the primitives
    FFT_FX_KEEP     +1,028   the kept picture
    FFT_FX_BAKED    +2,769   the bank reader, the pool, the index, the ring stack

So the thing to watch is **not** how many effects you bake -- a bank is data and
the index is a line -- it is the READER, which is paid once and does not grow
with the catalogue. A native routine family costs resident bytes and no archive;
a baked bank costs archive and no resident. That is the trade, and with the
resident already over, the next families are cheaper as banks until some cold
code moves into a module.

## 11j. SOME EFFECTS DO NOT SURVIVE FOUR GREYS, and only the sheet says so

Haste is the first one that failed. Its original is a green and blue crown with
two sparkle bursts -- a lot of small, coloured, *low-contrast* detail -- and on
Gariland's real board, at 4.9 KB and a perfectly healthy 15 fps, what reaches
the screen is a grey crumple over the target that the eye cannot separate from
the scenery. All three variants fail the same way, so it is **not a budget
problem and not a trim problem**: there is nothing in the source that survives
the quantisation.

The tell, in hindsight, is in `--ti-roles`: an effect whose emitters all score
like glows (low rim, flat radial) has no silhouette to give. When the sheet
comes back like this the answers are, in order:

1. **render it larger** (§11f) -- a sparkle two pixels across is noise, the same
   sparkle at six reads;
2. **keep fewer, bigger emitters** -- three faint things beat one solid thing
   only on a colour screen;
3. **give it a primitive instead of a bank** (§10b) -- a ring or a column drawn
   by the engine is unambiguous where a decoded sparkle is not;
4. **drop it and fall back** -- the ripping plan already factors Haste onto
   Haste 2 and Slow, so one good picture can serve the family.

This is exactly what §0a exists to catch, and a contact sheet on a flat
background would have passed it.

**A cloud of small stars is one of these, and Cure 2 and Potion passed (2026-12-27).** With
`--exact` first (the motion was wrong, `effects.md` §13), then `--rim black --halo 60
--factor 1.3 --scale 0.70`: a thin light-grey halo, white heads, black round it whatever the
map. Refused on the way: stars redrawn by hand (all one grey, "trop voyant"), a wide halo (the
spiral becomes a lump), points without a halo.

## 11i. AN AREA CAST HAS SEVERAL VICTIMS AND ONE CLOCK  (2026-11-30)

The engine had **one** impact tick for the whole batch: `batch_commit` applied
every victim at ACT_HIT, `numbers.inc` drew every number at the same
`act_t - ACT_HIT`, and the effect -- anchored on `st.tgt` -- played once. The
original does neither, and **which of its two stagings an ability gets is a
property of the EFFECT FILE, not of the ability**:

* **per victim** -- the whole animation replays on each of them in turn;
* **once over the map centre** -- it plays once and the victims are then walked
  for their numbers alone.

`effect_anim.py --ti-plan` prints it as `played`, read off the cast records'
`ORIGIN_MASK`. Measured across the seventy-five of the ripping plan: **53 per
victim, 12 once over the map** (Meteor, Quake, Ultima, Ice 4, Earth Slash,
Murasame, Kikuichimoji, Shell, Float, Yell, Dark Holy, Galaxy Stop). Note that
**Fire 4 and Bolt 4 are per victim while Ice 4 is not**, so "the level-4 spells
share one asset" is wrong for Ice 4.

It travels in the index as a `*` after the head -- `0x02c:ffe047:74*` -- in the
top bit of `prim` (`FXI_GLOBAL`). Not in `head`: that is a pixel count `--fit`
lets reach 140, while a primitive id is one of a handful.

**What it costs to implement is almost nothing, because the single-target
presentation already does all of it.** `fx_parade_arm()` arms at the impact and
`fx_parade_next()` rewinds the clock onto the next victim instead of closing the
action -- to `ACT_WIND` to replay the wash, to `ACT_HIT` to show the number
alone. Nothing is recomputed: the batch committed once and the scalar state the
presentation reads (`st.tgt`, `st.dmg`, `st.hit`, `st.effect_kind`) is re-armed
from `W->cast.victim[]`. The camera follows by itself, because `cam_target`
already frames `st.tgt`.

**The one trap: the cursor cannot be a core-side static.** The numbers are drawn
by `numbers.inc`, which is also compiled into **MOD_AREA_UI**, a module built
without the effect flags -- and `sizeof(State)` and `sizeof(Work)` both feed
`MOD_SIG`. So it is neither a static nor a flag-conditional field: it is
`AreaImpact.parade`, **unconditional**, one byte, the victim index plus one.

## 11k. WRITING A PRIMITIVE: what a drawn effect costs, and in what  (2026-11-30)

Holy (E015) and Meteor (E047) ship DRAWN -- `fx_holy` and `fx_meteor`, `@2` and
`@3` in `ffex`, zero bytes of archive. §0b said they had to be; this is what it
took. Every number was measured on the 13-actor gate
(`check_capacity_render.py --case battle-fx --fx-abil <id>`), ceiling 360,000
cycles a frame.

### DO NOT INVENT THE LOOK. It was accepted before you started.

The first version of both drew something nobody had agreed to: a dither ladder
washing the whole screen white. The look that HAD been composed, looked at and
accepted was shown by the review films `x/fx-review/holy-procedural.gif` and
`meteor-procedural.gif` (made by `scratchpad/ship.py`; **both deleted
2026-12-01**, so what follows is the record): the decoded effect in
four greys over the real board, with its one big blob replaced by a drawn
shape -- a wide white column with dark seams, and a white dome with a grey
shoulder and a black outline, dented for Meteor. **A flat wash has no edge and
no centre and it reads as the screen blanking.** Before coding a primitive,
find the decision artefact the verdict was given on (§0a says to write it down;
`EFFECT_CHOICES.md` names the file) and draw THAT.

### The cost of a drawn effect is its per-row overhead, not its pixels

Writing the whole screen is 100 rows of 20 bytes on two planes -- four thousand
bytes. A flat wash walking the plane pointers does it for **14,000 cycles**.
The same four thousand bytes cost:

    126 000   une boucle d'octets
    100 000   un helper appele par ligne (masques refaits, 4 appels)
    190 000   un disque plein par fx_span + fx_dot par ligne
    123 000   une colonne de 25 px de large, fx_rs_row + bords par ligne
     14 000   ...le plancher: le trafic memoire lui-meme

So the rules, in the order they were worth:

* **a shape that covers the screen gets its row loop written out INLINE.** Not
  a helper per row: the arguments, the re-derived masks and the call are five
  sixths of the bill. `fx_blob` does this; `fx_disc` may call `fx_wide_row` per
  row because the rock and its embers are five rows, not a hundred;
* **hoist what is constant.** A column's x range is the same on every row, so
  its byte masks are computed once and the loop is four byte writes a plane;
* **look the masks up, never shift them.** A variable shift on the 68000 is 6
  cycles plus 2 a bit, so `0xFF >> (x & 7)` averages about 20 and two of them a
  row is 300 cycles a row of arithmetic. `fx_lmask`, `fx_rmask`, `fx_pix`:
  eight bytes each;
* **write the middle of a wide row in `u32`**, aligned to an EVEN byte and no
  further. Rows are 30 bytes apart so a long inside one is never reliably
  long-aligned anyway, and on the 68000 only an ODD address faults; walking up
  to a multiple of four cost three byte writes a plane for nothing;
* **draw less when it cannot be seen.** The column goes once the dome covers
  it; the embers only come out while the cloud thins. Both were free.

* **measure the shape, do not guess it.** The accepted film's dome covers
  about 70 % of the screen in white: a wide FLAT ellipse, not a ball, which is
  sixty rows instead of a hundred. Guessing it round cost 35 % of the frame
  for a picture that was also wrong;
* **a three-pixel band is two masks a side, not three pixels.** Six bounds
  tests and twelve byte accesses a row measured 42,000 cycles a frame.

Final: **Holy 293,170** and **Meteor 339,096**, beside Lightning Stab's
342,416 and the ring stack's 325,706.

**A camera can be part of the effect.** `cam_target` frames the victim at
`head + FXB_CAM_PAD` above her feet, so a primitive that wants a pan raises the
head while its clock runs: `fx_cam_rise` climbs 46 rows over the first third of
Meteor's fall and comes back down as the rock lands, which is the original's
593 px into the sky. The camera already eases toward its target, so it is a pan
and not a jump, and `cam_clamp` keeps it on the map. It returns 0 for every
other ability, so nothing else moves.

### Three levels, and which way round depends on the picture

The sky is white (§11e), so a bright object is an outline and nothing more
unless something else is done about it:

* a shape's BODY white, its end bytes grey -- they were going to be written
  anyway -- and one black pixel just outside. That is the accepted films' own
  reading and it costs two writes;
* a wide white PILLAR needs dark seams running down it to be seen at all
  (`RS_PILLAR`), where the ring stack's narrow shaft of light wants the
  opposite: a light-grey body with a white core (`RS_BEAM`);
* **`RS_BEAM` was wrong for anything narrower than a byte.** `fx_rs_row` folded
  the pattern into its end-byte masks from the start -- right for the three
  levels that only paint where the pattern falls, wrong for the one whose body
  is the whole span: `w0 = m0 & pat` then equalled the body, so the end bytes
  came out WHITE instead of grey. Invisible on the ring stack, whose column
  spans two bytes; fatal for a five-pixel beam that lives inside one.

### Traps worth the minute they cost

* **compute a row base SIGNED, and in a long.** Meteor's rock enters thirty
  rows above the screen, so `cy` is negative and `(u16)(cy * RT_PBYTES)` wraps
  to an enormous offset; the walk then steps down into the plane from a base
  pointing nowhere. SIGSEGV on the PC, worse on the calculator;
* **a dither needs an ODD rotation between rows.** Half a byte is a no-op on
  every pattern a wash uses (0x11, 0x55, 0x77) and the picture dissolves in
  vertical bars;
* **rebuild `data/ffex.89y`, not just `data/ffex.bin`.** The gate runs the PC
  build against the TI build and the TI build reads the `.89y`. A `.bin`
  written by hand leaves the two machines looking at different indexes, the
  actions then have different lengths, and the final frames disagree -- which
  reads exactly like a PC/TI divergence in the engine and cost an afternoon;
* **the hold of a drawn effect is chosen, not measured.** A bank gives its own
  length; a routine has none. The original runs both of these 229 frames --
  7.6 s, most of it camera -- against the sword arts' 26 to 44 ticks, so Holy
  takes 56 and Meteor 64.

### The sheet itself: a primitive's, and at a watchable rate

`effect_review.py <id> --abil <ab> --prim <N> --ticks <T> [--global]` films the
`@N` index entry instead of exporting a bank: one TI panel, no three variants,
and a title that says PRIMITIVE and 0 octet d'archive. There is nothing to
weigh; what is worth a person's eyes is whether the drawn version reads as the
original beside it.

**A sheet that plays at three frames a second is not a sheet.** The cap was 35
frames with `duration = 66 * step`, which kept the total length honest by
throwing four frames in five away and holding each survivor 330 ms. None of
that was the browser or the number of tiles on the page -- the GIF said 330 ms.
And 66 was wrong anyway: **the two machines do not run at the same rate.** The
PlayStation film is one libretro frame a picture at **59.5 fps** (measured:
22 frames in 0.37 s) and the carrier films one picture an engine frame at 30,
so the sheet is timed from the longer of the two windows in its own units.

**The window is "far from the resting brightness", in either direction**, and
`compose` needs it as much as `battle_frames` does. The dim rule alone -- under
60 % of the opening -- kept frames 44 to 51 of a 300-frame film: EIGHT images
of a 256-image effect. That, and nothing else, was "the animation never reaches
its end".

**FILM IT LONG ENOUGH, AND TAKE THE LENGTH FROM THE DECODER.** This one was
got wrong four times in a row, each time by reaching for a better heuristic on
the picture instead of for the number that was already known:

    la regle          ce qu'elle gardait de Meteor (film de 460)
    le noir seul      8 images sur 256     -- l'effet finit CLAIR
    noir ou flash     230 sur 256          -- la queue brule encore apres
    + le mouvement    jusqu'a la 679e      -- c'est la camera qui revient
    le decodeur       454 images, exactement

`--ti-plan` prints the effect's own length -- Holy and Meteor are 229 frames
-- the engine runs effects at 30 fps and the film is one libretro frame at
59.5, so the effect spans `229 / 30 * 59.5 = 454` film frames from wherever it
starts. The PICTURE says where it starts (the first frame far from the resting
brightness, which is the dim); the DECODER says how long it lasts. And it does
not start until about frame 140, after the walk and the camera, so a 460-frame
film stopped a hundred and forty frames short of the end -- every time, which
is what "il manque la fin" was through four rounds of fixing the window.

**CHOOSING THE IMAGES AND TIMING THEM ARE TWO DECISIONS, not one.** Once the
film was long enough the sheet still stuttered, and only on the fast parts. Two
faults, both measured on the cached film rather than argued about:

* `pick()` spaces its samples along the CUMULATIVE CHANGE, which is right -- it
  is what stops the blast getting two images while a slow pan gets fifty-six.
  But it cannot go below one source frame: when a single frame changes more
  than the per-image budget `total / (n - 1)`, the walk stands still and the
  next image jumps two. On Meteor's film that happened **nine times out of
  seventy, all during the fall**: the sheet showed 15, 27, 30, *0*, 26, *0*, 21
  of change where the median was 9. Make the walk strictly increasing;
* **one duration for every image is a lie about the pace.** The step between
  two chosen images ran from one source frame to **eighty-six** -- a second and
  a half of battle -- and both were held 110 ms. Hold each image for the time
  it really stands for, taken from the reference panel's clock, floored at
  60 ms (a GIF counts in hundredths and browsers turn anything under 20 ms into
  100) and capped at 400 so a still stretch cannot stall the sheet. Meteor then
  plays 70 images in 7.70 s against a real window of 7.85 s.

**And the target has to be somewhere the effect can be SEEN.** A tall effect
needs a unit standing high with open sky above it, not merely an unobstructed
tile: from down in Gariland's street a roof cuts Holy's column in half. Of five
aims tried, only `LEFT:40 UP:40` -- a unit up on the roofs -- both casts and
shows the whole of it; it is now `effect_film_ps1.py`'s default. **The tell
that an aim did not even cast is that the screen never DIMS**: a staged ability
darkens the picture, so a film whose minimum brightness never drops is a film
of a menu.

## 11l. THE EFFECTS SHIP, AND THE ONLY BATTLE THAT CASTS ONE DOES NOT RUN  (2026-12-03)

The thirteen banks and the three native programs are in `FX_BANKS`, in `ffex` and in
`packages/core.json`, and `fftbat` is built with `-DFFT_COMBAT_FX -DFFT_FX_KEEP
-DFFT_FX_BAKED -DFFT_FX_BANKS -DFFT_FX_IMAGE`: the layer is on, and the battle
starts with it on. **Seeing one cast in a real battle is another matter.**

Chapter I has two battles. **Gariland has no Sword Art user at all** -- squires and
thieves -- so nothing in it reaches the index. **Orbonne does**: u2 is Agrias
(job23, Holy Sword: 0x09b..0x09f) and u1 is Gaffgarion (job52, Night Sword 0x0a5),
both guests, both AI. And the Orbonne battle **dies with `Error: Protected memory`
on Agrias's turn**, a few seconds after the field is drawn (`campaign/QA.md` B09).

**It is not the effect layer.** The same walk with an EMPTY `ffex` -- the index
rebuilt with no rows, core 773,513 bytes instead of 776,882 -- crashes in the same
place. The honest reading is that Orbonne's battle has never run on hardware:
`CORE_PACKAGES.md` records Gariland, 2026-11-22, as the first and only battle seen
running with this core.

**So do not try to film a shipped effect through the game yet.** What exists, and
what the verdicts were given on, is the PS1-vs-TI reel: `swordart_gif.py` films the
TI side from the carrier's own framebuffer on Gariland's real board. And beware the
carrier as a DEMO: `check_capacity_render.c` built without `-DRT_CYCLES` runs in
TiEmu and loops the action, but with `-DCAP_FX_ABIL` alone it played the cut-away
and drew no picture -- the staging the check does around it is part of what makes
the bank draw.

## 11m. THE PIPELINE IS A FILE, AND ITS HASH IS THE CONTRACT  (2026-12-03)

The goal is fifty to seventy effects coming off the ISO and onto the
calculator, and **the same ISO must give the same bytes next year**. That is not
true of a recipe written in prose: it is true of one command recorded with the
hash of what it produced.

`games/fft/campaign/effects.json` is that record, one entry an effect:

    {
      "ability": "0x0a2", "name": "Hellcry Punch", "effect": 170,
      "kind": "bank", "bank": "ffe170",
      "args": ["--keep", "1,5"], "pool": "fx", "head": 82,
      "why": "la lame (em5) et la fumee a sa BASE (em1); em9 coiffait la pointe",
      "sha256": "219a84a7...", "bytes": 4723, "images": 15, "images_total": 15,
      "ticks": 30, "box": "45x82", "real_head": 82
    }

`games/fft/tools/effect_manifest.py` is the only thing that reads it:

    effect_manifest.py build 0x0a2 --out data/ffe170.bin   what the Makefile runs
    effect_manifest.py index                               the ffex argument list
    effect_manifest.py check [0x0a2 ...]                   re-export, compare hashes
    effect_manifest.py record [0x0a2 ...]                  refresh after a verdict
    effect_manifest.py list                                the table, for a human

**The export is byte-deterministic** -- same disc, same arguments, same bytes,
verified -- so `check` is a real gate and not a smell test. It is wired into
`make -C games/fft/campaign test` as `effects-check`; without the local ISO it
says which entries it could not rebuild and checks the hashes of the files on
disk for the rest.

### WHY: the arguments lived in three places and they drifted

The trim used to be typed into the campaign `Makefile`, written again in the
`EFFECT_CHOICES.md` row, and typed a third time by whoever was filming the reel.
They diverged, quietly and more than once:

* **E163 lost its `--fit 400`** in the Makefile while the sheet still claimed
  it, so the shipped Stasis Sword was not the one the verdict was given on.
* **E170's `--keep`** was corrected in the sheet and not in the Makefile on the
  same afternoon, and the reel filmed the sheet's version.

A bank whose command was never recorded cannot be made again from the ISO; a
bank whose command is recorded in three places cannot be made again either,
because you do not know which copy is the one that ran. One file, and the
Makefile and the `ffex` index both read it.

### THE COMPOSITION: which skill does which step

Ripping one effect is three skills in order, and each hands the next a named
artefact rather than a description:

    ti-port-ps1     the disc, read with psxiso.py / extract.py; the decompilation
                    (sources/fft_decomp) names the overlay and says what it does
          |         -> EFFECT/Exxx.BIN, and a PICTURE-or-GENERATOR answer
          v
    fft-assets      references/effect-catalog.md says which kind it is;
    (this file)     effect_anim.py --ti-roles ranks the emitters; a HUMAN picks
                    the object; effect_export.py bakes the bank; effect_review.py
                    draws the four-panel sheet and swordart_gif.py the PS1-vs-TI
                    reel; a HUMAN gives the verdict at x1
          |         -> the `--keep`/`--scale`/`--fit` line, and a pinned reel
          v
    effects.json    the line is recorded with the hash of what it produced,
                    by `effect_manifest.py record`; the Makefile builds from it
          |         -> data/ffeNNN.89y, an ffex entry, a row in EFFECT_CHOICES.md
          v
    ti-commit       branch, tests (`effects-check` included), merge

**The two human steps are step 2 (which emitter is the object) and the verdict.**
Everything on either side of them is a command that can be replayed, and
`effects-check` is what proves it still replays the same.

### ADDING THE FIFTY-FIRST EFFECT

1. `effect_catalog.py` / `effect-catalog.md`: PICTURE or GENERATOR. A picture
   ships as a bank, always, whatever the resident costs that week.
2. `effect_anim.py <id> --ti-roles`, pick the emitters, `--keep` them.
3. `effect_review.py` for the sheet, `swordart_gif.py` for the reel, pin both
   with `ti-view --decision`, get the verdict at x1.
4. Add the entry to `effects.json` with its `args`, `pool`, `head` and `why`,
   leaving `sha256` empty.
5. Add `ffeNNN` to `FX_BANKS` in the campaign Makefile (its hundred `ffebN` is in `packages/core.json`),
   and write the two-line rule that calls `effect_manifest.py build`.
6. `effect_manifest.py record 0xNNN` fills the hash and the figures.
7. Measure it: index line first, then `check_capacity_render.py --fx-abil`
   `--report-only` against 418,810.
8. The row goes into `EFFECT_CHOICES.md`, and `make test` keeps it honest.

## 12. How to not waste a day

- **Film the 68000, not the PC.** Three separate faults in this work were
  invisible on the PC and obvious in one TI film: `vbuf` not being idle, the kept
  picture baked over an unfinished scene copy, and the stray bars.
- **A film whose build flags you cannot name proves nothing.** Two wrong
  hypotheses here came from comparing films from builds whose flags had been
  lost. Every filming script prints its `-D` list beside the frames.
- **The capacity gate compares the LAST screen only.** It will happily pass two
  builds that are both wrong in the same way, and it did. Compare films frame by
  frame when a rendering rule changes.
- **A zone's maximum is not its value on the frame you are chasing.** Diff the
  zone TOTALS between an N-frame and an (N+1)-frame run to price one frame; the
  maximum can sit still while the frame you care about moves 24,000 cycles.
- **Rebuild the module bank after reverting.** `data/ffb*.bin` are built from
  `fft.c`; a revert that leaves them stale produces a picture that matches
  nothing you have in front of you.
- **Measure before promising a number.** The 10 KB figure went out before the
  68000 had been filmed, and it was not reachable.
- **A cost difference with an identical checksum is a BOOKING difference.** When
  two builds draw the same screen and one costs 72,000 cycles more, stop looking
  at the drawing code: something optional was allowed to run because the frame
  under-reserved. Section 11b is that bug, found after an hour of reading the
  blit.
- **Render on a canvas bigger than the screen.** A crop at the canvas edge
  looks exactly like an effect that ends there, and the measurement taken from
  it -- the height the camera frames on -- is then the canvas and not the
  effect. Section 11a cost a round of "the blade is cut off".
- **"It links" is not "it runs".** The linker's 65,514 is a variable-size limit;
  what a battle needs is a FREE BLOCK after the program unpacks, and AMS's
  largest is 65,520. Six kilobytes of program cost thirty-five of usable heap.
  One TiEmu run said so after every PC check had passed.
- **Check what the SHIPPED build defines before quoting a cost.** The effect
  layer's three flags are set on the measurement carriers and nowhere else, so
  for a long while "what does it cost on the TI" had the answer "nothing, it is
  not compiled in". Build `fftbat` with and without them; the packer is the only
  build that sees the resident's hard limit.
- **An effect that saturates its clock draws its last frame for ever.**
  `fx_wash_t` stops at `fxb_ticks` and stays there to the end of the action, so
  a native primitive drawn on `>=` left its beam standing on a picture that had
  already lit up again. Draw strictly inside the wash, and have the shape LEAVE
  rather than be cut.
- **A bank that is given back is not an effect that is over.** `fx_bank_return`
  drops `fxb_bank` on the wash's last image while `fx_washing()` stays true to
  the end of the action's window, and everything that tested the BANK rather
  than the INDEX fell back to the procedural effect for the ticks in between --
  Lightning Stab stood as the old spike on a cut-away field for half its blow.
  Test what the index says, not what the pool currently holds.
- **Run `make test` before you start, not only after.** `combat-fx-test` and
  `unit-blit-test` were already red on `main` -- the held clock had changed what
  the focus walk means and `unit_blit_covered` had grown an argument -- and an
  hour went into wondering which of those failures were mine.
