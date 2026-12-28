/* The TI look computed on the console (games/fft/STUDIO_PLAN.md P2 "The TI look"): a view's
   kit (games/fft/studio/look.py kit_bytes, studio/lk-R.bin) holds every per-pixel input of a
   look; lookkit_render repeats look.render / look.render_bank step for step, in the same
   order and the same double arithmetic, so a Look tap redraws the TI views at once and the
   picture is the PC's pixel for pixel (games/fft/studio/test_lookkit.py compiles this file
   on the PC and compares). Plain C and zlib: the studio and the host test include it. */
#ifndef LOOKKIT_H
#define LOOKKIT_H
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

typedef struct {
    int W, H, top, rows, bank, rim, outline;     /* outline: the decor's silhouette on by default */
    double q[3], med;
    double qtop[3];                    /* the thresholds without the underside (after the stream, look.kit_bytes */
    int hasqtop;                       /* 2026-12-22): the look's `thresholds` knob 1; 0 an older kit */
    unsigned npairs;
    double *lum, *sat, *mode;          /* the distinct (luminance, saturation, commonest sample) triples */
    unsigned nmat;
    double *matM, *matT;               /* each material's mean luminance and target (look.materials) */
    double *matV;                      /* and its mean in this view (the unify knob, kit v8; NULL before) */
    unsigned char *still;              /* a windmill's sails or gears, painted last: 1 white .. 4 black, 5 the line around them; 0 none */
    unsigned char *shore;              /* the outer edge beside water: 1 a black line, 2 a white one (the edge knob) */
    unsigned char *grain;              /* each pixel's ground kind (look._grain, kit v8): 1 natural, 2 a tree */
    unsigned char *mat;                /* each canvas pixel's material, 0 none else 1 + index */
    unsigned char *marks;              /* 1 wall facing left, 2 right, 4 seam, 8 an element's edge */
    unsigned nel;                      /* the wall elements this view shows (look.elements) */
    unsigned char *elkind;             /* each one's kind: 0 door P, 1 window F, 2 timber C */
    unsigned short *elnum;             /* and number: P3 is kind 0, number 3 */
    unsigned char *elem, *ring;        /* each pixel's element, the element whose ring it is: 0 none, else 1 + index */
    unsigned char *brk;                /* the 3D breaks (look._breaks): bits 0-1 the right pair 1 silhouette
                                          2 fold, 2 the line on the right pixel; 3-5 the same below */
    unsigned char *facing;             /* each wall pixel's facing 1-4 the relight knob moves, 0 none */
    double *relight;                   /* look.relight_tables: the target's 101 percentiles, then each facing's */
    double *master;                    /* look.master_tables: this view's left/right walls' 101 percentiles,
                                          then views 0-3's (-1 a side too small); sides: marks 16 / 32 */
    unsigned *idx;                     /* each canvas pixel's pair */
    unsigned char *bits, *rimd, *extra;
    signed char *pal;
    int rot;                           /* the view it draws, set by the caller (a look's per-view
                                          lighting), -1 unknown: lookkit_parse's */
} LookKit;

enum { LK_C2, LK_C2_LIGHT, LK_FLAT, LK_BANK };
#define LK_OFFS 16
#define LK_ELS 64
typedef struct {
    int style, rim, outline;           /* rim, outline -1: the kit's default */
    double contrast, brightness, shadow, colour, matter, crisp, light;
    int seams, features;               /* features: every element's treatment, 0 off 1 contour 2 fill
                                          3 dark 4 light 5 contrast (look.TREATMENTS) */
    int noff, offp[LK_OFFS], offs[LK_OFFS];
    int nel, elk[LK_ELS], eln[LK_ELS], elt[LK_ELS];   /* one element's own treatment (P3=2), number 0 a whole kind's (P=2) */
    int volumes;                       /* 0 off, 1 silhouettes, 2 and folds (look.VOLUMES) */
    int fold;                          /* a fold's line: 1 or 2 greys, 3 full (look fold) */
    double relight;                    /* 0 the PS1's lighting .. 1 the wall facings equalised */
    int relight_view;                  /* -1 by facing, 0-3 every view's walls lit as that view's */
    int vset[4], vview[4];             /* a view's own lighting (look views, user 2026-12-11): */
    double vrelight[4];                /* vset[r] 1 = view r takes vrelight[r] / vview[r] */
    int under;                         /* the underside's grey: 0 absent (white) .. 3 black (look under) */
    int thresholds;                    /* 0 the grey thresholds over the whole geometry, 1 without the underside */
    double unify;                      /* 0..1: each material's tone in this view moved to its four views' */
    int blocks;                        /* 0 off, 1-3 natural ground in blocks (blur radius + a majority vote) */
    int trees;                         /* 1: each tree material one grey */
    int edge;                          /* the map's outer edge: 0 no line beside water, 1 a line everywhere */
} LookParams;

