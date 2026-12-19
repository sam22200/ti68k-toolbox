/* The FFT Sprite Studio on the 3DS (games/fft/studio/SPRITE_STUDIO.md, S3; user 2026-12-19:
   rip Chapter I's sprites and poses from the 3DS, from the start of the game to Dorter).
   Included by host_3ds.c after studio_3ds.inc and studio_efx.inc (efx_field, st_json_str).

   The PC (games/fft/studio/sprite_tds.py, `fft-sprites sync`) pushes into studio/spr/:
     list.txt        one character a line, TAB-separated: key, name, chapters, body family,
                     kept, dropped, approved verdicts, look state ('-' none), open notes
     KEY/poses.txt   one pose a line: id, animations, flags (C combat, S scene, N shipped),
                     scene appearances, verdict (kept|dropped|-), its state, by, note, bytes, warning
     KEY/anims.txt   one animation facing a line: id, name, facing, pose:wait steps (pose = the
                     line in poses.txt, -1 not shown)
     KEY/info.txt    name, look state, look knobs, budget, then one note a line
                     (#id, pose, state, text, last reply)
     KEY/ps1.spp, KEY/ti.spp   the poses (SPP1: u16 n, colours, w, h, RGB565 palette, n u32
                     offsets, frames of palette indices run-length coded as FXA1, 0 transparent)
     index.txt       written last: its writes (api_fs_gen) say a push landed
   The console writes its open character in studio/spr/open.txt and one JSON request a file in
   studio/spr/out/ (verdict, approve, note, look); the PC applies them as the user's.

   List page: the characters, A or a tap opens one. Pose page: the PS1 pose on the top screen
   (large) beside its facts, the TI pose below on the LCD's greys; d-pad left/right the
   previous/next pose, up/down or L/R the previous/next pose with no verdict of the user's,
   A keeps, X drops, Y plays an animation of the pose (L/R then another one), SELECT
   the background (light LCD / map grey), B back. Touch: Garder, Écarter, Valider (Claude's
   proposal as it is), Note, Look OK. */

#define SPR_DIR ROOT "/studio/spr"
#define SPR_MAXC 64
#define SPR_MAXP 640
#define SPR_MAXA 1400
#define SPR_MAXS 12000
#define SPR_ROWS 7
#define SPR_ROW_H 27
#define SPR_LIST_Y 30
typedef struct { char key[32], name[32], chap[16], fam[8], look[10]; int kept, dropped, approved, notes; } SprRow;
typedef struct { char id[8], anims[64], flags[4], verdict[8], state[10], by[8], note[84], bytes[8], warn[48]; int appear; } SprPose;
typedef struct { char name[24]; short id, facing; int first, n; } SprAnim;
typedef struct { int n, ncol, w, h; u16 pal[256]; u8 *fr; } SprPics;

static SprRow spr_rows[SPR_MAXC];
static SprPose spr_p[SPR_MAXP];
static SprAnim spr_a[SPR_MAXA];
static short spr_step_pose[SPR_MAXS];
static u8 spr_step_wait[SPR_MAXS];
static SprPics spr_ps, spr_ti;
static char spr_info[24][200];
static int spr_n, spr_sel, spr_top, spr_page, spr_np, spr_na, spr_ninfo, spr_pose, spr_loaded = -1;
static int spr_anim = -1, spr_astep, spr_atick, spr_bg, spr_prev_speed = 1, spr_dirty_top = 1, spr_sent;
static unsigned spr_gen_seen, spr_gen_files[5];
static const char *const SPR_FILES[5] = { "poses.txt", "anims.txt", "info.txt", "ps1.spp", "ti.spp" };

/* ---- reading what the PC pushed ---- */

static int spr_read_list(void)
{
    u32 n;
    char *b = (char *)slurp(SPR_DIR "/list.txt", &n), *p, *end, t[12];
    spr_n = 0;
    if (!b) return 0;
    for (p = b, end = b + n; p < end && spr_n < SPR_MAXC;) {
        SprRow *r = &spr_rows[spr_n];
        char *line = p;
        while (p < end && *p != '\n') p++;
        if (p < end) *p++ = 0;
        if (!*line) continue;
        efx_field(&line, r->key, sizeof r->key); efx_field(&line, r->name, sizeof r->name);
        efx_field(&line, r->chap, sizeof r->chap); efx_field(&line, r->fam, sizeof r->fam);
        efx_field(&line, t, sizeof t); r->kept = atoi(t);
        efx_field(&line, t, sizeof t); r->dropped = atoi(t);
        efx_field(&line, t, sizeof t); r->approved = atoi(t);
        efx_field(&line, r->look, sizeof r->look);
        efx_field(&line, t, sizeof t); r->notes = atoi(t);
        spr_n++;
    }
    free(b);
    return spr_n;
}

