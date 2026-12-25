/* The FFT Effects Studio on the 3DS (games/fft/studio/EFFECT_STUDIO.md, user 2026-12-19:
   "un ripper d'effets, surtout utilisable sur la 3DS"): its own sub-menu "Studio effets",
   beside the map Studio's. Included by host_3ds.c after studio_3ds.inc (its toolkit, the
   FXA1 decoder st_fx_decode and the TI's greys st_c565).

   The PC pushes (`fft-effects push-3ds`, fxstudio.push_3ds) into studio/efx/:
     list.txt     one asset a line, TAB-separated: id, tier, category, name, size, kind,
                  filmed (1/0), the abilities it plays, the assets it may share a bank with, note,
                  its measured group (E2: "~ representative (score)" or "représentant de N"),
                  the verdict (E3: "garder", "partager E019", " +" Claude's proposal, "-"), open notes,
                  the jobs that hold it, monster technique (1/0), what its bank could also play
     ID.fxc       the PS1 original in a real battle (FXC1: u16 w, h, frames, ms, colours, the
                  RGB565 palette, then per frame u32 bytes of palette indices XOR'd with the
                  frame before and run-length coded as FXA1)
     ID.fxa       the TI engine's battle frame with the bank staged (FXA1, 160x100, four greys)
     ID.txt       the film's figures: name, variant, bytes, images, TI fps, PS1 s, TI s, args,
                  why there is no TI film (empty if there is one), the three nearest effects
                  (no ID.fxa: a native program or a failed export; the PS1 side plays alone);
                  then (E3-E4) the verdict, the last note and its answer, what this bank could
                  also play, the 68000's peak, the effect to share with ("EID|name")
   The console cannot run the PS1 side (no PS1 emulator here): the PC films it and the
   console plays both films on one clock, x1 (each side by its own rate, the shorter one
   holding its last picture), or slowed four times (Y).

   List page (bottom): the assets by tier, d-pad / touch to choose. The chosen asset's PS1
   film plays on the top screen at once (loaded once the cursor rests 0.25 s), its TI film
   beside it at x1 (the centre 144 of its 160 columns: the PS1 takes 256 of the 400); A, or a
   tap on the row's ▶, opens the TI detail (user 2026-12-20). B leaves. Player: PS1 on the top screen (1:1) beside the figures, TI below (x2);
   L/R or d-pad left/right the previous/next filmed asset, A replays, Y slow motion,
   B back to the list, X the decision panel (E3): keep, share with the measured group's
   representative, drop, take Claude's proposal, write a note. Each choice is one JSON file
   in studio/efx/out/ that the PC applies as the user's (`fft-effects sync`, fxtds.py). */

#define EFX_MAX 128
#define EFX_DIR ROOT "/studio/efx"
typedef struct { char id[24], tier, cat[28], name[40], size[12], kind[16], film, plays[96], reuse[80], note[64], group[64], verdict[40], jobs[100], covers[100], light; int open, monster; } EfxRow;   /* light: g o r, '-' not filmed */
typedef struct { int w, h, n, ms, ncol; u16 pal[256]; u8 *fr; } EfxClip;   /* fr: n frames of w*h indices */

static EfxRow efx_rows[EFX_MAX];
static int efx_n, efx_sel, efx_top, efx_page;            /* page 0 the list, 1 the player */
static EfxClip efx_ps;
static StFxAnim efx_ti;
#define EFX_FIGS 17
static char efx_ai[320];                                  /* ID.txt line 18: Claude's look, "state|summary|words" */
static char efx_ask[16];                                  /* line 19: the last « 3 variantes » request: pending, working, done */
static char efx_fig[EFX_FIGS][96];                       /* ID.txt; [15] the ids most like it, [16] the variants */
/* the variants (point 7: Claude's renders, or the user's), ID.txt's line 17 "name|l|bytes|fps;...",
   their films ID~NAME.fxa; the decision panel's ◀▶ shows one in place of the filmed bank */
#define EFX_VARS 4
typedef struct { char name[28], light, bytes[10], fps[8], cyc[10]; } EfxVar;   /* cyc: the 68000's peak, '' not measured yet */
static EfxVar efx_vars[EFX_VARS];
static int efx_nvar, efx_var;                            /* efx_var 0: the effect's own film */
static const char *efx_out_variant;                      /* the next efx_out's "variant" member */
/* the kept images (point c): ID.img, the bank's images and, a filmed frame, the image it
   shows; the decision's « Images gardées » drops some, the effect replays without them */
#define EFX_IMG_MAX 64
static int efx_img_n, efx_img_ticks, efx_img_archive, efx_img_nf, efx_img_loaded = -1;
static int efx_img_raw[EFX_IMG_MAX], efx_img_src[EFX_IMG_MAX], efx_img_rep[EFX_IMG_MAX];
static short *efx_img_map, *efx_img_wash;                /* a filmed frame: the image shown, the wash's tick */
static char efx_img_keep[EFX_IMG_MAX];
static int efx_img_page, efx_img_sel, efx_img_top;
/* the layers (point a): ID.lay, one emitter a layer (ID_L<n>.fxa, levels 0 none, 1 light,
   2 white, cropped at lay_x, lay_y of the TI's 160x100); the ticked ones composited live */
#define EFX_LAY_MAX 24
typedef struct { char name[8], title[64], tick; StFxAnim a; } EfxLay;
static EfxLay efx_lays[EFX_LAY_MAX];
static int efx_lay_n, efx_lay_frames, efx_lay_ticks, efx_lay_archive, efx_lay_raw, efx_lay_parts, efx_lay_cap;
static int efx_lay_x, efx_lay_y, efx_lay_calib = 1000, efx_lay_loaded = -1, efx_lay_page, efx_lay_sel, efx_lay_top;
static int efx_lay_bytes, efx_lay_fps10, efx_lay_imgs;    /* the ticked set's estimate */
static char efx_lay_light;
static int efx_tone_page, efx_tone_sel, efx_tone[2];      /* the tone (point b): light, contrast, -3..3 */
static unsigned long long efx_held;                       /* while a report is open: the clock's time, frozen */
static int efx_frozen;

static u8 efx_lay_buf[100][160];                          /* a composite: 0 none, 1 light, 2 white, 3 rim */
/* the layer combinations the PC filmed ahead (effects of at most six layers): ID.cmb, a line
   "mask bytes fps" each, mask bit i = the i-th layer of ID.lay; their films ID_K<mask hex>.fxa.
   The ticked set's, when there is one, plays at once instead of the approximate composite. */
#define EFX_CMB_MAX 64
static struct { int mask, bytes, fps10; } efx_cmbs[EFX_CMB_MAX];
static int efx_cmb_n, efx_cmb_mask = -1, efx_cmb_i = -1;
static StFxAnim efx_cmb;
static int efx_lay_done;   /* the PC's exact film of the ticked set came back: shown with its figures */
static int efx_loaded = -1, efx_slow, efx_dirty_top = 1, efx_menu, efx_msel, efx_sent, efx_pick;   /* efx_pick: the share picker over the decision */
static unsigned long long efx_t0;
static int efx_last_ps = -1, efx_last_ti = -1, efx_prev_speed = 1;
static unsigned long long efx_sel_t;                     /* when the cursor last moved (autoplay) */
#define EFX_PS_W 256                                     /* list page: the PS1 film's columns, the TI beside */
#define EFX_THUMB_X EFX_PS_W
#define EFX_THUMB_W (TOP_W - EFX_PS_W)   /* the calculator pauses meanwhile, as in the map Studio */
static const char *const EFX_TIERS[5] = { "Livré", "Nominal", "Secondaire", "Optionnel", "Oublié" };
#define EFX_TIER(r) EFX_TIERS[(r)->tier >= 0 && (r)->tier < 5 ? (r)->tier : 0]
#define EFX_ROW_H 19
#define EFX_LIST_Y 30
#define EFX_ROWS 10

static void efx_field(char **p, char *dst, size_t cap)
{
    size_t k = 0;
    while (**p && **p != '\t' && **p != '\n') { if (k + 1 < cap) dst[k++] = **p; (*p)++; }
    dst[k] = 0;
    if (**p == '\t') (*p)++;
}

static int efx_read_list(void)
{
    u32 n;
    char *b = (char *)slurp(EFX_DIR "/list.txt", &n), *p, *end, tier[4], film[4], opn[8];
    efx_n = 0;
    if (!b) return 0;
    for (p = b, end = b + n; p < end && efx_n < EFX_MAX;) {
        EfxRow *r = &efx_rows[efx_n];
        char *line = p;
        while (p < end && *p != '\n') p++;
        if (p < end) *p++ = 0;
        if (!*line) continue;
        efx_field(&line, r->id, sizeof r->id); efx_field(&line, tier, sizeof tier);
        efx_field(&line, r->cat, sizeof r->cat); efx_field(&line, r->name, sizeof r->name);
        efx_field(&line, r->size, sizeof r->size); efx_field(&line, r->kind, sizeof r->kind);
        efx_field(&line, film, sizeof film); efx_field(&line, r->plays, sizeof r->plays);
        efx_field(&line, r->reuse, sizeof r->reuse); efx_field(&line, r->note, sizeof r->note);
        efx_field(&line, r->group, sizeof r->group); efx_field(&line, r->verdict, sizeof r->verdict);
        efx_field(&line, opn, sizeof opn); r->open = atoi(opn);
        efx_field(&line, r->jobs, sizeof r->jobs); efx_field(&line, opn, sizeof opn); r->monster = opn[0] == '1';
        efx_field(&line, r->covers, sizeof r->covers);
        efx_field(&line, opn, sizeof opn); r->light = opn[0] ? opn[0] : '-';
        r->tier = (char)(tier[0] - '0'); r->film = film[0] == '1';
        efx_n++;
    }
    free(b);
    return efx_n;
}

static void efx_clip_free(EfxClip *c) { free(c->fr); c->fr = NULL; c->n = 0; }

static int efx_clip_decode(EfxClip *c, const u8 *b, u32 n)
{
    u32 i, fs, k;
    if (n < 14 || memcmp(b, "FXC1", 4)) return 0;
    c->w = b[4] | b[5] << 8; c->h = b[6] | b[7] << 8; c->n = b[8] | b[9] << 8;
    c->ms = b[10] | b[11] << 8; c->ncol = b[12] | b[13] << 8;
    if (c->w <= 0 || c->w > TOP_W || c->h <= 0 || c->h > SCR_H || c->n <= 0 || c->n > 600 || c->ncol > 256 || c->ms < 10) return 0;
    if (14u + 2u * c->ncol > n) return 0;
    for (k = 0; k < (u32)c->ncol; k++) c->pal[k] = (u16)(b[14 + 2 * k] | b[15 + 2 * k] << 8);
    fs = (u32)c->w * c->h;
    if (!(c->fr = malloc((size_t)c->n * fs))) return 0;
    i = 14 + 2 * c->ncol;
    for (k = 0; k < (u32)c->n; k++) {
        u8 *d = c->fr + (size_t)k * fs;
        u32 len, o = 0, j, e;
        if (i + 4 > n) goto bad;
        len = b[i] | b[i + 1] << 8 | b[i + 2] << 16 | (u32)b[i + 3] << 24;
        i += 4; e = i + len;
        if (e > n) goto bad;
        for (j = i; j < e && o < fs;) {
            u32 cc = b[j++], m;
            if (cc < 128) { m = cc + 1; if (j + m > e || o + m > fs) goto bad; memcpy(d + o, b + j, m); j += m; }
            else { m = cc - 126; if (o + m > fs) goto bad; memset(d + o, 0, m); }
            o += m;
        }
        if (o != fs) goto bad;
        if (k) for (o = 0; o < fs; o++) d[o] ^= (d - fs)[o];
        i = e;
    }
    return 1;
bad:
    efx_clip_free(c);
    return 0;
}

/* the films of row i into memory; 1 when both decoded */
static char efx_vline[400];                      /* ID.txt line 17, the variants: 4 x ~45 chars with the cycles */
static char *efx_gets(char *d, int n, FILE *f)   /* one whole line, cut to n: a long one never spills on the next */
{
    int c;
    if (!fgets(d, n, f)) return NULL;
    if (!strchr(d, '\n')) while ((c = getc(f)) != EOF && c != '\n') {}
    d[strcspn(d, "\n")] = 0;
    return d;
}

static int efx_load(int i)
{
    char path[120];
    u8 *b;
    u32 n;
    FILE *f;
    int k;
    if (efx_loaded == i) return efx_ps.fr != NULL;
    efx_clip_free(&efx_ps);
    free(efx_ti.fr); memset(&efx_ti, 0, sizeof efx_ti);
    memset(efx_fig, 0, sizeof efx_fig); efx_vline[0] = 0;
    efx_ai[0] = efx_ask[0] = 0;                  /* no ID.txt: no look, not the last effect's */
    efx_loaded = i;
    snprintf(path, sizeof path, EFX_DIR "/%s.fxc", efx_rows[i].id);
    if ((b = slurp(path, &n))) { efx_clip_decode(&efx_ps, b, n); free(b); }
    snprintf(path, sizeof path, EFX_DIR "/%s.fxa", efx_rows[i].id);
    if ((b = slurp(path, &n))) { if (!st_fx_decode(&efx_ti, b, n, 0)) efx_ti.fr = NULL; free(b); }
    snprintf(path, sizeof path, EFX_DIR "/%s.txt", efx_rows[i].id);
    if ((f = fopen(path, "r"))) {
        for (k = 0; k < EFX_FIGS && efx_gets(k == 16 ? efx_vline : efx_fig[k], k == 16 ? (int)sizeof efx_vline
                                                                                   : (int)sizeof efx_fig[k], f); k++) {}
        if (k == EFX_FIGS && efx_gets(efx_ai, sizeof efx_ai, f)) efx_gets(efx_ask, sizeof efx_ask, f);
        fclose(f);
    }
    efx_t0 = osGetTime(); efx_last_ps = efx_last_ti = -1;
    {                                            /* line 17: the variants */
        char *p = efx_vline;
        efx_nvar = efx_var = 0;
        while (*p && efx_nvar < EFX_VARS) {
            EfxVar *v = &efx_vars[efx_nvar];
            char *end = strchr(p, ';'), *f[5] = { 0 };
            int j = 0;
            if (end) *end = 0;
            f[0] = p;
            for (j = 1; j < 5 && (f[j] = strchr(f[j - 1], '|')); j++) *f[j]++ = 0;
            if (j >= 4) {                                /* name|light|bytes|fps[|peak cycles] */
                snprintf(v->name, sizeof v->name, "%s", f[0]); v->light = f[1][0] ? f[1][0] : '-';
                snprintf(v->bytes, sizeof v->bytes, "%s", f[2]); snprintf(v->fps, sizeof v->fps, "%s", f[3]);
                snprintf(v->cyc, sizeof v->cyc, "%s", j == 5 ? f[4] : "");
                efx_nvar++;
            }
            if (!end) break;
            p = end + 1;
        }
    }
    return efx_ps.fr != NULL;
}

/* the TI film shown: 0 the effect's own (ID.fxa), k the k-th variant (ID~NAME.fxa) */
static void efx_var_show(int k)
{
    char path[120];
    u8 *b;
    u32 n;
    if (k < 0 || k > efx_nvar || k == efx_var || efx_loaded < 0) return;
    efx_lay_done = 0;
    free(efx_ti.fr); memset(&efx_ti, 0, sizeof efx_ti);
    if (k) snprintf(path, sizeof path, EFX_DIR "/%s~%s.fxa", efx_rows[efx_loaded].id, efx_vars[k - 1].name);
    else snprintf(path, sizeof path, EFX_DIR "/%s.fxa", efx_rows[efx_loaded].id);
    if ((b = slurp(path, &n))) { if (!st_fx_decode(&efx_ti, b, n, 0)) efx_ti.fr = NULL; free(b); }
    efx_var = k;
    efx_t0 = osGetTime(); efx_last_ti = -1;
    efx_dirty_top = 1; bot_dirty = 1;
}

/* ---- the layers ---- */
static int efx_lay_ticked(void)
{
    int i, k = 0;
    for (i = 0; i < efx_lay_n; i++) k += efx_lays[i].tick;
    return k;
}

static int efx_lay_level(const StFxAnim *a, int f, int x, int y)
{
    const u8 *fr;
    if (!a->fr || f < 0 || f >= a->n || x < 0 || y < 0 || x >= a->w || y >= a->h) return 0;
    fr = a->fr + (size_t)f * FX_FS(a) + y * (a->w / 4);
    return fr[x >> 2] >> (6 - 2 * (x & 3)) & 3;
}

/* image f of the ticked layers into efx_lay_buf: the highest level, a rim of 3 around */
static void efx_lay_compose(int f)
{
    int i, x, y;
    memset(efx_lay_buf, 0, sizeof efx_lay_buf);
    for (i = 0; i < efx_lay_n; i++) {
        const StFxAnim *a = &efx_lays[i].a;
        if (!efx_lays[i].tick || !a->fr) continue;
        for (y = 0; y < a->h && efx_lay_y + y < 100; y++)
            for (x = 0; x < a->w && efx_lay_x + x < 160; x++) {
                int v = efx_lay_level(a, f, x, y);
                u8 *d = &efx_lay_buf[efx_lay_y + y][efx_lay_x + x];
                if (v > *d) *d = (u8)v;
            }
    }
#define EFX_LIT(yy, xx) (efx_lay_buf[yy][xx] == 1 || efx_lay_buf[yy][xx] == 2)
    for (y = 0; y < 100; y++)
        for (x = 0; x < 160; x++)
            if (!efx_lay_buf[y][x] && ((y && EFX_LIT(y - 1, x)) || (y < 99 && EFX_LIT(y + 1, x))
                                       || (x && EFX_LIT(y, x - 1)) || (x < 159 && EFX_LIT(y, x + 1))))
                efx_lay_buf[y][x] = 4;                    /* marked, then turned into the rim */
#undef EFX_LIT
    for (y = 0; y < 100; y++)
        for (x = 0; x < 160; x++)
            if (efx_lay_buf[y][x] == 4) efx_lay_buf[y][x] = 3;
}

