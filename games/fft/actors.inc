// The common actor bank's frame cache (actors.h).
// A logical frame (units.h / actors.h) of the common actor bank, decoded into its
// unit's slot of the frame cache: at most one ordinary decode a frame (actor_budget).
#ifdef __m68k__
// The four planes' 104 rows mirrored in place, by the 256 mirrored bytes ahead of ffca's streams
// (common_actors.py REV): ~6.5k cycles (SpriteX8_MIRROR_H_R took 22.9k, and a copy on the stack).
static void actor_flip(u8 *p)
{
    register u8 *a0 asm("%a0") = p;
    register const u8 *a1 asm("%a1") = abank[0] + 2 + 2 * RD16(abank[0], 0);
    asm volatile(
        "\tmoveq\t#0,%%d0\n\tmoveq\t#0,%%d1\n\tmoveq\t#%c[n],%%d2\n"
        "1:\tmove.b\t(%%a0),%%d0\n\tmove.b\t1(%%a0),%%d1\n"
        "\tmove.b\t(%%a1,%%d1.w),(%%a0)+\n\tmove.b\t(%%a1,%%d0.w),(%%a0)+\n"
        "\tmove.b\t(%%a0),%%d0\n\tmove.b\t1(%%a0),%%d1\n"
        "\tmove.b\t(%%a1,%%d1.w),(%%a0)+\n\tmove.b\t(%%a1,%%d0.w),(%%a0)+\n"
        "\tdbra\t%%d2,1b\n"
        : "+a"(a0) : "a"(a1), [n] "i"(UNIT_FB / 4 - 1) : "d0", "d1", "d2", "memory", "cc");
}
#endif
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
#ifdef __m68k__
        if (frame_key & 0x8000) actor_flip((u8 *)acache[e]);
#else
        if (frame_key & 0x8000) {
            static const u8 rev[16] = {0,8,4,12,2,10,6,14,1,9,5,13,3,11,7,15};
            u8 *p = (u8 *)acache[e], *end = p + UNIT_FB;
            for (; p < end; p += 2) {
                u8 a = p[0], c = p[1];
                p[0] = (u8)(rev[c & 15] << 4 | rev[c >> 4]);
                p[1] = (u8)(rev[a & 15] << 4 | rev[a >> 4]);
            }
        }
#endif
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
