/* The Studio's effect film (fxfilm.h). The plan is games/fft/studio/fxprev.py's plan.txt:
       FXP1
       key K                     the route the state was made for
       state PATH                the battle, ready (relative to the data folder)
       desc ADDR SURF PAD        the descriptor in the archive (TI address), SURF_FX's offset, its room
       field NAME OFFSET         State's address (name "state") and its fields' offsets
       units N SIZE X Z FLAGS    the unit table: capacity, a unit's size, x, z, status_flags offsets
       grid NX NZ                the battle's tiles
       cat ID INDEX LAYER FALLS  the catalogue: its number, a glintless water effect (takes the glints off), a falls effect
       zone 1|2 HEX              the low / high zone's tile bits (surface_fx.effects_block)
       spot ID CELL...           a spot effect's tiles (z * NX + x)
       falls HEX                 the falls block (zone 4)
       settle N FIRST            game frames a window waits before its first picture; the first
                                 window FIRST (a turned view composes its scene over a few frames)
       view ROT W H              a kept view: the Studio picture's size
       reach ROT X0 Y0 X1 Y1     what the battle's camera reaches of it (cam_target follows a tile)
       wet HEX                   the water's tile bits (glints, water effects)
       win ROT AX AZ CX CY PX PY HEX  a window: the hidden unit's tile (the camera's anchor), the
                                 camera it settles on (State.camx/camy), its place in the picture,
                                 the tiles it shows (a film skips the windows its choice cannot draw in)
       unit ROT Y X0 LEN         a run of the picture's own units (left to the picture)
       idle LO HI HEX            the battle's idle loop (GrayWaitNSwitches) and its code: skipped
                                 to the next hardware update while filming (patches/0008)
   The block is effects_block's: n, zone bits, the low and high bits' offsets, 4 bytes an effect
   (number, zone, cells offset), then the bits, cells and falls block. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fxfilm.h"
#include "emu.h"
#include "session.h"

#define FX_CAT 160
#define FX_WIN 16
#define FX_SPOT 16
#define FX_RUNS 4096
#define STATUS_AIRBORNE 128              /* fft.c status_policy.h: a unit not drawn (vis) */

typedef struct { char id[8]; int idx, layer, falls; } FxCat;
typedef struct { char id[8]; int n; uint16_t cell[64]; } FxSpot;
typedef struct { int rot, ax, az, cx, cy, px, py; uint8_t *tiles; } FxWin;
typedef struct { int16_t rot, y, x0, len; } FxRun;

struct FxPlan {
    char key[64], state[160];
    uint32_t desc, surf, pad, st;
    int f_tick, f_camx, f_rot, f_dbg_zone, f_morph_mask, f_morph_t, f_unit;
    int ucap, usize, ux, uz, uflags;
    int nx, nz, settle, settle0;
    FxCat cat[FX_CAT]; int ncat;
    uint8_t *zone[3], *wet;
    FxSpot spot[FX_SPOT]; int nspot;
    uint8_t *falls; int nfalls;
    int vw[4], vh[4], reach[4][4];
    FxWin win[FX_WIN]; int nwin;
    FxRun *run; int nrun;
    uint32_t idle_lo, idle_hi; uint8_t *idle_code; int nidle;
};
extern unsigned ti3ds_idle_lo, ti3ds_idle_hi;   /* patches/0008 */

struct FxJob {
    const FxPlan *p;
    int rot, frames, w, h, wi, phase, k, err_set;
    int list[FX_WIN], nlist;
    uint8_t tick;
    uint64_t emulated;
    FxFilm *f;
    char err[96];
};

static int hexbytes(const char *s, uint8_t **out)
{
    int n = (int)strlen(s) / 2, i;
    uint8_t *b = malloc(n ? n : 1);
    for (i = 0; i < n; i++) { unsigned v; sscanf(s + 2 * i, "%2x", &v); b[i] = (uint8_t)v; }
    *out = b;
    return n;
}