/* the bank the ticked layers would make, estimated as effect_export counts it (calibrated
   by the PC on the export's own layers, ID.lay's calib): an image's
   rows from its box's top to bottom, 2 bytes a row plus 3 a byte of its drawn span, 8 a
   header; images dropped evenly when the pool's blocks are short; the film's ZX0 rate */
static void efx_lay_estimate(void)
{
    long raw = 0, room = efx_lay_cap - 8L * (efx_lay_parts > 0 ? efx_lay_parts : 1);
    int f, x, y, keep, r, i;
    for (f = 0; f < efx_lay_frames; f++) {
        int top = -1, bot = -1;
        long img = 8;
        efx_lay_compose(f);
        for (y = 0; y < 100; y++)
            for (x = 0; x < 160; x++)
                if (efx_lay_buf[y][x]) { if (top < 0) top = y; bot = y; break; }
        for (y = top; top >= 0 && y <= bot; y++) {
            int a = -1, b = -1;
            for (x = 0; x < 160; x++) if (efx_lay_buf[y][x]) { if (a < 0) a = x; b = x; }
            img += 2 + (a < 0 ? 0 : 3 * ((b >> 3) - (a >> 3) + 1));
        }
        raw += top >= 0 ? img : 0;
    }
    raw = raw * efx_lay_calib / 1000;               /* the PC's calibration on the export's own layers */
    keep = raw <= room || !raw ? efx_lay_frames : (int)((long long)efx_lay_frames * room / raw);
    if (keep < 1) keep = 1;
    efx_lay_imgs = keep;
    efx_lay_bytes = efx_lay_raw ? (int)((long long)(raw < room ? raw : room) * efx_lay_archive / efx_lay_raw) : 0;
    efx_lay_fps10 = efx_lay_ticks ? 300 * keep / efx_lay_ticks : 0;
    if (efx_lay_fps10 > 300) efx_lay_fps10 = 300;
    r = efx_lay_fps10 >= 100 ? 0 : efx_lay_fps10 < 60 ? 2 : 1;
    i = efx_lay_bytes <= 4096 ? 0 : efx_lay_bytes > 6144 ? 2 : 1;
    efx_lay_light = "gor"[r > i ? r : i];
}

static void efx_cmb_pick(void)                   /* the ticked set's precomputed film, if any */
{
    char path[120];
    u8 *b;
    u32 n;
    int i, mask = 0;
    for (i = 0; i < efx_lay_n && i < 30; i++) mask |= efx_lays[i].tick << i;
    if (mask == efx_cmb_mask) return;
    free(efx_cmb.fr); memset(&efx_cmb, 0, sizeof efx_cmb);
    efx_cmb_mask = mask; efx_cmb_i = -1;
    for (i = 0; i < efx_cmb_n && efx_cmbs[i].mask != mask; i++) {}
    if (i == efx_cmb_n || efx_loaded < 0) return;
    snprintf(path, sizeof path, EFX_DIR "/%s_K%x.fxa", efx_rows[efx_loaded].id, mask);
    if ((b = slurp(path, &n))) {
        if (st_fx_decode(&efx_cmb, b, n, 0)) efx_cmb_i = i;
        else efx_cmb.fr = NULL;
        free(b);
    }
}

static void efx_lay_load(void)
{
    char path[120], line[160];
    FILE *f;
    int i;
    if (efx_lay_loaded == efx_loaded) return;
    for (i = 0; i < efx_lay_n; i++) free(efx_lays[i].a.fr);
    memset(efx_lays, 0, sizeof efx_lays);
    efx_lay_n = 0; efx_lay_loaded = efx_loaded; efx_lay_sel = efx_lay_top = 0;
    free(efx_cmb.fr); memset(&efx_cmb, 0, sizeof efx_cmb);
    efx_cmb_n = 0; efx_cmb_mask = efx_cmb_i = -1;
    snprintf(path, sizeof path, EFX_DIR "/%s.cmb", efx_rows[efx_loaded].id);
    if ((f = fopen(path, "r"))) {
        int m, by, fp1, fp2;
        while (efx_cmb_n < EFX_CMB_MAX && fgets(line, sizeof line, f))
            if (sscanf(line, "%x %d %d.%d", &m, &by, &fp1, &fp2) == 4) {
                efx_cmbs[efx_cmb_n].mask = m; efx_cmbs[efx_cmb_n].bytes = by;
                efx_cmbs[efx_cmb_n++].fps10 = fp1 * 10 + fp2 % 10;
            }
        fclose(f);
    }
    snprintf(path, sizeof path, EFX_DIR "/%s.lay", efx_rows[efx_loaded].id);
    if (!(f = fopen(path, "r"))) return;
    if (fgets(line, sizeof line, f) && sscanf(line, "%d %d %d %d %d %d %d %d %d %d", &efx_lay_n, &efx_lay_frames, &efx_lay_ticks,
                                              &efx_lay_archive, &efx_lay_raw, &efx_lay_parts, &efx_lay_cap, &efx_lay_x, &efx_lay_y, &efx_lay_calib) == 10
        && efx_lay_n > 0 && efx_lay_n <= EFX_LAY_MAX) {
        for (i = 0; i < efx_lay_n && fgets(line, sizeof line, f); i++) {
            EfxLay *L = &efx_lays[i];
            char *a = strchr(line, '|'), *b = a ? strchr(a + 1, '|') : NULL, *e;
            u8 *buf;
            u32 n;
            if (!b) break;
            *a = 0;
            snprintf(L->name, sizeof L->name, "%s", line);
            L->tick = a[1] == '1';
            if ((e = strchr(b + 1, '\n'))) *e = 0;
            snprintf(L->title, sizeof L->title, "%s", b + 1);
            snprintf(path, sizeof path, EFX_DIR "/%s_L%s.fxa", efx_rows[efx_loaded].id, L->name);
            /* a layer's film is cropped to its emitter (44x70 for Fire 2's): any size, not 160x100 --
               the tile check made every layer fail and the composite stay grey (user 2026-12-21) */
            if ((buf = slurp(path, &n))) { if (!st_fx_decode(&L->a, buf, n, 1)) L->a.fr = NULL; free(buf); }
        }
        efx_lay_n = i;
    } else efx_lay_n = 0;
    fclose(f);
    if (efx_lay_n) { efx_lay_estimate(); efx_cmb_pick(); }
}

/* the composite playing at the bank's pace (a pause after), on dark grey, at (x, y) x s */
static void efx_lay_blit(int x0, int y0, int s)
{
    u16 pal[4];
    unsigned long long t = (efx_frozen ? efx_held : osGetTime() - efx_t0) / (efx_slow ? 4 : 1);
    int tick = (int)(t * 30 / 1000 % (unsigned long long)(efx_lay_ticks + 20)), f, x, y, u, v;
    pal[0] = st_c565[2]; pal[1] = st_c565[1]; pal[2] = st_c565[0]; pal[3] = st_c565[3];
    f = tick < efx_lay_ticks ? tick * efx_lay_frames / efx_lay_ticks : -1;
    if (f >= 0) efx_lay_compose(f); else memset(efx_lay_buf, 0, sizeof efx_lay_buf);
    for (y = 0; y < 100; y++)
        for (x = 0; x < 160; x++) {                   /* over the battle: the TI film's first picture */
            u16 col = efx_lay_buf[y][x] || !efx_ti.fr ? pal[efx_lay_buf[y][x]] : st_c565[efx_lay_level(&efx_ti, 0, x, y)];
            for (v = 0; v < s; v++) for (u = 0; u < s; u++) *at(x0 + x * s + u, y0 + y * s + v) = col;
        }
}

/* ---- the kept images: ID.img (5 lines: "archive ticks n frames", the images' raw bytes,
   their source indices, a filmed frame's image (-1 none), its wash tick) ---- */
static int efx_img_kept(void)
{
    int i, k = 0;
    for (i = 0; i < efx_img_n; i++) k += efx_img_keep[i];
    return k;
}

static int efx_img_active(void) { return !efx_var && efx_img_loaded == efx_loaded && efx_img_n && efx_img_kept() < efx_img_n; }

static void efx_img_load(void)
{
    char path[120], *line;
    FILE *f;
    int i, k;
    if (efx_img_loaded == efx_loaded) return;
    free(efx_img_map); free(efx_img_wash); efx_img_map = efx_img_wash = NULL;
    efx_img_n = efx_img_nf = 0; efx_img_loaded = efx_loaded;
    snprintf(path, sizeof path, EFX_DIR "/%s.img", efx_rows[efx_loaded].id);
    if (!(f = fopen(path, "r")) || !(line = malloc(8192))) { if (f) fclose(f); return; }
    if (fgets(line, 8192, f) && sscanf(line, "%d %d %d %d", &efx_img_archive, &efx_img_ticks, &efx_img_n, &efx_img_nf) == 4
        && efx_img_n > 0 && efx_img_n <= EFX_IMG_MAX && efx_img_nf > 0 && efx_img_ticks > 0
        && (efx_img_map = malloc(efx_img_nf * sizeof(short))) && (efx_img_wash = malloc(efx_img_nf * sizeof(short)))) {
        int *dst[2] = { efx_img_raw, efx_img_src };
        short *fr[2] = { efx_img_map, efx_img_wash };
        for (k = 0; k < 2; k++) {
            char *p = fgets(line, 8192, f) ? line : "";
            for (i = 0; i < efx_img_n; i++) dst[k][i] = (int)strtol(p, &p, 10);
        }
        for (k = 0; k < 2; k++) {
            char *p = fgets(line, 8192, f) ? line : "";
            for (i = 0; i < efx_img_nf; i++) fr[k][i] = (short)strtol(p, &p, 10);
        }
        for (i = 0; i < efx_img_n; i++) { efx_img_keep[i] = 1; efx_img_rep[i] = -1; }
        for (i = efx_img_nf - 1; i >= 0; i--)          /* the first frame showing each image */
            if (efx_img_map[i] >= 0 && efx_img_map[i] < efx_img_n) efx_img_rep[efx_img_map[i]] = i;
    } else efx_img_n = 0;
    free(line);
    fclose(f);
    efx_img_sel = efx_img_top = 0;
}

/* film frame t, replayed with the kept images only: the engine's own pick
   ((tick - 1) * kept / ticks), shown through the first frame that drew that image */
static int efx_img_frame(int t)
{
    int k = efx_img_kept(), j, i, w;
    if (!efx_img_active() || t < 0 || t >= efx_img_nf || efx_img_map[t] < 0 || !k) return t;
    w = efx_img_wash[t];
    j = (w - 1) * k / efx_img_ticks;
    for (i = 0; i < efx_img_n; i++)
        if (efx_img_keep[i] && j-- == 0) return efx_img_rep[i] >= 0 ? efx_img_rep[i] : t;
    return t;
}

/* the kept images' figures: archive bytes (the film's ZX0 rate on the kept raw bytes), fps,
   the light by the PC's thresholds */
static void efx_img_figures(int *bytes, int *fps10, char *light)
{
    long raw = 0, kept = 0;
    int i, k = efx_img_kept(), r;
    for (i = 0; i < efx_img_n; i++) { raw += efx_img_raw[i]; if (efx_img_keep[i]) kept += efx_img_raw[i]; }
    *bytes = raw ? (int)((long long)efx_img_archive * kept / raw) : 0;
    *fps10 = 300 * k / efx_img_ticks;
    r = *fps10 >= 100 ? 0 : *fps10 < 60 ? 2 : 1;
    i = *bytes <= 4096 ? 0 : *bytes > 6144 ? 2 : 1;
    *light = "gor"[r > i ? r : i];
}

/* the clock: each side's frame now; the loop is the longer film plus a 0.8 s hold */
static void efx_frames(int *ps, int *ti)
{
    unsigned long long span_ps = (unsigned long long)efx_ps.n * efx_ps.ms, span_ti = (unsigned long long)efx_ti.n * efx_ti.ms;
    unsigned long long span = (span_ps > span_ti ? span_ps : span_ti) + 800;
    unsigned long long t = (efx_frozen ? efx_held : osGetTime() - efx_t0) / (efx_slow ? 4 : 1) % span;
    *ps = efx_ps.n ? (int)(t / efx_ps.ms < (unsigned)efx_ps.n ? t / efx_ps.ms : (unsigned)efx_ps.n - 1) : 0;
    *ti = efx_ti.n ? (int)(t / efx_ti.ms < (unsigned)efx_ti.n ? t / efx_ti.ms : (unsigned)efx_ti.n - 1) : 0;
}

static int efx_next_filmed(int from, int dir)
{
    int i, k = from;
    for (i = 0; i < efx_n; i++) {
        k = (k + dir + efx_n) % efx_n;
        if (efx_rows[k].film) return k;
    }
    return from;
}

static void efx_open(void)
{
    efx_read_list();
    if (!efx_n) { say("Studio effets : aucune liste (fft-effects push-3ds sur le PC)"); return; }
    if (efx_sel >= efx_n) efx_sel = 0;
    efx_loaded = -1;
    efx_page = 0;
    efx_prev_speed = session_speed() ? session_speed() : 1;
    session_set_speed(0);
    panel = P_EFX; efx_dirty_top = 1; bot_dirty = 1;
}

static void efx_close(void)
{
    efx_clip_free(&efx_ps);
    free(efx_ti.fr); memset(&efx_ti, 0, sizeof efx_ti);
    efx_loaded = -1;
    session_set_speed(efx_prev_speed);
    panel = P_NONE; top_dirty = 1; bot_dirty = 1;
}

static void efx_play(int i)
{
    efx_sel = i; efx_menu = 0; efx_pick = 0;
    if (!efx_rows[i].film) { say("Pas encore filmé : fft-effects film sur le PC"); return; }
    efx_page = 1; efx_load(i); efx_var_show(0); efx_img_page = 0; efx_lay_page = 0; efx_tone_page = 0;
    efx_tone[0] = efx_tone[1] = 0;
    { int k; if (efx_img_loaded == efx_loaded) for (k = 0; k < efx_img_n; k++) efx_img_keep[k] = 1; }
    if (!efx_ps.fr) say("Film illisible : renvoyer depuis le PC");
    efx_dirty_top = 1; bot_dirty = 1;
}

static void efx_scroll_to(void)
{
    if (efx_sel < efx_top) efx_top = efx_sel;
    if (efx_sel >= efx_top + EFX_ROWS) efx_top = efx_sel - EFX_ROWS + 1;
}

/* ---- what the console writes back (E3): one JSON file a request, the PC applies it ---- */

/* the last request, followed until the PC has done it (user 2026-12-21: "il faut absolument
   un spinner ou indicateur clair"): 1 written, the PC has not taken it (fxtds.pull deletes it
   once applied, a slow one as soon as taken; a failure comes back as NAME.err); 2 taken, a
   variant is being filmed and pushed (Ton ~3 s on a kept render, Couches ~5-10 s); 3 done; 4 the PC's error. A tone, layers, images or variants
   request waits for the effect's ID.txt to change, then shows the new film by itself. */
typedef struct { char path[120], key[24], type[12], label[64], expect[28], err[120], ask[16]; unsigned long long t; long stamp; unsigned gen; int state, nvar; } EfxJob;   /* ask: the request's state on the PC, line 19; gen: ID.txt's write read last, + 1 */
static EfxJob efx_job;

/* who listens, before a request is sent (user 2026-12-25: "peut-être le client peut faire un
   ping avant"). The PC's sync reads studio/efx/out four times a second, a film holding it for
   some seconds: heard in the last 30 s = there. claude.txt: 1 while a Claude session reads the
   requests (fxtds.tell_claude). -1: just started, not known yet. The file is opened again only once
   the PC has written it: an open in this folder of hundreds of files takes the SD a third of a
   second, and four a second left the page at 2.7 frames a second (2026-12-25) */
extern volatile long long api_efx_t;
static int efx_pc = -1, efx_claude;
static void efx_link_poll(void)
{
    static unsigned long long t0;
    static unsigned gen;                         /* the write read last, + 1 */
    static int told;
    unsigned g;
    int pc;
    FILE *f;
    if (!t0) t0 = osGetTime();
    pc = api_efx_t && (long long)time(NULL) - api_efx_t < 30 ? 1 : osGetTime() - t0 < 15000 ? -1 : 0;
    if (pc == 1 && (g = api_fs_gen("studio/efx/claude.txt") + 1) != gen) {
        gen = g; told = 0;
        if ((f = fopen(EFX_DIR "/claude.txt", "r"))) { told = getc(f) == '1'; fclose(f); }
    }
    if (pc != efx_pc || (pc == 1 && told) != efx_claude) { efx_pc = pc; efx_claude = pc == 1 && told; bot_dirty = 1; }
}
/* the decision panel's line while no request is followed */
static void efx_link_draw(int y)
{
    u16 c = efx_pc < 0 ? C_MUTED : !efx_pc ? C_DANGER : efx_claude ? C_OK : C_WARN;
    circle(10, y + 7, 3, c);
    text_wrap(&font_small, 18, y, BOT_W - 22, 1,
              efx_pc < 0 ? "Recherche du PC…" : !efx_pc ? "PC absent : tes choix restent sur la 3DS jusqu'à son retour"
              : efx_claude ? "PC relié · Claude écoute" : "PC relié · aucune session Claude n'écoute", c);
}
static long efx_txt_stamp(const char *key)        /* FNV-1a of ID.txt (1-2 KB): the SD's stat gives
                                                    no mtime, and a new variant can keep the size */
{
    char path[120];
    unsigned long h = 2166136261u;
    int c;
    FILE *f;
    snprintf(path, sizeof path, EFX_DIR "/%s.txt", key);
    if (!(f = fopen(path, "rb"))) return -1;
    while ((c = getc(f)) != EOF) h = (h ^ (unsigned char)c) * 16777619u;
    fclose(f);
    return (long)(h & 0x7fffffff);
}
static int efx_job_slow(void)                    /* a request the PC computes, not only records */
{
    return !strcmp(efx_job.type, "tone") || !strcmp(efx_job.type, "layers") || !strcmp(efx_job.type, "frames")
        || !strcmp(efx_job.type, "ask");
}