static void spr_pics_free(SprPics *c) { free(c->fr); c->fr = NULL; c->n = 0; }

static int spr_pics_decode(SprPics *c, const u8 *b, u32 n)
{
    u32 k, fs, o0;
    spr_pics_free(c);
    if (n < 12 || memcmp(b, "SPP1", 4)) return 0;
    c->n = b[4] | b[5] << 8; c->ncol = b[6] | b[7] << 8; c->w = b[8] | b[9] << 8; c->h = b[10] | b[11] << 8;
    if (c->n <= 0 || c->n > SPR_MAXP || c->ncol > 256 || c->w <= 0 || c->w > 128 || c->h <= 0 || c->h > 128) return c->n = 0;
    if (12u + 2u * c->ncol + 4u * c->n > n) return c->n = 0;
    for (k = 0; k < (u32)c->ncol; k++) c->pal[k] = (u16)(b[12 + 2 * k] | b[13 + 2 * k] << 8);
    fs = (u32)c->w * c->h;
    if (!(c->fr = calloc((size_t)c->n, fs))) return c->n = 0;
    o0 = 12 + 2 * c->ncol;
    for (k = 0; k < (u32)c->n; k++) {
        const u8 *q = b + o0 + 4 * k;
        u32 i = q[0] | q[1] << 8 | q[2] << 16 | (u32)q[3] << 24, e = k + 1 < (u32)c->n
                ? (u32)(q[4] | q[5] << 8 | q[6] << 16 | (u32)q[7] << 24) : n, o = 0;
        u8 *d = c->fr + (size_t)k * fs;
        if (e > n || i > e) goto bad;
        while (i < e && o < fs) {
            u32 cc = b[i++], m;
            if (cc < 128) { m = cc + 1; if (i + m > e || o + m > fs) goto bad; memcpy(d + o, b + i, m); i += m; }
            else { m = cc - 126; if (o + m > fs) goto bad; o += m; continue; }   /* calloc: zeros */
            o += m;
        }
        if (o != fs) goto bad;
    }
    return 1;
bad:
    spr_pics_free(c);
    return 0;
}

static void spr_read_poses(const char *key)
{
    char path[120], t[12], *b, *p, *end;
    u32 n;
    snprintf(path, sizeof path, SPR_DIR "/%s/poses.txt", key);
    spr_np = 0;
    if (!(b = (char *)slurp(path, &n))) return;
    for (p = b, end = b + n; p < end && spr_np < SPR_MAXP;) {
        SprPose *q = &spr_p[spr_np];
        char *line = p;
        while (p < end && *p != '\n') p++;
        if (p < end) *p++ = 0;
        if (!*line) continue;
        efx_field(&line, q->id, sizeof q->id); efx_field(&line, q->anims, sizeof q->anims);
        efx_field(&line, q->flags, sizeof q->flags);
        efx_field(&line, t, sizeof t); q->appear = atoi(t);
        efx_field(&line, q->verdict, sizeof q->verdict); efx_field(&line, q->state, sizeof q->state);
        efx_field(&line, q->by, sizeof q->by); efx_field(&line, q->note, sizeof q->note);
        efx_field(&line, q->bytes, sizeof q->bytes); efx_field(&line, q->warn, sizeof q->warn);
        spr_np++;
    }
    free(b);
}

static void spr_read_anims(const char *key)
{
    char path[120], t[12], *b, *p, *end;
    u32 n;
    int steps = 0;
    snprintf(path, sizeof path, SPR_DIR "/%s/anims.txt", key);
    spr_na = 0;
    if (!(b = (char *)slurp(path, &n))) return;
    for (p = b, end = b + n; p < end && spr_na < SPR_MAXA;) {
        SprAnim *a = &spr_a[spr_na];
        char *line = p, *s;
        while (p < end && *p != '\n') p++;
        if (p < end) *p++ = 0;
        if (!*line) continue;
        efx_field(&line, t, sizeof t); a->id = (short)atoi(t);
        efx_field(&line, a->name, sizeof a->name);
        efx_field(&line, t, sizeof t); a->facing = (short)atoi(t);
        a->first = steps; a->n = 0;
        for (s = line; *s && steps < SPR_MAXS;) {
            int pose = (int)strtol(s, &s, 10), wait = 0;
            if (*s == ':') wait = (int)strtol(s + 1, &s, 10);
            spr_step_pose[steps] = (short)pose; spr_step_wait[steps] = (u8)(wait > 255 ? 255 : wait);
            steps++; a->n++;
            while (*s == ' ') s++;
        }
        if (a->n) spr_na++;
    }
    free(b);
}

