// The common actor bank (ffca.., tools/common_actors.py) and its frame cache, shared by the
// battle engine (fft.c) and the scene player (campaign/scene.c). The includer defines
// ACTOR_SLOTS (actors drawn at once, + 2), ACTOR_UNITS (slots that may wait a frame for a new
// pose), ACTOR_KEY(logical) (its frame key: bank frame, bit 15 mirrored), and a W pointer
// whose struct holds ACTOR_FIELDS; actors.inc holds the functions.
#define ACTOR_FIELDS \
    u8 actor_budget, actor_misses, actor_mirror; \
    u16 actor_key[ACTOR_SLOTS], ac_now;  /* each slot's pose; frames drawn so far */ \
    u8 actor_ent[ACTOR_SLOTS];           /* its acache entry */
// The actor frames (tools/common_actors.py): ffca..ffcc in the core, the jobs' bodies, then ffcd..
// in the chapter while present, each at most one archive variable; frames are numbered across them in order.
#define ACTOR_BANKS 6                   // ffca..ffcf: ~390 KB of frames
static const u8 *abank[ACTOR_BANKS + 1];   // then NULL: the frame lookup stops there
// The banks found in the archive into b (the missing ones and the one after: NULL); 1: ffca and
// ffcb are there. (A module builds the name without an initializer: it has no memcpy.)
static u8 actor_banks(const u8 **b)
{
    char name[5];
    u8 k;
    name[0] = name[1] = 'f'; name[2] = 'c'; name[4] = 0;
    for (k = 0; k < ACTOR_BANKS; k++) {
        name[3] = (char)('a' + k);
        b[k] = k && !b[k - 1] ? RT_NULL : rt_file(name, RT_NULL);
    }
    b[ACTOR_BANKS] = RT_NULL;
    return b[0] && b[1];
}
// Decoded frames shared by every actor: 48 hold Gariland's AI battle at 0.06 decodes
// a frame (1.8 with one pose per actor). Its own block: Gariland's Work + planes
// block (57,006 bytes) cannot grow by 7 KB under AMS's ~64 KB block limit.
#ifndef AC_N
// 2026-11-22: 48 -> 42. The battle would not start on the Titanium, 1,088 bytes short
// (campaign/CORE_PACKAGES.md); six frames of this cache are 1,272 of them and the only
// block of that size left. It is a measured trade, not a cleanup: README.md has Gariland's
// AI battle at ~9,073 frames with 48 and ~10,445 with 32, so six frames cost roughly 5 %.
//
// 2026-12-01: 42 -> 13, and the same kind of trade for the same kind of reason.
// A frame of this cache is 212 bytes and `BATTLE_RAM_BYTES` counts them, and
// heap and program eat the same hole (campaign/COMBAT_FX.md: the pressure
// table), so this is a dial on the battle program -- the one that was left once
// `FFT_CORE_COMPANION_MAX` had been tightened and the decoded banks had gone.
//
// THIRTEEN IS ONE PER ACTOR, and it was walked down to in the emulator rather
// than chosen: with the effect layer on, Gariland refused at 28 ("need 97 KB,
// free 96 KB") and at 26 ("need 99, free 96"), and started at 13.
//
// What it gives up is the HISTORY behind the live poses, not the live poses:
// the thirteen on the board each hold theirs, and a pose change now decodes
// instead of finding its predecessor. The capacity gate barely moves (board
// 336,544 at 13 against 337,636 at 26; Meteor 356,520 either way) because that
// scenario does not churn poses -- README.md's AI-battle frame count is the
// instrument that does, and it has not been re-measured here.
//
// 2026-12-11: 13 -> 32, once the battle's Work cuts had freed 8 KB (Gariland
// 13,702 -> 9,674 bytes free). Measured on the battles the AI plays on both sides
// (check_battle_live.c, shipping flags): their LENGTH no longer depends on this
// cache, the original's walking pace sets it. Gariland's decodes per battle: 13 ->
// 9,347; 24 -> 7,535; 32 -> 4,447; 40 -> 1,841; 48 -> 893. At 13 most pose changes
// simply never showed: the cache thrashed and the unit kept its old pose. At 32
// they show, and that is what cost frames until fft.c bounded it (one composition a
// frame outside the action, the units looked at a frame): real-check 733 dropped frames unbounded, 556 bounded, 557 at 13 --
// the same pace with 27 % more of the animation shown and 62 % fewer decodes.
#define AC_N 32
#endif
static u16 (*acache)[UNIT_FB / 2];      // AC_N frames, then ac_key and ac_age
// HOW MANY OF THEM ARE LIVE. Normally AC_N; while an effect borrows the tail of
// the block it is the number left. The entries beyond it are not "free" (that
// would make them the preferred victim) -- the eviction scan simply does not see
// them. Thirteen actors hold one pose each, so eighteen entries lose nothing:
// the poses on screen were never in the part that was lent out, and when it comes
// back the cache refills lazily at the one decode a frame it was already bounded
// to. That is why there is no reload hitch when the wash ends.
static u8 ac_live = AC_N;
static u16 *ac_key, *ac_age;            // frame key (0xFFFF: free), last frame drawn
                                        // (in the block: -mno-bss globals cost program bytes)
#ifdef __m68k__                         // ExtGraph (verified, ti68k-c-patterns.md: sprites)
void SpriteX8_MIRROR_H_R(unsigned short height asm("%d0"), const unsigned char *src asm("%a0"),
                         unsigned short bytewidth asm("%d1"), unsigned char *dest asm("%a1"))
                         __attribute__((__regparm__(4)));
#endif
static void actor_reset(void);