static int efx_out(const char *type, const char *value, const char *share, const char *text_)
{
    char path[160];
    FILE *f;
    mkdir(ROOT "/studio", 0777); mkdir(EFX_DIR, 0777); mkdir(EFX_DIR "/out", 0777);
    snprintf(path, sizeof path, EFX_DIR "/out/%llu-%d.json", (unsigned long long)osGetTime(), efx_sent);
    if (!(f = fopen(path, "w"))) { say("Studio effets : écriture SD impossible"); return -1; }
    fprintf(f, "{\"type\": \"%s\", \"key\": ", type); st_json_str(f, efx_rows[efx_sel].id);
    if (value) { fputs(", \"value\": ", f); st_json_str(f, value); }
    if (share) { fputs(", \"share_with\": ", f); st_json_str(f, share); }
    if (text_) { fputs(", \"text\": ", f); st_json_str(f, text_); }
    if (efx_out_variant) { fputs(", \"variant\": ", f); st_json_str(f, efx_out_variant); efx_out_variant = NULL; }
    fputs(", \"from\": \"3ds\"}\n", f);
    fclose(f);
    memset(&efx_job, 0, sizeof efx_job);
    snprintf(efx_job.path, sizeof efx_job.path, "%s", path);
    snprintf(efx_job.key, sizeof efx_job.key, "%s", efx_rows[efx_sel].id);
    snprintf(efx_job.type, sizeof efx_job.type, "%s", type);
    efx_job.t = osGetTime(); efx_job.stamp = efx_txt_stamp(efx_job.key); efx_job.state = 1; efx_job.nvar = efx_nvar;
    {                                            /* what the strip calls it, and the variant the PC will name */
        static const char *const W[][2] = { { "keep", "Garder" }, { "drop", "Abandonner" }, { "variant", "Variante retenue" } };
        int k, l, c;
        if (!strcmp(type, "verdict")) {
            for (k = 0; k < 3 && strcmp(W[k][0], value ? value : ""); k++) {}
            snprintf(efx_job.label, sizeof efx_job.label, "%s", k < 3 ? W[k][1] : "Verdict");
        } else if (!strcmp(type, "share")) snprintf(efx_job.label, sizeof efx_job.label, "Partage avec %s", share ? share : "");
        else if (!strcmp(type, "approve")) snprintf(efx_job.label, sizeof efx_job.label, "Proposition de Claude validée");
        else if (!strcmp(type, "ai")) snprintf(efx_job.label, sizeof efx_job.label, "Description de Claude validée");
        else if (!strcmp(type, "ask")) snprintf(efx_job.label, sizeof efx_job.label, "3 variantes demandées");
        else if (!strcmp(type, "tone") && value && sscanf(value, "%d,%d", &l, &c) == 2) {
            snprintf(efx_job.label, sizeof efx_job.label, "Ton %+d / %+d", l, c);
            snprintf(efx_job.expect, sizeof efx_job.expect, "ton-l%dc%d", l, c);
        } else if (!strcmp(type, "layers") && value) {
            snprintf(efx_job.label, sizeof efx_job.label, "Couches %s", value);
            if (strlen(value) + 8 <= 24) {               /* fxlayers.kept_variant's name */
                snprintf(efx_job.expect, sizeof efx_job.expect, "couches-%s", value);
                for (k = 8; efx_job.expect[k]; k++) if (efx_job.expect[k] == ',') efx_job.expect[k] = '.';
            }
        } else if (!strcmp(type, "frames")) snprintf(efx_job.label, sizeof efx_job.label, "Images gardées");
    }
    efx_sent++;
    session_log("effects: %s for %s written", type, efx_rows[efx_sel].id);
    return 0;
}

/* the TI light (fps and size, the PC's thresholds): its colour and word */
static u16 efx_light_c(char l) { return l == 'g' ? C_OK : l == 'o' ? C_WARN : l == 'r' ? C_DANGER : C_MUTED; }
static const char *efx_light_w(char l) { return l == 'g' ? "vert" : l == 'o' ? "orange" : l == 'r' ? "rouge" : ""; }

static void efx_var_show(int k);
static int efx_job_written(void)                 /* ID.txt written since it was last read (efx_link_poll: why) */
{
    char rel[60];
    unsigned g;
    snprintf(rel, sizeof rel, "studio/efx/%s.txt", efx_job.key);
    g = api_fs_gen(rel) + 1;
    if (g == efx_job.gen) return 0;
    efx_job.gen = g;
    return 1;
}

/* four times a second: has the PC taken the request, failed, or pushed the new film? */
static void efx_job_poll(void)
{
    char e[132];
    FILE *f;
    struct stat st;
    if (efx_job.state == 1 || efx_job.state == 2) {    /* a slow request is taken before it is computed */
        snprintf(e, sizeof e, "%s.err", efx_job.path);
        if ((f = fopen(e, "r"))) {
            if (!fgets(efx_job.err, sizeof efx_job.err, f)) snprintf(efx_job.err, sizeof efx_job.err, "erreur inconnue");
            efx_job.err[strcspn(efx_job.err, "\n")] = 0;
            fclose(f); remove(e);
            efx_job.state = 4; bot_dirty = 1;
            say("Le PC a refusé la demande : voir en bas");
            return;
        }
    }
    if (efx_job.state == 1) {
        if (stat(efx_job.path, &st)) {                      /* taken (slow) or applied, and deleted by the PC */
            efx_job.state = efx_job_slow() ? 2 : 3; bot_dirty = 1;
            if (efx_job.state == 3) say("Appliqué par le PC");
        }
    } else if (efx_job.state == 2 && efx_job_written() && (!strcmp(efx_job.type, "ask") || efx_txt_stamp(efx_job.key) != efx_job.stamp)) {
        int k;
        if (!strcmp(efx_job.type, "ask")) {          /* Claude's: pending, working, then done; read each
                                                        poll, "pending" and "working" weigh the same */
            char path[120], line[320];
            int n = 0;
            snprintf(path, sizeof path, EFX_DIR "/%s.txt", efx_job.key);
            if ((f = fopen(path, "r"))) {
                while (efx_gets(line, sizeof line, f) && ++n < 19) {}
                if (n == 19) snprintf(efx_job.ask, sizeof efx_job.ask, "%s", line);
                fclose(f);
            }
            if (!strcmp(efx_job.ask, "done") && efx_txt_stamp(efx_job.key) == efx_job.stamp)
                efx_job.ask[0] = 0;                  /* an earlier request's: not pushed again yet */
            if (strcmp(efx_job.ask, "done")) return;
        }
        efx_job.state = 3; bot_dirty = 1; efx_dirty_top = 1;
        if (efx_loaded >= 0 && !strcmp(efx_rows[efx_loaded].id, efx_job.key)) {   /* the new variant, shown at once */
            int i = efx_loaded;
            efx_loaded = -1; efx_load(i); efx_var = -1; efx_var_show(0);
            for (k = 0; k < efx_nvar && efx_job.expect[0] && strcmp(efx_vars[k].name, efx_job.expect); k++) {}
            if (k < efx_nvar) efx_var_show(k + 1);   /* the expected one, else the newest (line 17: last made first) */
            else if (efx_nvar) efx_var_show(1);
            efx_lay_done = !strcmp(efx_job.type, "layers") && efx_var > 0;
        }
        say(!strcmp(efx_job.type, "ask") ? "Prêt : les variantes de Claude sont là" : "Prêt : le nouveau film TI est affiché");
    }
}

/* Claude's variants asked for the chosen effect and not there yet: 1 waiting, 2 being made */
static int efx_asking(void)
{
    int mine = !strcmp(efx_job.type, "ask") && !strcmp(efx_job.key, efx_rows[efx_sel].id);
    const char *a = efx_loaded == efx_sel ? efx_ask : "";
    if (mine && efx_job.state == 1) return 1;
    if (mine && efx_job.state == 2) a = efx_job.ask[0] ? efx_job.ask : "pending";
    return !strcmp(a, "working") ? 2 : !strcmp(a, "pending");
}

/* such a request is followed again after another one, another effect or a restart */
static void efx_ask_resume(void)
{
    if (efx_page != 1 || efx_loaded != efx_sel || efx_job.state == 1 || efx_job.state == 4) return;
    if (efx_job.state == 2 && (strcmp(efx_job.type, "ask") || !strcmp(efx_job.key, efx_rows[efx_sel].id))) return;
    if (strcmp(efx_ask, "pending") && strcmp(efx_ask, "working")) return;
    memset(&efx_job, 0, sizeof efx_job);                  /* t 0: asked before, its age is not known */
    snprintf(efx_job.key, sizeof efx_job.key, "%s", efx_rows[efx_sel].id);
    snprintf(efx_job.type, sizeof efx_job.type, "ask");
    snprintf(efx_job.ask, sizeof efx_job.ask, "%s", efx_ask);
    efx_job.stamp = efx_txt_stamp(efx_job.key); efx_job.nvar = efx_nvar; efx_job.state = 2;
}

static const char *efx_job_words(char *t, size_t n)
{
    unsigned s = (unsigned)((osGetTime() - efx_job.t) / 1000);
    const char *what = efx_job.label[0] ? efx_job.label : efx_job.type;
    switch (efx_job.state) {
    case 1: if (!efx_pc) snprintf(t, n, "%s : gardé sur la 3DS, partira au retour du PC", what);
            else if (s < 15) snprintf(t, n, "%s : envoyé au PC… %u s", what, s);
            else if (!strcmp(efx_job.type, "ask")) snprintf(t, n, "%s : pas encore pris par le PC (%u s)", what, s);
            else snprintf(t, n, "%s : le PC ne l'a pas pris (%u s)", what, s);
            break;
    case 2: if (!strcmp(efx_job.type, "ask") && strcmp(efx_job.ask, "working") && efx_pc == 1 && !efx_claude)
                snprintf(t, n, "Reçu par le PC : attend qu'une session Claude écoute");
            else if (!strcmp(efx_job.type, "ask") && !efx_job.t)
                snprintf(t, n, !strcmp(efx_job.ask, "working") ? "Claude y travaille (3 variantes, export + film)…"
                                                                : "Demandé à Claude : en attente qu'il le prenne…");
            else if (!strcmp(efx_job.type, "ask"))
                snprintf(t, n, !strcmp(efx_job.ask, "working") ? "Claude y travaille (3 variantes, export + film)… %u s"
                                                                : "Demandé à Claude : en attente qu'il le prenne… %u s", s);
            else snprintf(t, n, "%s : le PC calcule (export + film)… %u s", what, s);
            break;
    case 3: snprintf(t, n, !strcmp(efx_job.type, "ask") ? "Prêt : les variantes de Claude sont là (◀▶)"
                           : efx_job_slow() ? "%s : prêt, le film TI est à jour" : "%s : appliqué par le PC", what); break;
    case 4: snprintf(t, n, "%s : erreur du PC : %s", what, efx_job.err); break;
    default: t[0] = 0;
    }
    return t;
}

/* the strip at y on the bottom screen: a turning spinner while the PC works */
static void efx_job_draw(int y)
{
    char t[200];
    int busy = efx_job.state == 1 || efx_job.state == 2;
    if (!efx_job.state || strcmp(efx_job.key, efx_rows[efx_sel].id)) return;
    fill(0, y, BOT_W, 15, busy ? RGB(30, 34, 46) : efx_job.state == 4 ? RGB(60, 24, 26) : RGB(22, 44, 30));
    if (busy) {                                           /* three dots chasing each other */
        int ph = (int)(osGetTime() / 150 % 3), k;
        for (k = 0; k < 3; k++) circle(8 + 7 * k, y + 7, 2, k == ph ? C_ACCENT2 : C_MUTED);
    } else text(&font_small, 5, y, efx_job.state == 4 ? "✕" : "✓", efx_job.state == 4 ? C_DANGER : C_OK);
    text_wrap(&font_small, 28, y, BOT_W - 32, 1, efx_job_words(t, sizeof t), busy ? C_TXT : efx_job.state == 4 ? C_DANGER : C_OK);
}

/* ---- the share picker (point 5): every effect of the game, all.txt, by likeness,
   category or job; A writes {"type": "share", "key", "share_with"}, the PC decides which
   of the two plays the other's bank (fxcatalog.share_pick) ---- */

#define EFX_ALL_MAX 420
typedef struct { char id[8], name[32], cat[12], label[28], jobs[64], fam[32], ai[32], planned, light, head, film; short rank; } EfxAll;
static EfxAll *efx_all;
static short efx_ord[EFX_ALL_MAX];
static int efx_all_n, efx_ord_n, efx_psort, efx_psel;
static const char *const EFX_PSORT[4] = { "avis de Claude", "ressemblance", "catégorie", "métier" };
static char efx_pfam[32], efx_pcat[12], efx_pai[32];
/* the chosen row's PS1 film beside the effect's own, on the top screen (X), one clock for both;
   Select the legend, A asks before writing the share */
static EfxClip efx_cmp;
static int efx_cmp_on, efx_cmp_at = -1, efx_cmp_err, efx_cmp_last = -1, efx_pconfirm, efx_plegend;   /* efx_cmp_err: 1 no film, 2 unreadable */
static unsigned long long efx_psel_t;                    /* when the picker's cursor last moved */
#define EFX_PROWS 7                                     /* lines of the picker: rows and group titles */
#define EFX_PLIST_Y 58
#define EFX_PBTN_Y 205                                  /* the A / X buttons */
static short efx_pdisp[2 * EFX_ALL_MAX];                 /* the picker's lines: k >= 0 the row efx_ord[k], -1 - k its group's title */
static int efx_pdisp_n, efx_pdtop;
static void efx_cmp_stop(void);

static int efx_all_read(void)
{
    u32 n;
    char *b = (char *)slurp(EFX_DIR "/all.txt", &n), *p, *end, f[8];
    if (!efx_all) efx_all = (EfxAll *)malloc(sizeof *efx_all * EFX_ALL_MAX);
    efx_all_n = 0;
    if (!b || !efx_all) { free(b); return 0; }
    for (p = b, end = b + n; p < end && efx_all_n < EFX_ALL_MAX;) {
        EfxAll *a = &efx_all[efx_all_n];
        char *line = p;
        while (p < end && *p != '\n') p++;
        if (p < end) *p++ = 0;
        if (!*line) continue;
        efx_field(&line, a->id, sizeof a->id); efx_field(&line, a->name, sizeof a->name);
        efx_field(&line, a->cat, sizeof a->cat); efx_field(&line, a->label, sizeof a->label);
        efx_field(&line, a->jobs, sizeof a->jobs); efx_field(&line, a->fam, sizeof a->fam);
        efx_field(&line, f, sizeof f); a->planned = f[0] == '1';
        efx_field(&line, f, sizeof f); a->light = f[0] ? f[0] : '-';
        efx_field(&line, a->ai, sizeof a->ai);              /* Claude's family (fxai), '' none */
        efx_field(&line, f, sizeof f); a->head = f[0] == '1';
        {                                                   /* a PS1 film on the console: a filmed row of list.txt */
            int k;
            for (k = 0; k < efx_n && strcmp(efx_rows[k].id, a->id); k++) {}
            a->film = k < efx_n && efx_rows[k].film;
        }
        efx_all_n++;
    }
    free(b);
    return efx_all_n;
}

/* the group a row sits in for the current sort */
static const char *efx_pgroup(const EfxAll *a)
{
    static char g[64];
    if (efx_psort == 0) {                                   /* Claude's family (fxai), then the measured ones */
        if (efx_pai[0] && !strcmp(a->ai, efx_pai)) return "Même famille, selon Claude";
        return a->rank < 999 ? "Les plus ressemblants (mesurés)" : !strcmp(a->cat, efx_pcat) ? "Même catégorie" : "Les autres";
    }
    if (efx_psort == 2) return a->label;
    if (efx_psort == 3) {
        if (!a->jobs[0]) return "Sans métier";
        snprintf(g, sizeof g, "%.*s", (int)strcspn(a->jobs, ","), a->jobs);
        return g;
    }
    return a->rank < 999 ? "Les plus ressemblants (mesurés)" : !strcmp(a->fam, efx_pfam) ? "Même famille"
         : !strcmp(a->cat, efx_pcat) ? "Même catégorie" : "Les autres";
}

