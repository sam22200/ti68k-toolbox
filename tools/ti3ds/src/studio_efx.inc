/* The FFT Effects Studio on the 3DS (games/fft/studio/EFFECT_STUDIO.md, user 2026-12-19:
   "un ripper d'effets, surtout utilisable sur la 3DS"): its own sub-menu "Studio effets",
   beside the map Studio's. Included by host_3ds.c after studio_3ds.inc (its toolkit, the
   FXA1 decoder st_fx_decode and the TI's greys st_c565).

   The PC pushes (`fft-effects push-3ds`, fxstudio.push_3ds) into studio/efx/:
     list.txt     one asset a line, TAB-separated: id, tier, category, name, size, kind,
                  filmed (1/0), the abilities it plays, the assets it may share a bank with, note,
                  its measured group (E2: "~ representative (score)" or "représentant de N")
     ID.fxc       the PS1 original in a real battle (FXC1: u16 w, h, frames, ms, colours, the
                  RGB565 palette, then per frame u32 bytes of palette indices XOR'd with the
                  frame before and run-length coded as FXA1)
     ID.fxa       the TI engine's battle frame with the bank staged (FXA1, 160x100, four greys)
     ID.txt       the film's figures: name, variant, bytes, images, TI fps, PS1 s, TI s, args,
                  why there is no TI film (empty if there is one), the three nearest effects
                  (no ID.fxa: a native program or a failed export; the PS1 side plays alone)
   The console cannot run the PS1 side (no PS1 emulator here): the PC films it and the
   console plays both films on one clock, x1 (each side by its own rate, the shorter one
   holding its last picture), or slowed four times (Y).

   List page (bottom): the assets by tier, d-pad / touch to choose, A plays a filmed one,
   B leaves. Player: PS1 on the top screen (1:1) beside the figures, TI below (x2);
   L/R or d-pad left/right the previous/next filmed asset, A replays, Y slow motion,
   B back to the list. Nothing is written back yet (notes and verdicts: E3). */

#define EFX_MAX 128
#define EFX_DIR ROOT "/studio/efx"
typedef struct { char id[24], tier, cat[28], name[40], size[12], kind[16], film, plays[96], reuse[80], note[64], group[64]; } EfxRow;
typedef struct { int w, h, n, ms, ncol; u16 pal[256]; u8 *fr; } EfxClip;   /* fr: n frames of w*h indices */

static EfxRow efx_rows[EFX_MAX];
static int efx_n, efx_sel, efx_top, efx_page;            /* page 0 the list, 1 the player */
static EfxClip efx_ps;
static StFxAnim efx_ti;
#define EFX_FIGS 10
static char efx_fig[EFX_FIGS][96];                       /* ID.txt */
static int efx_loaded = -1, efx_slow, efx_dirty_top = 1;
static unsigned long long efx_t0;
static int efx_last_ps = -1, efx_last_ti = -1, efx_prev_speed = 1;   /* the calculator pauses meanwhile, as in the map Studio */
static const char *const EFX_TIERS[4] = { "Livré", "Nominal", "Secondaire", "Optionnel" };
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
    char *b = (char *)slurp(EFX_DIR "/list.txt", &n), *p, *end, tier[4], film[4];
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
        efx_field(&line, r->group, sizeof r->group);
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
    if (c->w <= 0 || c->w > 320 || c->h <= 0 || c->h > SCR_H || c->n <= 0 || c->n > 600 || c->ncol > 256 || c->ms < 10) return 0;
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
    memset(efx_fig, 0, sizeof efx_fig);
    efx_loaded = i;
    snprintf(path, sizeof path, EFX_DIR "/%s.fxc", efx_rows[i].id);
    if ((b = slurp(path, &n))) { efx_clip_decode(&efx_ps, b, n); free(b); }
    snprintf(path, sizeof path, EFX_DIR "/%s.fxa", efx_rows[i].id);
    if ((b = slurp(path, &n))) { if (!st_fx_decode(&efx_ti, b, n, 0)) efx_ti.fr = NULL; free(b); }
    snprintf(path, sizeof path, EFX_DIR "/%s.txt", efx_rows[i].id);
    if ((f = fopen(path, "r"))) {
        for (k = 0; k < EFX_FIGS && fgets(efx_fig[k], sizeof efx_fig[k], f); k++) efx_fig[k][strcspn(efx_fig[k], "\n")] = 0;
        fclose(f);
    }
    efx_t0 = osGetTime(); efx_last_ps = efx_last_ti = -1;
    return efx_ps.fr != NULL;
}