static void spr_read_info(const char *key)
{
    char path[120];
    FILE *f;
    snprintf(path, sizeof path, SPR_DIR "/%s/info.txt", key);
    spr_ninfo = 0;
    if (!(f = fopen(path, "r"))) return;
    while (spr_ninfo < 24 && fgets(spr_info[spr_ninfo], sizeof spr_info[0], f))
        spr_info[spr_ninfo][strcspn(spr_info[spr_ninfo], "\n")] = 0, spr_ninfo++;
    fclose(f);
}

/* the character's files again, only those a push rewrote (all of them on a new character) */
static void spr_load(int i, int all)
{
    char rel[120], path[120];
    const char *key = spr_rows[i].key;
    int k;
    for (k = 0; k < 5; k++) {
        unsigned g;
        snprintf(rel, sizeof rel, "studio/spr/%s/%s", key, SPR_FILES[k]);
        g = api_fs_gen(rel);
        if (!all && g == spr_gen_files[k]) continue;
        spr_gen_files[k] = g;
        if (k == 0) spr_read_poses(key);
        else if (k == 1) spr_read_anims(key);
        else if (k == 2) spr_read_info(key);
        else {
            u8 *b;
            u32 n;
            snprintf(path, sizeof path, SPR_DIR "/%s/%s", key, SPR_FILES[k]);
            if ((b = slurp(path, &n))) { spr_pics_decode(k == 3 ? &spr_ps : &spr_ti, b, n); free(b); }
            else spr_pics_free(k == 3 ? &spr_ps : &spr_ti);
        }
    }
    spr_loaded = i;
    if (spr_pose >= spr_np) spr_pose = spr_np ? spr_np - 1 : 0;
    if (spr_anim >= spr_na) spr_anim = -1;
}

static int spr_ready(void) { return spr_np && spr_ps.n == spr_np && spr_ti.n == spr_np; }

/* ---- what the console writes back ---- */

static void spr_set_open(const char *key)
{
    FILE *f;
    mkdir(ROOT "/studio", 0777); mkdir(SPR_DIR, 0777);
    if ((f = fopen(SPR_DIR "/open.txt", "w"))) { fputs(key, f); fputc('\n', f); fclose(f); }
}

static int spr_out(const char *type, const char *pose, const char *value, const char *text_)
{
    char path[160];
    FILE *f;
    mkdir(ROOT "/studio", 0777); mkdir(SPR_DIR, 0777); mkdir(SPR_DIR "/out", 0777);
    snprintf(path, sizeof path, SPR_DIR "/out/%llu-%d.json", (unsigned long long)osGetTime(), spr_sent);
    if (!(f = fopen(path, "w"))) { say("Studio sprites : écriture SD impossible"); return -1; }
    fprintf(f, "{\"type\": \"%s\", \"key\": ", type); st_json_str(f, spr_rows[spr_loaded].key);
    if (pose) { fputs(", \"pose\": ", f); st_json_str(f, pose); }
    if (value) { fputs(", \"value\": ", f); st_json_str(f, value); }
    if (text_) { fputs(", \"text\": ", f); st_json_str(f, text_); }
    fputs(", \"from\": \"3ds\"}\n", f);
    fclose(f);
    spr_sent++;
    session_log("sprites: %s for %s written", type, spr_rows[spr_loaded].key);
    return 0;
}

/* a verdict of the user's: shown at once, the PC's push confirms it */
static void spr_verdict(const char *value)
{
    SprPose *q = &spr_p[spr_pose];
    if (!spr_np || spr_out("verdict", q->id, value, NULL)) return;
    snprintf(q->verdict, sizeof q->verdict, "%s", value);
    snprintf(q->state, sizeof q->state, "approved"); snprintf(q->by, sizeof q->by, "user");
    spr_dirty_top = 1; bot_dirty = 1;
}

static void spr_approve(void)
{
    SprPose *q = &spr_p[spr_pose];
    if (!spr_np) return;
    if (!strcmp(q->verdict, "-")) { say("Aucune proposition : Garder ou Écarter"); return; }
    if (!strcmp(q->state, "approved")) { say("Déjà validée"); return; }
    if (spr_out("approve", q->id, NULL, NULL)) return;
    snprintf(q->state, sizeof q->state, "approved"); snprintf(q->by, sizeof q->by, "user");
    spr_dirty_top = 1; bot_dirty = 1;
}

static void spr_note(void)
{
    char t[300] = "";
    if (!spr_np) return;
    edit_field(t, sizeof t, "Ce qui ne va pas sur cette pose", 1);
    if (t[0] && !spr_out("note", spr_p[spr_pose].id, NULL, t)) say("Note écrite, le PC la relève");
}

/* ---- moving ---- */

static int spr_user_done(int i) { return !strcmp(spr_p[i].state, "approved"); }