static int efx_ptier(const EfxAll *a)
{
    if (efx_psort == 0)                                     /* Claude's family first, its head on top */
        return efx_pai[0] && !strcmp(a->ai, efx_pai) ? (a->head ? 0 : 1) : a->rank < 999 ? 2 : !strcmp(a->cat, efx_pcat) ? 3 : 4;
    return a->rank < 999 ? 0 : !strcmp(a->fam, efx_pfam) ? 1 : !strcmp(a->cat, efx_pcat) ? 2 : 3;
}

static int efx_pcmp(const void *x, const void *y)
{
    const EfxAll *a = &efx_all[*(const short *)x], *b = &efx_all[*(const short *)y];
    int c;
    if (efx_psort <= 1) {
        if ((c = efx_ptier(a) - efx_ptier(b))) return c;
        if ((c = a->rank - b->rank)) return c;
    } else if (efx_psort == 2) {
        if ((c = strcmp(a->label, b->label))) return c;
    } else {
        if (!a->jobs[0] != !b->jobs[0]) return a->jobs[0] ? -1 : 1;
        if ((c = strcmp(a->jobs, b->jobs))) return c;
    }
    return strcmp(a->name, b->name);
}

static void efx_psort_apply(void)
{
    int i, k;
    const EfxRow *r = &efx_rows[efx_sel];
    char ids[96], *t;
    efx_pfam[0] = efx_pcat[0] = efx_pai[0] = 0;
    for (i = 0; i < efx_all_n; i++) {
        efx_all[i].rank = 999;
        if (!strcmp(efx_all[i].id, r->id)) {
            snprintf(efx_pfam, sizeof efx_pfam, "%s", efx_all[i].fam);
            snprintf(efx_pcat, sizeof efx_pcat, "%s", efx_all[i].cat);
            snprintf(efx_pai, sizeof efx_pai, "%s", efx_all[i].ai);
        }
    }
    snprintf(ids, sizeof ids, "%s", efx_fig[15]);           /* ID.txt line 16: best first */
    for (k = 0, t = strtok(ids, " "); t; t = strtok(NULL, " "), k++)
        for (i = 0; i < efx_all_n; i++) if (!strcmp(efx_all[i].id, t)) efx_all[i].rank = (short)k;
    for (efx_ord_n = 0, i = 0; i < efx_all_n; i++)
        if (strcmp(efx_all[i].id, r->id) && strcmp(efx_all[i].cat, "passive")) efx_ord[efx_ord_n++] = (short)i;
    qsort(efx_ord, efx_ord_n, sizeof efx_ord[0], efx_pcmp);
    efx_psel = efx_pdtop = 0;
}

static void efx_pick_open(void)
{
    if (!efx_all_read()) { say("Pas de liste du jeu : fft-effects push-3ds sur le PC"); return; }
    efx_pick = 1; efx_psort = 0;
    efx_cmp_stop(); efx_pconfirm = efx_plegend = 0;
    efx_psort_apply();
    bot_dirty = 1;
}

/* who would play whose bank if the effect shares with row a (fxcatalog.share_pick: a planned
   effect keeps its bank and lends it, otherwise the effect plays a's) */
static void efx_share_who(const EfxAll *a, const char **played, const char **bank)
{
    const EfxRow *r = &efx_rows[efx_sel];
    if (r->tier != 4 && !a->planned) { *played = a->name; *bank = r->name; }
    else { *played = r->name; *bank = a->name; }
}

static void efx_pick_apply(void)
{
    const char *played, *bank;
    char t[128];
    if (efx_psel >= efx_ord_n) return;
    if (efx_out("share", NULL, efx_all[efx_ord[efx_psel]].id, NULL)) return;
    snprintf(efx_rows[efx_sel].verdict, sizeof efx_rows[efx_sel].verdict, "partager %s", efx_all[efx_ord[efx_psel]].id);
    efx_share_who(&efx_all[efx_ord[efx_psel]], &played, &bank);
    snprintf(t, sizeof t, "Écrit : %s jouera la version TI de %s (en attente du PC)", played, bank);
    say(t);
    efx_pick = 0; efx_menu = 0; efx_dirty_top = 1; bot_dirty = 1;
}

/* ---- the side-by-side preview ---- */
static void efx_cmp_stop(void)
{
    efx_cmp_on = 0;
    efx_clip_free(&efx_cmp);
    efx_cmp_at = -1;
    efx_dirty_top = 1;
}

/* efx_all[k]'s PS1 film (ID.fxc, pushed for every filmed effect); both films restart together */
static void efx_cmp_load(int k)
{
    char path[120];
    u8 *b;
    u32 n;
    if (efx_cmp_at == k) return;
    efx_clip_free(&efx_cmp);
    efx_cmp_at = k; efx_cmp_last = -1;
    snprintf(path, sizeof path, EFX_DIR "/%s.fxc", efx_all[k].id);
    if (!(b = slurp(path, &n))) efx_cmp_err = 1;
    else { efx_cmp_err = efx_clip_decode(&efx_cmp, b, n) ? 0 : 2; free(b); }
    efx_t0 = osGetTime(); efx_last_ps = -1;
    efx_dirty_top = 1;
}

/* both PS1 films on one clock: the longer one plus a 0.8 s hold, the shorter holding its last picture */
static void efx_cmp_frames(int *a, int *b)
{
    unsigned long long sa = (unsigned long long)efx_ps.n * efx_ps.ms, sb = (unsigned long long)efx_cmp.n * efx_cmp.ms;
    unsigned long long t = (efx_frozen ? efx_held : osGetTime() - efx_t0) / (efx_slow ? 4 : 1) % ((sa > sb ? sa : sb) + 800);
    *a = efx_ps.n ? (int)(t / efx_ps.ms < (unsigned)efx_ps.n ? t / efx_ps.ms : (unsigned)efx_ps.n - 1) : 0;
    *b = efx_cmp.n ? (int)(t / efx_cmp.ms < (unsigned)efx_cmp.n ? t / efx_cmp.ms : (unsigned)efx_cmp.n - 1) : 0;
}

/* a whole PS1 picture shrunk into w x h, nearest pixel */
static void efx_clip_blit(const EfxClip *c, int f, int x0, int y0, int w, int h)
{
    const u8 *fr = c->fr + (size_t)f * c->w * c->h;
    int x, y;
    for (y = 0; y < h; y++) {
        const u8 *row = fr + (y * c->h / h) * c->w;
        for (x = 0; x < w; x++) *at(x0 + x, y0 + y) = c->pal[row[x * c->w / w]];
    }
}

#define EFX_CMP_W 198                                     /* 256x240 at 0.77: two side by side */
#define EFX_CMP_H 186
#define EFX_CMP_Y 16
static void efx_draw_cmp_top(void)
{
    const EfxAll *o = &efx_all[efx_ord[efx_psel]];
    const char *played, *bank;
    int a, b, here = efx_cmp_at == efx_ord[efx_psel], rx = TOP_W - EFX_CMP_W, y = EFX_CMP_Y + EFX_CMP_H + 3;
    char t[160];
    efx_cmp_frames(&a, &b);
    fill(0, 0, TOP_W, EFX_CMP_Y - 1, C_SURF);
    text_wrap(&font_small, 4, 1, EFX_CMP_W - 8, 1, efx_rows[efx_sel].name, C_TXT);
    if (o->light != '-') round_rect(rx + 3, 4, 7, 7, 3, efx_light_c(o->light));
    text_wrap(&font_small, rx + 14, 1, EFX_CMP_W - 18, 1, o->name, o->planned ? C_TXT : C_MUTED);
    if (efx_ps.fr) { efx_clip_blit(&efx_ps, a, 0, EFX_CMP_Y, EFX_CMP_W, EFX_CMP_H); efx_last_ps = a; }
    if (here && efx_cmp.fr) { efx_clip_blit(&efx_cmp, b, rx, EFX_CMP_Y, EFX_CMP_W, EFX_CMP_H); efx_cmp_last = b; }
    else {
        fill(rx, EFX_CMP_Y, EFX_CMP_W, EFX_CMP_H, C_SURF);
        if (!here) text_c(&font_body, rx, EFX_CMP_Y + 80, EFX_CMP_W, "chargement…", C_MUTED);
        else {
            text_c(&font_body, rx, EFX_CMP_Y + 70, EFX_CMP_W, efx_cmp_err == 2 ? "film PS1 illisible" : "pas de film PS1", C_WARN);
            snprintf(t, sizeof t, efx_cmp_err == 2 ? "renvoyer : fft-effects push-3ds %s" : "sur le PC : fft-effects film %s", o->id);
            text_wrap(&font_small, rx + 8, EFX_CMP_Y + 96, EFX_CMP_W - 16, 2, t, C_MUTED);
        }
    }
    text(&font_small, 4, EFX_CMP_Y + 2, "cet effet", RGB(255, 255, 255));
    text(&font_small, rx + 4, EFX_CMP_Y + 2, "l'effet choisi", RGB(255, 255, 255));
    fill(0, y - 2, TOP_W, SCR_H - y + 2, C_SURF);
    efx_share_who(o, &played, &bank);
    snprintf(t, sizeof t, "Si tu partages : %s jouera la version TI de %s", played, bank);
    text_wrap(&font_small, 4, y, TOP_W - 8, 1, t, C_ACCENT2);
    snprintf(t, sizeof t, "PS1, une horloge pour les deux%s · %s", efx_slow ? " · ralenti x1/4" : "", efx_pgroup(o));
    text_wrap(&font_small, 4, y + 14, TOP_W - 8, 1, t, C_MUTED);
}

/* Select: the picker's help, in plain words */
static void efx_legend_draw(void)
{
    static const struct { char l; const char *t; } LIGHTS[] = {
        { 'g', "vert : fluide et léger (10 fps ou plus, 4 Ko au plus)" }, { 'o', "orange : entre les deux" },
        { 'r', "rouge : saccadé ou lourd (moins de 6 fps, plus de 6 Ko)" } };
    static const char *const LINES[] = {
        "Pas de pastille : pas encore essayé sur la TI.",
        "Nom blanc : prévu dans le jeu ; gris : pas prévu.",
        "PS1 : son film original est là, X le compare.",
        "Les groupes vont du plus proche au plus lointain ;",
        "◀▶ saute au groupe suivant, Y change le tri." };
    int i, y = 32;
    header("Aide · Partager", C_ACCENT);
    y += text_wrap(&font_small, 8, y, BOT_W - 16, 3, "Deux effets qui se ressemblent peuvent jouer une seule version TI : "
                   "ça fait de la place sur la calculatrice. Choisis le plus ressemblant, compare-le (X), puis partage (A).", C_TXT) * 14 + 6;
    text(&font_small, 8, y, "La pastille : comment rend la version TI", C_TXT); y += 14;
    for (i = 0; i < 3; i++, y += 14) {
        round_rect(14, y + 4, 7, 7, 3, efx_light_c(LIGHTS[i].l));
        text(&font_small, 26, y, LIGHTS[i].t, C_TXT);
    }
    for (i = 0; i < (int)(sizeof LINES / sizeof *LINES); i++, y += 14) text(&font_small, 8, y, LINES[i], C_TXT);
    fill(0, 227, BOT_W, 13, C_SURF);
    text(&font_small, 4, 228, "Select ou B : fermer l'aide", C_MUTED);
}

#define EFX_CONF_Y 150                                   /* the confirmation's two buttons */
static void efx_confirm_draw(void)
{
    const EfxAll *a = &efx_all[efx_ord[efx_psel]];
    const char *played, *bank;
    char t[160];
    int y = 40;
    efx_share_who(a, &played, &bank);
    header("Partager ?", C_WARN);
    snprintf(t, sizeof t, "%s jouera la version TI de %s.", played, bank);
    y += text_wrap(&font_body, 12, y, BOT_W - 24, 3, t, C_TXT) * font_body.line + 8;
    snprintf(t, sizeof t, "%s n'aura plus sa propre version TI : une seule pour les deux, ça fait de la place. "
             "Le PC l'applique à la prochaine synchro.", played);
    text_wrap(&font_small, 12, y, BOT_W - 24, 4, t, C_MUTED);
    round_rect(20, EFX_CONF_Y, 130, 36, 8, C_ACCENT);
    text_c(&font_body, 20, EFX_CONF_Y + 9, 130, "A  Confirmer", C_TXT);
    round_rect(170, EFX_CONF_Y, 130, 36, 8, C_SURF2);
    text_c(&font_body, 170, EFX_CONF_Y + 9, 130, "B  Annuler", C_TXT);
}

/* the picker's lines: each group's title, then its rows; the view keeps the cursor's row
   (and its title right above it) in sight */
static int efx_pdisp_build(void)
{
    int k, at = 0;
    const char *prev = NULL;
    char g[64];
    efx_pdisp_n = 0;
    for (k = 0; k < efx_ord_n; k++) {
        const char *cur = efx_pgroup(&efx_all[efx_ord[k]]);
        if (!prev || strcmp(cur, g)) { efx_pdisp[efx_pdisp_n++] = (short)(-1 - k); snprintf(g, sizeof g, "%s", cur); prev = g; }
        if (k == efx_psel) at = efx_pdisp_n;
        efx_pdisp[efx_pdisp_n++] = (short)k;
    }
    if (at - (at && efx_pdisp[at - 1] < 0) < efx_pdtop) efx_pdtop = at - (at && efx_pdisp[at - 1] < 0);
    if (at >= efx_pdtop + EFX_PROWS) efx_pdtop = at - EFX_PROWS + 1;
    if (efx_pdtop < 0) efx_pdtop = 0;
    return at;
}

static void efx_pick_draw(void)
{
    int i;
    char t[160];
    const EfxAll *c = efx_psel < efx_ord_n ? &efx_all[efx_ord[efx_psel]] : NULL;
    if (efx_plegend) { efx_legend_draw(); return; }
    if (efx_pconfirm && c) { efx_confirm_draw(); return; }
    snprintf(t, sizeof t, "Partager · %s", efx_rows[efx_sel].name);
    header(t, C_ACCENT);
    snprintf(t, sizeof t, "Choisis un effet qui ressemble à %s : les deux joueront une seule version TI.", efx_rows[efx_sel].name);
    text_wrap(&font_small, 6, 29, BOT_W - 12, 2, t, C_TXT);
    efx_pdisp_build();
    for (i = 0; i < EFX_PROWS && efx_pdtop + i < efx_pdisp_n; i++) {
        int d = efx_pdisp[efx_pdtop + i], y = EFX_PLIST_Y + i * EFX_ROW_H;
        const EfxAll *a;
        if (d < 0) {                                        /* a group's title */
            a = &efx_all[efx_ord[-1 - d]];
            fill(6, y + EFX_ROW_H / 2, BOT_W - 12, 1, C_BORDER);
            snprintf(t, sizeof t, " %s ", efx_pgroup(a));
            fill(10, y + 3, text_w(&font_small, t), 13, C_BG);
            text(&font_small, 10, y + 3, t, C_ACCENT2);
            continue;
        }
        a = &efx_all[efx_ord[d]];
        if (d == efx_psel) round_rect(2, y, BOT_W - 4, EFX_ROW_H - 1, 5, C_SURF2);
        if (a->light != '-') round_rect(6, y + 6, 6, 6, 3, efx_light_c(a->light));
        text(&font_body, 17, y + 2, a->name, a->planned ? C_TXT : C_MUTED);
        if (a->planned) text_r(&font_small, BOT_W - 34, y + 4, "prévu", C_OK);
        if (a->film) text(&font_small, BOT_W - 28, y + 4, "PS1", C_ACCENT2);
    }
    if (!efx_ord_n) text_c(&font_body, 0, 110, BOT_W, "liste vide", C_MUTED);
    fill(0, EFX_PBTN_Y - 14, BOT_W, SCR_H - EFX_PBTN_Y + 14, C_SURF);
    round_rect(6, EFX_PBTN_Y - 10, 6, 6, 3, C_OK); round_rect(13, EFX_PBTN_Y - 10, 6, 6, 3, C_WARN); round_rect(20, EFX_PBTN_Y - 10, 6, 6, 3, C_DANGER);
    text(&font_small, 30, EFX_PBTN_Y - 14, "rendu TI · gris : pas prévu · Select : aide", C_MUTED);
    button(4, EFX_PBTN_Y, 152, 21, c ? "A  Partager" : "", c ? 1 : 0);
    button(164, EFX_PBTN_Y, 152, 21, efx_cmp_on ? "X  Arrêter la comparaison" : c && c->film ? "X  Comparer en PS1" : "X  (pas de film PS1)", 0);
    snprintf(t, sizeof t, "▲▼ choisir · ◀▶ groupe · Y tri : %s · B retour", EFX_PSORT[efx_psort]);
    text(&font_small, 4, 228, t, C_MUTED);
}

/* ◀ ▶: the first row of the previous / next group */
static void efx_pick_group(int dir)
{
    char g[64];
    int i = efx_psel;
    if (!efx_ord_n) return;
    snprintf(g, sizeof g, "%s", efx_pgroup(&efx_all[efx_ord[i]]));
    if (dir > 0) {
        while (i < efx_ord_n - 1 && !strcmp(efx_pgroup(&efx_all[efx_ord[i]]), g)) i++;
    } else {
        while (i > 0 && !strcmp(efx_pgroup(&efx_all[efx_ord[i - 1]]), g)) i--;
        if (i > 0) { i--; snprintf(g, sizeof g, "%s", efx_pgroup(&efx_all[efx_ord[i]]));
                     while (i > 0 && !strcmp(efx_pgroup(&efx_all[efx_ord[i - 1]]), g)) i--; }
    }
    efx_psel = i;
}

/* ---- the shared reporter (studio_rep.inc, point 3): a note typed or dictated, on the whole
   picture, a point or a zone of the PS1 or the TI; fxtds applies it (key = "effect") ---- */
