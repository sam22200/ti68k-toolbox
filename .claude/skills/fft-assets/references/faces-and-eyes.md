# FFT faces and eyes on the TI

How `units.sprite` (`games/fft/tools/units.py`) draws a human face in 16 x 26 pixels and four
greys, the user's rules behind it (reviews of 2026-12-23) and the traps already met. Read it before
touching the converter, its console twin or a character's look. History and measures:
`games/fft/studio/SPRITE_STUDIO.md`, « Yeux protégés ».

## The approved picture

The user approved this drawing on 2026-12-23, on nine characters walking left and right (« Wow c'est
parfait là »): Ramza, Delita, Algus, Agrias, Ovelia, the knight, both archers, the thief. From the
edge of the face inwards, on the eyes' two rows: dark grey (the softened outline), black (the front
eye), white or light grey, black (the other eye). Measured on 85 bodies: 80 have the front eye
against the edge, none has an eye that moves in the walk. A change to the converter keeps this
picture, or goes back to the user with the nine side by side.

## The user's rules

1. **Straight**: both eyes on one row, 1 x 2 pixels each, a pixel between them.
2. **No black clump**: never a 2 x 2 block or an L. Black beside an eye turns dark grey; a dark
   pixel right over or under it goes one grey lighter, the outline too. Never a white cut: it
   wiped the face's own shades (« trop violent »).
3. **Between the eyes**: white or light grey (`eye_mid`, light grey at most by default).
4. **The eyes look where the face looks.** FFT's bodies are seen at 45 degrees, so the eyes sit
   ahead in the head, not in its middle: the front eye **against the edge of the face**, that edge
   softened to dark grey (Ramza's pose 12 is the user's model: « ça semble idéal »). Facing us
   (pose 3) they are centred. Pose 4 is pose 2 mirrored, and so is its picture.
5. **Both eyes stay visible** (one under a visor: « One eye or two » below), and **they never move in the head** from one frame to the next.
6. **The head bounces** one whole TI row on the low frames of the walk (9 and 13), and the hair's
   shades live. A head locked in place looked frozen.
7. **Keep the details**: hair, chin, collar and shoulder. The legs absorb the bounce.

## The poses

| Poses | What | `pose_face` kind |
|---|---|---|
| 9-13 (14-18 from the back) | the walk; there and back, 9 10 11 12 13 12 11 10 | `walk` / `back` |
| 2, 4 | standing at 45 degrees, 4 = 2 mirrored (one drawing, flipped) | `walk` / `own` |
| 3 | facing us | `front` |
| 1, 5 | side, one eye | `own` |
| 6, 7, 8, 20, 22, 26, 29, 30, 33 | from the back: no eyes | `back` |
| 19, 35, 36, 84 and up | the walk's own head, moved | `face` where it is found |
| 21 | the crouch: one bowed head for every body, turned left | `own`, eyes from `kneel_face` |

- The head is **one drawing** in most poses. `find_walk_face` looks for the 7 x 7 pixels around
  the walk's eyes (40 of 49 equal) and takes the eyes from there. Searched anew, they were put on a
  shadow in Ramza's pose 36.