static void spr_goto(int i)
{
    if (!spr_np) return;
    spr_pose = (i % spr_np + spr_np) % spr_np;
    spr_anim = -1;
    spr_dirty_top = 1; bot_dirty = 1;
}

static void spr_next_open(int dir)
{
    int k, i = spr_pose;
    for (k = 0; k < spr_np; k++) {
        i = (i + dir + spr_np) % spr_np;
        if (!spr_user_done(i)) { spr_goto(i); return; }
    }
    say("Toutes les poses ont un verdict validé");
}

/* the next animation (dir) that shows the pose */
static void spr_anim_next(int dir)
{
    int k, a = spr_anim < 0 ? (dir > 0 ? -1 : 0) : spr_anim;
    for (k = 0; k < spr_na; k++) {
        int s;
        a = (a + dir + spr_na) % spr_na;
        for (s = 0; s < spr_a[a].n; s++)
            if (spr_step_pose[spr_a[a].first + s] == spr_pose) {
                spr_anim = a; spr_astep = 0; spr_atick = 0;
                spr_dirty_top = 1; bot_dirty = 1;
                return;
            }
    }
    say("Cette pose n'est jouée par aucune animation listée");
}

/* the pose shown now: the animation's step when one plays */
static int spr_shown(void)
{
    if (spr_anim >= 0) {
        int p = spr_step_pose[spr_a[spr_anim].first + spr_astep];
        return p >= 0 && p < spr_np ? p : -1;
    }
    return spr_pose;
}

/* ---- opening and closing ---- */

static void spr_open(void)
{
    spr_read_list();
    if (!spr_n) { say("Studio sprites : aucune liste (fft-sprites sync sur le PC)"); return; }
    if (spr_sel >= spr_n) spr_sel = 0;
    spr_page = 0;
    spr_gen_seen = api_fs_gen("studio/spr/index.txt");
    spr_prev_speed = session_speed() ? session_speed() : 1;
    session_set_speed(0);
    panel = P_SPR; spr_dirty_top = 1; bot_dirty = 1;
}

static void spr_close(void)
{
    spr_pics_free(&spr_ps); spr_pics_free(&spr_ti);
    spr_loaded = -1; spr_np = spr_na = 0; spr_anim = -1;
    spr_set_open("");                                     /* the PC stops preparing it */
    session_set_speed(spr_prev_speed);
    panel = P_NONE; top_dirty = 1; bot_dirty = 1;
}

static void spr_open_character(int i)
{
    spr_sel = i;
    spr_set_open(spr_rows[i].key);
    if (spr_loaded != i) { spr_pose = 0; spr_anim = -1; spr_load(i, 1); }
    spr_page = 1;
    if (!spr_ready()) say("Le PC prépare ce personnage…");
    spr_dirty_top = 1; bot_dirty = 1;
}

/* ---- drawing ---- */

static void spr_blit(const SprPics *c, int f, int x0, int y0, int s, int bg)
{
    int x, y, i, j;
    const u8 *fr;
    if (f < 0 || f >= c->n) return;
    fr = c->fr + (size_t)f * c->w * c->h;
    for (y = 0; y < c->h; y++)
        for (x = 0; x < c->w; x++) {
            u8 k = fr[y * c->w + x];
            if (!k) { if (bg >= 0) fill(x0 + x * s, y0 + y * s, s, s, (u16)bg); continue; }
            for (j = 0; j < s; j++)
                for (i = 0; i < s; i++) *at(x0 + x * s + i, y0 + y * s + j) = c->pal[k];
        }
}

static const char *spr_verdict_fr(const SprPose *q)
{
    if (!strcmp(q->verdict, "kept")) return !strcmp(q->state, "approved") ? "Gardée · validée" : "Gardée · proposée";
    if (!strcmp(q->verdict, "dropped")) return !strcmp(q->state, "approved") ? "Écartée · validée" : "Écartée · proposée";
    return "Sans verdict";
}

static u16 spr_verdict_c(const SprPose *q)
{
    if (!strcmp(q->verdict, "-")) return C_MUTED;
    if (strcmp(q->state, "approved")) return C_WARN;
    return !strcmp(q->verdict, "kept") ? C_OK : C_DANGER;
}

