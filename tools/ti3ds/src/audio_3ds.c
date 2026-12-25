/* ti3ds: plays audio.c's events on the 3DS. Music: stereo IMA ADPCM streamed from the SD on ndsp
   channel 0, looped at its own points; the short tunes over it on channel 7. Effects: a bank kept
   in memory, decoded when they start, on channels 1-6. The DSP mixes: this thread only reads and
   decodes (core 0, the one the 68000 does not use). Files: games/fft/tools/audio_rip.py. */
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

/* a short tune: the music fades out in 120 frames, waits, and fades back in 120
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
        if (queued) music_play(queued); else slope = 1 / 120.0f;
    } else if (!jingle.f) tune_tick(&music);
}

/* ---- effects: audio/sfx.ffb = "FFB1", count, count x { offset, samples }, then the blocks ---- */
static u8 *bank;
static u32 *dir;
static struct { ndspWaveBuf w; s16 *pcm; unsigned id; } sf[NSFX];
static int sf_next;

static void sfx_play(unsigned id)
{
    u32 n, i, blocks;
    int c;
    if (!bank || vol_sfx <= 0 || id >= dir[1] || !(n = dir[2 + 2 * id + 1])) return;
    for (c = 0; c < NSFX && !(sf[c].id == id && ndspChnIsPlaying(1 + c)); c++) ;     /* again: it restarts */
    if (c == NSFX) { c = sf_next; sf_next = (sf_next + 1) % NSFX; }
    ndspChnWaveBufClear(1 + c);
    if (sf[c].pcm) linearFree(sf[c].pcm);
    blocks = (n + SPB - 1) / SPB;
    if (!(sf[c].pcm = linearAlloc(blocks * SPB * 4))) return;
    for (i = 0; i < blocks; i++) decode(bank + dir[2 + 2 * id] + i * BLOCK, sf[c].pcm + i * SPB * 2);
    DSP_FlushDataCache(sf[c].pcm, n * 4);
    memset(&sf[c].w, 0, sizeof sf[c].w);
    sf[c].id = id; sf[c].w.data_pcm16 = sf[c].pcm; sf[c].w.nsamples = n;
    ndspChnReset(1 + c); ndspChnSetFormat(1 + c, NDSP_FORMAT_STEREO_PCM16); ndspChnSetRate(1 + c, RATE); mix(1 + c, vol_sfx);
    ndspChnWaveBufAdd(1 + c, &sf[c].w);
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
    case AU_TUNE: if (!jingle.f && !jingle_asked) { jingle_asked = e->id; slope = -1 / 120.0f; } break;
    case AU_SFX: sfx_play(e->id); break;
    case AU_OFF: for (c = 0; c < NSFX; c++) if (sf[c].id == e->id) ndspChnWaveBufClear(1 + c); break;
    }
}

static void settings(void)
{
    int c;
    if (vol_music != want_music) { vol_music = want_music; mix(0, gain * vol_music); mix(7, vol_music); }
    if (vol_sfx != want_sfx) { vol_sfx = want_sfx; for (c = 1; c <= NSFX; c++) mix(c, vol_sfx); }
    if (paused != want_pause) {
        paused = want_pause;
        for (c = 0; c < 8; c++) ndspChnSetPaused(c, paused || (!c && jingle.f));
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
        if (!paused) tunes_tick((float)(t - last) * 60.0f / SYSCLOCK_ARM11);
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
    FILE *f;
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
    if ((f = fopen(p, "rb"))) {
        long n;
        fseek(f, 0, SEEK_END); n = ftell(f); rewind(f);
        if ((bank = malloc((size_t)n)) && fread(bank, 1, (size_t)n, f) == (size_t)n) dir = (u32 *)bank;
        else { free(bank); bank = NULL; }
        fclose(f);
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
                            "\"underruns\": %u, \"cpu_pct\": %.3f, \"dropped\": %lu}", ready, (unsigned long)init_res, music.id,
                            (unsigned long)music.at, played, underruns, 100.0 * (double)busy / wall, ready ? (unsigned long)ndspGetDroppedFrames() : 0);
}
