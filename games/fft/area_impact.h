#ifndef FFT_AREA_IMPACT_H
#define FFT_AREA_IMPACT_H
// Only live during an owned area action, after AI candidate evaluation finishes.
typedef struct {
    u32 glyph[FFT_CORE_UNIT_MAX][7],oil[7];
    u8 width[FFT_CORE_UNIT_MAX],oil_width;
    u16 centre;                       // MAP_N means absent; tile255 remains valid
    u8 next,oil_ready;
    // THE SECOND LINE'S WORD: "Oil-" (0), or the status a damaging area adds on a hit, packed
    // byte << 8 | bit as status_label reads it (3DS ac47a470: Stasis Sword's "Stop" was missing).
    u16 oil_status;
    // WHICH VICTIM THE PRESENTATION IS ON, plus one; zero when every number
    // rises together as it always did. The effect layer walks an area cast's
    // victims one at a time (fx_play.inc) and `numbers.inc` has to follow -- but
    // numbers.inc is also compiled into MOD_AREA_UI, which is built without the
    // effect flags and cannot see a core-side static. So the cursor lives here,
    // in the shared state, and UNCONDITIONALLY: a field that exists under a flag
    // in the core and not in its modules is exactly what makes `MOD_SIG` diverge
    // and the core refuse every image.
    u8 parade;
    u16 ready;
    // KO BODIES IN THE BATCH, NEVER PRESENTED (3DS bug 4e10bc4e): set once by batch_prepare
    // (area_dead), read by the resident's presentation, which has no bytes to compute it.
    u16 dead;
} AreaImpact;
typedef char AreaImpactFitsGainScratch[(sizeof(AreaImpact)<=512)?1:-1];
#endif