static void spr_draw_top(void)
{
    char t[160];
    int x = 236, y = 8, w = TOP_W - x - 6, k;
    target(studio_top, TOP_W);
    fill(0, 0, TOP_W, SCR_H, C_BG);
    if (spr_page == 0) {
        const SprRow *r = &spr_rows[spr_sel];
        text_c(&font_huge, 0, 70, 230, "PS1", C_SURF2);
        text_c(&font_body, 0, 120, 230, "A : ouvrir le personnage", C_MUTED);
        if (spr_n) {
            text_wrap(&font_title, x, y, w, 2, r->name, C_TXT); y += 2 * font_title.line + 4;
            snprintf(t, sizeof t, "%s · chapitres %s", r->fam, r->chap); text(&font_small, x, y, t, C_MUTED); y += font_small.line + 6;
            snprintf(t, sizeof t, "%d gardées · %d écartées", r->kept, r->dropped); text(&font_body, x, y, t, C_TXT); y += font_body.line;
            snprintf(t, sizeof t, "%d verdicts validés", r->approved); text(&font_body, x, y, t, r->approved ? C_OK : C_MUTED); y += font_body.line + 6;
            snprintf(t, sizeof t, "Look : %s", !strcmp(r->look, "approved") ? "validé" : !strcmp(r->look, "proposed") ? "proposé" : "livré");
            text(&font_body, x, y, t, !strcmp(r->look, "approved") ? C_OK : C_TXT); y += font_body.line;
            if (r->notes) { snprintf(t, sizeof t, "%d note(s) ouverte(s)", r->notes); text(&font_body, x, y, t, C_WARN); }
        }
        target(bot_img, BOT_W);
        return;
    }
    if (spr_ready()) {
        int p = spr_shown(), s = 4;
        if (spr_ps.w * s > 228 || spr_ps.h * s > 232) s = 3;
        if (spr_ps.w * s > 228 || spr_ps.h * s > 232) s = 2;
        if (p >= 0) spr_blit(&spr_ps, p, (230 - spr_ps.w * s) / 2, (SCR_H - spr_ps.h * s) / 2, s, -1);
        text(&font_small, 4, 2, "PS1 original", C_MUTED);
    } else {
        text_c(&font_huge, 0, 70, 230, "PS1", C_SURF2);
        text_c(&font_body, 0, 120, 230, "le PC prépare les poses…", C_MUTED);
    }
    if (spr_np) {
        const SprPose *q = &spr_p[spr_pose];
        snprintf(t, sizeof t, "%s · pose %s", spr_rows[spr_loaded].name, q->id);
        text_wrap(&font_title, x, y, w, 2, t, C_TXT); y += 2 * font_title.line + 2;
        snprintf(t, sizeof t, "%d / %d", spr_pose + 1, spr_np); text(&font_small, x, y, t, C_MUTED); y += font_small.line + 4;
        text(&font_body, x, y, spr_verdict_fr(q), spr_verdict_c(q)); y += font_body.line;
        if (strcmp(q->by, "-")) { snprintf(t, sizeof t, "par %s", !strcmp(q->by, "user") ? "toi" : q->by); text(&font_small, x, y, t, C_MUTED); y += font_small.line; }
        if (q->note[0]) y += text_wrap(&font_small, x, y, w, 2, q->note, C_TXT) * font_small.line;
        y += 4;
        snprintf(t, sizeof t, "%s%s%s", strchr(q->flags, 'C') ? "Combat " : "", strchr(q->flags, 'S') ? "Scène " : "",
                 strchr(q->flags, 'N') ? "Livrée" : "");
        text(&font_small, x, y, t, C_ACCENT2); y += font_small.line;
        if (q->appear) { snprintf(t, sizeof t, "%d scène(s)", q->appear); text(&font_small, x, y, t, C_MUTED); y += font_small.line; }
        if (strcmp(q->bytes, "-")) { snprintf(t, sizeof t, "%s o sur la TI", q->bytes); text(&font_small, x, y, t, C_MUTED); y += font_small.line; }
        if (q->anims[0]) y += text_wrap(&font_small, x, y, w, 3, q->anims, C_TXT) * font_small.line;
        if (spr_anim >= 0) {
            snprintf(t, sizeof t, "▶ anim %d « %s » face %d", spr_a[spr_anim].id, spr_a[spr_anim].name, spr_a[spr_anim].facing);
            y += 2 + text_wrap(&font_small, x, y + 2, w, 2, t, C_OK) * font_small.line;
        }
        for (k = 4; k < spr_ninfo && y < SCR_H - 2 * font_small.line; k++) {   /* this pose's notes */
            char id[8], pose[8], st[10], *line = spr_info[k];
            efx_field(&line, id, sizeof id); efx_field(&line, pose, sizeof pose); efx_field(&line, st, sizeof st);
            if (strcmp(pose, q->id)) continue;
            y += 2 + text_wrap(&font_small, x, y + 2, w, 3, line, strcmp(st, "open") ? C_MUTED : C_WARN) * font_small.line;
        }
    }
    target(bot_img, BOT_W);
}

