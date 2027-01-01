// The common actor bank's frame cache (actors.h).
// A logical frame (units.h / actors.h) of the common actor bank, decoded into its
// unit's slot of the frame cache: at most one ordinary decode a frame (actor_budget).
#include "flip.inc"
#ifdef ACTOR_OWN                        // in RAM already, a 208-byte copy: a glued body's strips change together
#define ACTOR_WAITS(id) (!ACTOR_OWN(id))
#else
#define ACTOR_WAITS(id) 1
#endif
static const u8 *actor_frame(u16 logical, u8 slot)
{
    u16 frame_key = ACTOR_KEY(logical), id = frame_key & 0x7FFF, best = 0;
    u8 e = W->actor_ent[slot], victim = 0;
    // A standing actor normally keeps its entry. Check the cache key as well:
    // another slot may have evicted it since this actor was last drawn.
    if (ac_key[e] == frame_key) goto found;
    for (e = 0; e < ac_live && ac_key[e] != frame_key; e++) ;
    if (e == ac_live) {
        // Animation alone can wait a frame (its pose still cached); a new actor never
        // borrows another's appearance. One ordinary miss per frame bounds decompression.
        e = W->actor_ent[slot];
        if (ACTOR_WAITS(id) && !W->actor_budget && W->actor_key[slot] != 0xFFFF && slot < ACTOR_UNITS && ac_key[e] == W->actor_key[slot]) {
            ac_age[e] = W->ac_now;
            return (const u8 *)acache[e];
        }
        if (ACTOR_WAITS(id) && W->actor_budget) W->actor_budget--;
        ZB(20);
        // The least recently drawn entry: never one drawn this frame (AC_N > 13 actors).
        for (e = 0; e < ac_live; e++) {
            u16 unused = (u16)(W->ac_now - ac_age[e]);   // (not "idle": a TIGCC ROM call)
            if (ac_key[e] == 0xFFFF) { victim = e; break; }
            if (unused >= best) { best = unused; victim = e; }
        }
        e = victim;
#ifdef ACTOR_OWN                        // a story scene's own poses, already in RAM (scene.c)
        if (ACTOR_OWN(id)) {
            memcpy(acache[e], ACTOR_OWN(id), UNIT_FB);
        } else
#endif
        {   // frames are numbered across ffca then ffcb, LZSA1 streams (tools/common_actors.py)
            const u8 *const *k = abank, *b; u16 r = id;
            while (r >= RD16(*k, 0) && k[1]) { r -= RD16(*k, 0); k++; }   // its bank, its index there
            b = *k;
            b += 2 + 2 * RD16(b, 0) + RD16(b + 2, r);
            lzsa1_asm(b, (u8 *)acache[e]);
        }
        if (frame_key & 0x8000) actor_flip((u8 *)acache[e], UNIT_FB / 4 - 1);
        ac_key[e] = frame_key;
        W->actor_misses++;
        // Counted apart: the flip's own cycles (ACTOR_FLIP_K).
        // Counted on both CPUs, so the frame budget stays identical PC/TI.
        if (frame_key & 0x8000) W->actor_mirror++;
        ZE(20);
    }
found:
    ac_age[e] = W->ac_now;
    W->actor_key[slot] = frame_key; W->actor_ent[slot] = e;
    return (const u8 *)acache[e];
}

// Forget every slot's pose and every cached frame (a new battle or chapter scene).
static void actor_reset(void)
{
    memset(W->actor_key, 255, sizeof W->actor_key);
    memset(ac_key, 255, AC_N * 2);
    W->actor_budget = 255; W->actor_misses = W->actor_mirror = 0;
}
