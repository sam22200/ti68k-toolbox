/* ti3ds: plays audio.c's events on the 3DS. Music: stereo IMA ADPCM streamed from the SD on ndsp
   channel 0, looped at its own points; the short tunes over it on channel 7. Effects: a bank kept
   in memory, decoded when they start, on channels 1-6; the spells' files are read from the SD into
   memory as their action begins and played on the same channels; the ambiences, looped on channels 8-10 with their own volume ramps. The DSP
   mixes: this thread only reads and decodes (core 0, the one the 68000 does not use). Files: games/fft/tools/audio_rip.py. */
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "audio.h"
#include "audio_3ds.h"

#define RATE 32728.0f
#define BLOCK 2048                                   /* ADPCM bytes: 2041 stereo samples */
#define SPB 2041
#define NBUF 12                                      /* 12 blocks: 748 ms of music ahead */
#define NSFX 6
#define NENV 3
#define SYSTEM_N 168                                 /* sfx.ffb: the game's own effects, then its ambiences */
#define TUNE_FADE 30                                 /* 120 ticks of the original's 240 Hz driver */
static Thread th;
static volatile int run;
static int ready, files;
static Result init_res;
static char root[64];
static uint32_t cursor;
static u64 busy, t_start;
static unsigned underruns, played;
static volatile float want_music = 1, want_sfx = 1;  /* audio_set: the two volumes, 0 while dictating */
static volatile int want_pause;

static const s16 step[89] = { 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66,
    73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
    724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428,
    4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385,
    24623, 27086, 29794, 32767 };
static const s8 adj[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };

/* one WAV IMA ADPCM stereo block: 4 bytes of header a channel, then 8 samples a channel in turn */
static void decode(const u8 *b, s16 *out)
{
    int c;
    for (c = 0; c < 2; c++) {
        int p = (s16)(b[4 * c] | b[4 * c + 1] << 8), x = b[4 * c + 2], g, k, n = 1;
        const u8 *d = b + 8 + 4 * c;
        if (x > 88) x = 88;
        out[c] = (s16)p;
        for (g = 0; g < (BLOCK - 8) / 8; g++, d += 8)
            for (k = 0; k < 8; k++, n++) {
                int q = d[k >> 1] >> (k & 1 ? 4 : 0) & 15, s = step[x], v = s >> 3;
                if (q & 4) v += s;
                if (q & 2) v += s >> 1;
                if (q & 1) v += s >> 2;
                p += q & 8 ? -v : v;
                if (p > 32767) p = 32767; else if (p < -32768) p = -32768;
                x += adj[q & 7];
                if (x < 0) x = 0; else if (x > 88) x = 88;
                out[2 * n + c] = (s16)p;
            }
    }
}

/* ---- a tune: audio/music_NN.ffa = "FFA1", samples, loop start (0xFFFFFFFF none), then blocks ---- */
#define NO_LOOP 0xFFFFFFFFu
typedef struct { int ch; FILE *f; int id; u32 n, loop, at, blk; int next, ended; ndspWaveBuf wb[NBUF]; s16 *pcm; } Tune;
static Tune music = { 0 }, jingle = { 7 };
static float gain = 1, slope, vol_music = 1, vol_sfx = 1;    /* the music's fade: gain, change a frame */
static int queued, jingle_asked, paused;                     /* a tune for the fade's end */

static void mix(int ch, float v)
{
    float x[12] = { 0 };
    x[0] = x[1] = v;
    ndspChnSetMix(ch, x);
}

static int fill(Tune *t, ndspWaveBuf *w)             /* the next block, cut at the loop */
{
    static u8 raw[BLOCK];
    static s16 tmp[SPB * 2];
    u32 blk, skip, n;
    if (t->at >= t->n) { if (t->loop == NO_LOOP) return 0; t->at = t->loop; }
    blk = t->at / SPB; skip = t->at % SPB;
    if (blk != t->blk) fseek(t->f, (long)(16 + blk * BLOCK), SEEK_SET);
    if (fread(raw, 1, BLOCK, t->f) != BLOCK) return 0;
    t->blk = blk + 1;
    decode(raw, tmp);
    n = SPB - skip;
    if (t->at + n > t->n) n = t->n - t->at;
    memcpy((s16 *)w->data_pcm16, tmp + 2 * skip, n * 4);
    w->nsamples = n;
    DSP_FlushDataCache(w->data_pcm16, n * 4);
    t->at += n;
    return 1;
}