static void spr_draw_bottom(void)
{
    int i;
    char t[96];
    if (spr_page == 0) {
        snprintf(t, sizeof t, "Studio sprites · %d", spr_n);
        header(t, C_ACCENT);
        for (i = 0; i < SPR_ROWS && spr_top + i < spr_n; i++) {
            const SprRow *r = &spr_rows[spr_top + i];
            int y = SPR_LIST_Y + i * SPR_ROW_H, on = spr_top + i == spr_sel;
            if (on) round_rect(2, y, BOT_W - 4, SPR_ROW_H - 1, 5, C_SURF2);
            text(&font_body, 8, y + 4, r->name, C_TXT);
            snprintf(t, sizeof t, "%d/%d · %d ok", r->kept, r->dropped, r->approved);
            text_r(&font_small, BOT_W - 30, y + 6, t, r->approved ? C_OK : C_MUTED);
            if (r->notes) circle(BOT_W - 16, y + 13, 4, C_WARN);
            else if (!strcmp(r->look, "approved")) circle(BOT_W - 16, y + 13, 4, C_OK);
        }
        fill(0, 227, BOT_W, 13, C_SURF);
        text(&font_small, 4, 228, "▲▼ choisir · A ouvrir · ◀ ▶ page · B quitter", C_MUTED);
        return;
    }
    snprintf(t, sizeof t, "TI · %s", spr_loaded >= 0 ? spr_rows[spr_loaded].name : "");
    header(t, C_OK);
    if (spr_ready()) {
        const u16 BG[2] = { RGB(208, 214, 190), RGB(150, 158, 135) };
        int p = spr_shown(), s = 6;
        fill(8, 32, spr_ti.w * s + 16, spr_ti.h * s + 4, BG[spr_bg]);
        if (p >= 0) spr_blit(&spr_ti, p, 16, 34, s, -1);
        snprintf(t, sizeof t, "%dx%d", spr_ti.w, spr_ti.h);
        text(&font_small, 120, 34, t, C_MUTED);
        for (i = -2; i <= 2; i++) {                        /* the neighbours, small */
            int k = spr_pose + i, x = 120 + (i + 2) * 38;
            if (i == 0 || k < 0 || k >= spr_np) continue;
            fill(x - 2, 56, spr_ti.w * 2 + 4, spr_ti.h * 2 + 4, BG[spr_bg]);
            spr_blit(&spr_ti, k, x, 58, 2, -1);
            fill(x - 2, 56 + spr_ti.h * 2 + 6, spr_ti.w * 2 + 4, 3, spr_verdict_c(&spr_p[k]));
        }
        fill(118, 56 + spr_ti.h * 2 + 14, 196, 1, C_BORDER);
        if (spr_np) {
            const SprPose *q = &spr_p[spr_pose];
            text(&font_body, 120, 130, spr_verdict_fr(q), spr_verdict_c(q));
            if (q->warn[0]) text_wrap(&font_small, 120, 148, 196, 2, q->warn, C_WARN);
        }
    } else {
        text_c(&font_body, 0, 90, BOT_W, "le PC prépare les poses…", C_MUTED);
        text_c(&font_small, 0, 112, BOT_W, "(fft-sprites sync tourne sur le PC ?)", C_MUTED);
    }
    button(2, 194, 60, 30, "Garder", 3);
    button(65, 194, 60, 30, "Écarter", 2);
    button(128, 194, 62, 30, "Valider", 1);
    button(193, 194, 56, 30, "Note", 0);
    button(252, 194, 66, 30, "Look OK", 0);
    fill(0, 227, BOT_W, 13, C_SURF);
    text(&font_small, 4, 228, spr_anim >= 0 ? "Y stop · L/R autre anim · ◀ ▶ pose · B liste"
                                            : "A garder · X écarter · Y anim · ▲▼ à décider · B liste", C_MUTED);
}

/* each frame: a push landed (index.txt rewritten), an animation step */
static void spr_tick(void)
{
    unsigned g = api_fs_gen("studio/spr/index.txt");
    if (g != spr_gen_seen) {
        spr_gen_seen = g;
        spr_read_list();
        if (spr_loaded >= 0 && spr_loaded < spr_n) spr_load(spr_loaded, 0);
        spr_dirty_top = 1; bot_dirty = 1;
    }
    if (spr_anim >= 0 && spr_page == 1) {
        const SprAnim *a = &spr_a[spr_anim];
        int w = spr_step_wait[a->first + spr_astep];
        if (++spr_atick >= (w ? w : 8) + (spr_astep + 1 == a->n ? 30 : 0)) {   /* a pause at the loop's end */
            spr_atick = 0; spr_astep = (spr_astep + 1) % a->n;
            spr_dirty_top = 1; bot_dirty = 1;
        }
    }
}