static const char *const efx_rep_kinds[] = { "mal cadré", "trop petit", "trop grand", "illisible", "durée / rythme",
                                             "il manque un élément", "partage à revoir", "autre" };
static const char *const efx_rep_ids[] = { "framing", "small", "big", "unreadable", "timing", "missing", "sharing",
                                           "other" };   /* reports.KINDS['effects'] */

/* PS1 256x240 at 5/6 (213x200), TI 160x100 at x2 (320x200), above the bar */
static int efx_rep_draw(int side, int *x0, int *y0, int *w, int *h, int *num, int *den)
{
    int ps, ti, x, y;
    efx_frames(&ps, &ti);
    if (side == 0) {
        const u8 *fr;
        if (!efx_ps.fr) return 0;
        fr = efx_ps.fr + (size_t)ps * efx_ps.w * efx_ps.h;
        *w = efx_ps.w; *h = efx_ps.h; *num = 5; *den = 6;
        *x0 = (BOT_W - *w * 5 / 6) / 2; *y0 = 0;
        for (y = 0; y < *h * 5 / 6 && y < REP_BAR; y++)
            for (x = 0; x < *w * 5 / 6; x++) *at(*x0 + x, y) = efx_ps.pal[fr[(y * 6 / 5) * efx_ps.w + x * 6 / 5]];
        return 1;
    }
    if (!efx_ti.fr || !efx_ti.n) return 0;
    *w = FX_W; *h = FX_H; *num = 2; *den = 1; *x0 = 0; *y0 = 1;
    st_fx_blit(&efx_ti, ti, 0, 0, FX_W, FX_H, 0, 1, 2);
    return 1;
}

static void efx_rep_context(FILE *f)
{
    int ps, ti;
    efx_frames(&ps, &ti);
    fprintf(f, ", \"frame_ps\": %d, \"frame_ti\": %d", ps, ti);
    if (efx_var) { fputs(", \"variant\": ", f); st_json_str(f, efx_vars[efx_var - 1].name); }
}

static void efx_rep_sent(const char *text_, const char *kind)
{
    (void)text_; (void)kind;
    efx_rows[efx_sel].open++;
    efx_sent++;
}

static void efx_rep_freeze(int on)
{
    if (on && !efx_frozen) efx_held = osGetTime() - efx_t0;
    if (!on && efx_frozen) efx_t0 = osGetTime() - efx_held;
    efx_frozen = on;
    efx_dirty_top = 1;
}

static RepMode efx_rep = { EFX_DIR "/out", "", { "PS1", "TI" }, efx_rep_draw, efx_rep_context, efx_rep_kinds,
                           efx_rep_ids, 8, efx_rep_sent, efx_rep_freeze };

static void efx_report(void)
{
    snprintf(efx_rep.subject, sizeof efx_rep.subject, "\"studio\": \"effects\", \"effect\": \"%s\"", efx_rows[efx_sel].id);
    efx_menu = 0;                              /* closing the report comes back to the detail */
    rep_open(&efx_rep, 1);
    efx_dirty_top = 1;
}

#define EFX_MENU_N 10
#define EFX_MENU_Y 26                            /* the panel's first row, and the pitch */
#define EFX_MENU_H 18
#define EFX_JOB_Y 209                             /* the request's strip, above the footer */
/* the effect to share with, from ID.txt's last line "EID|name" */
static void efx_share_target(char *id, size_t ni, char *name, size_t nn)
{
    const char *bar = strchr(efx_fig[14], '|');
    id[0] = name[0] = 0;
    if (!bar) return;
    snprintf(id, ni, "%.*s", (int)(bar - efx_fig[14]), efx_fig[14]);
    snprintf(name, nn, "%s", bar + 1);
}

/* an effect made by a routine (a generator's code), not by pictures: no images, no layers */
static int efx_routine(void) { return !strncmp(efx_rows[efx_sel].kind, "générateur", 11); }

static void efx_menu_label(int k, char *t, size_t n)
{
    char sid[24], sname[64];
    const char *plus = strstr(efx_rows[efx_sel].verdict, " +");
    switch (k) {
    case 0: if (efx_var) snprintf(t, n, "Retenir la variante %s", efx_vars[efx_var - 1].name);
            else snprintf(t, n, "Garder la banque filmée");
            break;
    case 1: efx_share_target(sid, sizeof sid, sname, sizeof sname);
            if (sid[0]) snprintf(t, n, "Partager… (proche : %s)", sname); else snprintf(t, n, "Partager… (choisir dans le jeu)");
            break;
    case 2: snprintf(t, n, "Abandonner cet effet"); break;
    case 3: if (plus) snprintf(t, n, "Valider la proposition de Claude : %.*s", (int)(plus - efx_rows[efx_sel].verdict), efx_rows[efx_sel].verdict);
            else snprintf(t, n, "Proposition de Claude : aucune ici");
            break;
    case 4: if (efx_asking()) snprintf(t, n, "%s%.*s", efx_asking() == 2 ? "Claude prépare 3 variantes" : "3 variantes demandées à Claude",
                                       (int)(osGetTime() / 400 % 4), "...");
            else snprintf(t, n, efx_nvar ? "Demander 3 autres variantes à Claude" : "Demander 3 variantes à Claude");
            break;
    case 5: if (efx_routine()) { snprintf(t, n, "Images : effet en routine, pas d'images"); break; }
            efx_img_load();
            if (efx_img_n) snprintf(t, n, "Images gardées… (%d/%d)", efx_img_kept(), efx_img_n);
            else snprintf(t, n, "Images : pas encore de carte (PC)");
            break;
    case 6: if (efx_routine()) { snprintf(t, n, "Couches : effet en routine, pas de couches"); break; }
            efx_lay_load();
            if (efx_lay_n) snprintf(t, n, "Couches… (%d/%d cochées)", efx_lay_ticked(), efx_lay_n);
            else snprintf(t, n, "Couches : pas encore rendues (PC)");
            break;
    case 7: snprintf(t, n, "Ton… (lumière %+d, contraste %+d)", efx_tone[0], efx_tone[1]); break;
    case 8: snprintf(t, n, !efx_ai[0] ? "Description de Claude : pas encore" : efx_ai[0] == 'p' ? "Valider la description de Claude"
                             : "Description de Claude : validée"); break;
    default: snprintf(t, n, "Note : dictée ou écrite, sur l'image"); break;
    }
}

/* a row that can do nothing here: drawn grey, its tap says why */
static int efx_menu_off(int k)
{
    switch (k) {
    case 3: return !strstr(efx_rows[efx_sel].verdict, " +");
    case 4: return efx_asking();
    case 5: if (efx_routine()) return 1; efx_img_load(); return !efx_img_n;
    case 6: if (efx_routine()) return 1; efx_lay_load(); return !efx_lay_n;
    case 8: return efx_ai[0] != 'p';
    default: return 0;
    }
}

static void efx_menu_apply(void)
{
    EfxRow *r = &efx_rows[efx_sel];
    switch (efx_msel) {
    case 0: if (efx_var) {
                efx_out_variant = efx_vars[efx_var - 1].name;
                if (!efx_out("verdict", "variant", NULL, NULL)) {
                    snprintf(r->verdict, sizeof r->verdict, "variante %s", efx_vars[efx_var - 1].name);
                    say("Variante retenue : écrit, le PC le relève");
                }
            } else if (!efx_out("verdict", "keep", NULL, NULL)) { snprintf(r->verdict, sizeof r->verdict, "garder"); say("Garder : écrit, le PC le relève"); }
            break;
    case 1: efx_pick_open(); return;
    case 2: if (!efx_out("verdict", "drop", NULL, NULL)) { snprintf(r->verdict, sizeof r->verdict, "abandonner"); say("Abandon écrit, le PC le relève"); } break;
    case 5: if (efx_routine()) { say("Effet en routine (code) : il n'a pas d'images à trier"); return; }
            efx_img_load();
            if (!efx_img_n) { say("Pas de carte des images : fft-effects images sur le PC"); return; }
            efx_var_show(0); efx_img_page = 1; bot_dirty = 1; efx_dirty_top = 1;
            return;
    case 7: efx_tone_page = 1; bot_dirty = 1; return;
    case 8: if (efx_ai[0] != 'p') { say(efx_ai[0] ? "Description déjà validée" : "Claude n'a pas encore décrit cet effet"); return; }
            if (!efx_out("ai", "approved", NULL, NULL)) { efx_ai[0] = 'a'; say("Description de Claude validée : envoyée au PC"); }
            break;
    case 6: if (efx_routine()) { say("Effet en routine (code) : il n'a pas de couches"); return; }
            efx_lay_load();
            if (!efx_lay_n) { say("Pas de couches : fft-effects layers sur le PC"); return; }
            efx_var_show(0); efx_lay_page = 1; bot_dirty = 1; efx_dirty_top = 1;
            return;
    case 4: if (efx_asking()) { say("Déjà demandé : les 3 variantes s'afficheront ici"); return; }
            if (!efx_out("ask", "variants", NULL, NULL))
                say(!efx_pc ? "PC absent : demande gardée, elle partira à son retour"
                    : efx_pc == 1 && !efx_claude ? "Demandé : aucune session Claude n'écoute encore" : "Demandé à Claude : 3 variantes");
            bot_dirty = 1;
            return;                              /* the panel stays: its row and its strip follow the request */
    case 3: { char *plus = strstr(r->verdict, " +");
              if (!plus) { say("Claude n'a rien proposé pour cet effet"); return; }
              if (!efx_out("approve", NULL, NULL, NULL)) { *plus = 0; say("Proposition de Claude validée : envoyée au PC"); } }
            break;
    default: efx_report(); return;
    }
    efx_menu = 0; efx_dirty_top = 1; bot_dirty = 1;
}

/* ---- drawing ---- */

static void efx_info(int x, int y, int w, const EfxRow *r)
{
    char t[96];
    text_wrap(&font_title, x, y, w, 2, r->name, C_TXT);
    y += 2 * font_title.line + 2;
    snprintf(t, sizeof t, "%s · %s%s", EFX_TIER(r), r->cat, r->monster ? " · monstre" : "");
    y += text_wrap(&font_body, x, y, w, 2, t, C_ACCENT2) * font_body.line + 4;
    snprintf(t, sizeof t, "%s · %s · %s", r->id, r->kind, r->size);
    text(&font_small, x, y, t, C_MUTED); y += font_small.line + 4;
    if (!strncmp(r->kind, "générateur", 11)) {   /* made by code: nothing to pick among pictures */
        y += text_wrap(&font_small, x, y, w, 2, "Fait par une routine (code), pas par des images : ni couches ni images à trier.", C_WARN) * font_small.line + 4;
    }
    if (r->tier == 4 && efx_page == 0) {          /* a forgotten effect: Claude's suggestion, nothing filmed */
        text(&font_small, x, y, "Suggestion de Claude (hors plan) :", C_WARN); y += font_small.line;
        y += text_wrap(&font_small, x, y, w, 4, r->note, C_TXT) * font_small.line + 4;
    }
    if (r->jobs[0] && efx_page == 0) { text(&font_small, x, y, "Métiers :", C_MUTED); y += font_small.line;
                       y += text_wrap(&font_small, x, y, w, 2, r->jobs, C_TXT) * font_small.line + 4; }
    if (r->covers[0] && efx_page == 0) { text(&font_small, x, y, "Couvrirait aussi :", C_ACCENT2); y += font_small.line;
                       y += text_wrap(&font_small, x, y, w, 2, r->covers, C_TXT) * font_small.line + 4; }
    if (r->plays[0] && efx_page == 0) { text(&font_small, x, y, "Joue :", C_MUTED); y += font_small.line;
                       y += text_wrap(&font_small, x, y, w, 3, r->plays, C_TXT) * font_small.line + 4; }
    if (r->reuse[0] && efx_page == 0) { text(&font_small, x, y, "Partage proposé avec :", C_WARN); y += font_small.line;
                       y += text_wrap(&font_small, x, y, w, 2, r->reuse, C_TXT) * font_small.line + 4; }
    if (r->group[0]) { text(&font_small, x, y, "Groupe mesuré :", C_ACCENT2); y += font_small.line;
                       y += text_wrap(&font_small, x, y, w, 2, r->group, C_TXT) * font_small.line + 4; }
    if (r->verdict[0] && strcmp(r->verdict, "-")) {
        snprintf(t, sizeof t, "Verdict : %s%s", r->verdict, r->open ? " · note en attente" : "");
        y += text_wrap(&font_small, x, y, w, 2, t, strstr(r->verdict, " +") ? C_WARN : C_OK) * font_small.line + 3;
    }
    if (efx_page == 1 && efx_fig[8][0]) {
        snprintf(t, sizeof t, "PS1 %s s · pas de film TI", efx_fig[5]);
        text(&font_small, x, y, t, C_TXT); y += font_small.line;
        text_wrap(&font_small, x, y, w, 3, efx_fig[8], C_WARN);
    } else if (efx_page == 1 && efx_fig[1][0]) {
        snprintf(t, sizeof t, "TI %s%s%s", efx_fig[1], r->light != '-' ? " · feu " : "", efx_light_w(r->light));
        text(&font_small, x, y, t, r->light != '-' ? efx_light_c(r->light) : C_OK); y += font_small.line;
        snprintf(t, sizeof t, "%s o · %s img · %s fps", efx_fig[2], efx_fig[3], efx_fig[4]);
        text(&font_small, x, y, t, C_TXT); y += font_small.line;
        snprintf(t, sizeof t, "PS1 %s s · TI %s s%s", efx_fig[5], efx_fig[6], efx_slow ? " · ralenti x1/4" : "");
        text(&font_small, x, y, t, C_TXT); y += font_small.line;
        if (efx_fig[7][0]) y += text_wrap(&font_small, x, y, w, 1, efx_fig[7], C_MUTED) * font_small.line;
        y += 3;
        if (efx_fig[13][0]) { text(&font_small, x, y, efx_fig[13], C_ACCENT2); y += font_small.line; }
        if (efx_fig[12][0]) { text(&font_small, x, y, "Couvre aussi :", C_MUTED); y += font_small.line;
                              y += text_wrap(&font_small, x, y, w, 2, efx_fig[12], C_TXT) * font_small.line; }
        if (efx_fig[11][0]) y += text_wrap(&font_small, x, y, w, 2, efx_fig[11], C_WARN) * font_small.line;
        else if (efx_fig[9][0]) { text(&font_small, x, y, "Proches :", C_MUTED);
                                  y += font_small.line + text_wrap(&font_small, x, y + font_small.line, w, 2, efx_fig[9], C_TXT) * font_small.line; }
    } else if (!r->film) text_wrap(&font_small, x, y, w, 3, "Pas encore filmé.", C_MUTED);
}

/* one line "Label : value" cut to the width, only while the screen has room: returns the new y */
static int efx_line(int x, int y, int w, const char *label, const char *v, u16 c)
{
    char t[160];
    if (!v[0] || !strcmp(v, "-") || y + font_small.line > SCR_H - 1) return y;
    snprintf(t, sizeof t, "%s%s", label, v);
    return y + text_wrap(&font_small, x, y, w, 1, t, c) * font_small.line;
}

/* under the list page's TI thumbnail (130 px wide, 120 px high): one line each, the
   decision's facts first, the rest while it fits */
static void efx_info_compact(int x, int y, int w, const EfxRow *r)
{
    char t[96];
    y += text_wrap(&font_body, x, y, w, 1, r->name, C_TXT) * font_body.line;
    snprintf(t, sizeof t, "%s · %s · %s", EFX_TIER(r), r->cat, r->size);
    y = efx_line(x, y, w, "", t, C_ACCENT2);
    y = efx_line(x, y, w, "Feu TI : ", efx_light_w(r->light), efx_light_c(r->light));
    if (r->verdict[0] && strcmp(r->verdict, "-")) {
        snprintf(t, sizeof t, "%s%s", r->verdict, r->open ? " · note" : "");
        y = efx_line(x, y, w, "Verdict : ", t, strstr(r->verdict, " +") ? C_WARN : C_OK);
    }
    y = efx_line(x, y, w, "Partage : ", r->reuse, C_WARN);
    y = efx_line(x, y, w, "Couvre : ", r->covers, C_TXT);
    y = efx_line(x, y, w, "Groupe : ", r->group, C_ACCENT2);
    y = efx_line(x, y, w, "Métiers : ", r->jobs, C_MUTED);
    efx_line(x, y, w, "Joue : ", r->plays, C_MUTED);
}