/* a look on one line, as look.wire writes it (look.from_wire reads it back): the console's
   snapshot of its Look page, sent once a minute (user 2026-12-10). Always a local look: the
   console holds no percentiles. 0, or -1 when it does not fit */
static int lookkit_wire(const LookParams *p, char *out, size_t n)
{
    size_t o;
    int i, o2;
#define LK_PUT(...) do { int w_ = snprintf(out + o, n - o, __VA_ARGS__); if (w_ < 0 || (size_t)w_ >= n - o) return -1; o += (size_t)w_; } while (0)
    o = 0;
    LK_PUT("%d;%.6g;%.6g;%.6g;%.6g;%d;%d;%.6g;%.6g;%.6g;%d;%d;1;", p->style, p->contrast, p->brightness, p->shadow,
           p->colour, p->rim, p->outline, p->matter, p->crisp, p->light, p->seams, p->features);
    for (i = 0; i < p->noff; i++) LK_PUT("%s%d:%d", i ? "," : "", p->offp[i], p->offs[i]);
    LK_PUT(";");
    for (i = 0; i < p->nel; i++) {
        if (p->eln[i]) LK_PUT("%s%c%d=%d", i ? "," : "", "PFC"[p->elk[i]], p->eln[i], p->elt[i]);
        else LK_PUT("%s%c=%d", i ? "," : "", "PFC"[p->elk[i]], p->elt[i]);
    }
    LK_PUT(";%d;%d;%.6g;%d;", p->volumes, p->fold, p->relight, p->relight_view);
    for (i = 0, o2 = 0; i < 4; i++) if (p->vset[i]) LK_PUT("%s%d:%.6g:%d", o2++ ? "," : "", i, p->vrelight[i], p->vview[i]);
    LK_PUT(";%d;%d;%.6g;%d;%d;%d", p->under, p->thresholds, p->unify, p->blocks, p->trees, p->edge);
#undef LK_PUT
    return 0;
}

static void lookkit_free(LookKit *k)
{
    free(k->lum); free(k->sat); free(k->idx); free(k->bits); free(k->rimd); free(k->extra); free(k->pal);
    free(k->matM); free(k->matT); free(k->mat); free(k->mode); free(k->marks);
    free(k->elkind); free(k->elnum); free(k->elem); free(k->ring); free(k->brk); free(k->facing); free(k->relight); free(k->master);
    free(k->matV); free(k->grain); free(k->shore); free(k->still);
    memset(k, 0, sizeof *k);
}

static unsigned lk_u16(const unsigned char *b) { return b[0] | b[1] << 8; }
static unsigned lk_u32(const unsigned char *b) { return b[0] | b[1] << 8 | b[2] << 16 | (unsigned)b[3] << 24; }
static double lk_f64(const unsigned char *b)
{
    unsigned long long v = 0;
    double d;
    int i;
    for (i = 7; i >= 0; i--) v = v << 8 | b[i];
    memcpy(&d, &v, 8);
    return d;
}

/* 0, or why not */
static int lk_cmp(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return x < y ? -1 : x > y;
}

/* look.SCALES: the water's scales, Lenalia's tile -- bit x of row y a scale at canvas column
   x % 24, row y % 12, the same on every map */
static const unsigned long lk_scales[12] = { 8392243, 409730, 14731009, 15212289, 2051076, 131296, 14891008, 532580, 7347724, 15736449, 12599796, 917536 };

