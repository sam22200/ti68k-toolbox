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
5. **Both eyes stay visible**, and **they never move in the head** from one frame to the next.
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

- The head is **one drawing** in most poses. `find_walk_face` looks for the 7 x 7 pixels around
  the walk's eyes (40 of 49 equal) and takes the eyes from there. Searched anew, they were put on a
  shadow in Ramza's pose 36.
- An attack frame is drawn from the sheet's other half; `units.Page.home` keeps the standing one.
- 24 sheets have no reference face (helmets, one eye): their eyes are searched in each pose.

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
| Bomb | BOM | **as it ships, no knob** | the grey slant |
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
