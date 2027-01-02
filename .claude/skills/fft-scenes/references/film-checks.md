# Checks on a scene's film, before showing it to the user

Each line is a fault the user saw, or one found just before showing. Go through all of them on every scene, new or re-recorded.

## The commands

```sh
PY=tools/pyenv/bin/python
$PY games/fft/studio/scenepilot_ti.py S          # reads out who is hidden and not drawn, and who comes in out of frame
$PY games/fft/tools/scene_hidden.py [S...]       # the same for the package's scenes, from their records (all of them: ~20 s)
$PY games/fft/tools/scene_hidden.py S --png F --beats 38,39    # those beats before and after the rule
$PY games/fft/tools/scene_film.py SET S OUT_DIR  # a packaged scene through the real player, beside the PS1
make -C games/fft/campaign scene-staging-test scene-test scene-pack-test pose-doubles-test
```

## People who come in or go out

1. **Nobody waiting in another room shows before the entrance**, not even a white outline (02C's Larg; Ramza inside the
   monastery in 003; 007's knight). `scene_stage.waiting` does it for every scene. Look at the picture one second before each entrance.
2. **A name hidden for a whole scene, or in its middle**, is to be looked at on the PS1's film: is he out of sight there too?
3. **Whoever comes in is whole, head in frame** (Larg came in headless): no « comes in out of frame » line, else say why.
4. **Half behind a table, a chair, a pillar**: stays drawn. The rule only takes who has under 15 % in view.
   **Walking on behind a tree or a pillar** between two places in the clear: stays too, as a white silhouette (039's Algus behind
   the first cypress; the user, 2026-12-29: « ça fait une coupure là »).
5. **The exit**: gone behind the scenery, or with the fade. Nobody vanishes in the open.

## The picture

6. **The angle is the PS1's own** (`scenepilot.view_kept(S)`), checked on its film **before** the sheet of fifteen looks. Another
   scene of the same map can have another angle (01A view 2, 02C view 1).
7. The look is the one the user picked, nothing added to it.
8. The same map from the same view elsewhere: one stored picture (`fft-scenes owned S`).

## The movements

9. Whoever moves walks with the battle's cycle; nobody slides. The pace is the PS1's: a slow walk (~1 s a cycle) unless he
   runs there (the record's `run`).
10. Every blow, fall and gesture of the PS1's film is there: list them first. One that falls inside a line's pages gets lost.
11. Swords visible, thin, pointed; the short flash on the mortal blow.
    Whoever stands still has both feet down. Whoever comes in walks in, drawn whole: a white body on open floor is
    a depth too small for that tile (00D's Ramza, 2027-01-01).
12. Around each change of pose, every frame: no stray strip, no body missing for a frame.
13. **A replaced gesture is still that gesture** (2027-01-02, from the console): the pilot swaps the poses it does not keep for
    the nearest battle pose, however far it is. Put each swap held over ~1 s beside the PS1's picture. Algus introducing
    himself (018) did something odd instead of his nod; the stone's ripples (01C) had become a crouched Zalbag.
    An effect's picture (stone, ripple) is never replaced by a person.
14. **Nobody is mid-walk or mid-leap when a line opens** (a line freezes everyone), and a line that answers people leaving
    waits until they are off the picture (01C's Alma spoke with Teta and Delita still there).
15. A walk down a slope leaps where the PS1's does: four short beats with the pose held (a fourth field `false`).
16. A split picture shows both speakers' heads: look at each half, not at the cut alone.

## The camera and the ends

17. No move around a dialogue; a vertical move goes further than the PS1's.
    No black in the middle that the PS1's film has not.
18. The first and the last ten frames: a full fade, no text left over, nobody popping in.

Tell the user which of these were looked at on the real player and which on a picture redrawn on the PC.