static const char *lookkit_parse(const unsigned char *b, unsigned n, LookKit *k)
{
    unsigned np, zlen, px, wide, i, ver, start, nm, ne;
    uLongf len, want;
    unsigned char *body, *p;
    memset(k, 0, sizeof *k);
    k->rot = -1;
    if (n < 56 || memcmp(b, "T3LK", 4) || (ver = lk_u16(b + 4)) < 1 || ver > 8) return "kit illisible";
    start = ver >= 2 ? 60 : 56;
    nm = ver >= 2 && n >= 60 ? lk_u16(b + 56) : 0;
    ne = ver >= 4 && n >= 60 ? lk_u16(b + 58) : 0;
    k->W = lk_u16(b + 6); k->H = lk_u16(b + 8); k->top = lk_u16(b + 10); k->rows = lk_u16(b + 12);
    k->bank = b[14] & 1; wide = b[14] & 2; k->outline = !!(b[14] & 4); k->rim = b[15];
    np = lk_u32(b + 16);
    for (i = 0; i < 3; i++) k->q[i] = lk_f64(b + 20 + 8 * i);
    k->med = lk_f64(b + 44);
    zlen = lk_u32(b + 52);
    if (start + zlen > n || k->top + k->rows > k->H) return "kit tronqué";
    if ((k->hasqtop = n >= start + zlen + 24))
        for (i = 0; i < 3; i++) k->qtop[i] = lk_f64(b + start + zlen + 8 * i);
    px = (unsigned)k->W * k->H;
    want = (ver >= 3 ? 24ul : 16ul) * np + (wide ? 4ul : 2ul) * px + 4ul * px + (nm ? 16ul * nm + px : 0)
           + (ver >= 3 ? px : 0) + (ver >= 4 ? 3ul * ne + 2ul * px : 0) + (ver >= 5 ? px : 0)
           + (ver >= 6 ? px + 8ul * 505 : 0) + (ver >= 7 ? 8ul * 1010 : 0) + (ver >= 8 ? 8ul * nm + px : 0);
    if (!(body = malloc(want))) return "mémoire";
    len = want;
    if (uncompress(body, &len, b + start, zlen) != Z_OK || len != want) { free(body); return "kit corrompu"; }
    k->npairs = np;
    k->lum = malloc(8u * np); k->sat = malloc(8u * np); k->mode = malloc(8u * np); k->idx = malloc(4u * px);
    k->marks = calloc(px, 1); k->brk = calloc(px, 1); k->facing = calloc(px, 1); k->relight = calloc(505, 8); k->master = malloc(1010 * 8);
    k->bits = malloc(px); k->rimd = malloc(px); k->extra = malloc(px); k->pal = malloc(px);
    if (!k->lum || !k->sat || !k->mode || !k->marks || !k->brk || !k->facing || !k->relight || !k->master || !k->idx || !k->bits || !k->rimd || !k->extra || !k->pal) {
        free(body); lookkit_free(k); return "mémoire";
    }
    p = body;
    for (i = 0; i < np; i++) k->lum[i] = lk_f64(p + 8 * i);
    p += 8 * np;
    for (i = 0; i < np; i++) k->sat[i] = lk_f64(p + 8 * i);
    p += 8 * np;
    for (i = 0; i < np; i++) k->mode[i] = ver >= 3 ? lk_f64(p + 8 * i) : k->lum[i];
    if (ver >= 3) p += 8 * np;
    for (i = 0; i < px; i++) k->idx[i] = wide ? lk_u32(p + 4 * i) : lk_u16(p + 2 * i);
    p += (wide ? 4 : 2) * px;
    memcpy(k->bits, p, px); p += px;
    memcpy(k->pal, p, px); p += px;
    memcpy(k->rimd, p, px); p += px;
    memcpy(k->extra, p, px); p += px;
    if ((k->nmat = nm)) {
        k->matM = malloc(8u * nm); k->matT = malloc(8u * nm); k->mat = malloc(px);
        if (!k->matM || !k->matT || !k->mat) { free(body); lookkit_free(k); return "mémoire"; }
        for (i = 0; i < nm; i++) k->matM[i] = lk_f64(p + 8 * i);
        p += 8 * nm;
        for (i = 0; i < nm; i++) k->matT[i] = lk_f64(p + 8 * i);
        p += 8 * nm;
        memcpy(k->mat, p, px);
        for (i = 0; i < px; i++) if (k->mat[i] > nm) { free(body); lookkit_free(k); return "kit corrompu"; }
        p += px;
    }
    if (ver >= 3) { memcpy(k->marks, p, px); p += px; }
    if (ver >= 4) {
        k->nel = ne;
        k->elkind = malloc(ne + 1); k->elnum = malloc(2u * ne + 2); k->elem = malloc(px); k->ring = malloc(px);
        if (!k->elkind || !k->elnum || !k->elem || !k->ring) { free(body); lookkit_free(k); return "mémoire"; }
        memcpy(k->elkind, p, ne); p += ne;
        for (i = 0; i < ne; i++) k->elnum[i] = (unsigned short)lk_u16(p + 2 * i);
        p += 2 * ne;
        memcpy(k->elem, p, px); p += px;
        memcpy(k->ring, p, px); p += px;
        for (i = 0; i < px; i++)
            if (k->elem[i] > ne || k->ring[i] > ne) { free(body); lookkit_free(k); return "kit corrompu"; }
    }
    if (ver >= 5) { memcpy(k->brk, p, px); p += px; }
    if (ver >= 6) {
        memcpy(k->facing, p, px); p += px;
        for (i = 0; i < 505; i++) k->relight[i] = lk_f64(p + 8 * i);
        p += 8 * 505;
        for (i = 0; i < px; i++) if (k->facing[i] > 4) { free(body); lookkit_free(k); return "kit corrompu"; }
    }
    for (i = 0; i < 1010; i++) k->master[i] = ver >= 7 ? lk_f64(p + 8 * i) : -1;
    if (ver >= 7) p += 8 * 1010;
    if (!(k->grain = calloc(px, 1))) { free(body); lookkit_free(k); return "mémoire"; }
    if (ver >= 8) {
        if (nm) {
            if (!(k->matV = malloc(8u * nm))) { free(body); lookkit_free(k); return "mémoire"; }
            for (i = 0; i < nm; i++) k->matV[i] = lk_f64(p + 8 * i);
        }
        p += 8 * nm;
        memcpy(k->grain, p, px); p += px;
    }
    free(body);
    for (i = 0; i < px; i++) if (k->idx[i] >= np) { lookkit_free(k); return "kit corrompu"; }
    if (!(k->shore = calloc(px, 1))) { lookkit_free(k); return "mémoire"; }
    if (n >= start + zlen + 28) {       /* the outer edge beside water (look.kit_bytes, 2026-12-27) */
        unsigned sn = lk_u32(b + start + zlen + 24);
        len = px;
        if (sn > n - (start + zlen + 28) || uncompress(k->shore, &len, b + start + zlen + 28, sn) != Z_OK || len != px) {
            lookkit_free(k); return "kit corrompu";
        }
        start += zlen + 28 + sn;
        if (n >= start + 4) {           /* then the sails (look._still, 2026-12-28) */
            if (!(k->still = malloc(px))) { lookkit_free(k); return "mémoire"; }
            sn = lk_u32(b + start);
            len = px;
            if (sn > n - (start + 4) || uncompress(k->still, &len, b + start + 4, sn) != Z_OK || len != px) {
                lookkit_free(k); return "kit corrompu";
            }
        }
    }
    return 0;
}