/* the decision panel is on the bottom screen: the TI moves up, x2, the PS1 a third beside */
static void efx_draw_decision_top(void)
{
    int ps, ti, x, y, k;
    char t[96];
    const int px = 2 * FX_W, pw = TOP_W - px, ph = 80;
    efx_frames(&ps, &ti);
    ti = efx_img_frame(ti);                         /* the kept images only, when some are dropped */
    int lay = efx_lay_page && efx_lay_n && !efx_lay_done;   /* the composite or a combo, until the PC's film is back */
    if (lay && efx_cmb_i >= 0) {                    /* filmed ahead by the PC: the exact film, at once */
        unsigned long long t = (efx_frozen ? efx_held : osGetTime() - efx_t0) / (efx_slow ? 4 : 1)
                               % ((unsigned long long)efx_cmb.n * efx_cmb.ms + 800);
        int f = (int)(t / efx_cmb.ms < (unsigned)efx_cmb.n ? t / efx_cmb.ms : (unsigned)efx_cmb.n - 1);
        st_fx_blit(&efx_cmb, f, 0, 0, FX_W, FX_H, 0, 20, 2);
        text(&font_small, 4, 20 + 2 * FX_H - 14, "film TI exact (calculé d'avance) · Y : le retenir", C_OK);
    } else if (lay) {
        efx_lay_blit(0, 20, 2);                     /* the ticked layers, an approximation */
        text(&font_small, 4, 20 + 2 * FX_H - 14, "aperçu console (approché) · Y : rendu exact sur le PC", C_WARN);
    } else if (efx_ti.fr) {
        st_fx_blit(&efx_ti, ti, 0, 0, FX_W, FX_H, 0, 20, 2);
        efx_last_ti = ti;
    } else text_c(&font_body, 0, 110, px, "pas de film TI", C_MUTED);
    text(&font_small, 4, 3, "TI", C_OK);
    if (efx_var) snprintf(t, sizeof t, "%s · variante %s", efx_rows[efx_sel].name, efx_vars[efx_var - 1].name);
    else snprintf(t, sizeof t, "%s", efx_rows[efx_sel].name);
    text_wrap(&font_small, 24, 3, px - 28, 1, t, efx_var ? C_ACCENT2 : C_TXT);
    if (efx_ps.fr) {                                /* every third pixel of the 240 middle columns */
        const u8 *fr = efx_ps.fr + (size_t)ps * efx_ps.w * efx_ps.h;
        int x0 = efx_ps.w > 3 * pw ? (efx_ps.w - 3 * pw) / 2 : 0;
        for (y = 0; y < ph && 3 * y < efx_ps.h; y++)
            for (x = 0; x < pw && x0 + 3 * x < efx_ps.w; x++)
                *at(px + x, 20 + y) = efx_ps.pal[fr[3 * y * efx_ps.w + x0 + 3 * x]];
        efx_last_ps = ps;
    }
    text(&font_small, px + 3, 3, "PS1", RGB(255, 255, 255));
    y = 20 + ph + 4;
    k = px + 3;
    {
        char l = efx_var ? efx_vars[efx_var - 1].light : efx_rows[efx_sel].light;
        if (l != '-' && !efx_img_active()) {
            round_rect(k, y + 2, 9, 9, 4, efx_light_c(l));
            text(&font_small, k + 13, y, efx_light_w(l), efx_light_c(l));
            y += font_small.line + 2;
        }
    }
    if (lay && efx_cmb_i >= 0) {
        int by = efx_cmbs[efx_cmb_i].bytes, fp = efx_cmbs[efx_cmb_i].fps10;
        int r = fp >= 100 ? 0 : fp < 60 ? 2 : 1, i = by <= 4096 ? 0 : by > 6144 ? 2 : 1;
        char l = "gor"[r > i ? r : i];
        round_rect(k, y + 2, 9, 9, 4, efx_light_c(l));
        snprintf(t, sizeof t, "%d/%d couches", efx_lay_ticked(), efx_lay_n); text(&font_small, k + 13, y, t, efx_light_c(l)); y += font_small.line;
        snprintf(t, sizeof t, "%d,%d fps", fp / 10, fp % 10); text(&font_small, k, y, t, C_TXT); y += font_small.line;
        snprintf(t, sizeof t, "%d o", by); text(&font_small, k, y, t, C_TXT); y += font_small.line;
        text(&font_small, k, y, "exact", C_OK); y += font_small.line;
    } else if (lay) {
        round_rect(k, y + 2, 9, 9, 4, efx_light_c(efx_lay_light));
        snprintf(t, sizeof t, "%d/%d couches", efx_lay_ticked(), efx_lay_n); text(&font_small, k + 13, y, t, efx_light_c(efx_lay_light)); y += font_small.line;
        snprintf(t, sizeof t, "~%d/%d img", efx_lay_imgs, efx_lay_frames); text(&font_small, k, y, t, C_TXT); y += font_small.line;
        snprintf(t, sizeof t, "~%d,%d fps", efx_lay_fps10 / 10, efx_lay_fps10 % 10); text(&font_small, k, y, t, C_TXT); y += font_small.line;
        snprintf(t, sizeof t, "~%d o", efx_lay_bytes); text(&font_small, k, y, t, C_TXT); y += font_small.line;
    } else if (efx_img_active()) {
        int bytes, fps10;
        char l;
        efx_img_figures(&bytes, &fps10, &l);
        round_rect(k, y + 2, 9, 9, 4, efx_light_c(l));
        snprintf(t, sizeof t, "%d/%d img", efx_img_kept(), efx_img_n); text(&font_small, k + 13, y, t, efx_light_c(l)); y += font_small.line;
        snprintf(t, sizeof t, "%d,%d fps", fps10 / 10, fps10 % 10); text(&font_small, k, y, t, C_TXT); y += font_small.line;
        snprintf(t, sizeof t, "~%d o", bytes); text(&font_small, k, y, t, C_TXT); y += font_small.line;
    } else if (efx_var) {
        const EfxVar *v = &efx_vars[efx_var - 1];
        long c = atol(v->cyc);
        snprintf(t, sizeof t, "%s fps", v->fps); text(&font_small, k, y, t, C_TXT); y += font_small.line;
        snprintf(t, sizeof t, "%s o", v->bytes); text(&font_small, k, y, t, C_TXT); y += font_small.line;
        if (c) snprintf(t, sizeof t, "pic %ldk cyc", c / 1000); else snprintf(t, sizeof t, "cycles : mesure…");
        text(&font_small, k, y, t, !c ? C_MUTED : c > 418810 ? C_DANGER : c > 310000 ? C_WARN : C_TXT); y += font_small.line;
    } else if (efx_fig[1][0]) {
        const char *pk = strstr(efx_fig[13], "pic ");
        snprintf(t, sizeof t, "%s fps", efx_fig[4]); text(&font_small, k, y, t, C_TXT); y += font_small.line;
        snprintf(t, sizeof t, "%s o", efx_fig[2]); text(&font_small, k, y, t, C_TXT); y += font_small.line;
        snprintf(t, sizeof t, "%s img", efx_fig[3]); text(&font_small, k, y, t, C_TXT); y += font_small.line;
        if (pk) {                                    /* "68000 : pic 245k / 310k (livré)" */
            long c = atol(pk + 4);
            snprintf(t, sizeof t, "pic %ldk cyc", c);
            text(&font_small, k, y, t, c > 418 ? C_DANGER : c > 310 ? C_WARN : C_TXT); y += font_small.line;
        }
    }
    if (efx_slow) { text(&font_small, k, y, "x1/4", C_WARN); y += font_small.line; }
    if (efx_rows[efx_sel].verdict[0] && strcmp(efx_rows[efx_sel].verdict, "-"))
        text_wrap(&font_small, k, y, pw - 5, 4, efx_rows[efx_sel].verdict, C_OK);
}

static void efx_draw_top(void)
{
    int ps, ti, x, y;
    target(studio_top, TOP_W);
    fill(0, 0, TOP_W, SCR_H, C_BG);
    if (efx_page == 1 && efx_menu && efx_pick && efx_cmp_on && efx_psel < efx_ord_n && efx_loaded == efx_sel) {
        efx_draw_cmp_top();                         /* X in the share picker: the two PS1 films */
        target(bot_img, BOT_W);
        return;
    }
    if (efx_page == 1 && efx_menu && efx_loaded == efx_sel) {
        efx_draw_decision_top();
        if (efx_ai[0] && efx_ai[1] == '|') {        /* Claude's look (fxai): its sentence, under the films */
            char t[200];
            const char *bar = strchr(efx_ai + 2, '|');
            snprintf(t, sizeof t, "%s %.*s", efx_ai[0] == 'p' ? "Claude :" : "Claude (validé) :",
                     bar ? (int)(bar - efx_ai - 2) : 150, efx_ai + 2);
            fill(0, SCR_H - 15, TOP_W, 15, C_SURF);
            text_wrap(&font_small, 4, SCR_H - 14, TOP_W - 8, 1, t, efx_ai[0] == 'p' ? C_ACCENT2 : C_OK);
        }
        target(bot_img, BOT_W);
        return;
    }
    if (efx_ps.fr && efx_loaded == efx_sel) {
        const u8 *fr;
        int ox = 0, oy = (SCR_H - efx_ps.h) / 2, pw = efx_page == 0 && efx_ps.w > EFX_PS_W ? EFX_PS_W : efx_ps.w;
        efx_frames(&ps, &ti);
        fr = efx_ps.fr + (size_t)ps * efx_ps.w * efx_ps.h;
        for (y = 0; y < efx_ps.h; y++)
            for (x = 0; x < pw; x++) *at(ox + x, oy + y) = efx_ps.pal[fr[y * efx_ps.w + x]];
        text(&font_small, 4, 2, "PS1 original", RGB(255, 255, 255));
        efx_last_ps = ps;
        if (efx_page == 0 && efx_ti.fr) {          /* the TI beside it, small: A opens its detail */
            st_fx_blit(&efx_ti, ti, (FX_W - EFX_THUMB_W) / 2, 0, EFX_THUMB_W, FX_H, EFX_THUMB_X, 0, 1);
            fill(EFX_THUMB_X, FX_H, EFX_THUMB_W, 13, C_SURF);
            text(&font_small, EFX_THUMB_X + 3, FX_H + 1, "TI · A : détail", C_OK);
            efx_last_ti = ti;
        }
    } else {
        text_c(&font_huge, 0, 70, 256, "PS1", C_SURF2);
        text_c(&font_body, 0, 120, 256, efx_page ? "film absent" : efx_rows[efx_sel].film ? "chargement…" : "pas encore filmé", C_MUTED);
    }
    if (efx_n) {
        int below = efx_page == 0 && efx_ti.fr && efx_loaded == efx_sel;   /* under the TI thumbnail */
        if (below) efx_info_compact(264, FX_H + 16, TOP_W - 268, &efx_rows[efx_sel]);
        else efx_info(264, 8, TOP_W - 270, &efx_rows[efx_sel]);
    }
    target(bot_img, BOT_W);
}

/* the grid: 6 a row, 4 rows; a cell the image's first frame, its centre (96x60) at half */
#define EFX_IMG_COLS 6
#define EFX_IMG_ROWS 4
#define EFX_IMG_Y 26
static void efx_img_cell(int i, int *x, int *y)
{
    int k = i - efx_img_top * EFX_IMG_COLS;
    *x = 4 + (k % EFX_IMG_COLS) * 52;
    *y = EFX_IMG_Y + (k / EFX_IMG_COLS) * 44;
}

static void efx_img_draw(void)
{
    int i, xx, yy, bytes, fps10;
    char t[120], l;
    snprintf(t, sizeof t, "Images · %s", efx_rows[efx_sel].name);
    header(t, C_ACCENT);
    for (i = efx_img_top * EFX_IMG_COLS; i < efx_img_n && i < (efx_img_top + EFX_IMG_ROWS) * EFX_IMG_COLS; i++) {
        int x, y, f = efx_img_rep[i];
        efx_img_cell(i, &x, &y);
        if (i == efx_img_sel) fill(x - 2, y - 2, 52, 34, C_ACCENT);
        fill(x, y, 48, 30, C_SURF2);
        if (f >= 0 && efx_ti.fr && f < efx_ti.n) {
            const u8 *fr = efx_ti.fr + (size_t)f * FX_FS(&efx_ti);
            for (yy = 0; yy < 30; yy++)
                for (xx = 0; xx < 48; xx++) {
                    int px = 32 + 2 * xx, py = 20 + 2 * yy;
                    u16 c = st_c565[fr[py * (efx_ti.w / 4) + (px >> 2)] >> (6 - 2 * (px & 3)) & 3];
                    if (!efx_img_keep[i] && ((xx ^ yy) & 1)) c = C_BG;      /* dropped: greyed out */
                    *at(x + xx, y + yy) = c;
                }
        }
        snprintf(t, sizeof t, "%d%s", i + 1, efx_img_keep[i] ? "" : " ✕");
        text(&font_small, x, y + 30, t, efx_img_keep[i] ? C_MUTED : C_DANGER);
    }
    efx_img_figures(&bytes, &fps10, &l);
    fill(0, 203, BOT_W, 37, C_SURF);
    round_rect(4, 207, 9, 9, 4, efx_light_c(l));
    snprintf(t, sizeof t, "%d/%d images · ~%d,%d Ko · %d,%d fps · %s", efx_img_kept(), efx_img_n,
             bytes / 1024, bytes % 1024 * 10 / 1024, fps10 / 10, fps10 % 10, efx_light_w(l));
    text(&font_small, 17, 205, t, efx_light_c(l));
    efx_job_draw(203);
    text(&font_small, 4, 222, "A garde/retire · X tout · Y rendu exact PC · B retour", C_MUTED);
}

static void efx_img_apply(void)
{
    char v[400];
    int i, n = 0;
    if (efx_img_kept() == efx_img_n) { say("Toutes les images sont gardées : rien à retenir"); return; }
    v[0] = 0;
    for (i = 0; i < efx_img_n; i++)
        if (efx_img_keep[i]) n += snprintf(v + n, sizeof v - n, "%s%d", n ? "," : "", efx_img_src[i]);
    if (!efx_out("frames", v, NULL, NULL)) say("Images envoyées : le PC calcule le film exact (~3 s)");
}

static void efx_img_keys(u32 down)
{
    int step = down & (KEY_DRIGHT | KEY_CPAD_RIGHT) ? 1 : down & (KEY_DLEFT | KEY_CPAD_LEFT) ? -1
             : down & (KEY_DDOWN | KEY_CPAD_DOWN) ? EFX_IMG_COLS : down & (KEY_DUP | KEY_CPAD_UP) ? -EFX_IMG_COLS : 0;
    if (down & KEY_B) { efx_img_page = 0; bot_dirty = 1; efx_dirty_top = 1; return; }
    if (step) {
        int to = efx_img_sel + step;
        efx_img_sel = to < 0 ? 0 : to >= efx_img_n ? efx_img_n - 1 : to;
        if (efx_img_sel < efx_img_top * EFX_IMG_COLS) efx_img_top = efx_img_sel / EFX_IMG_COLS;
        if (efx_img_sel >= (efx_img_top + EFX_IMG_ROWS) * EFX_IMG_COLS) efx_img_top = efx_img_sel / EFX_IMG_COLS - EFX_IMG_ROWS + 1;
    }
    if (down & KEY_A) { efx_img_keep[efx_img_sel] ^= 1; if (!efx_img_kept()) efx_img_keep[efx_img_sel] = 1; efx_t0 = osGetTime(); }
    if (down & KEY_X) { int i; for (i = 0; i < efx_img_n; i++) efx_img_keep[i] = 1; }
    if (down & KEY_Y) efx_img_apply();
    if (down) { bot_dirty = 1; efx_dirty_top = 1; }
}

static void efx_img_touch(int x, int y)
{
    int i;
    for (i = efx_img_top * EFX_IMG_COLS; i < efx_img_n && i < (efx_img_top + EFX_IMG_ROWS) * EFX_IMG_COLS; i++) {
        int cx, cy;
        efx_img_cell(i, &cx, &cy);
        if (x >= cx && x < cx + 48 && y >= cy && y < cy + 42) {
            efx_img_sel = i; efx_img_keys(KEY_A); return;
        }
    }
}

#define EFX_LAY_ROWS 8
#define EFX_LAY_Y 26
#define EFX_LAY_H 22
static void efx_lay_draw(void)
{
    int i;
    char t[120];
    snprintf(t, sizeof t, "Couches · %s", efx_rows[efx_sel].name);
    header(t, C_ACCENT);
    for (i = efx_lay_top; i < efx_lay_n && i < efx_lay_top + EFX_LAY_ROWS; i++) {
        int y = EFX_LAY_Y + (i - efx_lay_top) * EFX_LAY_H;
        EfxLay *L = &efx_lays[i];
        if (i == efx_lay_sel) round_rect(4, y, BOT_W - 8, EFX_LAY_H - 2, 5, C_SURF2);
        round_rect(10, y + 4, 13, 13, 3, L->tick ? C_OK : C_SURF);
        if (L->tick) text(&font_small, 12, y + 4, "✓", RGB(255, 255, 255));
        snprintf(t, sizeof t, "%s · %s", L->name, L->title);
        text(&font_body, 30, y + 3, t, L->tick ? C_TXT : C_MUTED);
    }
    fill(0, 203, BOT_W, 37, C_SURF);
    if (efx_cmb_i >= 0) {                            /* filmed ahead: exact figures, no PC round trip */
        int by = efx_cmbs[efx_cmb_i].bytes, fp = efx_cmbs[efx_cmb_i].fps10;
        snprintf(t, sizeof t, "%d/%d couches · %d,%d Ko · %d,%d fps · exact (calculé d'avance)", efx_lay_ticked(), efx_lay_n,
                 by / 1024, by % 1024 * 10 / 1024, fp / 10, fp % 10);
        text(&font_small, 6, 205, t, C_OK);
    } else {
        round_rect(4, 207, 9, 9, 4, efx_light_c(efx_lay_light));
        snprintf(t, sizeof t, "%d/%d couches · ~%d img · ~%d,%d Ko · ~%d,%d fps · %s", efx_lay_ticked(), efx_lay_n, efx_lay_imgs,
                 efx_lay_bytes / 1024, efx_lay_bytes % 1024 * 10 / 1024, efx_lay_fps10 / 10, efx_lay_fps10 % 10, efx_light_w(efx_lay_light));
        text(&font_small, 17, 205, t, efx_light_c(efx_lay_light));
    }
    efx_job_draw(203);
    text(&font_small, 4, 222, efx_cmb_i >= 0 ? "A coche (film exact en haut) · X proposé · Y retenir · B"
                                             : "A coche (aperçu en haut) · X proposé · Y rendu exact PC · B", C_MUTED);
}