static void tune_stop(Tune *t) { ndspChnWaveBufClear(t->ch); if (t->f) fclose(t->f); t->f = NULL; t->id = 0; }

static void tune_play(Tune *t, int id, float v)
{
    char p[100];
    u32 h[4];
    int i;
    tune_stop(t);
    snprintf(p, sizeof p, "%s/music_%02d.ffa", root, id);
    if (!(t->f = fopen(p, "rb"))) return;
    setvbuf(t->f, NULL, _IOFBF, 16 * BLOCK);
    if (fread(h, 4, 4, t->f) != 4 || h[0] != 0x31414646) { tune_stop(t); return; }
    t->id = id; t->n = h[1]; t->loop = h[2]; t->at = t->blk = 0; t->next = t->ended = 0;
    ndspChnReset(t->ch); ndspChnSetFormat(t->ch, NDSP_FORMAT_STEREO_PCM16); ndspChnSetRate(t->ch, RATE); mix(t->ch, v);
    ndspChnSetPaused(t->ch, paused);
    for (i = 0; i < NBUF; i++) {
        memset(&t->wb[i], 0, sizeof t->wb[i]);
        t->wb[i].data_pcm16 = t->pcm + i * SPB * 2;
        if (!t->ended && fill(t, &t->wb[i])) ndspChnWaveBufAdd(t->ch, &t->wb[i]); else t->ended = 1;
    }
}

static int tune_tick(Tune *t)                        /* 0 = it came to its end */
{
    int i, left = 0;
    if (!t->f) return 0;
    while (!t->ended && t->wb[t->next].status == NDSP_WBUF_DONE) {
        if (!fill(t, &t->wb[t->next])) { t->ended = 1; break; }
        ndspChnWaveBufAdd(t->ch, &t->wb[t->next]);
        t->next = (t->next + 1) % NBUF;
    }
    for (i = 0; i < NBUF; i++) left += t->wb[i].status == NDSP_WBUF_QUEUED || t->wb[i].status == NDSP_WBUF_PLAYING;
    if (!left && !t->ended) underruns++;
    if (!left && t->ended) { tune_stop(t); return 0; }
    return 1;
}

static void music_play(int id) { gain = 1; slope = 0; queued = 0; tune_play(&music, id, vol_music); }

/* a short tune: the music fades out in 30 frames, waits, and fades back in 30
   (main_sound_play_tune, main_sound_update_tunes) */
static void tunes_tick(float frames)
{
    if (slope) {
        gain += slope * frames;
        if (gain >= 1) { gain = 1; slope = 0; }
        if (gain <= 0) {
            gain = 0; slope = 0;
            if (jingle_asked) { if (music.f) ndspChnSetPaused(0, true); tune_play(&jingle, jingle_asked, vol_music); jingle_asked = 0; }
            else { int id = queued; tune_stop(&music); if (id) music_play(id); }
        }
        mix(0, gain * vol_music);
    }
    if (jingle.f && !tune_tick(&jingle)) {
        ndspChnSetPaused(0, paused);
        if (queued) music_play(queued); else slope = 1.0f / TUNE_FADE;
    } else if (!jingle.f) tune_tick(&music);
}

/* ---- effects: audio/sfx.ffb = "FFB2", count, count x { offset, samples, loop start }, then the blocks;
   audio/spell_NNN.ffb = "FFS1", 0, 3 x { offset, samples }: effect file NNN's start, strike, next target ---- */
typedef struct { ndspWaveBuf w[2]; s16 *pcm; unsigned id; } Voice;
static u8 *bank;                                     /* the directory and the game's own effects */
static u32 *dir;
static FILE *env_f;
static Voice sf[NSFX], ev[NENV];
static float env_gain[NENV], env_to[NENV], env_step[NENV], env_left[NENV];    /* env_left: frames still to play, 0 = free */
static int sf_next;