/* numpy.percentile, method 'linear' (numpy 2: virtual index (n-1)*q, _lerp) */
__attribute__((optimize("fp-contract=off")))
static double lookkit_percentile(const double *v, unsigned n, double pct)
{
    double vi = (double)(n - 1) * (pct / 100), a, b, t, d;
    unsigned i;
    if (vi >= (double)(n - 1)) return v[n - 1];
    i = (unsigned)floor(vi);
    a = v[i]; b = v[i + 1]; t = vi - i; d = b - a;
    return t >= .5 ? b - d * (1 - t) : a + d * t;
}

/* look.relit: v through the table xp -> fp (101 values each), linearly between the last
   entry at or below v and the next, clamped outside */
__attribute__((optimize("fp-contract=off")))
static double lk_relit(double v, const double *xp, const double *fp)
{
    int lo = 0, hi = 100;
    double a, b, r;
    if (v <= xp[0]) return fp[0];
    if (v >= xp[100]) return fp[100];
    while (hi - lo > 1) { int mid = (lo + hi) >> 1; if (xp[mid] <= v) lo = mid; else hi = mid; }
    a = xp[lo]; b = xp[lo + 1]; r = (v - a) / (b - a);
    return fp[lo] + r * (fp[lo + 1] - fp[lo]);
}

static int lk_quant(double s, const double *q) { return s > q[2] ? 0 : s > q[1] ? 1 : s > q[0] ? 2 : 3; }

#define LK_VOL_BRIDGE 2                    /* look.VOL_BRIDGE */
#define LK_VOL_THIN 4                      /* look.VOL_THIN */

/* how many of the 8 neighbours of (x, y) are set in m (rows x W) */
static int lk_around(const unsigned char *m, int W, int rows, int x, int y)
{
    int s = 0, u, v;
    for (v = -1; v <= 1; v++)
        for (u = -1; u <= 1; u++)
            if ((u || v) && x + u >= 0 && x + u < W && y + v >= 0 && y + v < rows) s += m[(y + v) * W + x + u];
    return s;
}

/* the volumes knob (look._volumes) on the window's greys, in place: where two neighbours
   break in 3D but took one grey, the farther one becomes a line (black on light, white on
   dark); a break fused along most of its run drawn whole, a lone pixel left out; a fold's
   line (no silhouette asked for the pixel: cand bit 1) moves `fold` greys only. 0, or -1 */