static void spr_scroll_to(void)
{
    if (spr_sel < spr_top) spr_top = spr_sel;
    if (spr_sel >= spr_top + SPR_ROWS) spr_top = spr_sel - SPR_ROWS + 1;
}

static void spr_keys(u32 down, u32 held)
{
    (void)held;
    if (down & KEY_B) {
        if (spr_page == 1) { spr_page = 0; spr_anim = -1; spr_scroll_to(); spr_dirty_top = 1; bot_dirty = 1; }
        else spr_close();
        return;
    }
    if (spr_page == 1) {
        if (down & (KEY_DRIGHT | KEY_CPAD_RIGHT)) spr_goto(spr_pose + 1);
        if (down & (KEY_DLEFT | KEY_CPAD_LEFT)) spr_goto(spr_pose - 1);
        if (spr_anim >= 0) {
            if (down & KEY_R) spr_anim_next(1);
            if (down & KEY_L) spr_anim_next(-1);
        } else {
            if (down & (KEY_DDOWN | KEY_CPAD_DOWN | KEY_R)) spr_next_open(1);
            if (down & (KEY_DUP | KEY_CPAD_UP | KEY_L)) spr_next_open(-1);
        }
        if (down & KEY_A) spr_verdict("kept");
        if (down & KEY_X) spr_verdict("dropped");
        if (down & KEY_Y) { if (spr_anim >= 0) { spr_anim = -1; spr_dirty_top = 1; bot_dirty = 1; } else spr_anim_next(1); }
        if (down & KEY_SELECT) { spr_bg = !spr_bg; bot_dirty = 1; }
        return;
    }
    if (down & (KEY_DDOWN | KEY_CPAD_DOWN)) spr_sel = spr_sel + 1 < spr_n ? spr_sel + 1 : spr_sel;
    if (down & (KEY_DUP | KEY_CPAD_UP)) spr_sel = spr_sel > 0 ? spr_sel - 1 : 0;
    if (down & (KEY_DRIGHT | KEY_R)) spr_sel = spr_sel + SPR_ROWS < spr_n ? spr_sel + SPR_ROWS : spr_n - 1;
    if (down & (KEY_DLEFT | KEY_L)) spr_sel = spr_sel > SPR_ROWS ? spr_sel - SPR_ROWS : 0;
    if (down & (KEY_DDOWN | KEY_DUP | KEY_DRIGHT | KEY_DLEFT | KEY_L | KEY_R | KEY_CPAD_DOWN | KEY_CPAD_UP)) {
        spr_scroll_to(); spr_dirty_top = 1; bot_dirty = 1;
    }
    if ((down & KEY_A) && spr_n) spr_open_character(spr_sel);
}

static void spr_touch(int x, int y, int down_edge)
{
    int i;
    if (!down_edge) return;
    if (spr_page == 1) {
        if (y >= 194 && y < 224) {
            if (x < 63) spr_verdict("kept");
            else if (x < 126) spr_verdict("dropped");
            else if (x < 191) spr_approve();
            else if (x < 250) spr_note();
            else if (spr_loaded >= 0 && !spr_out("look", NULL, NULL, NULL)) say("Look approuvé tel quel, le PC le relève");
        } else if (y >= 56 && y < 120 && x >= 118) {       /* a neighbour */
            i = (x - 118) / 38 - 2;
            if (i) spr_goto(spr_pose + i);
        } else if (y >= 227) spr_goto(spr_pose + (x < BOT_W / 2 ? -1 : 1));
        bot_dirty = 1;
        return;
    }
    if (y < SPR_LIST_Y || y >= SPR_LIST_Y + SPR_ROWS * SPR_ROW_H) return;
    i = spr_top + (y - SPR_LIST_Y) / SPR_ROW_H;
    if (i >= spr_n) return;
    if (i == spr_sel) spr_open_character(i);
    else { spr_sel = i; spr_dirty_top = 1; bot_dirty = 1; }
}

/* ---- the Studios chooser: one command for every Studio (the command grid is full) ---- */

static const char *const HUB_NAMES[4] = { "Cartes", "Effets", "Sprites", "Scènes" };
static const char *const HUB_SUBS[4] = { "les cartes de combat", "les effets de combat", "les personnages et leurs poses",
                                         "bientôt" };

static void hub_draw_bottom(void)
{
    int i;
    header("Studios", C_ACCENT);
    for (i = 0; i < 4; i++) {
        int x = 8 + (i % 2) * 156, y = 40 + (i / 2) * 82;
        button(x, y, 148, 72, "", i == 3 ? 0 : 1);
        text_c(&font_title, x, y + 16, 148, HUB_NAMES[i], i == 3 ? C_MUTED : C_TXT);
        text_c(&font_small, x, y + 44, 148, HUB_SUBS[i], i == 3 ? C_MUTED : C_TXT);
    }
    fill(0, 227, BOT_W, 13, C_SURF);
    text(&font_small, 4, 228, "Touche un Studio · B fermer", C_MUTED);
}