/* the next line of text t (at *at) into line, 0 at the end */
static int next_line(const char *t, size_t len, size_t *at, char *line, size_t cap)
{
    size_t i = 0;
    if (*at >= len) return 0;
    while (*at < len && t[*at] != '\n') { if (i + 1 < cap) line[i++] = t[*at]; (*at)++; }
    if (*at < len) (*at)++;
    line[i] = 0;
    return 1;
}

FxPlan *fxfilm_plan_parse(const char *text, size_t len, char *err, size_t n)
{
    FxPlan *p;
    size_t at = 0;
    static char line[16384];
    p = calloc(1, sizeof *p);
    p->run = malloc(FX_RUNS * sizeof *p->run);
    p->settle = 8;
    p->f_tick = p->f_camx = p->f_rot = p->f_dbg_zone = p->f_morph_mask = p->f_morph_t = p->f_unit = -1;
    if (!next_line(text, len, &at, line, sizeof line) || strncmp(line, "FXP1", 4)) { snprintf(err, n, "not a plan"); goto bad; }
    while (next_line(text, len, &at, line, sizeof line)) {
        char w[16], a[64], b[64];
        int i, v[8];
        unsigned u[3];
        char *e = strpbrk(line, "\r\n");
        if (e) *e = 0;
        if (sscanf(line, "%15s", w) != 1) continue;
        if (!strcmp(w, "key")) sscanf(line, "key %63s", p->key);
        else if (!strcmp(w, "state")) sscanf(line, "state %159s", p->state);
        else if (!strcmp(w, "desc") && sscanf(line, "desc %u %u %u", &u[0], &u[1], &u[2]) == 3) { p->desc = u[0]; p->surf = u[1]; p->pad = u[2]; }
        else if (!strcmp(w, "field") && sscanf(line, "field %63s %d", a, &v[0]) == 2) {
            if (!strcmp(a, "state")) p->st = (uint32_t)v[0];
            else if (!strcmp(a, "tick")) p->f_tick = v[0];
            else if (!strcmp(a, "camx")) p->f_camx = v[0];
            else if (!strcmp(a, "rot")) p->f_rot = v[0];
            else if (!strcmp(a, "dbg_zone")) p->f_dbg_zone = v[0];
            else if (!strcmp(a, "morph_mask")) p->f_morph_mask = v[0];
            else if (!strcmp(a, "morph_t")) p->f_morph_t = v[0];
            else if (!strcmp(a, "unit")) p->f_unit = v[0];
        } else if (!strcmp(w, "units")) sscanf(line, "units %d %d %d %d %d", &p->ucap, &p->usize, &p->ux, &p->uz, &p->uflags);
        else if (!strcmp(w, "grid")) sscanf(line, "grid %d %d", &p->nx, &p->nz);
        else if (!strcmp(w, "settle")) { p->settle0 = 0; sscanf(line, "settle %d %d", &p->settle, &p->settle0); }
        else if (!strcmp(w, "cat") && p->ncat < FX_CAT && sscanf(line, "cat %7s %d %d %d", a, &v[0], &v[1], &v[2]) == 4) {
            FxCat *c = &p->cat[p->ncat++];
            snprintf(c->id, sizeof c->id, "%.7s", a); c->idx = v[0]; c->layer = v[1]; c->falls = v[2];
        } else if (!strcmp(w, "zone") && sscanf(line, "zone %d %63s", &v[0], a) >= 1 && v[0] >= 1 && v[0] <= 2) {
            free(p->zone[v[0]]); hexbytes(line + 7, &p->zone[v[0]]);
        } else if (!strcmp(w, "spot") && p->nspot < FX_SPOT && sscanf(line, "spot %7s", a) == 1) {
            FxSpot *s = &p->spot[p->nspot++];
            char *t = line + 5 + strlen(a);
            int c, used;
            snprintf(s->id, sizeof s->id, "%.7s", a);
            while (s->n < 64 && sscanf(t, "%d%n", &c, &used) == 1) { s->cell[s->n++] = (uint16_t)c; t += used; }
        } else if (!strcmp(w, "falls")) { free(p->falls); p->nfalls = hexbytes(line + 6, &p->falls); }
        else if (!strcmp(w, "view") && sscanf(line, "view %d %d %d", &v[0], &v[1], &v[2]) == 3 && v[0] >= 0 && v[0] < 4) {
            p->vw[v[0]] = (v[1] + 3) & ~3; p->vh[v[0]] = v[2];
        } else if (!strcmp(w, "reach") && sscanf(line, "reach %d %d %d %d %d", &v[0], &v[1], &v[2], &v[3], &v[4]) == 5
                   && v[0] >= 0 && v[0] < 4) {
            memcpy(p->reach[v[0]], v + 1, sizeof p->reach[0]);
        } else if (!strcmp(w, "wet")) { free(p->wet); hexbytes(line + 4, &p->wet); }
        else if (!strcmp(w, "win") && p->nwin < FX_WIN
                   && sscanf(line, "win %d %d %d %d %d %d %d %n", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &i) == 7) {
            FxWin *x = &p->win[p->nwin++];
            x->rot = v[0]; x->ax = v[1]; x->az = v[2]; x->cx = v[3]; x->cy = v[4]; x->px = v[5]; x->py = v[6];
            if (line[i]) hexbytes(line + i, &x->tiles);
        } else if (!strcmp(w, "idle") && sscanf(line, "idle %u %u %63s", &u[0], &u[1], a) >= 2) {
            p->idle_lo = u[0]; p->idle_hi = u[1];
            free(p->idle_code); p->nidle = hexbytes(a, &p->idle_code);
        } else if (!strcmp(w, "unit") && p->nrun < FX_RUNS && sscanf(line, "unit %d %d %d %d", &v[0], &v[1], &v[2], &v[3]) == 4) {
            FxRun *r = &p->run[p->nrun++];
            r->rot = (int16_t)v[0]; r->y = (int16_t)v[1]; r->x0 = (int16_t)v[2]; r->len = (int16_t)v[3];
        }
        (void)b; (void)i;
    }
    if (!p->desc || !p->st || p->f_tick < 0 || p->f_camx < 0 || p->f_rot < 0 || p->f_dbg_zone < 0 || p->f_morph_mask < 0
        || p->f_morph_t < 0 || p->f_unit < 0 || !p->usize || !p->nx || !p->nwin) {
        snprintf(err, n, "incomplete plan");
        fxfilm_plan_free(p);
        return NULL;
    }
    return p;
bad:
    fxfilm_plan_free(p);
    return NULL;
}