static int lk_volumes(const LookKit *k, unsigned char *out, int level, int ledges, int fold)
{
    int W = k->W, rows = k->rows, x, y, it, sh;
    unsigned n = (unsigned)rows * W, j;
    unsigned char *cand = calloc(n, 1), *hit = calloc(n, 1), *next = malloc(n);
    const unsigned char *bits = k->bits + (unsigned)k->top * W, *brk = k->brk + (unsigned)k->top * W;
    if (!cand || !hit || !next) { free(cand); free(hit); free(next); return -1; }
    for (sh = 0; sh <= 3; sh += 3) {
        int dx = sh ? 0 : 1, dy = sh ? 1 : 0;
        for (y = 0; y < rows - dy; y++)
            for (x = 0; x < W - dx; x++) {
                unsigned a = (unsigned)y * W + x, c = a + dy * W + dx, t;
                int b = brk[a] >> sh;
                if (!(b & 1) && !((b & 2) && level >= 2)) continue;
                t = b & 4 ? c : a;
                cand[t] |= 1 | (b & 1) << 1;
                if (out[a] == out[c] && !(ledges && (bits[a] & 8)) && !(ledges && (bits[c] & 8))) hit[t] = 1;
            }
    }
    for (y = 0; y < rows; y++)                    /* none inside a piece thin against the background */
        for (x = 0; x < W; x++) {
            int l = 0, r = 0, d;
            for (d = 1; d <= LK_VOL_THIN; d++) {
                l |= x - d >= 0 && (bits[y * W + x - d] & 1);
                r |= x + d < W && (bits[y * W + x + d] & 1);
            }
            if (l && r) cand[y * W + x] = hit[y * W + x] = 0;
        }
    for (it = 0; it < LK_VOL_BRIDGE; it++) {
        memcpy(next, hit, n);
        for (y = 0; y < rows; y++)
            for (x = 0; x < W; x++)
                if (cand[y * W + x] && !hit[y * W + x] && lk_around(hit, W, rows, x, y)) next[y * W + x] = 1;
        memcpy(hit, next, n);
    }
    memcpy(next, hit, n);
    for (y = 0; y < rows; y++)
        for (x = 0; x < W; x++)
            if (hit[y * W + x] && !lk_around(hit, W, rows, x, y)) next[y * W + x] = 0;
    for (j = 0; j < n; j++)
        if (next[j]) {
            int step = cand[j] & 2 ? 3 : fold, g = out[j];
            out[j] = (unsigned char)(g >= 2 ? (g - step < 0 ? 0 : g - step) : (g + step > 3 ? 3 : g + step));
        }
    free(cand); free(hit); free(next);
    return 0;
}

/* the blocks knob's two regions (look.block_masks): natural ground's tops 1, its sides 2 */
static unsigned char lk_region(const LookKit *k, unsigned i)
{
    return k->grain[i] == 1 && !(k->bits[i] & (1 | 4 | 128)) ? (k->bits[i] & 2 ? 2 : 1) : 0;
}

/* look.blocks_blur in place: each region pixel's luminance the mean of its region's pixels
   over the (2r+1)^2 square of the values before the blur, summed dy then dx. 0, or -1 */
__attribute__((optimize("fp-contract=off")))
static int lk_blocks_blur(const LookKit *k, double *small, const unsigned char *reg, int r)
{
    int W = k->W, H = k->H, x, y, dx, dy;
    double *src = malloc(8u * W * H);
    if (!src) return -1;
    memcpy(src, small, 8u * W * H);
    for (y = 0; y < H; y++)
        for (x = 0; x < W; x++) {
            unsigned i = (unsigned)y * W + x;
            double s = 0, c = 0;
            if (!reg[i]) continue;
            for (dy = -r; dy <= r; dy++) {
                if (y + dy < 0 || y + dy >= H) continue;
                for (dx = -r; dx <= r; dx++) {
                    unsigned j = (unsigned)(y + dy) * W + x + dx;
                    if (x + dx < 0 || x + dx >= W || reg[j] != reg[i]) continue;
                    s += src[j]; c += 1;
                }
            }
            small[i] = s / c;
        }
    free(src);
    return 0;
}

/* look.blocks_majority: g holds the cut greys of every region pixel (the whole canvas); a
   region pixel whose grey fewer of its 8 neighbours in the region share than the most
   shared one, held by five or more, takes that grey (the darkest on a tie) into out */
