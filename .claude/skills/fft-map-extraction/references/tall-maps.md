# Maps too tall for the engine: what to do when some heights do not fit

A view holds **202 rows** (`SC_HMAX`) and **18,520 bytes of depth** (`FFT_CORE_DEPTH_MAX`), and the four views
share one window (`extract.MAP_CROP`, or the Studio's `window` decision). What the window leaves out is white
on the calculator: a roof is missing, a unit on it floats, its reach squares do not show, the camera stops
too low to see it. Built and approved on Slums in Dorter (32), 2026-12-27.

## 1. Measure what each view loses

```python
import look                                             # games/fft/studio and games/fft/tools on sys.path
for rot in range(4):
    on = look.base(m, rot)['diag'] >= 0                 # the whole canvas: True on the scenery
    top, rows = look.window(m)
    print(rot, on[:top].sum(), on[top + rows:].sum())   # pixels lost above, below
```

Usually one or two views only. The maps with a window today (rows lost above, per view 0 to 3; 2026-12-27):

| Map | Above | Below | The techniques here |
|---|---|---|---|
| 32 Slums in Dorter | 0 / 6 / 60 / 0 | 0 | shipped |
| 103 Windmill Shed | 0 / 0 / 0 / 18 | 0 | done 2026-12-28: only the sails and the roof's tip |
| 28 Colliery 1F | 0 / 8 / 0 / 0 | 0 | fit |
| 30 Colliery 3F | 0 / 26 / 38 / 26 | 0 | fit |
| 88 Finath River | 0 / 32 / 20 / 0 | 0 | fit |
| 29 Colliery 2F | 0 / 61 / 67 / 1 | 0 | view 1 fits; view 2 is 3 rows over the 64 |
| 100 Public Cemetery | 23 / 35 / 0 / 47 | up to 59 | above fits; below does not |
| 26, 62 | up to 80 / 82 | up to 47 / 54 | too much: rooms, their own crop |
| 108, 114 | 2 | up to 37 / 9 | below: not covered |

## 2. Choose, from the cheapest for the player

1. **Slide the window** so the loss falls on scenery nobody stands on, or under 64 rows above.
2. **Free depth first** (props, underside: this skill's budget rules): a taller window needs nothing below.
3. **Draw the missing rows from the archive** (section 3). The default answer when what is lost is above.
4. Skip the view, or crop ground: last, it takes something from the player. Their decision.

Show the user today's picture beside the result. Edges alone cost exactly as much as the whole picture: for
Dorter they took the **whole picture**, so propose it first.

## 3. The technique: four parts, all needed

| Part | Where | What it does |
|---|---|---|
| **The picture** | `studio/build.py` `HEADS = {map: (views)}`, `band_views.with_head`, `fft.c` `copy_view` | the 64 rows above the window, raw in the view's archive file, read in place. 5 KB of archive a view, no RAM of its own |
| **Its top edge** | `build.bank` | a pale roof on the white screen has no edge: blackened there |
| **The reach squares** | `fft.c` `tiles_above`, `tile_blit.inc` | computed from the tile's height, drawn on the screen before the units, so units stand in front. **Nothing stored**, ~3k cycles a tile |
| **The camera** | `camera_clamp.h` `CAM_HEAD` | climbs 50 more rows on a view with a head, so a unit on the highest tile shows whole |

For another map, only `HEADS` changes; check `CAM_HEAD` against its highest tile (feet row above the window, 50
at Dorter). The engine side is shared and does nothing on a view without a head.

Measured (Dorter, datasheet cycles): 32 frames a second still, 24 to 31 scrolling, 32 while aiming, 28 with a
Move's 16 tiles on the roof.

## 4. Traps met

- `look.render` draws its lines on the window only: open the kit's window to the whole canvas
  (`dict(k, top=0, rows=len(k['small']))`), or the head has no folds.
- The head goes in word 2 of an `RC` bank **without a contour tail** (`with_head` asserts it), and must come from
  `build.py`: `make` regenerates the banks, a hand-patched one is lost.
- 8 x 4 dots for the squares are enough for a Move, **not for an attack** (its tiles are full black diamonds
  elsewhere). Look at both.
- A marker above row 0 must never reach `ring_into_scene`: its asm no longer clips there (`ensure_scene` skips it).
- The battle program is near its size limit: a build that links can still fail to start
  (`campaign/RESIDENT_BUDGET.md`). Run `ram-check`, not only the build.

## 5. Limits, to say to the user

- No depth on those rows: a unit **behind** that roof is drawn in front of it.
- 64 rows at most, and nothing for rows cut at the **bottom**.
- The Move's contour style shows as full tiles there.

## 6. Check in the real game

`ram-check`, then a battle state on ti3ds-pc: put a unit on the highest tile by RAM (`Unit.x`, `z`, `cell`;
`State.cx`, `cz`, `cursor_cell`), turn to the view, and look at four things: the unit's head, the top edge, the Move's
squares, the attack's squares. Then the guard and `fluidity-check`.