static void efx_lay_apply(void)
{
    char v[200];
    int i, n = 0;
    v[0] = 0;
    for (i = 0; i < efx_lay_n; i++)
        if (efx_lays[i].tick) n += snprintf(v + n, sizeof v - n, "%s%s", n ? "," : "", efx_lays[i].name);
    if (!n) { say("Aucune couche cochée"); return; }
    if (!efx_out("layers", v, NULL, NULL))
        say(efx_cmb_i >= 0 ? "Couches retenues : le PC les enregistre (film déjà calculé)"
                           : "Couches envoyées : le PC calcule le film exact (~5-10 s)");
}

static void efx_lay_keys(u32 down)
{
    if (down & KEY_B) { efx_lay_page = efx_lay_done = 0; bot_dirty = 1; efx_dirty_top = 1; return; }
    if (down & (KEY_DDOWN | KEY_CPAD_DOWN) && efx_lay_sel < efx_lay_n - 1) efx_lay_sel++;
    if (down & (KEY_DUP | KEY_CPAD_UP) && efx_lay_sel > 0) efx_lay_sel--;
    if (efx_lay_sel < efx_lay_top) efx_lay_top = efx_lay_sel;
    if (efx_lay_sel >= efx_lay_top + EFX_LAY_ROWS) efx_lay_top = efx_lay_sel - EFX_LAY_ROWS + 1;
    if (down & KEY_A) { efx_lay_done = 0; efx_lays[efx_lay_sel].tick ^= 1; efx_lay_estimate(); efx_cmb_pick(); efx_t0 = osGetTime(); }
    if (down & KEY_X) { efx_lay_done = 0; efx_lay_loaded = -1; efx_lay_load(); efx_lay_page = 1; }   /* back to the proposal */
    if (down & KEY_Y) efx_lay_apply();
    if (down) { bot_dirty = 1; efx_dirty_top = 1; }
}

static void efx_lay_touch(int x, int y)
{
    int i = efx_lay_top + (y - EFX_LAY_Y) / EFX_LAY_H;
    (void)x;
    if (y >= EFX_LAY_Y && i >= efx_lay_top && i < efx_lay_n && i < efx_lay_top + EFX_LAY_ROWS) { efx_lay_sel = i; efx_lay_keys(KEY_A); }
}

/* the tone: two knobs like a sprite's look; « Filmer » asks the PC for the variant ton-lLcC
   (the bank re-quantised, filmed in the battle), back as a variant at the next push */
static void efx_tone_draw(void)
{
    static const char *name[2] = { "Lumière", "Contraste" };
    static const char *what[2] = { "+ : plus de halo et de blanc", "+ : blanc et vide plus francs" };
    char t[96];
    int k;
    snprintf(t, sizeof t, "Ton · %s", efx_rows[efx_sel].name);
    header(t, C_ACCENT);
    for (k = 0; k < 2; k++) {
        int y = 40 + k * 56, i;
        if (k == efx_tone_sel) round_rect(6, y - 4, BOT_W - 12, 50, 6, C_SURF2);
        text(&font_body, 16, y, name[k], C_TXT);
        text(&font_small, 16, y + 20, what[k], C_MUTED);
        for (i = -3; i <= 3; i++) {
            int x = 160 + (i + 3) * 21;
            round_rect(x, y + 2, 18, 18, 4, i == efx_tone[k] ? C_ACCENT : C_SURF);
            snprintf(t, sizeof t, "%+d", i);
            text_c(&font_small, x, y + 4, 18, i ? t : "0", i == efx_tone[k] ? RGB(255, 255, 255) : C_MUTED);
        }
    }
    text(&font_small, 16, 152, "Le ton se calcule sur le PC (export + film, ~3 s) :", C_MUTED);
    text(&font_small, 16, 166, "A lance le calcul ; le nouveau film TI s'affiche seul,", C_MUTED);
    text(&font_small, 16, 180, "avec sa taille et ses fps (en haut).", C_MUTED);
    efx_job_draw(200);
    fill(0, 227, BOT_W, 13, C_SURF);
    text(&font_small, 4, 228, "▲▼ réglage · ◀▶ valeur · A calculer sur le PC · B retour", C_MUTED);
}

static void efx_tone_keys(u32 down)
{
    int *v = &efx_tone[efx_tone_sel];
    if (down & KEY_B) { efx_tone_page = 0; bot_dirty = 1; return; }
    if (down & (KEY_DUP | KEY_CPAD_UP | KEY_DDOWN | KEY_CPAD_DOWN)) efx_tone_sel ^= 1;
    if (down & (KEY_DRIGHT | KEY_CPAD_RIGHT) && *v < 3) (*v)++;
    if (down & (KEY_DLEFT | KEY_CPAD_LEFT) && *v > -3) (*v)--;
    if (down & (KEY_A | KEY_Y)) {
        char val[16];
        if (!efx_tone[0] && !efx_tone[1]) say("Ton neutre : c'est la banque filmée");
        else {
            snprintf(val, sizeof val, "%d,%d", efx_tone[0], efx_tone[1]);
            if (!efx_out("tone", val, NULL, NULL)) say("Ton envoyé : le PC calcule le film (~3 s)");
        }
    }
    if (down) bot_dirty = 1;
}

static void efx_tone_touch(int x, int y)
{
    int k = (y - 36) / 56, i = (x - 160) / 21 - 3;
    if (k < 0 || k > 1 || x < 160 || i > 3) return;
    efx_tone_sel = k; efx_tone[k] = i; bot_dirty = 1;
}

static void efx_draw_bottom(void)
{
    int i, ps, ti;
    char t[80];
    if (rep_active()) { rep_draw(); return; }
    if (efx_page == 1 && efx_menu && efx_pick) { efx_pick_draw(); return; }
    if (efx_page == 1 && efx_menu && efx_img_page) { efx_img_draw(); return; }
    if (efx_page == 1 && efx_menu && efx_lay_page) { efx_lay_draw(); return; }
    if (efx_page == 1 && efx_menu && efx_tone_page) { efx_tone_draw(); return; }
    if (efx_page == 1 && efx_menu) {
        snprintf(t, sizeof t, "Décision · %s", efx_rows[efx_sel].name);
        header(t, C_ACCENT);
        for (i = 0; i < EFX_MENU_N; i++) {
            char l[96];
            int y = EFX_MENU_Y + i * EFX_MENU_H;
            efx_menu_label(i, l, sizeof l);
            if (i == efx_msel) round_rect(6, y, BOT_W - 12, EFX_MENU_H - 1, 6, C_SURF2);
            text_wrap(&font_body, 16, y + 1, BOT_W - 24, 1, l, efx_menu_off(i) ? C_MUTED : C_TXT);
        }
        if (!efx_job.state || strcmp(efx_job.key, efx_rows[efx_sel].id)) efx_link_draw(EFX_JOB_Y);
        efx_job_draw(EFX_JOB_Y);
        fill(0, 227, BOT_W, 13, C_SURF);
        if (efx_nvar) snprintf(t, sizeof t, "▲▼ choisir · A valider · ◀▶ variante %d/%d · B fermer", efx_var, efx_nvar);
        else snprintf(t, sizeof t, "▲▼ choisir · A valider · B fermer");
        text(&font_small, 4, 228, t, C_MUTED);
        return;
    }
    if (efx_page == 1) {
        snprintf(t, sizeof t, "TI · %s", efx_rows[efx_sel].name);
        header(t, C_OK);
        if (efx_ti.fr) {
            efx_frames(&ps, &ti);
            st_fx_blit(&efx_ti, ti, 0, 0, FX_W, FX_H, 0, 27, 2);
            efx_last_ti = ti;
        } else {
            text_c(&font_body, 0, 100, BOT_W, "pas de film TI", C_MUTED);
            if (efx_fig[8][0]) text_c(&font_small, 0, 124, BOT_W, efx_fig[8], C_WARN);
        }
        fill(0, 227, BOT_W, 13, C_SURF);
        text(&font_small, 4, 228, "◀ L / R ▶ effet · A rejouer · Y ralenti · X décider · B liste", C_MUTED);
        return;
    }
    snprintf(t, sizeof t, "Studio effets · %d", efx_n);
    header(t, C_ACCENT);
    for (i = 0; i < EFX_ROWS && efx_top + i < efx_n; i++) {
        const EfxRow *r = &efx_rows[efx_top + i];
        int y = EFX_LIST_Y + i * EFX_ROW_H, on = efx_top + i == efx_sel;
        if (on) round_rect(2, y, BOT_W - 4, EFX_ROW_H - 1, 5, C_SURF2);
        text(&font_small, 6, y + 4, EFX_TIER(r), r->tier ? C_MUTED : C_OK);
        if (r->light != '-') round_rect(57, y + 6, 6, 6, 3, efx_light_c(r->light));
        text(&font_body, 66, y + 2, r->name, C_TXT);
        if (r->verdict[0] && strcmp(r->verdict, "-"))
            text_r(&font_small, BOT_W - 64, y + 4, r->verdict, strstr(r->verdict, " +") ? C_WARN : C_OK);
        text_r(&font_small, BOT_W - 26, y + 4, r->size, C_MUTED);
        if (r->film) text(&font_body, BOT_W - 20, y + 2, "▶", C_ACCENT2);
    }
    fill(0, 227, BOT_W, 13, C_SURF);
    text(&font_small, 4, 228, "▲▼ choisir · A détail TI · ◀ ▶ page · B quitter", C_MUTED);
}

/* each frame: redraw a side only when its picture changed */
static void efx_tick(void)
{
    static int last_sel = -1;
    static unsigned long long poll_t, spin_t;
    if (osGetTime() - poll_t > 250) { poll_t = osGetTime(); efx_link_poll(); efx_ask_resume(); if (efx_job.state) efx_job_poll(); }
    if ((efx_job.state == 1 || efx_job.state == 2) && osGetTime() - spin_t > 150) { spin_t = osGetTime(); bot_dirty = 1; }
    if (efx_page == 0 && efx_n) {                 /* autoplay: the chosen film, once the cursor rests */
        if (efx_sel != last_sel) { last_sel = efx_sel; efx_sel_t = osGetTime(); }
        if (efx_rows[efx_sel].film && efx_loaded != efx_sel && osGetTime() - efx_sel_t > 250) {
            efx_load(efx_sel); efx_dirty_top = 1;
        }
    }
    if (efx_page == 1 && efx_menu && efx_pick) {    /* the preview: the chosen row's film once the cursor rests */
        if (efx_cmp_on && efx_psel < efx_ord_n) {
            int k = efx_ord[efx_psel], a, b;
            if (efx_cmp_at != k && osGetTime() - efx_psel_t > 250) efx_cmp_load(k);
            efx_cmp_frames(&a, &b);
            if (a != efx_last_ps || (efx_cmp_at == k && efx_cmp.fr && b != efx_cmp_last)) efx_dirty_top = 1;
            return;
        }
    } else if (efx_cmp_on || efx_cmp_at >= 0 || efx_pconfirm || efx_plegend) {   /* the picker closed, whatever closed it */
        efx_cmp_stop(); efx_pconfirm = efx_plegend = 0;
    }
    if (efx_loaded == efx_sel && efx_ps.fr) {
        int ps, ti;
        efx_frames(&ps, &ti);
        if (ps != efx_last_ps) efx_dirty_top = 1;
        if (ti != efx_last_ti) { if (efx_page == 0 || efx_menu) efx_dirty_top = 1; else bot_dirty = 1; }   /* list page and decision: the TI is on top */
    }
    if (efx_lay_page && efx_lay_n) {               /* the layers' composite runs its own 30 fps clock */
        static unsigned long long lt;
        unsigned long long tk = osGetTime() / 33;
        if (tk != lt) { lt = tk; efx_dirty_top = 1; }
    }
}

static void efx_keys(u32 down, u32 held)
{
    static int rep_frames;                     /* up/down held: one step, then after 0.33 s one every 2 frames */
    u32 ud = held & (KEY_DDOWN | KEY_DUP | KEY_CPAD_DOWN | KEY_CPAD_UP);
    if (efx_page == 0 && !efx_menu && ud && !(down & ud)) {
        if (++rep_frames > 20 && !(rep_frames & 1)) down |= ud;
    } else if (!ud) rep_frames = 0;
    if (rep_active()) { rep_keys(down, held); if (!rep_active()) { efx_dirty_top = 1; bot_dirty = 1; } return; }
    if (efx_page == 1 && efx_menu && efx_img_page) { efx_img_keys(down); return; }
    if (efx_page == 1 && efx_menu && efx_lay_page) { efx_lay_keys(down); return; }
    if (efx_page == 1 && efx_menu && efx_tone_page) { efx_tone_keys(down); return; }
    if (efx_page == 1 && efx_menu && efx_pick) {
        int was = efx_psel;
        if (efx_plegend) { if (down & (KEY_SELECT | KEY_B)) { efx_plegend = 0; bot_dirty = 1; } return; }
        if (efx_pconfirm) {                            /* A writes the share, B goes back to the list */
            if (down & KEY_A) { efx_pconfirm = 0; efx_pick_apply(); return; }
            if (down & KEY_B) { efx_pconfirm = 0; bot_dirty = 1; }
            return;
        }
        if (ud && !(down & ud)) { if (++rep_frames > 20 && !(rep_frames & 1)) down |= ud; } else if (!ud) rep_frames = 0;
        if (down & KEY_B) { if (efx_cmp_on) efx_cmp_stop(); else efx_pick = 0; efx_dirty_top = 1; }
        if (down & (KEY_DDOWN | KEY_CPAD_DOWN)) efx_psel = efx_psel + 1 < efx_ord_n ? efx_psel + 1 : efx_psel;
        if (down & (KEY_DUP | KEY_CPAD_UP)) efx_psel = efx_psel > 0 ? efx_psel - 1 : 0;
        if (down & (KEY_DRIGHT | KEY_R)) efx_pick_group(1);
        if (down & (KEY_DLEFT | KEY_L)) efx_pick_group(-1);
        if (down & KEY_Y) { efx_psort = (efx_psort + 1) % 4; efx_psort_apply(); }
        if (efx_psel != was || (down & KEY_Y)) { efx_psel_t = osGetTime(); efx_dirty_top = 1; }
        if (down & KEY_X) { if (efx_cmp_on) efx_cmp_stop(); else if (efx_ord_n) { efx_cmp_on = 1; efx_psel_t = 0; efx_dirty_top = 1; } }
        if (down & KEY_SELECT) efx_plegend = 1;
        if ((down & KEY_A) && efx_psel < efx_ord_n) efx_pconfirm = 1;
        if (down) bot_dirty = 1;
        return;
    }
    if (efx_page == 1 && efx_menu) {
        if (down & KEY_B) { efx_menu = 0; efx_var_show(0); efx_dirty_top = 1; }
        if (down & (KEY_DRIGHT | KEY_R)) efx_var_show(efx_var < efx_nvar ? efx_var + 1 : 0);
        if (down & (KEY_DLEFT | KEY_L)) efx_var_show(efx_var > 0 ? efx_var - 1 : efx_nvar);
        if (down & (KEY_DDOWN | KEY_CPAD_DOWN)) efx_msel = (efx_msel + 1) % EFX_MENU_N;
        if (down & (KEY_DUP | KEY_CPAD_UP)) efx_msel = (efx_msel + EFX_MENU_N - 1) % EFX_MENU_N;
        if (down & KEY_A) { efx_menu_apply(); return; }
        if (down) bot_dirty = 1;
        return;
    }
    if (efx_page == 1 && (down & KEY_X)) { efx_menu = 1; efx_msel = 0; efx_dirty_top = 1; bot_dirty = 1; return; }
    if (down & KEY_B) {
        if (efx_page == 1) { efx_page = 0; efx_scroll_to(); efx_dirty_top = 1; bot_dirty = 1; }
        else efx_close();
        return;
    }
    if (efx_page == 1) {
        if (down & (KEY_R | KEY_DRIGHT)) { efx_play(efx_next_filmed(efx_sel, 1)); }
        if (down & (KEY_L | KEY_DLEFT)) { efx_play(efx_next_filmed(efx_sel, -1)); }
        if (down & KEY_A) { efx_t0 = osGetTime(); }
        if (down & KEY_Y) { efx_slow = !efx_slow; efx_t0 = osGetTime(); efx_dirty_top = 1; }
        return;
    }
    if (down & (KEY_DDOWN | KEY_CPAD_DOWN)) efx_sel = efx_sel + 1 < efx_n ? efx_sel + 1 : efx_sel;
    if (down & (KEY_DUP | KEY_CPAD_UP)) efx_sel = efx_sel > 0 ? efx_sel - 1 : 0;
    if (down & (KEY_DRIGHT | KEY_R)) efx_sel = efx_sel + EFX_ROWS < efx_n ? efx_sel + EFX_ROWS : efx_n - 1;
    if (down & (KEY_DLEFT | KEY_L)) efx_sel = efx_sel > EFX_ROWS ? efx_sel - EFX_ROWS : 0;
    if (down & (KEY_DDOWN | KEY_DUP | KEY_DRIGHT | KEY_DLEFT | KEY_L | KEY_R | KEY_CPAD_DOWN | KEY_CPAD_UP)) {
        efx_scroll_to(); efx_dirty_top = 1; bot_dirty = 1;
    }
    if (down & KEY_A) efx_play(efx_sel);
}