static void lk_blocks_majority(const LookKit *k, const signed char *g, const unsigned char *reg, signed char *out)
{
    int W = k->W, H = k->H, x, y, dx, dy, c;
    for (y = 0; y < H; y++)
        for (x = 0; x < W; x++) {
            unsigned i = (unsigned)y * W + x;
            int cnt[4] = { 0, 0, 0, 0 }, best, maj;
            if (!reg[i]) continue;
            for (dy = -1; dy <= 1; dy++)
                for (dx = -1; dx <= 1; dx++) {
                    unsigned j;
                    if ((!dx && !dy) || y + dy < 0 || y + dy >= H || x + dx < 0 || x + dx >= W) continue;
                    j = (unsigned)(y + dy) * W + x + dx;
                    if (reg[j] == reg[i]) cnt[g[j]]++;
                }
            best = cnt[3]; maj = 3;
            for (c = 2; c >= 0; c--) if (cnt[c] > best) { best = cnt[c]; maj = c; }
            out[i] = (signed char)(best >= 5 && cnt[g[i]] < best ? maj : g[i]);
        }
}

static int lk_offset(const LookKit *k, const LookParams *p, unsigned i, int g)
{
    int j;
    for (j = 0; j < p->noff; j++)
        if (k->pal[i] == p->offp[j]) { g += p->offs[j]; g = g < 0 ? 0 : g > 3 ? 3 : g; }
    return g;
}