FxPlan *fxfilm_plan_load(const char *path, char *err, size_t n)
{
    FILE *f = fopen(path, "rb");
    FxPlan *p;
    char *t;
    long len;
    if (!f) { snprintf(err, n, "no plan %s", path); return NULL; }
    fseek(f, 0, SEEK_END); len = ftell(f); fseek(f, 0, SEEK_SET);
    t = malloc(len > 0 ? (size_t)len : 1);
    len = t ? (long)fread(t, 1, (size_t)len, f) : 0;
    fclose(f);
    p = t ? fxfilm_plan_parse(t, (size_t)len, err, n) : NULL;
    free(t);
    return p;
}

void fxfilm_plan_free(FxPlan *p)
{
    int i;
    if (!p) return;
    for (i = 0; i < 3; i++) free(p->zone[i]);
    for (i = 0; i < p->nwin; i++) free(p->win[i].tiles);
    free(p->wet);
    free(p->falls); free(p->run); free(p->idle_code); free(p);
}

const char *fxfilm_plan_key(const FxPlan *p) { return p->key; }
const char *fxfilm_plan_state(const FxPlan *p) { return p->state; }

int fxfilm_plan_view(const FxPlan *p, int rot, int *w, int *h)
{
    if (rot < 0 || rot > 3 || !p->vw[rot]) return 0;
    *w = p->vw[rot]; *h = p->vh[rot];
    return 1;
}