/* n samples decoded from memory (`b`) or a file, looped from `loop` on when it has one */
static int voice_play(Voice *v, int ch, unsigned id, const u8 *b, FILE *f, u32 at, u32 n, u32 loop, float vol)
{
    static u8 raw[BLOCK];
    u32 i, blocks = (n + SPB - 1) / SPB;
    int k, two = loop && loop < n;
    ndspChnWaveBufClear(ch);
    if (v->pcm) linearFree(v->pcm);
    v->id = ~0u;
    if (!(v->pcm = linearAlloc(blocks * SPB * 4))) return 0;
    if (f) fseek(f, (long)at, SEEK_SET);
    for (i = 0; i < blocks; i++) {
        if (f && fread(raw, 1, BLOCK, f) != BLOCK) return 0;
        decode(f ? raw : b + at + i * BLOCK, v->pcm + i * SPB * 2);
    }
    DSP_FlushDataCache(v->pcm, n * 4);
    memset(v->w, 0, sizeof v->w);
    v->id = id;
    ndspChnReset(ch); ndspChnSetFormat(ch, NDSP_FORMAT_STEREO_PCM16); ndspChnSetRate(ch, RATE); mix(ch, vol);
    ndspChnSetPaused(ch, paused);
    v->w[0].data_pcm16 = v->pcm; v->w[0].nsamples = two ? loop : n;
    if (two) { v->w[1].data_pcm16 = v->pcm + 2 * loop; v->w[1].nsamples = n - loop; v->w[1].looping = true; }
    for (k = 0; k <= two; k++) ndspChnWaveBufAdd(ch, &v->w[k]);
    return 1;
}

static int voice_free(unsigned id)                   /* the same sound again restarts it; else the oldest goes */
{
    int c;
    for (c = 0; c < NSFX && !(sf[c].id == id && ndspChnIsPlaying(1 + c)); c++) ;
    if (c == NSFX) { c = sf_next; sf_next = (sf_next + 1) % NSFX; }
    return c;
}

static void sfx_play(unsigned id)
{
    const u32 *d = bank ? dir + 2 + 3 * id : NULL;
    int c;
    if (!bank || vol_sfx <= 0 || id >= SYSTEM_N || !d[1]) return;
    c = voice_free(id);
    voice_play(&sf[c], 1 + c, id, bank, NULL, d[0], d[1], id == 0x1F || id == 0x21 ? d[2] : 0, vol_sfx);  /* the charges last until AU_OFF */
}

/* The last effects' files stay in memory, read a slice a turn of the thread from AU_LOAD on: the
   half second the SD takes passes while the caster winds up, not once the effect has started. */
#define NSPELL 4
#define SLICE (32 * 1024)
typedef struct { int effect; u8 *b; u32 n, got; FILE *f; u32 used; } Spell;     /* effect 0: free (E000 has no sounds) */
static Spell sp[NSPELL];
static u32 sp_clock;
static unsigned load_ms, late_ms, late_max;          /* the last file read; an effect's, asked to playing */

static void spell_slice(Spell *s)                    /* the next slice; a file that cannot be read frees its place */
{
    u32 n = s->n - s->got < SLICE ? s->n - s->got : SLICE;
    if (n && fread(s->b + s->got, 1, n, s->f) == n) { s->got += n; if (s->got < s->n) return; }
    fclose(s->f); s->f = NULL;
    if (s->got < s->n) { free(s->b); memset(s, 0, sizeof *s); }
}

static Spell *spell_load(int effect)
{
    Spell *s = sp;
    char p[100];
    long n;
    int i;
    for (i = 0; i < NSPELL; i++) if (sp[i].effect == effect) { sp[i].used = ++sp_clock; return &sp[i]; }
    for (i = 1; i < NSPELL; i++) if (sp[i].used < s->used) s = &sp[i];
    if (s->f) fclose(s->f);
    free(s->b); memset(s, 0, sizeof *s);
    snprintf(p, sizeof p, "%s/spell_%03d.ffb", root, effect);
    if (!(s->f = fopen(p, "rb"))) return NULL;
    setvbuf(s->f, NULL, _IONBF, 0);
    fseek(s->f, 0, SEEK_END); n = ftell(s->f); rewind(s->f);
    if (n < 32 || !(s->b = malloc((size_t)n))) { fclose(s->f); memset(s, 0, sizeof *s); return NULL; }
    s->effect = effect; s->n = (u32)n; s->used = ++sp_clock;
    return s;
}

static void spells_tick(void)
{
    int i;
    for (i = 0; i < NSPELL; i++) if (sp[i].f) { u64 t = svcGetSystemTick(); spell_slice(&sp[i]); load_ms += (unsigned)((svcGetSystemTick() - t) * 1000 / SYSCLOCK_ARM11); return; }
}