static void hub_pick(int i)
{
    panel = P_NONE;
    if (i == 0) studio_open_menu();
    else if (i == 1) efx_open();
    else if (i == 2) spr_open();
    else { panel = P_HUB; say("Studio scènes : pas encore sur la 3DS"); }
    bot_dirty = 1; top_dirty = 1;
}

static void hub_touch(int x, int y, int down_edge)
{
    if (!down_edge || y < 40 || y >= 204) return;
    hub_pick((y - 40) / 82 * 2 + (x >= 160));
}

static void hub_keys(u32 down)
{
    if (down & KEY_B) { panel = P_NONE; bot_dirty = 1; }
}

/* /studio?act=hub|hubpick i=|spr|sprtap x= y=|sprkey k=|sprshot|sprstate: the chooser and the
   Sprite Studio for the PC (Claude's QA); every other act is the map Studio's (studio_api) */
static int spr_api(const char *act, const char *query, char *out, size_t n)
{
    static const struct { const char *k; u32 bit; } KEYS[] = {
        { "A", KEY_A }, { "B", KEY_B }, { "X", KEY_X }, { "Y", KEY_Y }, { "L", KEY_L }, { "R", KEY_R },
        { "LEFT", KEY_DLEFT }, { "RIGHT", KEY_DRIGHT }, { "UP", KEY_DUP }, { "DOWN", KEY_DDOWN }, { "SELECT", KEY_SELECT } };
    char v[64], v2[16];
    const char *err = NULL;
    unsigned i;
    if (strcmp(act, "hub") && strcmp(act, "hubpick") && strncmp(act, "spr", 3)) return studio_api(act, query, out, n);
    if (!strcmp(act, "hub")) { if (panel && panel != P_HUB) err = "a panel is open"; else panel = P_HUB; }
    else if (!strcmp(act, "hubpick")) {
        if (panel != P_HUB) err = "the chooser is not open (act=hub)";
        else { query_get(query, "i", v, sizeof v); hub_pick(atoi(v)); }
    } else if (!strcmp(act, "spr")) { if (panel != P_SPR) spr_open(); if (panel != P_SPR) err = toast; }
    else if (strcmp(act, "sprstate") && panel != P_SPR && !(panel == P_HUB && !strcmp(act, "sprshot")))
        err = "the Sprite Studio is not open (act=spr)";
    else if (!strcmp(act, "sprtap")) {
        query_get(query, "x", v, sizeof v); query_get(query, "y", v2, sizeof v2);
        spr_touch(atoi(v), atoi(v2), 1);
    } else if (!strcmp(act, "sprkey")) {
        query_get(query, "k", v, sizeof v);
        for (i = 0; i < sizeof KEYS / sizeof *KEYS && strcmp(KEYS[i].k, v); i++) {}
        if (i == sizeof KEYS / sizeof *KEYS) err = "k: A B X Y L R LEFT RIGHT UP DOWN SELECT";
        else spr_keys(KEYS[i].bit, 0);
    } else if (!strcmp(act, "sprshot")) {
        spr_draw_top(); spr_dirty_top = 0;
        target(bot_img, BOT_W); draw_bottom(); bot_dirty = 0;
        if (studio_shot()) err = "PNG write failed";
    } else if (strcmp(act, "sprstate")) err = "act: hub hubpick spr sprtap sprkey sprshot sprstate";
    bot_dirty = 1;
    {
        const SprPose *q = spr_np ? &spr_p[spr_pose] : NULL;
        snprintf(out, n, "{\"ok\": %s%s%s%s, \"panel\": %d, \"open\": %s, \"page\": %d, \"chars\": %d, \"sel\": %d, \"key\": \"%s\", "
                 "\"poses\": %d, \"anims\": %d, \"ready\": %s, \"pose\": %d, \"id\": \"%s\", \"verdict\": \"%s\", \"state\": \"%s\", "
                 "\"anim\": %d, \"step\": %d, \"sent\": %d, \"status\": \"%s\"}",
                 err ? "false" : "true", err ? ", \"error\": \"" : "", err ? err : "", err ? "\"" : "",
                 panel, panel == P_SPR ? "true" : "false", spr_page, spr_n, spr_sel, spr_loaded >= 0 ? spr_rows[spr_loaded].key : "",
                 spr_np, spr_na, spr_ready() ? "true" : "false", spr_pose, q ? q->id : "", q ? q->verdict : "", q ? q->state : "",
                 spr_anim, spr_astep, spr_sent, toast_frames > 0 ? toast : "");
    }
    return err ? 1 : 0;
}