/* the clock: each side's frame now; the loop is the longer film plus a 0.8 s hold */
static void efx_frames(int *ps, int *ti)
{
    unsigned long long span_ps = (unsigned long long)efx_ps.n * efx_ps.ms, span_ti = (unsigned long long)efx_ti.n * efx_ti.ms;
    unsigned long long span = (span_ps > span_ti ? span_ps : span_ti) + 800;
    unsigned long long t = (osGetTime() - efx_t0) / (efx_slow ? 4 : 1) % span;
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
    efx_sel = i;
    if (!efx_rows[i].film) { say("Pas encore filmé : fft-effects film sur le PC"); return; }
    efx_page = 1; efx_load(i);
    if (!efx_ps.fr) say("Film illisible : renvoyer depuis le PC");
    efx_dirty_top = 1; bot_dirty = 1;
}

static void efx_scroll_to(void)
{
    if (efx_sel < efx_top) efx_top = efx_sel;
    if (efx_sel >= efx_top + EFX_ROWS) efx_top = efx_sel - EFX_ROWS + 1;
}

/* ---- drawing ---- */

static void efx_info(int x, int y, int w, const EfxRow *r)
{
    char t[96];
    text_wrap(&font_title, x, y, w, 2, r->name, C_TXT);
    y += 2 * font_title.line + 2;
    snprintf(t, sizeof t, "%s · %s", EFX_TIERS[r->tier & 3], r->cat);
    y += text_wrap(&font_body, x, y, w, 2, t, C_ACCENT2) * font_body.line + 4;
    snprintf(t, sizeof t, "%s · %s · %s o", r->id, r->kind, r->size);
    text(&font_small, x, y, t, C_MUTED); y += font_small.line + 4;
    if (r->plays[0] && efx_page == 0) { text(&font_small, x, y, "Joue :", C_MUTED); y += font_small.line;
                       y += text_wrap(&font_small, x, y, w, 3, r->plays, C_TXT) * font_small.line + 4; }
    if (r->reuse[0]) { text(&font_small, x, y, "Partage proposé avec :", C_WARN); y += font_small.line;
                       y += text_wrap(&font_small, x, y, w, 2, r->reuse, C_TXT) * font_small.line + 4; }
    if (r->group[0]) { text(&font_small, x, y, "Groupe mesuré :", C_ACCENT2); y += font_small.line;
                       y += text_wrap(&font_small, x, y, w, 2, r->group, C_TXT) * font_small.line + 4; }
    if (efx_page == 1 && efx_fig[8][0]) {
        snprintf(t, sizeof t, "PS1 %s s · pas de film TI", efx_fig[5]);
        text(&font_small, x, y, t, C_TXT); y += font_small.line;
        text_wrap(&font_small, x, y, w, 3, efx_fig[8], C_WARN);
    } else if (efx_page == 1 && efx_fig[1][0]) {
        snprintf(t, sizeof t, "TI %s", efx_fig[1]); text(&font_small, x, y, t, C_OK); y += font_small.line;
        snprintf(t, sizeof t, "%s o · %s img · %s fps", efx_fig[2], efx_fig[3], efx_fig[4]);
        text(&font_small, x, y, t, C_TXT); y += font_small.line;
        snprintf(t, sizeof t, "PS1 %s s · TI %s s%s", efx_fig[5], efx_fig[6], efx_slow ? " · ralenti x1/4" : "");
        text(&font_small, x, y, t, C_TXT); y += font_small.line;
        if (efx_fig[7][0]) y += text_wrap(&font_small, x, y, w, 1, efx_fig[7], C_MUTED) * font_small.line;
        if (efx_fig[9][0]) { text(&font_small, x, y + 2, "Proches :", C_MUTED);
                             text_wrap(&font_small, x, y + 2 + font_small.line, w, 2, efx_fig[9], C_TXT); }
    } else if (!r->film) text_wrap(&font_small, x, y, w, 3, "Pas encore filmé.", C_MUTED);
}