/* the window's greys 0..3 (rows x W) into out; 0, or -1 (a bank asked of a map without) */
__attribute__((optimize("fp-contract=off")))
static int lookkit_render(const LookKit *k, const LookParams *p, unsigned char *out)
{
    LookParams pv;
    if (k->rot >= 0 && k->rot < 4 && p->vset[k->rot]) {   /* this view's own lighting (look.render) */
        pv = *p; pv.relight = p->vrelight[k->rot]; pv.relight_view = p->vview[k->rot]; p = &pv;
    }
    int W = k->W, x, y, rim = p->rim < 0 ? k->rim : p->rim, outline = p->outline < 0 ? k->outline : p->outline;
    unsigned n = (unsigned)W * k->H, i;
    double st[3], shade[3], bshift, *small = NULL;
    unsigned char *reg = NULL;          /* the blocks knob's regions (lk_region) */
    signed char *voted = NULL;          /* and their greys after the vote */
    const double *q = p->thresholds && k->hasqtop ? k->qtop : k->q;
    int shaded = 0, lt = p->style == LK_C2_LIGHT ? 1 : 2, ledges = p->style == LK_C2 || p->style == LK_C2_LIGHT;
    unsigned char treat[256];          /* each element's treatment (look.treatments), [0] none */
    int anyt = 0;
    if (p->style == LK_BANK) {
        if (!k->bank) return -1;
        for (y = 0; y < k->rows; y++)
            for (x = 0; x < W; x++) {
                unsigned j = (unsigned)(k->top + y) * W + x;
                int g = k->extra[j] & 3, rb = k->rimd[j] >> 4;
                if (k->bits[j] & 16) g = lk_offset(k, p, j, g);
                if (outline && (k->bits[j] & 32)) g = 0;
                if (rim && rb > 0 && rb <= rim) g = 3;
                out[y * W + x] = (unsigned char)g;
            }
        return 0;
    }
    treat[0] = 0;
    for (i = 0; i < k->nel; i++) {
        int j, own = -1, kind = -1, t;
        for (j = 0; j < p->nel; j++)
            if (p->elk[j] == k->elkind[i]) {
                if (p->eln[j] == k->elnum[i]) own = p->elt[j];
                else if (p->eln[j] == 0) kind = p->elt[j];
            }
        t = own >= 0 ? own : kind >= 0 ? kind : p->features;
        treat[i + 1] = (unsigned char)t;
        anyt |= t;
    }
    bshift = (p->brightness * (q[2] - q[0])) / 4;
    for (i = 0; i < 3; i++) st[i] = q[1] + (q[i] - q[1]) * p->contrast - bshift;
    /* the luminance the greys are cut from: the matter knob pulls the materials apart
       (each one's grain calmed, its mean moved to its target), the colour knob folds the
       saturation in */
    if (p->colour != 0 || (p->matter != 0 && k->nmat) || p->crisp != 0 || p->light != 0 || p->relight != 0
        || (p->unify != 0 && k->matV) || (p->trees && k->nmat) || p->blocks) {
        if (!(small = malloc(8u * n))) return -1;
        for (i = 0; i < n; i++) {
            double v = k->lum[k->idx[i]];
            int sd = k->marks[i] & 1 ? -1 : k->marks[i] & 2 ? 1 : 0;
            if (p->crisp != 0) v = v + p->crisp * (k->mode[k->idx[i]] - v);   /* the commonest sample */
            if (p->unify != 0 && k->matV && k->mat[i])       /* this view's material mean to its four views' */
                v = v + p->unify * (k->matM[k->mat[i] - 1] - k->matV[k->mat[i] - 1]);
            if (p->matter != 0 && k->nmat && k->mat[i]) {
                double M = k->matM[k->mat[i] - 1];
                v = M + (1 - p->matter / 2) * (v - M) + p->matter * (k->matT[k->mat[i] - 1] - M);
            }
            if (p->trees && k->nmat && k->mat[i] && k->grain[i] == 2) v = k->matT[k->mat[i] - 1];   /* a tree one grey */
            if (p->light != 0 && sd) v = v - ((p->light * sd) * (q[2] - q[0])) / 4;   /* + : left walls lit */
            if (p->colour != 0) v = v - ((p->colour * (k->sat[k->idx[i]] - k->med)) * (q[2] - q[0])) / 2;
            if (p->relight != 0 && p->relight_view >= 0) {   /* lit as the master view (look.master_tables) */
                int s = k->marks[i] & 16 ? 0 : k->marks[i] & 32 ? 1 : -1;
                if (s >= 0) {
                    const double *src = k->master + 101 * s, *dst = k->master + 101 * (2 * (1 + p->relight_view) + s);
                    if (src[0] >= 0 && dst[0] >= 0) v = v + p->relight * (lk_relit(v, src, dst) - v);
                }
            } else if (p->relight != 0 && k->facing[i])        /* towards the lit facings (look.relight_tables) */
                v = v + p->relight * (lk_relit(v, k->relight + 101 * k->facing[i], k->relight) - v);
            small[i] = v;
        }
    }
    if (p->blocks) {                    /* natural ground in blocks: the blur (look.blocks_blur) */
        if (!(reg = malloc(n))) { free(small); return -1; }
        for (i = 0; i < n; i++) reg[i] = lk_region(k, i);
        if (lk_blocks_blur(k, small, reg, p->blocks)) { free(small); free(reg); return -1; }
    }
#define LK_SMALL(i) (small ? small[i] : k->lum[k->idx[i]])
    /* the walls' own black threshold (the shadow knob), from all the canvas's walls */
    if (p->shadow != 0) {
        unsigned nw = 0, cnt = 0, j = 0;
        for (i = 0; i < n; i++) if (k->bits[i] & 2) { nw++; if (LK_SMALL(i) <= st[0]) cnt++; }
        if (nw) {
            double *wv = malloc(8u * nw), share, v;
            if (!wv) { free(small); free(reg); return -1; }
            for (i = 0; i < n; i++) if (k->bits[i] & 2) wv[j++] = LK_SMALL(i);
            qsort(wv, nw, 8, lk_cmp);
            share = ((double)cnt / nw) * 100;
            v = lookkit_percentile(wv, nw, fmin(100.0, fmax(0.0, share - 15 * p->shadow)));
            free(wv);
            shade[0] = v < st[1] - 1e-6 ? v : st[1] - 1e-6; shade[1] = st[1]; shade[2] = st[2];
            shaded = 1;
        }
    }
    if (p->blocks) {                    /* and the majority vote on the cut greys (look.blocks_majority) */
        signed char *cut = malloc(n);
        if (!cut || !(voted = malloc(n))) { free(cut); free(small); free(reg); return -1; }
        for (i = 0; i < n; i++) if (reg[i]) cut[i] = (signed char)lk_quant(LK_SMALL(i), shaded && (k->bits[i] & 2) ? shade : st);
        lk_blocks_majority(k, cut, reg, voted);
        free(cut);
    }
    for (y = 0; y < k->rows; y++)
        for (x = 0; x < W; x++) {
            unsigned j = (unsigned)(k->top + y) * W + x;
            int b = k->bits[j], g, rd = k->rimd[j] & 15;
            g = voted && reg[j] ? voted[j] : lk_quant(LK_SMALL(j), shaded && (b & 2) ? shade : st);
            if (b & 1) g = 0;
            if (b & 4) g = lk_quant(k->lum[k->idx[j]], q);
            if (!(b & 1)) g = lk_offset(k, p, j, g);
            if (p->seams && (k->marks[j] & 4) && (p->seams == 1 || (b & 4) || (p->seams == 3 && !((k->top + y + x) & 1)))
                && !(p->blocks && k->grain[j] == 1 && !(b & 4)))
                g = g + 1 > 3 ? 3 : g + 1;   /* a seam (2: the water's only, 3: and one other in two): one grey darker */
            if (anyt && k->elem[j]) {           /* a wall element: fill, or contour (its edge black) */
                int t = treat[k->elem[j]], kd = k->elkind[k->elem[j] - 1];
                if (t == 2) g = kd == 0 ? 3 : kd == 1 ? 2 : g <= 1 ? 3 : g;
                if (t == 1 && (k->marks[j] & 8)) g = 3;
                if (t == 3) g = g + 1 > 3 ? 3 : g + 1;          /* one grey darker */
                if (t == 4) g = g - 1 < 0 ? 0 : g - 1;          /* one grey lighter */
                if (t == 5) g = g <= 1 ? 0 : 3;                 /* contrast: to white or black */
            } else if (anyt && k->ring[j]) {    /* its ring white: contour, a filled window's frame */
                int t = treat[k->ring[j]], kd = k->elkind[k->ring[j] - 1];
                if (t == 1 || (t == 2 && kd == 1)) g = 0;
            }
            if (b & 128) g = p->under;          /* the underside one grey, black by default */
            if (ledges && (b & 8)) g = g >= lt ? 0 : 3;
            if (outline && (b & 32)) g = 0;           /* the decor's white silhouette */
            if (rim && rd > 0 && rd <= rim) g = 3;
            out[y * W + x] = (unsigned char)g;
        }
#undef LK_SMALL
    free(small); free(reg); free(voted);
    if (p->volumes && lk_volumes(k, out, p->volumes, ledges, p->fold >= 1 && p->fold <= 3 ? p->fold : 3)) return -1;
    if (p->edge && ledges)              /* the outer edge's line beside water too (look.render) */
        for (i = 0; i < (unsigned)k->rows * W; i++) {
            unsigned j = (unsigned)k->top * W + i;
            if (k->shore[j] && !(outline && (k->bits[j] & 32))) out[i] = k->shore[j] == 2 && p->under >= lt ? 0 : 3;
        }
    if (k->still)
        for (i = 0; i < (unsigned)k->rows * W; i++) {
            unsigned s = k->still[(unsigned)k->top * W + i];
            if (s) out[i] = s == 5 ? (out[i] < 2 ? 3 : 0) : s - 1;
        }
    return 0;
}