static const FxCat *cat_of(const FxPlan *p, const char *id)
{
    int i;
    for (i = 0; i < p->ncat; i++) if (!strcmp(p->cat[i].id, id)) return &p->cat[i];
    return NULL;
}

/* ---- the block (tools/surface_fx.py effects_block, no pool) ---- */
typedef struct { int idx, zone; const FxSpot *cells; } FxPick;

size_t fxfilm_block(const FxPlan *p, const char *water, const char *weather, uint8_t *out, size_t cap,
                    char *err, size_t n)
{
    FxPick pk[32];
    int np = 0, glints = 0, layer = 0, zones = 0, i, falls_at = -1, zb = (p->nx * p->nz + 7) / 8;
    size_t head, at;
    char buf[512], *t, *save;
    /* the water, then the weather, in the caller's order (fxprev.block's, the engine draws in it) */
    snprintf(buf, sizeof buf, "%s", water ? water : "");
    for (t = strtok_r(buf, ",", &save); t; t = strtok_r(NULL, ",", &save)) {
        const FxCat *c;
        if (!strcmp(t, "base")) { glints = 1; continue; }
        if (!(c = cat_of(p, t))) { snprintf(err, n, "unknown effect %s", t); return 0; }
        if (np < 32) { pk[np].idx = c->idx; pk[np].zone = c->falls ? 4 : 0; pk[np].cells = NULL; np++; }
        layer |= c->layer;
    }
    if (!glints && !layer) {             /* no glints: 4, a glintless baked bottom drawing nothing, takes them (surf_dark) */
        const FxCat *c = cat_of(p, "4");
        if (c && np < 32) { pk[np].idx = c->idx; pk[np].zone = 0; pk[np].cells = NULL; np++; }
    }
    snprintf(buf, sizeof buf, "%s", weather ? weather : "");
    for (t = strtok_r(buf, ",", &save); t; t = strtok_r(NULL, ",", &save)) {
        char *z = strchr(t, ':');
        const FxCat *c;
        const FxSpot *s = NULL;
        if (z) *z++ = 0;
        if (!(c = cat_of(p, t))) { snprintf(err, n, "unknown effect %s", t); return 0; }
        for (i = 0; i < p->nspot; i++) if (!strcmp(p->spot[i].id, t)) s = &p->spot[i];
        if (np >= 32) continue;
        pk[np].idx = c->idx; pk[np].cells = s;
        pk[np].zone = s ? 3 : z && !strcmp(z, "low") ? 1 : z && !strcmp(z, "high") ? 2 : 0;
        np++;
    }
    if (cap < 8) { snprintf(err, n, "no room"); return 0; }
    memset(out, 0, cap < 8 ? cap : 8);
    if (!np) return 4;                   /* n 0: the battle draws its glints alone */
    for (i = 0; i < np; i++) if (pk[i].zone == 1 || pk[i].zone == 2) zones |= pk[i].zone == 1 ? 1 : 2;
    head = 6 + 4 * (size_t)np;
    at = head;
    if (at > cap) goto full;
    memset(out, 0, head);
    out[0] = (uint8_t)np;
    for (i = 1; i <= 2; i++) {
        if (!(zones & i)) continue;
        if (!p->zone[i] || at + zb + 1 > cap) { snprintf(err, n, "no zone %d bits", i); return 0; }
        out[1] |= (uint8_t)i;
        out[i == 1 ? 2 : 4] = (uint8_t)(at >> 8); out[i == 1 ? 3 : 5] = (uint8_t)at;
        memcpy(out + at, p->zone[i], zb); at += zb;
        if (at & 1) out[at++] = 0;
    }
    for (i = 0; i < np; i++) {
        size_t off = 0;
        if (pk[i].cells) {
            int k;
            off = at;
            if (at + 2 + 2 * (size_t)pk[i].cells->n > cap) goto full;
            out[at++] = (uint8_t)pk[i].cells->n; out[at++] = 0;
            for (k = 0; k < pk[i].cells->n; k++) { out[at++] = (uint8_t)(pk[i].cells->cell[k] >> 8); out[at++] = (uint8_t)pk[i].cells->cell[k]; }
        } else if (pk[i].zone == 4) {
            if (falls_at < 0) {
                if (at & 1) { if (at + 1 > cap) goto full; out[at++] = 0; }
                falls_at = p->nfalls ? (int)at : 0;
                if (at + p->nfalls > cap) goto full;
                memcpy(out + at, p->falls, p->nfalls); at += p->nfalls;
            }
            off = (size_t)falls_at;
        }
        out[6 + 4 * i] = (uint8_t)pk[i].idx; out[7 + 4 * i] = (uint8_t)pk[i].zone;
        out[8 + 4 * i] = (uint8_t)(off >> 8); out[9 + 4 * i] = (uint8_t)off;
    }
    if (at + 4 > cap) goto full;
    memset(out + at, 0, 4);
    return at + 4;
full:
    snprintf(err, n, "block over %u bytes", (unsigned)cap);
    return 0;
}