static void efx_touch(int x, int y, int down_edge)
{
    int i;
    if (rep_active()) { rep_touch(x, y, down_edge); return; }   /* a stroke needs the drag too */
    if (!down_edge) return;
    if (efx_page == 1 && efx_menu && efx_img_page) { efx_img_touch(x, y); return; }
    if (efx_page == 1 && efx_menu && efx_lay_page) { efx_lay_touch(x, y); return; }
    if (efx_page == 1 && efx_menu && efx_tone_page) { efx_tone_touch(x, y); return; }
    if (efx_page == 1 && efx_menu && efx_pick) {   /* the picker: a row chooses, the chosen one asks to share */
        bot_dirty = 1;
        if (efx_plegend) { efx_plegend = 0; return; }
        if (efx_pconfirm) {
            if (y >= EFX_CONF_Y && y < EFX_CONF_Y + 36) { efx_pconfirm = 0; if (x < BOT_W / 2) efx_pick_apply(); }
            return;
        }
        if (y >= EFX_PLIST_Y && y < EFX_PLIST_Y + EFX_PROWS * EFX_ROW_H) {
            int d;
            efx_pdisp_build();
            d = efx_pdtop + (y - EFX_PLIST_Y) / EFX_ROW_H;
            if (d < efx_pdisp_n && efx_pdisp[d] >= 0) {     /* a title does nothing */
                int i = efx_pdisp[d];
                if (i == efx_psel) efx_pconfirm = 1; else { efx_psel = i; efx_psel_t = osGetTime(); efx_dirty_top = 1; }
            }
        } else if (y >= EFX_PBTN_Y && y < EFX_PBTN_Y + 22) {   /* the two buttons */
            if (x < BOT_W / 2) { if (efx_psel < efx_ord_n) efx_pconfirm = 1; }
            else efx_keys(KEY_X, 0);
        } else if (y >= EFX_PBTN_Y - 14 && y < EFX_PBTN_Y) efx_plegend = 1;   /* the legend's line */
        return;
    }
    if (efx_page == 1 && efx_menu) {           /* the decision panel: a row chooses and applies */
        if (y >= EFX_MENU_Y && y < EFX_MENU_Y + EFX_MENU_N * EFX_MENU_H) { efx_msel = (y - EFX_MENU_Y) / EFX_MENU_H; efx_menu_apply(); }
        return;
    }
    if (efx_page == 1) {                       /* the footer: left half previous, right half next */
        if (y >= 227) efx_play(efx_next_filmed(efx_sel, x < BOT_W / 2 ? -1 : 1));
        else efx_t0 = osGetTime();
        return;
    }
    if (y < EFX_LIST_Y || y >= EFX_LIST_Y + EFX_ROWS * EFX_ROW_H) return;
    i = efx_top + (y - EFX_LIST_Y) / EFX_ROW_H;
    if (i >= efx_n) return;
    if (i == efx_sel || (x >= BOT_W - 24 && efx_rows[i].film)) efx_play(i);   /* ▶: the TI detail */
    else { efx_sel = i; efx_dirty_top = 1; bot_dirty = 1; }
}

/* ---- /studio?act=efx...: the Effects Studio for the PC (Claude's QA, `fft-effects 3ds ACT`), as
   spr_api does for the sprites. efx opens, efxclose, efxsel id=|i= (the list's cursor), efxplay [id=]
   (the TI detail), efxtap x= y=, efxkey k=, efxreplay, efxslow [on=], efxvar k= (0 the film, k a
   variant), efxverdict v=keep|drop|approve|ai|variants|share with=EID, efxnote text=, efxshot,
   efxstate; the share picker: efxpick [sort=0..3] (opens it), efxpsel i=|id= (its cursor),
   efxcmp [on=] (the side-by-side PS1 preview, loaded at once), efxlegend [on=], efxshare (A: the
   confirmation), efxconfirm [yes=1|0]: each answers the state below. */
static void efx_esc(char *d, size_t n, const char *s)
{
    size_t j = 0;
    for (; *s && j + 2 < n; s++) { if (*s == '"' || *s == '\\') d[j++] = '\\'; d[j++] = (unsigned char)*s < 32 ? ' ' : *s; }
    d[j] = 0;
}

static int efx_find(const char *id)
{
    int i;
    for (i = 0; i < efx_n && strcmp(efx_rows[i].id, id); i++) {}
    return i < efx_n ? i : -1;
}

static int efx_pending(void)                   /* requests written, not yet taken by the PC */
{
    DIR *d = opendir(EFX_DIR "/out");
    struct dirent *e;
    int k = 0;
    if (!d) return 0;
    while ((e = readdir(d))) if (strstr(e->d_name, ".json")) k++;
    closedir(d);
    return k;
}

static int efx_api(const char *act, const char *query, char *out, size_t n)
{
    char v[300], v2[24];
    const char *err = NULL;
    int i, sent = efx_sent;
    if (!strcmp(act, "efx")) { if (panel != P_EFX) efx_open(); if (panel != P_EFX) err = toast; }
    else if (strcmp(act, "efxstate") && panel != P_EFX) err = "the Effects Studio is not open (act=efx)";
    else if (strcmp(act, "efxstate") && !efx_n) err = "no list (fft-effects push-3ds)";
    else if (!strcmp(act, "efxclose")) { if (rep_active()) rep_close(); efx_close(); }
    else if (!strcmp(act, "efxsel")) {
        i = query_get(query, "id", v, sizeof v) ? efx_find(v) : (query_get(query, "i", v, sizeof v) ? atoi(v) : -1);
        if (i < 0 || i >= efx_n) err = "id=EID or i=N of the list";
        else { efx_sel = i; efx_page = 0; efx_menu = efx_pick = 0; efx_scroll_to(); efx_dirty_top = 1; }
    } else if (!strcmp(act, "efxplay")) {
        i = query_get(query, "id", v, sizeof v) ? efx_find(v) : efx_sel;
        if (i < 0) err = "no such effect in the list";
        else { efx_play(i); if (efx_page != 1) err = toast; }
    } else if (!strcmp(act, "efxtap")) {
        query_get(query, "x", v, sizeof v); query_get(query, "y", v2, sizeof v2);
        efx_touch(atoi(v), atoi(v2), 1);
    } else if (!strcmp(act, "efxkey")) {
        query_get(query, "k", v, sizeof v);
        if (!st_key_bit(v)) err = "k: A B X Y L R LEFT RIGHT UP DOWN SELECT START";
        else efx_keys(st_key_bit(v), 0);
    } else if (!strcmp(act, "efxreplay")) { efx_t0 = osGetTime(); efx_dirty_top = 1; }
    else if (!strcmp(act, "efxslow")) {
        efx_slow = query_get(query, "on", v, sizeof v) ? atoi(v) != 0 : !efx_slow;
        efx_t0 = osGetTime(); efx_dirty_top = 1;
    } else if (!strcmp(act, "efxvar")) {
        query_get(query, "k", v, sizeof v);
        if (efx_page != 1) err = "the TI detail is not open (act=efxplay)";
        else if (atoi(v) < 0 || atoi(v) > efx_nvar) err = "k: 0 the film, 1..variants";
        else efx_var_show(atoi(v));
    } else if (!strcmp(act, "efxverdict")) {     /* the decision panel's rows, without the panel */
        static const struct { const char *v; int row; } ROWS[] = {
            { "keep", 0 }, { "drop", 2 }, { "approve", 3 }, { "variants", 4 }, { "ai", 8 } };
        query_get(query, "v", v, sizeof v);
        if (efx_page != 1) err = "the TI detail is not open (act=efxplay)";
        else if (!strcmp(v, "share")) {
            query_get(query, "with", v2, sizeof v2);
            if (!v2[0]) err = "with=EID";
            else if (!efx_out("share", NULL, v2, NULL)) {
                snprintf(efx_rows[efx_sel].verdict, sizeof efx_rows[efx_sel].verdict, "partager %s", v2);
                say("Partage écrit, le PC le relève");
            }
        } else {
            for (i = 0; i < (int)(sizeof ROWS / sizeof *ROWS) && strcmp(ROWS[i].v, v); i++) {}
            if (i == (int)(sizeof ROWS / sizeof *ROWS)) err = "v: keep drop share approve ai variants";
            else { efx_menu = 1; efx_msel = ROWS[i].row; efx_menu_apply(); efx_menu = 0; efx_pick = 0; efx_dirty_top = 1; }
        }
        if (!err && efx_sent == sent) err = toast;     /* nothing written: the toast says why */
    } else if (!strcmp(act, "efxpick")) {
        if (efx_page != 1) err = "the TI detail is not open (act=efxplay)";
        else {
            if (!efx_pick) { efx_menu = 1; efx_msel = 1; efx_pick_open(); }
            if (!efx_pick) { efx_menu = 0; err = toast; }
            else if (query_get(query, "sort", v, sizeof v)) { efx_psort = atoi(v) & 3; efx_psort_apply(); efx_psel_t = 0; }
            efx_dirty_top = 1;
        }
    } else if (!strcmp(act, "efxpsel") || !strcmp(act, "efxcmp") || !strcmp(act, "efxlegend")
               || !strcmp(act, "efxshare") || !strcmp(act, "efxconfirm")) {
        if (efx_page != 1 || !efx_menu || !efx_pick) err = "the share picker is not open (act=efxpick)";
        else if (!strcmp(act, "efxpsel")) {
            int k = -1;
            if (query_get(query, "id", v, sizeof v)) { for (i = 0; i < efx_ord_n; i++) if (!strcmp(efx_all[efx_ord[i]].id, v)) k = i; }
            else if (query_get(query, "i", v, sizeof v)) k = atoi(v);
            if (k < 0 || k >= efx_ord_n) err = "id=EID or i=N of the picker";
            else { efx_psel = k; efx_pconfirm = efx_plegend = 0; efx_psel_t = 0; if (efx_cmp_on) efx_cmp_load(efx_ord[k]); efx_dirty_top = 1; }
        } else if (!strcmp(act, "efxcmp")) {
            int on = query_get(query, "on", v, sizeof v) ? atoi(v) != 0 : !efx_cmp_on;
            if (!on) efx_cmp_stop();
            else if (!efx_ord_n) err = "the picker is empty";
            else { efx_cmp_on = 1; efx_pconfirm = efx_plegend = 0; efx_cmp_load(efx_ord[efx_psel]); }
        } else if (!strcmp(act, "efxlegend")) efx_plegend = query_get(query, "on", v, sizeof v) ? atoi(v) != 0 : !efx_plegend;
        else if (!strcmp(act, "efxshare")) { if (efx_psel < efx_ord_n) { efx_plegend = 0; efx_pconfirm = 1; } }
        else if (!strcmp(act, "efxconfirm")) {
            if (!efx_pconfirm) err = "no confirmation open (act=efxshare)";
            else if (query_get(query, "yes", v, sizeof v) && !atoi(v)) efx_pconfirm = 0;
            else { efx_pconfirm = 0; efx_pick_apply(); if (efx_sent == sent) err = toast; }
        } else err = "act: efxpick efxpsel efxcmp efxlegend efxshare efxconfirm";
    } else if (!strcmp(act, "efxnote")) {          /* a note with this text: the open report, else one on the whole picture */
        int opened = !rep_active();
        query_get(query, "text", v, sizeof v);
        if (opened) efx_report();
        if (!rep_active()) err = "no report could open";
        else { err = rep_send(v); if (opened) rep_close(); }
        efx_dirty_top = 1;
    } else if (!strcmp(act, "efxshot")) {
        efx_draw_top(); efx_dirty_top = 0;
        target(bot_img, BOT_W); draw_bottom(); bot_dirty = 0;
        if (studio_shot()) err = "PNG write failed";
    } else if (strcmp(act, "efxstate"))
        err = "act: efx efxclose efxsel efxplay efxtap efxkey efxreplay efxslow efxvar efxverdict efxnote efxshot efxstate "
              "efxpick efxpsel efxcmp efxlegend efxshare efxconfirm";
    if (strcmp(act, "efxshot")) bot_dirty = 1;
    {
        const EfxRow *r = efx_n ? &efx_rows[efx_sel] : NULL;
        const char *sub = rep_active() ? "note" : efx_page != 1 || !efx_menu ? "" : efx_pick ? "share" : efx_img_page ? "images"
                        : efx_lay_page ? "layers" : efx_tone_page ? "tone" : "decision";
        int ps = 0, ti = 0, here = r && efx_loaded == efx_sel;
        char name[96], verdict[96], ai[120], e[200], var[64], st[200], pick[600], jw[200], job[300];
        if (here) efx_frames(&ps, &ti);
        efx_esc(name, sizeof name, r ? r->name : "");
        efx_esc(verdict, sizeof verdict, r ? r->verdict : "");
        efx_esc(ai, sizeof ai, here ? efx_ai : "");
        efx_esc(e, sizeof e, err ? err : "");
        efx_esc(var, sizeof var, efx_var ? efx_vars[efx_var - 1].name : "");
        efx_esc(st, sizeof st, toast_frames > 0 ? toast : "");
        if (efx_pick && efx_psel < efx_ord_n) {     /* the picker: its row, the preview, the confirmation */
            const EfxAll *o = &efx_all[efx_ord[efx_psel]];
            const char *played, *bank;
            int a = 0, b = 0, cmp_here = efx_cmp_on && efx_cmp_at == efx_ord[efx_psel];
            char on[64], pl[64], bk[64];
            efx_share_who(o, &played, &bank);
            efx_esc(on, sizeof on, o->name); efx_esc(pl, sizeof pl, played); efx_esc(bk, sizeof bk, bank);
            if (cmp_here && efx_cmp.fr) efx_cmp_frames(&a, &b);
            snprintf(pick, sizeof pick, "\"pick_id\": \"%s\", \"pick_name\": \"%s\", \"pick_film\": %s, \"pick_planned\": %s, "
                     "\"pick_light\": \"%c\", \"pick_group\": \"%s\", \"cmp\": \"%s\", \"cmp_frame\": %d, \"cmp_frames\": %d, "
                     "\"legend\": %s, \"confirm\": %s, \"played\": \"%s\", \"bank\": \"%s\", ",
                     o->id, on, o->film ? "true" : "false", o->planned ? "true" : "false", o->light, efx_pgroup(o),
                     !efx_cmp_on ? "off" : !cmp_here ? "loading" : efx_cmp_err == 1 ? "absent" : efx_cmp_err ? "unreadable" : "ok",
                     b, cmp_here ? efx_cmp.n : 0, efx_plegend ? "true" : "false", efx_pconfirm ? "true" : "false", pl, bk);
        } else pick[0] = 0;
        efx_job_poll();                             /* the request's progress, as the strip says it */
        efx_esc(jw, sizeof jw, efx_job.state ? efx_job_words(e, sizeof e) : "");
        snprintf(job, sizeof job, "\"pc\": %d, \"claude\": %d, \"job\": {\"state\": \"%s\", \"key\": \"%s\", \"type\": \"%s\", \"text\": \"%s\"}, ", efx_pc, efx_claude,
                 (const char *[]){ "none", "sent", "computing", "done", "error" }[efx_job.state], efx_job.key, efx_job.type, jw);
        efx_esc(e, sizeof e, err ? err : "");
        snprintf(out, n, "{\"ok\": %s%s%s%s, \"open\": %s, \"page\": \"%s\", \"sub\": \"%s\", \"effects\": %d, \"sel\": %d, "
                 "\"id\": \"%s\", \"name\": \"%s\", \"filmed\": %s, \"light\": \"%c\", \"loaded\": \"%s\", "
                 "\"frame_ps\": %d, \"frames_ps\": %d, \"frame_ti\": %d, \"frames_ti\": %d, \"slow\": %s, \"variant\": \"%s\", \"variants\": %d, "
                 "\"verdict\": \"%s\", \"notes_open\": %d, \"ai\": \"%s\", \"menu_row\": %d, \"sort\": \"%s\", \"pick_sel\": %d, \"pick_n\": %d, "
                 "%s%s\"layers\": [%d, %d], \"layers_exact\": %s, \"images\": [%d, %d], \"tone\": [%d, %d], \"sent\": %d, \"pending\": %d, \"status\": \"%s\"}",
                 err ? "false" : "true", err ? ", \"error\": \"" : "", err ? e : "", err ? "\"" : "",
                 panel == P_EFX ? "true" : "false", efx_page ? "detail" : "list", sub, efx_n, efx_sel,
                 r ? r->id : "", name, r && r->film ? "true" : "false", r && r->light ? r->light : '-',
                 efx_loaded >= 0 && efx_loaded < efx_n ? efx_rows[efx_loaded].id : "",
                 ps, here ? efx_ps.n : 0, ti, here ? efx_ti.n : 0, efx_slow ? "true" : "false", var, efx_nvar,
                 verdict, r ? r->open : 0, ai, efx_menu ? efx_msel : -1, EFX_PSORT[efx_psort], efx_pick ? efx_psel : -1, efx_pick ? efx_ord_n : 0,
                 pick, job,
                 efx_lay_loaded == efx_loaded && here ? efx_lay_ticked() : 0, efx_lay_loaded == efx_loaded && here ? efx_lay_n : 0,
                 efx_lay_loaded == efx_loaded && here && efx_cmb_i >= 0 ? "true" : "false",
                 efx_img_loaded == efx_loaded && here ? efx_img_kept() : 0, efx_img_loaded == efx_loaded && here ? efx_img_n : 0,
                 efx_tone[0], efx_tone[1], efx_sent, efx_pending(), st);
    }
    return err ? 1 : 0;
}