/* the grey (0..3) a pixel shows: a preview unit's when one stands there */
static int lookkit_pixel(const LookKit *k, const unsigned char *greys, int x, int y)
{
    int u = k->extra[(unsigned)(k->top + y) * k->W + x] >> 4;
    return u ? u - 1 : greys[y * k->W + x];
}

/* look.water_frame for one pixel: the grey g of the final picture at (x, y) on frame t (the
   TI's 30 fps) of the battle's water -- mode 0 none, 1 still, 2 rapid, 3 static, 4 falls,
   5 plain (the surface alone, no glint: decision fx_base off);
   tone 0 texture (the look's greys, the shipped water), 1 light grey, 2 dark grey (the
   surface one flat grey), 3 / 4 the scales: white / light grey, Lenalia's constant tile
   a light / dark grey scale (look.water_scale, lk_scales); white glints on every tone. draw_glints' 2-px dashes on
   even rows at even columns, phase ((x/2)+3(y/2))&7 (4..7 never), one every 8 frames (rapid 4, static 0)
   on the water tops (kit bit 4); falls pours WATERFALL.md's ropes on the falling faces (64) */
static int lookkit_wet(const LookKit *k, int x, int y, int mode)
{
    unsigned i = (unsigned)(k->top + y) * k->W + x;
    return (k->bits[i] & 4) && !(k->extra[i] >> 4) && !(mode == 4 && (k->bits[i] & 64));
}
static int lookkit_water(const LookKit *k, int g, int x, int y, int t, int mode, int tone)
{
    static const signed char wob[16] = { 0, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0, -1, -1, -1, -1, -1 };
    unsigned i = (unsigned)(k->top + y) * k->W + x;
    int cy = k->top + y, x0 = x & ~1, ph;
    if (mode < 1 || mode > 5 || (k->extra[i] >> 4)) return g;
    if (mode == 4 && (k->bits[i] & 64)) {
        int j = cy - (t >> 1) + 5 * (x >> 3), u;
        u = ((x + wob[((j % 16) + 16) % 16]) % 8 + 8) % 8;
        return u < 2 + (((j % 14) + 14) % 14 < 6) ? 0 : 1;
    }
    if (tone && lookkit_wet(k, x, y, mode))
        g = tone < 3 ? tone : (tone - 3) + (int)(lk_scales[cy % 12] >> (x % 24) & 1);   /* flat light / dark grey, or the scales */
    ph = mode == 3 ? 0 : (t >> (mode == 2 ? 2 : 3)) & 3;
    if (mode == 5 || (cy & 1) || x0 + 1 >= k->W || (((x0 >> 1) + 3 * (cy >> 1)) & 7) != ph
        || !lookkit_wet(k, x0, y, mode) || !lookkit_wet(k, x0 + 1, y, mode)) return g;
    return 0;                                              /* a glint: white on both tones */
}
#endif