/* ---- the film ---- */
enum { PH_WIN, PH_SETTLE, PH_SHOOT, PH_DONE };
static int film_steps(FxJob *j, int budget);

static void put8(uint32_t a, uint8_t v) { emu_write_ram(a, &v, 1); }
static void put16(uint32_t a, int v) { uint8_t b[2] = { (uint8_t)(v >> 8), (uint8_t)v }; emu_write_ram(a, b, 2); }
static uint8_t get8(uint32_t a) { uint8_t v = 0; emu_read(a, &v, 1); return v; }

static void one_frame(void)
{
    int s = session_speed();
    session_set_speed(1);
    session_frame();
    session_set_speed(s);
}

static int fail(FxJob *j, const char *why)
{
    snprintf(j->err, sizeof j->err, "%s", why);
    j->err_set = 1;
    return -1;
}

FxJob *fxfilm_start(const FxPlan *p, int rot, const char *water, const char *weather, int frames,
                    char *err, size_t n)
{
    static uint8_t blk[16384];
    FxJob *j;
    size_t len;
    int w, h, i;
    if (!fxfilm_plan_view(p, rot, &w, &h)) { snprintf(err, n, "view %d not kept", rot); return NULL; }
    if (!(len = fxfilm_block(p, water, weather, blk, sizeof blk, err, n))) return NULL;
    if (len > p->pad) { snprintf(err, n, "block of %u bytes, room for %u", (unsigned)len, (unsigned)p->pad); return NULL; }
    j = calloc(1, sizeof *j);
    j->p = p; j->rot = rot; j->frames = frames > 0 ? frames : 60; j->w = w; j->h = h;
    {   /* the tiles this choice can draw on: a window showing none is not filmed */
        int nt = p->nx * p->nz, all = 0, c, k;
        uint8_t *need = calloc(1, (size_t)(nt + 7) / 8);
        char buf[512], *t, *save;
        if (p->wet) for (k = 0; k < (nt + 7) / 8; k++) need[k] |= p->wet[k];   /* water, glints */
        snprintf(buf, sizeof buf, "%s", water ? water : "");
        for (t = strtok_r(buf, ",", &save); t; t = strtok_r(NULL, ",", &save)) {
            const FxCat *c2 = cat_of(p, t);
            if (c2 && c2->falls) all = 1;
        }
        snprintf(buf, sizeof buf, "%s", weather ? weather : "");
        for (t = strtok_r(buf, ",", &save); t; t = strtok_r(NULL, ",", &save)) {
            char *z = strchr(t, ':');
            const uint8_t *bits = NULL;
            int spot = 0;
            if (z) *z++ = 0;
            for (k = 0; k < p->nspot; k++)
                if (!strcmp(p->spot[k].id, t)) {
                    spot = 1;
                    for (c = 0; c < p->spot[k].n; c++)
                        if (p->spot[k].cell[c] < nt) need[p->spot[k].cell[c] >> 3] |= (uint8_t)(0x80 >> (p->spot[k].cell[c] & 7));
                }
            if (spot) continue;
            bits = z && !strcmp(z, "low") ? p->zone[1] : z && !strcmp(z, "high") ? p->zone[2] : NULL;
            if (!bits) { all = 1; continue; }
            for (k = 0; k < (nt + 7) / 8; k++) need[k] |= bits[k];
        }
        for (i = 0; i < p->nwin; i++) {
            const FxWin *x = &p->win[i];
            int hit = all || !x->tiles;
            if (x->rot != rot) continue;
            for (k = 0; !hit && k < (nt + 7) / 8; k++) hit = (x->tiles[k] & need[k]) != 0;
            if (hit) j->list[j->nlist++] = i;
        }
        free(need);
    }
    j->f = calloc(1, sizeof *j->f);
    j->f->w = w; j->f->h = h; j->f->n = j->frames;
    j->f->rx0 = 0; j->f->ry0 = 0; j->f->rx1 = w; j->f->ry1 = h;      /* no reach line: all of it */
    if (p->reach[rot][2] > p->reach[rot][0]) {
        j->f->rx0 = p->reach[rot][0]; j->f->ry0 = p->reach[rot][1];
        j->f->rx1 = p->reach[rot][2]; j->f->ry1 = p->reach[rot][3];
    }
    j->f->fr = calloc((size_t)j->frames, (size_t)w * h / 4);
    j->f->cov = calloc(1, ((size_t)w * h + 7) / 8);
    if (!j->f->fr || !j->f->cov) {
        snprintf(err, n, "no memory for the film");
        fxfilm_abort(j);
        return NULL;
    }
    /* the choice into the archive's descriptor, the layer keyed again (surface_door.inc), the view */
    emu_write_ram(p->desc + p->surf, blk, (uint32_t)len);
    put8(p->st + p->f_dbg_zone, get8(p->st + p->f_dbg_zone) ^ 1);
    put8(p->st + p->f_rot, (uint8_t)rot);
    session_note_jump("the Studio's effect film");
    j->phase = j->nlist ? PH_WIN : PH_DONE;  /* nothing to draw: the picture alone */
    return j;
}