static void efx_draw_top(void)
{
    int ps, ti, x, y;
    target(studio_top, TOP_W);
    fill(0, 0, TOP_W, SCR_H, C_BG);
    if (efx_page == 1 && efx_ps.fr) {
        const u8 *fr;
        int ox = 0, oy = (SCR_H - efx_ps.h) / 2;
        efx_frames(&ps, &ti);
        fr = efx_ps.fr + (size_t)ps * efx_ps.w * efx_ps.h;
        for (y = 0; y < efx_ps.h; y++)
            for (x = 0; x < efx_ps.w; x++) *at(ox + x, oy + y) = efx_ps.pal[fr[y * efx_ps.w + x]];
        text(&font_small, 4, 2, "PS1 original", RGB(255, 255, 255));
        efx_last_ps = ps;
    } else {
        text_c(&font_huge, 0, 70, 256, "PS1", C_SURF2);
        text_c(&font_body, 0, 120, 256, efx_page ? "film absent" : "A : jouer l'effet", C_MUTED);
    }
    if (efx_n) efx_info(264, 8, TOP_W - 270, &efx_rows[efx_sel]);
    target(bot_img, BOT_W);
}

static void efx_draw_bottom(void)
{
    int i, ps, ti;
    char t[80];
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
        text(&font_small, 4, 228, "◀ L / R ▶ effet · A rejouer · Y ralenti · B liste", C_MUTED);
        return;
    }
    snprintf(t, sizeof t, "Studio effets · %d", efx_n);
    header(t, C_ACCENT);
    for (i = 0; i < EFX_ROWS && efx_top + i < efx_n; i++) {
        const EfxRow *r = &efx_rows[efx_top + i];
        int y = EFX_LIST_Y + i * EFX_ROW_H, on = efx_top + i == efx_sel;
        if (on) round_rect(2, y, BOT_W - 4, EFX_ROW_H - 1, 5, C_SURF2);
        text(&font_small, 6, y + 4, EFX_TIERS[r->tier & 3], r->tier ? C_MUTED : C_OK);
        text(&font_body, 66, y + 2, r->name, C_TXT);
        text_r(&font_small, BOT_W - 26, y + 4, r->size, C_MUTED);
        if (r->film) text(&font_body, BOT_W - 20, y + 2, "▶", C_ACCENT2);
    }
    fill(0, 227, BOT_W, 13, C_SURF);
    text(&font_small, 4, 228, "▲▼ choisir · A jouer · ◀ ▶ page · B quitter", C_MUTED);
}

/* each frame: redraw a side only when its picture changed */
static void efx_tick(void)
{
    if (efx_page == 1) {
        int ps, ti;
        efx_frames(&ps, &ti);
        if (ps != efx_last_ps) efx_dirty_top = 1;
        if (ti != efx_last_ti) bot_dirty = 1;
    }
}

static void efx_keys(u32 down, u32 held)
{
    (void)held;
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
    (void)x;
    if (!down_edge) return;
    if (efx_page == 1) {                       /* the footer: left half previous, right half next */
        if (y >= 227) efx_play(efx_next_filmed(efx_sel, x < BOT_W / 2 ? -1 : 1));
        else efx_t0 = osGetTime();
        return;
    }
    if (y < EFX_LIST_Y || y >= EFX_LIST_Y + EFX_ROWS * EFX_ROW_H) return;
    i = efx_top + (y - EFX_LIST_Y) / EFX_ROW_H;
    if (i >= efx_n) return;
    if (i == efx_sel) efx_play(i);
    else { efx_sel = i; efx_dirty_top = 1; bot_dirty = 1; }
}