- **The crouch (21) looks ahead too** (the user, 2026-12-28: « il faut les yeux un pixel plus à gauche [...] corriger
  cette pose globalement »): its front eye goes to the edge of the face, one TI column at most, and a body whose
  eyes were not found (a lock of hair, a hat's shadow) takes the other bodies' place. 31 drawings of 85 changed;
  none where no skin shows (wide hats, masks). A pose touched up by hand (`pixels`) keeps its own picture.
- **What a hat, a collar or a headband adds to the eyes** (the user, 2026-12-28, on seven jobs). Look for these on
  every human look before showing it, on 9, 12, 3, 1, 14 and 21:
  - a helmet's hole, flap, tip or visor shadow drawn black on the eyes' rows, or on the row above, reads as a third
    eye (both mediators, both lancers): black there turns dark grey, dark grey right beside an eye turns light;
  - a collar ahead of the face takes the front eye to its own outline (both calculators): `eye_dx` +1;
  - an eye one source row high is not found (`front_face`: the female samurai facing us), and a lock of hair five
    columns away was taken for the second eye of a side view (`SIDE`);
  - a mask has no eye the search knows (the female mime): two eyes 1 x 2 put by hand, the front one against the edge.
  What a rule cannot tell from the drawing is a touch-up per pose (`fft-sprites pixels`), on every pose that shows
  that head, never on the standing one alone.
- An attack frame is drawn from the sheet's other half; `units.Page.home` keeps the standing one.
- 24 sheets have no reference face (helmets, one eye): their eyes are searched in each pose.

## Tuning a face with the user (2026-12-28, seven jobs, « franchement parfait »)

What the converter draws is a start: helmets, collars, masks and hoods were settled by the user, face by face.

- **What a good face is, at 16 x 26**: a clear white or light patch, the eyes inside it, and nothing dark touching
  them. Dark grey ahead of, under or right over an eye makes it a blot. Where the face is small and pale, its edge
  beside the front eye goes **light grey**, not dark grey (the female calculator's C, chosen over three other faces);
  the dark grey edge of the approved nine stays for faces with skin shades around.
- **Count the vertical black strokes on the eyes' rows**: more than the eyes themselves and one too many is read as an
  eye (a collar, a visor, a hood's edge). Remove the stroke, do not move the eyes away from it.
- **One eye or two**: two, as everybody. **One** under a visor that hides the other on the PS1 (both lancers, the
  user's A), with two facing us. One in a side view, always. On the female calculator one eye was tried and refused:
  « le calc femme doit avoir deux yeux ».
- **A mask** (mime) has two eyes put by hand, although the PS1 shows holes.
- **The brother and the sister**: when one is approved (« parfait »), take **what was done around the eyes**, not the
  cells: the male calculator's face copied onto the female kept a third stroke, her own collar.
- **A line of dark grey behind the back eye** (hair, headband) reads as a scar: light grey (the female samurai).
- **Hats**: a light helmet needs one dark row, its brim, between it and the face (the mediators' D).
- **The same knobs are not the same darkness** on two bodies: show them side by side. The user has the last word on
  how close: the geomancer's F is paler than what was recommended, and it is what they chose.

How to work it out:

1. A first remark (« un peu bizarre ») gets one correction. A second one on the same face gets **four faces that really
   differ**, side by side on the walk's steps, the approved brother above: three small touch-ups in a row were refused.
2. Draw the face once, on step 10, and carry that head to 9, 11, 12, 13, 2 and 4 (mirrored) by its own bounce: drawn
   step by step, the eyes jump (« ça saute au niveau des yeux », the lancers, the mime).
3. Then the poses that do not share that head, each looked at: facing us (3), the sides (1, 5), crouched (21), and the
   **raised arm** (28, 31, 32, 39, 48, 56, 57): a collar removed at the eyes' height had cut the arm in two.
4. `fft-sprites walk OUT.gif PERSON ...`: them walking side by side, large and near real size, and any step where the
   eyes leave their place on the head. Send that GIF: it is what the user judges, a still sheet hides the jump.
5. Record with `fft-sprites pixels`, on every pose, the user's words in the note. Never while the checks run:
   `studio/test_batch.py` fails when a record changes under it.

**Where a look is judged** (the user, 2027-01-01, on looks approved on a grey sheet that then read badly in the game): on
**white, in Formation**, and as a **walk GIF**, on every pose. On each of them the face stays white and the same, its eyes
one straight line, and nothing sticks out of it (a collar pixel read as a nose on the Priests). What they asked for most
often: darker clothes (Chemists, Summoners), one face for every step of the walk, a wider body when it is lost in its
outline (the male Geomancer, `wide`), a white robe with black ink (the Priests, `inks`).

## The knobs (the Studio's « Yeux » list)

`eyes`, `eye_guard`, `eye_mid`, `eye_dx` (-1 ahead, +1 towards the nape: it follows the gaze, so
2 and 4 stay mirrors), `eye_dy` (-1 up, +1 down), `eye_h`, `eye_gap`, `glint`. The greys around the
eyes are worked out after the move. `adv=True` in `LOOK_KNOBS` puts a knob in that list: a section
of the web page, SELECT on the 3DS. The console holds `SPR_MAXK` knobs.

## Judge it on the walk, several characters side by side

A still pose hides an eye that jumps and a head that is frozen. On the 3DS look page, ZR twice:
five characters walk, PS1 over TI, under the knobs tried; hold ZL for the looks in force. Never
judge a rule on Ramza alone: his cheek slants, most do not.

## Monsters (wide bodies, 2026-12-25)

`games/fft/tools/monster_eyes.py`, checked against the console's twin. The user chose each family's
drawing on images over five rounds (2026-12-25): one drawing for all was refused. Off by default
(`m_eyes`), on in the approved look of the 13 families below; the greys may still be tuned.

- **Subtle and slanted**: two cells in a slant (`.3/30`, or `.2/30` in grey) read as a monster's
  eye; upright only on the Chocobo and the Pig. A 2x2 black block is a « pâté ».
- **Common drawings** (`STYLES`) get a ring lightened around them (white on a light face, else light
  grey) and are pushed inwards: one cell of face between the eye and the outline.
- **A head's own cells** (`own`, rows of greys from the eye's cell) when that is not enough: they
  redraw the socket and keep the rest of the shading. Goblin, Piscodaemon (one eye, as the original
  shows), Skeleton (front and back), Ghoul (two eyes in a V, and the mouth), Pig (its snout),
  Ahriman (today's face, two black cells; a white eyeball was refused).
- **Look at the original first**: the Piscodaemon's slit and its white pixel are one eye, not two.
- **Heads that overlap**: the Hydra keeps its picture; a dark line, cleared on its inner side,
  parts the upper head from the second and follows the second.
- **Finding it**: the eye is pointed at once per family (`VIEWS`, source pixels from the feet); in
  each pose the same pixels are searched, 85 % alike. Nothing found = shut or hidden, nothing drawn.
  A pose that redraws the head gets its own box, not a lower threshold.
- **Steady head**: the head is one drawing moved about, but the TI grid cuts it differently at each
  step (4 to 27 head pixels changed over a walk). The grid slides by under half a TI pixel so the
  head's move is whole: at most one pixel changes.
- **Materials**: `GROUPS` names a family's palette entries (cape, robe, skin), one knob each.

### The user's choice, family by family (validated 2026-12-25)

| Family | Sheet | Eye | Refused on the way |
|---|---|---|---|
| Chocobo | CYOKO | upright, black then white; light -3, contrast +2 | - |
| Goblin | GOB | its own: black between greys, circled, « parfait » | against the outline: invisible |
| Bomb | BOM | **as it ships, no knob, no treatment** (confirmed 2026-12-28) | the grey slant, chosen first then dropped on the film |
| Panther | HYOU | grey slant | black |
| Piscodaemon | IKA | its own: **one** eye, a slanted brow | two eyes (a false detection) |
| Skeleton | SUKERU | its own slanted socket, front and back; cape +1, limbs -1 | a 2x2 black block; a flat grey body |
| Ghoul | YUREI | its own: two eyes in a grey V, a short grey mouth | an L-shaped mouth, « bizarre » |
| Ahriman | ARLI | its own: today's face, two black cells | a white eyeball, three versions |
| Raptor | TORI | black slant | (grey was fine too) |
| Pig | URI | its own: upright, a light snout, « parfait » | slanted |
| Minotaur | MINOTA | black slant (hesitated with upright) | - |
| Behemoth | BEHI | black slant | grey |
| Dragon | DORA1 | black slant | grey |
| Hydra | DORA2 | eyes as they are; a dark line between its two front heads | redrawn eyes |
| Tree, Malboro | KI, MOL | none: no eye to draw | - |

**For a new monster**: look at the original large and count the eyes that show; try the black and
the grey slant first, then its own cells; show today's drawing beside, large, at real size and
walking. "Today's is better" is an answer (Bomb, Hydra, Ahriman).

**The demons and the bosses** (`monster_appearance.BOSSES`, open in the Sprite Studio since
2026-12-25, in no bank yet). The proposed looks were accepted in one go to move on (user, 2026-12-25);
some can be better: look at each again, on images, when its battle is ripped. All have light +2,
contrast +2 (Queklain, Byblos: light +2 alone), their greys are flat without it.

| Sheet | Eye on the disc | Accepted for now |
|---|---|---|
| KYUKU Queklain | a white pixel in black | a black brow, the pupil under it |
| VERI Velius, DEMON, HEBI Serpentarius | under a dark brow, one side of the face readable | two eyes and a frown |
| HASYU Hashmalum, BIBUROS Byblos, REZE_D (Reis) | one light pixel, profile | a slanted brow, the pupil behind a white cell |
| ADORA Adramelk | the salmon pixel, low, under the brow's ridge (not the orange horn) | the same, in greys |
| TETSU Steel Giant | two red pixels in a black hood, off on two steps of the walk | two white cells in black, kept on |
| ZARUE Zalera, ARUTE, KANZEN Altima | none visible (head down; a face of 3 cells) | no eye; wings -1 (Zalera), +1 (KANZEN) |

- Altima's forms are 60 and 116 source pixels tall: scale 400 and 325 hold every pose in the 40 rows.
  533 and 440 read better but need a body of about 52 rows (an engine change, not decided).
- An eye reference on an attack frame (29 and up on MON) reads the attack half of the SPR
  (`Heads.frame`); before that it matched empty canvases, and backs got eyes.
- DAMI is a test card (no job, no scene): left closed.

## Traps

- Halving puts two eyes in neighbouring columns; pushing always the right one centred the eyes of
  every face turned left (68 of 85 bodies a column off their own mirror).
- Pushing them one column ahead everywhere put the front eye on the outline of 42 of 85 bodies:
  one eye left. An estimate of the edge from the source missed by a column either way. The column
  is worked out on the real cut of the walk's middle frame (`front_column`), once a body.
- Where the cheek slants (Ramza), the front eye's lower pixel is on the outline: black already.
- Refused by the user: the eye on the outline, a skin pixel ahead of the eye, a wider face.
- An eye touching the outline is not found (Dycedarg's step 9, one body of 85): a low step of the
  walk with one eye takes the two of the walk's middle frame. Not the attack poses: an arm may hide it.
- The two largest black groups are not the eyes: a lock of hair is larger (the knight).
- Shadows and hair pass for eyes on the back poses of 12 to 54 bodies.
- `studio_sprlook.inc` is the C twin that draws on the console: every rule goes in both, and
  `make -C games/fft sprlook-test` (`SPRLOOK=--all` once at the end) compares them pixel for
  pixel. Do the arithmetic from the anchor in both, or a float rounds apart.