/* run until State.tick changes (a game frame), the KO pause held: 0, or -1 when it never does */
static int game_frame(FxJob *j, int *budget)
{
    const FxPlan *p = j->p;
    int k;
    for (k = 0; k < 120; k++) {
        if (*budget <= 0) return 1;      /* (not yet: the caller comes back) */
        one_frame(); j->emulated++; (*budget)--;
        if (get8(p->st + p->f_tick) != j->tick) {
            j->tick = get8(p->st + p->f_tick);
            put8(p->st + p->f_morph_t, 0);
            return 0;
        }
    }
    return -1;
}

/* the strip over the pause that says who turns into a crystal (menu_help.inc loot_draw): never filmed, the
   window behind or the Studio's picture shows there */
#define LOOT_STRIP 11
static void shoot(FxJob *j)
{
    static uint8_t lcd[EMU_LCD_W * EMU_LCD_H];
    const FxWin *x = &j->p->win[j->list[j->wi]];
    FxFilm *f = j->f;
    uint8_t *d = f->fr + (size_t)j->k * f->w * f->h / 4;
    int levels, u, v;
    emu_lcd(lcd, &levels);
    if (levels < 1) levels = 1;
    for (v = LOOT_STRIP; v < EMU_LCD_H; v++) {
        int y = x->py + v;
        if (y < 0 || y >= f->h) continue;
        for (u = 0; u < EMU_LCD_W; u++) {
            int px = x->px + u, c, i;
            if (px < 0 || px >= f->w) continue;
            c = lcd[v * EMU_LCD_W + u] * 3 / levels;
            i = y * f->w + px;
            d[i >> 2] = (uint8_t)((d[i >> 2] & ~(3 << (6 - 2 * (i & 3)))) | c << (6 - 2 * (i & 3)));
            if (!j->k) f->cov[i >> 3] |= (uint8_t)(0x80 >> (i & 7));
        }
    }
}