static void spell_play(unsigned effect, int part)
{
    unsigned id = 0x10000 | effect << 2 | (unsigned)part;
    u64 t = svcGetSystemTick();
    const u32 *d;
    Spell *s;
    int c, k = part;
    if (vol_sfx <= 0 || !(s = spell_load((int)effect))) return;
    while (s->f) spell_slice(s);
    if (!s->b || *(const u32 *)s->b != 0x31534646) return;
    d = (const u32 *)s->b + 2;
    if (!part && !d[1]) k = 1;                       /* no sound of its own when it starts: the strike's */
    if (part == 1 && !d[1]) k = 0;                   /* the strike's was played then: 0 is empty */
    if (part == 2 && !d[5]) k = 1;
    if (!d[2 * k + 1] || d[2 * k] + (d[2 * k + 1] + SPB - 1) / SPB * BLOCK > s->n) return;
    c = voice_free(id);
    voice_play(&sf[c], 1 + c, id, s->b, NULL, d[2 * k], d[2 * k + 1], 0, vol_sfx);
    late_ms = (unsigned)((svcGetSystemTick() - t) * 1000 / SYSCLOCK_ARM11);
    if (late_ms > late_max) late_max = late_ms;
}

/* an ambience goes to a volume (of 127, 96 being the one it was rendered at) in so many frames */
static void env_set(unsigned id, unsigned vol, unsigned frames)
{
    const u32 *d = bank ? dir + 2 + 3 * (SYSTEM_N + id) : NULL;
    float to = (float)vol / 96.0f;
    int c, k = -1;
    for (c = 0; c < NENV; c++)
        if (env_left[c] > 0 && (id == 0xFF || ev[c].id == id)) { env_to[c] = to; env_step[c] = (to - env_gain[c]) / (float)(frames ? frames : 1); k = c; }
    if (id == 0xFF || k >= 0 || !vol || !bank || SYSTEM_N + id >= dir[1] || !d[1]) return;
    for (c = 0, k = 0; c < NENV; c++) { if (env_left[c] <= 0) { k = c; break; } if (env_gain[c] < env_gain[k]) k = c; }
    env_gain[k] = frames ? 0 : to; env_to[k] = to; env_step[k] = frames ? to / (float)frames : 0;
    env_left[k] = d[2] == NO_LOOP ? (float)d[1] * 60.0f / RATE : 1e9f;
    if (!voice_play(&ev[k], 8 + k, id, NULL, env_f, d[0], d[1], d[2], env_gain[k] * vol_sfx)) env_left[k] = 0;
}

static void env_tick(float frames)
{
    int c;
    for (c = 0; c < NENV; c++) {
        if (env_left[c] > 0) env_left[c] -= frames;
        if (env_step[c] == 0) continue;
        env_gain[c] += env_step[c] * frames;
        if ((env_step[c] > 0) == (env_gain[c] >= env_to[c])) { env_gain[c] = env_to[c]; env_step[c] = 0; if (env_to[c] <= 0) { ndspChnWaveBufClear(8 + c); env_left[c] = 0; } }
        mix(8 + c, env_gain[c] * vol_sfx);
    }
}

static void event(const AuEvent *e)
{
    int c;
    switch (e->kind) {
    case AU_MUSIC: if (jingle.f || jingle_asked || (slope < 0 && music.f)) queued = e->id; else music_play(e->id); break;
    case AU_FADE:
        if (jingle.f || jingle_asked) { tune_stop(&jingle); jingle_asked = 0; ndspChnSetPaused(0, paused); }
        queued = 0; slope = -1.0f / (float)(e->id ? e->id : 1);
        break;
    case AU_TUNE: if (!jingle.f && !jingle_asked) { jingle_asked = e->id; slope = -1.0f / TUNE_FADE; } break;
    case AU_SFX: sfx_play(e->id); break;
    case AU_OFF:
        for (c = 0; c < NSFX; c++) if (e->id == 0xFFFF || sf[c].id == e->id) ndspChnWaveBufClear(1 + c);
        if (e->id == 0xFFFF) env_set(0xFF, 0, 1);
        break;
    case AU_ENV: env_set(e->id & 255, e->id >> 8, e->arg); break;
    case AU_LOAD: if (vol_sfx > 0) { load_ms = 0; spell_load(e->id); } break;
    case AU_SPELL: spell_play(e->id & 0xFFF, e->id >> 12); break;
    }
}