/* the plan's idle loop, when its code is where the plan says */
static void idle_on(const FxPlan *p)
{
    uint8_t b[64];
    if (!p->idle_hi || p->nidle <= 0 || p->nidle > (int)sizeof b || emu_read(p->idle_lo, b, (uint32_t)p->nidle)
        || memcmp(b, p->idle_code, (size_t)p->nidle)) return;
    ti3ds_idle_lo = p->idle_lo; ti3ds_idle_hi = p->idle_hi;
}

int fxfilm_step(FxJob *j, int budget)
{
    int r = film_steps(j, budget);
    ti3ds_idle_lo = ti3ds_idle_hi = 0;
    return r;
}

static int film_steps(FxJob *j, int budget)
{
    const FxPlan *p = j->p;
    if (j->err_set) return -1;
    idle_on(p);
    while (budget > 0 && j->phase != PH_DONE) {
        int r;
        if (j->phase == PH_WIN) {        /* the hidden anchor on its tile, the camera already there */
            const FxWin *x = &p->win[j->list[j->wi]];
            uint32_t u = p->st + p->f_unit;
            put8(u + p->ux, (uint8_t)x->ax); put8(u + p->uz, (uint8_t)x->az);
            put8(u + p->uflags, (uint8_t)(get8(u + p->uflags) | STATUS_AIRBORNE));
            put16(p->st + p->f_morph_mask, 1); put8(p->st + p->f_morph_t, 0);
            put16(p->st + p->f_camx, x->cx); put16(p->st + p->f_camx + 2, x->cy);
            int wait = j->wi || p->settle0 < p->settle ? p->settle : p->settle0;
            put8(p->st + p->f_tick, (uint8_t)(256 - wait));        /* every window's film from tick 0: */
            j->tick = (uint8_t)(256 - wait);                       /* the same phase at the seams */
            j->phase = PH_SETTLE; j->k = 0;
            continue;
        }
        if ((r = game_frame(j, &budget)) < 0) return fail(j, "the battle stalled (no game frame)");
        if (r) break;
        if (j->phase == PH_SETTLE) {
            if (j->tick == 0) { j->phase = PH_SHOOT; j->k = 0; }
            continue;
        }
        shoot(j);
        if (++j->k >= j->frames) {
            if (++j->wi >= j->nlist) j->phase = PH_DONE;
            else j->phase = PH_WIN;
        }
    }
    if (j->phase != PH_DONE) return 0;
    {   /* the Studio's own units: the picture's pixels */
        int i;
        FxFilm *f = j->f;
        for (i = 0; i < p->nrun; i++) {
            const FxRun *r = &p->run[i];
            int x;
            if (r->rot != j->rot || r->y < 0 || r->y >= f->h) continue;
            for (x = r->x0; x < r->x0 + r->len; x++)
                if (x >= 0 && x < f->w) f->cov[(r->y * f->w + x) >> 3] &= (uint8_t)~(0x80 >> ((r->y * f->w + x) & 7));
        }
    }
    return 1;
}

int fxfilm_progress(const FxJob *j)
{
    int per = j->p->settle + j->frames, done = j->wi * per + (j->phase == PH_SHOOT ? j->p->settle : 0) + j->k;
    return j->phase == PH_DONE || !j->nlist ? 100 : 100 * done / (per * j->nlist);
}

const char *fxfilm_error(const FxJob *j) { return j->err; }
uint64_t fxfilm_emulated(const FxJob *j) { return j->emulated; }

FxFilm *fxfilm_take(FxJob *j)
{
    FxFilm *f;
    if (j->phase != PH_DONE) return NULL;
    f = j->f; j->f = NULL;
    free(j);
    return f;
}

void fxfilm_abort(FxJob *j)
{
    if (!j) return;
    fxfilm_free(j->f);
    free(j);
}

void fxfilm_free(FxFilm *f)
{
    if (!f) return;
    free(f->fr); free(f->cov); free(f);
}