static void settings(void)
{
    int c;
    if (vol_music != want_music) { vol_music = want_music; mix(0, gain * vol_music); mix(7, vol_music); }
    if (vol_sfx != want_sfx) { vol_sfx = want_sfx; for (c = 1; c <= NSFX; c++) mix(c, vol_sfx); for (c = 0; c < NENV; c++) mix(8 + c, env_gain[c] * vol_sfx); }
    if (paused != want_pause) {
        paused = want_pause;
        for (c = 0; c < 8 + NENV; c++) ndspChnSetPaused(c, paused || (!c && jingle.f));
    }
}

static void player(void *arg)
{
    AuEvent e;
    u64 last;
    (void)arg;
    last = t_start = svcGetSystemTick();
    while (run) {
        u64 t = svcGetSystemTick();
        settings();
        while (audio_next(&cursor, &e)) { played++; event(&e); }
        if (!paused) { float frames = (float)(t - last) * 60.0f / SYSCLOCK_ARM11; tunes_tick(frames); env_tick(frames); }
        spells_tick();
        last = t;
        busy += svcGetSystemTick() - t;
        svcSleepThread(16666667LL);
    }
    tune_stop(&music); tune_stop(&jingle);
}

void audio_set(int music_v, int sfx_v, int hush, int pause)
{
    want_music = hush ? 0 : music_v / 4.0f; want_sfx = hush ? 0 : sfx_v / 4.0f; want_pause = pause;
}

void audio_start(const char *d, int priority)
{
    char p[100];
    snprintf(root, sizeof root, "%s", d);
    snprintf(p, sizeof p, "%s/tables.bin", root);
    if (audio_tables(p)) return;                     /* no sound files: nothing is started */
    files = 1;
    init_res = ndspInit();                           /* fails without sdmc:/3ds/dspfirm.cdc */
    if (R_FAILED(init_res)) return;
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    music.pcm = linearAlloc(2 * NBUF * SPB * 4);
    if (!music.pcm) { ndspExit(); return; }
    jingle.pcm = music.pcm + NBUF * SPB * 2;
    snprintf(p, sizeof p, "%s/sfx.ffb", root);
    if ((env_f = fopen(p, "rb"))) {
        u32 h[2 + 3 * SYSTEM_N + 1];                 /* up to the first ambience's offset: what stays in memory */
        if (fread(h, 1, sizeof h, env_f) == sizeof h && h[0] == 0x32424646 && h[1] > SYSTEM_N && (bank = malloc(h[2 + 3 * SYSTEM_N]))) {
            rewind(env_f);
            if (fread(bank, 1, h[2 + 3 * SYSTEM_N], env_f) == h[2 + 3 * SYSTEM_N]) dir = (u32 *)bank;
            else { free(bank); bank = NULL; }
        }
    }
    run = 1; ready = 1;
    th = threadCreate(player, NULL, 16 * 1024, priority, 0, false);
}

const char *audio_problem(void)
{
    if (!files) return "Pas de fichiers son sur la carte SD : « ti-3ds audio » depuis le PC, puis relancer l'application.";
    if (!ready) return "Firmware DSP absent : menu Rosalina (L + bas + Select), Miscellaneous options, Dump DSP firmware, puis relancer.";
    return NULL;
}

void audio_stop(void)
{
    if (!ready) return;
    run = 0;
    if (th) { threadJoin(th, 1000000000ULL); threadFree(th); }
    ndspExit();
}

size_t audio_status(char *out, size_t n)
{
    double wall = t_start ? (double)(svcGetSystemTick() - t_start) : 1;
    return (size_t)snprintf(out, n, "\"audio\": {\"ready\": %d, \"init\": \"%08lx\", \"music\": %d, \"at\": %lu, \"events\": %u, "
                            "\"underruns\": %u, \"cpu_pct\": %.3f, \"spell_load_ms\": %u, \"spell_late_ms\": %u, \"spell_late_max\": %u, \"dropped\": %lu}", ready, (unsigned long)init_res, music.id,
                            (unsigned long)music.at, played, underruns, 100.0 * (double)busy / wall, load_ms, late_ms, late_max, ready ? (unsigned long)ndspGetDroppedFrames() : 0);
}
