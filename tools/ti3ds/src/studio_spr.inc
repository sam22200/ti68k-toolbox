/* The FFT Sprite Studio on the 3DS (games/fft/studio/SPRITE_STUDIO.md, S3; user 2026-12-19:
   rip Chapter I's sprites and poses from the 3DS, from the start of the game to Dorter).
   Included by host_3ds.c after studio_3ds.inc and studio_efx.inc (efx_field, st_json_str).

   The PC (games/fft/studio/sprite_tds.py, `fft-sprites sync`) pushes into studio/spr/:
     list.txt        one character a line, TAB-separated: key, name, chapters, body family
                     (FMB1: a monster the battle draws as a wide body, no look of its own),
                     kept, dropped, approved verdicts, look state ('-' none), open notes,
                     group (C Chapter I's monsters, J jobs, M main, B secondary in battle,
                     S secondary in scenes, X other monsters), opens (0: no converter yet)
     faces.spp       one picture a line of list.txt (its face, PS1 frame 9)
     sheet.txt, sheet.spp  the walk sheet (page 4): the frames' corner on the 64 x 64 canvas
                     'x,y', then a character whose look is decided a line: key, short name, look
                     state, its walk's poses, the walk's steps frame:wait
     KEY/poses.txt   one pose a line: id, animations, flags (C combat, S scene, N shipped),
                     scene appearances, verdict (kept|dropped|-), its state, by, note, bytes, warning
     KEY/anims.txt   one animation facing a line: id, name, facing, pose:wait steps (pose = the
                     line in poses.txt, -1 not shown)
     KEY/info.txt    name, look state, look knobs, budget, then one note a line
                     (#id, pose, state, text, last reply)
     KEY/animlist.txt  the animations to rip (page 3), one a line: key, name, kind (C combat,
                     S scene), actions, scene appearances, poses, new (beyond native30),
                     removable, bytes, verdict, state, by, its poses (lines of poses.txt), pose:wait[:1 = mirrored] steps
     KEY/look.txt    the base look (page 2): state, by, the poses shown, trying, poses cut by the
                     16 x 26 frame with the look tried / in force, poses listed; then one knob a
                     line: key, label, index of its value, values (|), help, A if advanced (S10),
                     the raw values (|); the first line ends with looksrc.spp's 'ox,oy' (the feet
                     anchor) then ';lift,bob,dx,dy' a pose
     KEY/src.txt, KEY/src.spp  every pose's source drawing and face (as looksrc.spp's): ti.spp's
                     pictures are drawn again here when a knob moves (spr_fresh)
     KEY/tilook.spp  those poses on the TI under the look tried
     KEY/looksrc.spp their source drawings, KEY/psrc.spp the portrait's: the trial drawn here
     KEY/ref.txt, KEY/ref.spp  S5: the characters already in the game (rows, names), the
                     same poses under their look, column by column (ZR on the look page)
     KEY/pps1.spp, KEY/pti.spp  S11: the portrait, PS1 (turned, its colours), TI in force and
                     tried; look.txt carries its state, trial and knobs (P, SELECT's third list)
     KEY/ps1.spp, KEY/ti.spp   the poses (SPP1: u16 n, colours, w, h, RGB565 palette, n u32
                     offsets, frames of palette indices run-length coded as FXA1, 0 transparent)
     index.txt       written last: its writes (api_fs_gen) say a push landed
   The console writes its open character in studio/spr/open.txt and one JSON request a file in
   the Studios' one outbox, studio/out/ ("studio": "sprites"; verdict, approve, note, look,
   looktry, anim); the PC applies them as the user's.

   List page (0): the characters by group with their faces, A or a tap opens one (held up/down
   scrolls fast; a monster is listed, not opened yet). A character opens on its base look (2)
   until the user validates one (user 2026-12-20: it governs every sprite), then on its
   animations (3). Look page: the PS1 poses on top, the same poses on the TI below with the
   knobs; up/down a knob, left/right its value (the PC renders the trial), A validates, X
   cancels the trial, Y tries the look shipped today (S2), R the animations. Animation page:
   the animation plays on both screens, its poses below; A keeps it, X drops it (the PC writes
   it down to its poses) and the next one comes, SELECT shows only those still to decide
   (S16), Y its poses, L the look. A monster (FMB1) opens on its animations and never on a
   look page, by L, the Look button or a kept page; its 64 x 64 frames play there cut to the
   rectangle all its frames use, at 2x and 1x. Pose page (1): the PS1 pose on the top screen
   (large) beside its facts, the TI pose below on the LCD's greys; d-pad left/right the
   previous/next pose, up/down or L/R the previous/next pose with no verdict of the user's,
   A keeps, X drops, Y plays an animation of the pose (L/R then another one), SELECT
   the background (light LCD / map grey), B back. Walk sheet (4, the list's header button or
   SELECT; user 2026-12-25: is one too black, too grey beside the others?): every decided look's
   walk, 21 at a time, 2x on top and 1x below, on the battle's grey, the d-pad, the stick or a
   drag scrolls; A or a second tap opens the look page, and B comes back to the same place with
   that walk redrawn here under its knobs. Touch: Garder, Écarter, Valider (Claude's
   proposal as it is), Signaler (the shared reporter, studio_rep.inc; START on pages 1-3, or a
   tap on the header), Look OK. */

#define SPR_DIR ROOT "/studio/spr"
#define SPR_MAXC 128
#define SPR_MAXP 640
#define SPR_MAXA 1400
#define SPR_MAXS 12000
#define SPR_ROWS 7
#define SPR_ROW_H 27
#define SPR_LIST_Y 30
typedef struct { char key[32], name[32], chap[16], fam[8], look[10], grp; int kept, dropped, approved, notes, opens; } SprRow;
typedef struct { char id[8], anims[64], flags[4], verdict[8], state[10], by[8], note[84], bytes[8], warn[48]; int appear; } SprPose;
typedef struct { char name[24]; short id, facing; int first, n; } SprAnim;
typedef struct { int n, ncol, w, h; u16 pal[256]; u8 *fr; } SprPics;

static SprRow spr_rows[SPR_MAXC];
static SprPose spr_p[SPR_MAXP];
static SprAnim spr_a[SPR_MAXA];
static short spr_step_pose[SPR_MAXS];
static u8 spr_step_wait[SPR_MAXS];
static SprPics spr_ps, spr_ti, spr_faces;
static short spr_vis[SPR_MAXC + 8];              /* the list's rows: a character, or -1-g a group's title */
static int spr_nvis, spr_rep;
static const char SPR_GRP[] = "CJMBSX";
static const char *const SPR_GRP_NAME[6] = { "Monstres du chapitre 1", "Métiers génériques", "Personnages principaux",
    "Secondaires : combat et scènes", "Secondaires : scènes seules", "Monstres" };
static char spr_info[24][200];
static int spr_n, spr_sel, spr_top, spr_page, spr_np, spr_na, spr_ninfo, spr_pose, spr_loaded = -1;
static int spr_anim = -1, spr_astep, spr_atick, spr_bg, spr_prev_speed = 1, spr_dirty_top = 1, spr_sent;
#define SPR_NF 18
static unsigned spr_gen_seen, spr_gen_files[SPR_NF];
static const char *const SPR_FILES[SPR_NF] = { "poses.txt", "anims.txt", "info.txt", "ps1.spp", "ti.spp",
                                               "animlist.txt", "look.txt", "tilook.spp", "ref.txt", "ref.spp",
                                               "pps1.spp", "pti.spp", "looksrc.spp", "psrc.spp", "walk.txt", "walk.spp",
                                               "src.txt", "src.spp" };
/* page 3: the animations to rip (animlist.txt) */
#define SPR_MAXI 200
#define SPR_ISTEPS 96
#define SPR_IPOSES 40
#define SPR_IROWS 6
typedef struct { char key[12], name[44], kind[4], verdict[8], state[10], by[8];
                 int uses, appear, np, nnew, nrem, bytes, n, npo; short po[SPR_IPOSES]; } SprItem;
static SprItem spr_it[SPR_MAXI];
static short spr_istep_pose[SPR_MAXI][SPR_ISTEPS];
static u8 spr_istep_wait[SPR_MAXI][SPR_ISTEPS];
static u8 spr_istep_flip[SPR_MAXI][SPR_ISTEPS];     /* S13: the step's pose mirrored (Spin Fist turns) */
static int spr_ni, spr_isel, spr_itop, spr_istep, spr_itick;
static int spr_todo;      /* S16: SELECT on page 3, only the animations the user has not decided yet */
/* page 2: the base look (look.txt, tilook.spp) */
typedef struct { char key[12], label[28], val[8][20], help[160]; double raw[8]; int cur, nv, adv; } SprKnob;
#define SPR_MAXK 24
#define SPR_KROWS 9                                     /* knob rows on the look page */
static SprKnob spr_kn[SPR_MAXK];
static int spr_adv;                                     /* SELECT on the look page: 0 base, 1 the eyes, 2 portrait (S11) */
static int spr_asked;                                   /* S3: a look asked of Claude, not proposed yet */
static int spr_lclaude;                                 /* S3: Claude's look waits beside an approved one */
static int spr_nk, spr_ksel, spr_nrep, spr_rep_i[8], spr_trying, spr_cut_try, spr_cut_cur, spr_cut_n;
static char spr_lstate[12], spr_lby[8];
static SprPics spr_tl;
/* the look rendered here (studio_sprlook.inc): the poses' source drawings, their anchor and
   faces (look.txt's first line); what was tried last is sent once the keys rest */
static SprPics spr_ls, spr_pq;
static int spr_ls_n, spr_ls_x, spr_ls_y, spr_unsent, spr_unacked;
static int spr_ls_milli, spr_ls_bx, spr_ls_by;          /* a monster's: its family's scale, the part of its frame shown */
static u64 spr_tried_at;
#include "studio_sprlook.inc"
static SprFace spr_ls_f[8];
static SprFam spr_ls_fam;                                /* a monster's materials and eyes */
/* every pose's source (src.txt, src.spp): ti.spp's pictures under the knobs of the moment */
static SprPics spr_as;
static SprFace spr_as_f[SPR_MAXP];
static u8 spr_as_ok[SPR_MAXP], spr_ti_now[SPR_MAXP];     /* its source is there; its picture is up to date */
static SprFam spr_as_fam;                                /* a monster's (its line is the pose's head) */
static SprHead spr_as_h[SPR_MAXP];
static int spr_as_n, spr_as_x, spr_as_y, spr_as_milli, spr_used_old;
/* the walk of several characters side by side under the knobs (ZR twice; walk.txt, walk.spp) */
#define SPR_WN 5
static SprPics spr_wk;                                  /* SPR_WN source drawings a character, pal turned RGB565 */
static u16 spr_wk_bgr[80];
static struct { char name[28]; SprFace f[SPR_WN]; double v[SPR_MAXK]; } spr_wc[5];
static int spr_wk_n, spr_wk_x, spr_wk_y, spr_wk_step, spr_wk_tick, spr_wk_force;
/* S5: the characters already in the game, the same poses under their look (ref.txt, ref.spp) */
static SprPics spr_rf;
static char spr_rf_name[8][28];
static int spr_rf_rows, spr_rf_n, spr_cmp;             /* ZR: 1 the game's characters, 2 the walk */
/* S11: the portrait (SELECT's third list): PS1 (pps1.spp), TI in force then tried (pti.spp) */
static SprPics spr_pp, spr_pt;
static char spr_pstate[12];
static int spr_ptrying;

static void spr_pics_free(SprPics *c);
static int spr_pics_decode(SprPics *c, const u8 *b, u32 n);

/* page 4: the walk sheet (sheet.txt, sheet.spp) */
#define SPR_SCOLS 7
#define SPR_SROWS 3
#define SPR_SHOWN (SPR_SCOLS * SPR_SROWS)
#define SPR_SFX 32                                      /* the feet on the 64 x 64 canvas, a monster's */
#define SPR_SFY 44
typedef struct { char key[32], name[28], id[8][8]; int ok, tried, nid, first, n, total; short fr[16]; u8 wait[16]; } SprCell;
static SprCell spr_sh[SPR_MAXC];
static SprPics spr_shp;
static int spr_shn, spr_shsel, spr_shtop, spr_shx, spr_shy, spr_shlight, spr_from_sheet;   /* shtop: its first row shown */
static unsigned spr_shgen, spr_sht, spr_shsig;
static int spr_shpen, spr_shseen, spr_shdrag, spr_shpx, spr_shpy, spr_shptop;              /* the stylus on it */

/* ---- reading what the PC pushed ---- */

static void spr_sheet_move(int to)                      /* the cursor, its row kept on screen */
{
    spr_shsel = to >= spr_shn ? spr_shn - 1 : to;
    if (spr_shsel < 0) spr_shsel = 0;
    if (spr_shsel / SPR_SCOLS < spr_shtop) spr_shtop = spr_shsel / SPR_SCOLS;
    if (spr_shsel / SPR_SCOLS >= spr_shtop + SPR_SROWS) spr_shtop = spr_shsel / SPR_SCOLS - SPR_SROWS + 1;
}

static void spr_read_sheet(void)
{
    unsigned g = api_fs_gen("studio/spr/sheet.txt") + api_fs_gen("studio/spr/sheet.spp");
    char was[32] = "", t[200], *b, *p, *end, *s;
    u32 n;
    int k, at = 0;
    if (spr_shn && g == spr_shgen) return;
    spr_shgen = g;
    if (spr_shn) snprintf(was, sizeof was, "%s", spr_sh[spr_shsel].key);
    spr_shn = 0;
    if ((b = (char *)slurp(SPR_DIR "/sheet.spp", &n))) { spr_pics_decode(&spr_shp, (const u8 *)b, n); free(b); }
    else spr_pics_free(&spr_shp);
    if (!spr_shp.n || !(b = (char *)slurp(SPR_DIR "/sheet.txt", &n))) return;
    if (sscanf(b, "%d,%d", &spr_shx, &spr_shy) == 2)
        for (p = strchr(b, '\n'), end = b + n; p && ++p < end && spr_shn < SPR_MAXC;) {
            SprCell *c = &spr_sh[spr_shn];
            char *line = p;
            if (!(p = strchr(p, '\n'))) break;
            *p = 0;
            memset(c, 0, sizeof *c);
            efx_field(&line, c->key, sizeof c->key); efx_field(&line, c->name, sizeof c->name);
            efx_field(&line, t, sizeof t); c->ok = !strcmp(t, "approved");
            efx_field(&line, t, sizeof t);
            for (s = strtok(t, ","); s && c->nid < 8; s = strtok(NULL, ",")) snprintf(c->id[c->nid++], sizeof c->id[0], "%s", s);
            c->first = at; at += c->nid;
            efx_field(&line, t, sizeof t);
            for (s = t; *s && c->n < 16; c->n++) {
                c->fr[c->n] = (short)strtol(s, &s, 10);
                if (*s == ':') c->wait[c->n] = (u8)strtol(s + 1, &s, 10);
                c->total += c->wait[c->n];
                while (*s == ' ') s++;
            }
            if (c->total) spr_shn++;
        }
    free(b);
    if (at > spr_shp.n) spr_shn = 0;                    /* one of the two files only: the other lands next */
    for (k = 0; k < spr_shn; k++) if (!strcmp(spr_sh[k].key, was)) spr_shsel = k;
    spr_sheet_move(spr_shsel);
}

static int spr_read_list(void)
{
    u32 n;
    int k;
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
        efx_field(&line, t, sizeof t); r->grp = t[0] ? t[0] : 'S';
        efx_field(&line, t, sizeof t); r->opens = t[0] ? atoi(t) : 1;
        spr_n++;
    }
    free(b);
    spr_nvis = 0;
    for (k = 0; k < spr_n; k++) {
        const char *g = strchr(SPR_GRP, spr_rows[k].grp);
        if (!k || spr_rows[k].grp != spr_rows[k - 1].grp) spr_vis[spr_nvis++] = (short)(-1 - (g ? g - SPR_GRP : 4));
        spr_vis[spr_nvis++] = (short)k;
    }
    spr_pics_free(&spr_faces);
    if ((b = (char *)slurp(SPR_DIR "/faces.spp", &n))) {
        if (!spr_pics_decode(&spr_faces, (const u8 *)b, n) || spr_faces.n != spr_n) spr_pics_free(&spr_faces);
        free(b);
    }
    spr_read_sheet();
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

static void spr_read_items(const char *key)
{
    char path[120], t[16], po[400], st[480], *b, *p, *end, *s;
    u32 n;
    snprintf(path, sizeof path, SPR_DIR "/%s/animlist.txt", key);
    spr_ni = 0;
    if ((b = (char *)slurp(path, &n))) {
        for (p = b, end = b + n; p < end && spr_ni < SPR_MAXI;) {
            SprItem *it = &spr_it[spr_ni];
            char *line = p;
            while (p < end && *p != '\n') p++;
            if (p < end) *p++ = 0;
            if (!*line) continue;
            efx_field(&line, it->key, sizeof it->key); efx_field(&line, it->name, sizeof it->name);
            efx_field(&line, it->kind, sizeof it->kind);
            efx_field(&line, t, sizeof t); it->uses = atoi(t);
            efx_field(&line, t, sizeof t); it->appear = atoi(t);
            efx_field(&line, t, sizeof t); it->np = atoi(t);
            efx_field(&line, t, sizeof t); it->nnew = atoi(t);
            efx_field(&line, t, sizeof t); it->nrem = atoi(t);
            efx_field(&line, t, sizeof t); it->bytes = atoi(t);
            efx_field(&line, it->verdict, sizeof it->verdict); efx_field(&line, it->state, sizeof it->state);
            efx_field(&line, it->by, sizeof it->by);
            efx_field(&line, po, sizeof po); efx_field(&line, st, sizeof st);
            for (it->npo = 0, s = po; *s && it->npo < SPR_IPOSES;) {
                it->po[it->npo++] = (short)strtol(s, &s, 10);
                if (*s == ',') s++; else break;
            }
            for (it->n = 0, s = st; *s && it->n < SPR_ISTEPS;) {
                int pose = (int)strtol(s, &s, 10), wait = 0, flip = 0;
                if (*s == ':') wait = (int)strtol(s + 1, &s, 10);
                if (*s == ':') flip = (int)strtol(s + 1, &s, 10);
                spr_istep_flip[spr_ni][it->n] = (u8)!!flip;
                spr_istep_pose[spr_ni][it->n] = (short)pose;
                spr_istep_wait[spr_ni][it->n++] = (u8)(wait > 255 ? 255 : wait);
                while (*s == ' ') s++;
            }
            spr_ni++;
        }
        free(b);
    }
    if (spr_isel >= spr_ni) spr_isel = spr_ni ? spr_ni - 1 : 0;
}

/* the knobs the look page shows (the eyes', the portrait's or the others), as indices into spr_kn */
static int spr_kvis(int *v)
{
    int i, n = 0;
    for (i = 0; i < spr_nk; i++)
        if (spr_kn[i].adv == spr_adv) v[n++] = i;
    return n;
}

/* the knob `d` rows from the selected one among those shown (0: the selected one, else the first) */
static void spr_kmove(int d)
{
    int v[SPR_MAXK], n = spr_kvis(v), j;
    for (j = 0; j < n && v[j] != spr_ksel; j++) {}
    if (j == n) { spr_ksel = n ? v[0] : 0; return; }
    j += d;
    spr_ksel = v[j < 0 ? 0 : j >= n ? n - 1 : j];
}

/* the first knob row shown: the selected one stays in the SPR_KROWS rows */
static int spr_ktop(const int *v, int n)
{
    int j;
    for (j = 0; j < n && v[j] != spr_ksel; j++) {}
    return j < SPR_KROWS || j == n ? 0 : j - SPR_KROWS + 1;
}

/* S5: ref.txt, the rows shown per character, then the characters' names */
static void spr_read_ref(const char *key)
{
    char path[120], *b, *p, *e;
    u32 n;
    spr_rf_rows = spr_rf_n = 0;
    snprintf(path, sizeof path, SPR_DIR "/%s/ref.txt", key);
    if (!(b = (char *)slurp(path, &n))) return;
    if (!n) { free(b); return; }
    b[n - 1] = 0;                                       /* its newline */
    spr_rf_rows = (int)strtol(b, &p, 10);
    while (*p == '\t' && spr_rf_n < 8) {
        e = strchr(++p, '\t');
        snprintf(spr_rf_name[spr_rf_n++], sizeof spr_rf_name[0], "%.*s", (int)(e ? e - p : (long)strlen(p)), p);
        if (!e) break;
        p = e;
    }
    free(b);
}

/* the knobs tried, as the PC reads them ("scale=2;light=4"), the portrait's or the others */
static int spr_knobs(int portrait, char *v, int cap)
{
    int i, l = 0;
    for (i = 0, v[0] = 0; i < spr_nk && l < cap; i++)
        if ((spr_kn[i].adv == 2) == portrait)
            l += snprintf(v + l, (size_t)(cap - l), "%s%s=%d", l ? ";" : "", spr_kn[i].key, spr_kn[i].cur);
    return l;
}

/* a knob's value: v's (in the knobs' order), else the one tried */
static double spr_val(const char *key, const double *v)
{
    int i;
    for (i = 0; i < spr_nk; i++) if (!strcmp(spr_kn[i].key, key)) return v ? v[i] : spr_kn[i].raw[spr_kn[i].cur];
    return 0;
}
#define spr_raw(key) spr_val(key, NULL)

static int spr_get_look(SprLook *k, const double *v)
{
    k->scale = spr_val("scale", v); k->fill = spr_val("fill", v);
#define K(f) k->f = (int)spr_val(#f, v)
    K(light); K(contrast); K(vote); K(line); K(ffline); K(skin); K(eyes); K(eye_guard); K(eye_mid);
    K(hair); K(clothes); K(materials); K(eye_h); K(eye_gap); K(eye_dx); K(eye_dy); K(glint); K(inks); K(wide);
    K(m_eyes); K(m_style); K(m_ring); K(m_dx); K(m_dy); K(mat1); K(mat2); K(mat3);
#undef K
    return k->scale > 0;
}

/* the look (or the portrait) under the knobs, drawn here: 0 when the PC sent no source */
static int spr_look_local(void)
{
    SprLook k;
    int i, x, y;
    if (spr_adv == 2) {
        signed char o[29][32];
        if (spr_pq.n != 1 || spr_pq.w != 17 || spr_pq.h != 27 || spr_pq.ncol != 16
            || spr_pt.n != 2 || spr_pt.w != 32 || spr_pt.h != 29) return 0;
        spr_portrait_render(spr_pq.fr, spr_pq.pal, (int)spr_raw("plight"), (int)spr_raw("pcontrast"), (int)spr_raw("pskin"), o);
        for (y = 0; y < 29; y++) for (x = 0; x < 32; x++) spr_pt.fr[29 * 32 + y * 32 + x] = (u8)(o[y][x] + 1);
        return 1;
    }
    if (spr_ls_milli) {                                 /* a monster's wide body */
        static signed char o[SB_W][SB_W];
        if (!spr_ls.n || spr_ls.ncol != 16 || spr_tl.n != spr_ls.n || spr_ls_fam.n != spr_ls.n || spr_ls_bx + spr_tl.w > SB_W || spr_ls_by + spr_tl.h > SB_W) return 0;
        spr_get_look(&k, NULL);
        for (i = 0; i < spr_ls.n; i++) {
            if (!spr_body_render(spr_ls.fr + (size_t)i * spr_ls.w * spr_ls.h, spr_ls.w, spr_ls.h, spr_ls_x, spr_ls_y, spr_ls.pal,
                                 &spr_ls_fam, &spr_ls_fam.head[i], &k, o)) memset(o, -1, sizeof o);
            for (y = 0; y < spr_tl.h; y++) for (x = 0; x < spr_tl.w; x++)
                spr_tl.fr[(i * spr_tl.h + y) * spr_tl.w + x] = (u8)(o[spr_ls_by + y][spr_ls_bx + x] + 1);
        }
        return 1;
    }
    if (!spr_ls.n || spr_ls.ncol != 16 || spr_ls_n != spr_ls.n || spr_tl.n != spr_ls.n || spr_tl.w != SL_W || spr_tl.h != SL_H) return 0;
    if (!spr_get_look(&k, NULL)) return 0;
    for (i = 0; i < spr_ls.n; i++) {
        signed char o[SL_H][SL_W];
        if (!spr_look_render(spr_ls.fr + (size_t)i * spr_ls.w * spr_ls.h, spr_ls.w, spr_ls.h, spr_ls_x, spr_ls_y, spr_ls.pal,
                             &spr_ls_f[i], &k, o)) memset(o, -1, sizeof o);
        for (y = 0; y < SL_H; y++) for (x = 0; x < SL_W; x++) spr_tl.fr[(i * SL_H + y) * SL_W + x] = (u8)(o[y][x] + 1);
    }
    return 1;
}

static void spr_read_src(const char *key)
{
    char path[120], *b, *p, *end;
    u32 n;
    spr_as_n = spr_as_milli = 0;
    snprintf(path, sizeof path, SPR_DIR "/%s/src.txt", key);
    if (!(b = (char *)slurp(path, &n))) return;
    if (spr_fam_read(b, &spr_as_fam)) spr_as_milli = spr_as_fam.milli;
    if (spr_as_milli || sscanf(b, "%d,%d", &spr_as_x, &spr_as_y) == 2)
        for (p = strchr(b, '\n'), end = b + n; p && ++p < end && spr_as_n < SPR_MAXP; spr_as_n++) {
            char *line = p;
            if (!(p = strchr(p, '\n'))) break;
            *p = 0;
            spr_as_ok[spr_as_n] = *line != '-' && (spr_as_milli ? spr_head_read(line, &spr_as_h[spr_as_n]) : spr_face_read(line, &spr_as_f[spr_as_n]));
        }
    free(b);
}

/* ti.spp's picture f under the knobs as they stand, drawn here the first time it is shown (user
   2026-12-24: after a new look the animations waited ~10 s for the PC) */
static void spr_fresh(int f)
{
    static SprLook was;
    static signed char o[SB_W][SB_W];
    signed char h[SL_H][SL_W];
    SprLook k;
    const u8 *src;
    u8 *d;
    int x, y;
    if (!spr_nk || spr_as_n != spr_ti.n || spr_as.n != spr_ti.n || spr_as.ncol != 16 || f < 0 || f >= spr_ti.n) return;
    memset(&k, 0, sizeof k);
    if (!spr_get_look(&k, NULL) && !spr_as_milli) return;
    if (memcmp(&k, &was, sizeof k)) { was = k; memset(spr_ti_now, 0, sizeof spr_ti_now); }
    if (spr_ti_now[f] || !spr_as_ok[f]) return;
    spr_ti_now[f] = 1;
    src = spr_as.fr + (size_t)f * spr_as.w * spr_as.h;
    d = spr_ti.fr + (size_t)f * spr_ti.w * spr_ti.h;
    if (spr_as_milli) {
        if (spr_ti.w != SB_W || spr_ti.h != SB_W
            || !spr_body_render(src, spr_as.w, spr_as.h, spr_as_fam.ox, spr_as_fam.oy, spr_as.pal, &spr_as_fam, &spr_as_h[f], &k, o)) return;
        for (y = 0; y < SB_W; y++) for (x = 0; x < SB_W; x++) d[y * SB_W + x] = (u8)(o[y][x] + 1);
        spr_used_old = 1;
    } else {
        if (spr_ti.w != SL_W || spr_ti.h != SL_H
            || !spr_look_render(src, spr_as.w, spr_as.h, spr_as_x, spr_as_y, spr_as.pal, &spr_as_f[f], &k, h)) return;
        for (y = 0; y < SL_H; y++) for (x = 0; x < SL_W; x++) d[y * SL_W + x] = (u8)(h[y][x] + 1);
    }
}

static void spr_read_walk(const char *key)
{
    static char t[1600];
    char path[120], *b, *p, *end, *s;
    u32 n;
    int i;
    spr_wk_n = 0;
    snprintf(path, sizeof path, SPR_DIR "/%s/walk.txt", key);
    if (!(b = (char *)slurp(path, &n))) return;
    if (sscanf(b, "%d,%d", &spr_wk_x, &spr_wk_y) == 2)
        for (p = strchr(b, '\n'), end = b + n; p && ++p < end && spr_wk_n < 5;) {
            char *line = p;
            if (!(p = strchr(p, '\n'))) break;
            *p = 0;
            efx_field(&line, spr_wc[spr_wk_n].name, sizeof spr_wc[0].name);
            efx_field(&line, t, sizeof t);
            for (i = 0, s = t; i < SPR_WN && s && spr_face_read(s, &spr_wc[spr_wk_n].f[i]); i++)
                if ((s = strchr(s, ';'))) s++;
            if (i < SPR_WN) break;
            efx_field(&line, t, sizeof t);
            for (i = 0, s = t; i < SPR_MAXK; i++) { spr_wc[spr_wk_n].v[i] = *s ? strtod(s, &s) : 0; if (*s == '|') s++; }
            spr_wk_n++;
        }
    free(b);
}

static void spr_read_look(const char *key)
{
    static char t[1600];
    char path[120], vals[200], was[2][300], now[300], *b, *p, *end, *s;
    u32 n;
    int first = 1, i;
    /* the keys are ahead of this file (15 s at most: a trial made meanwhile on the web wins) */
    int own = spr_unsent || (spr_unacked && osGetTime() - spr_tried_at < 15000);
    int cur[SPR_MAXK], nk = spr_nk;
    spr_knobs(0, was[0], sizeof was[0]); spr_knobs(1, was[1], sizeof was[1]);
    for (i = 0; i < spr_nk; i++) cur[i] = spr_kn[i].cur;
    snprintf(path, sizeof path, SPR_DIR "/%s/look.txt", key);
    spr_nk = spr_nrep = 0;
    if (!(b = (char *)slurp(path, &n))) return;
    for (p = b, end = b + n; p < end;) {
        char *line = p;
        while (p < end && *p != '\n') p++;
        if (p < end) *p++ = 0;
        if (!*line) continue;
        if (first) {                                     /* state, by, the poses shown, trying */
            first = 0;
            efx_field(&line, spr_lstate, sizeof spr_lstate); efx_field(&line, spr_lby, sizeof spr_lby);
            efx_field(&line, t, sizeof t);
            for (s = t; *s && spr_nrep < 8;) { spr_rep_i[spr_nrep++] = (int)strtol(s, &s, 10); if (*s == ',') s++; else break; }
            efx_field(&line, t, sizeof t); if (!own) spr_trying = atoi(t);
            efx_field(&line, t, sizeof t); spr_cut_try = atoi(t);      /* poses cut by the 16 x 26 frame */
            efx_field(&line, t, sizeof t); spr_cut_cur = atoi(t);
            efx_field(&line, t, sizeof t); spr_cut_n = atoi(t);
            efx_field(&line, t, sizeof t); spr_asked = atoi(t);
            efx_field(&line, t, sizeof t); spr_lclaude = atoi(t);
            efx_field(&line, spr_pstate, sizeof spr_pstate);
            efx_field(&line, t, sizeof t); if (!own) spr_ptrying = atoi(t);
            efx_field(&line, t, sizeof t);
            spr_ls_n = spr_ls_milli = 0;
            if (spr_fam_read(t, &spr_ls_fam)) {
                spr_ls_x = spr_ls_fam.ox; spr_ls_y = spr_ls_fam.oy; spr_ls_milli = spr_ls_fam.milli;
                spr_ls_bx = spr_ls_fam.bx; spr_ls_by = spr_ls_fam.by;
            }
            if (!spr_ls_milli && sscanf(t, "%d,%d", &spr_ls_x, &spr_ls_y) == 2)
                for (s = t; spr_ls_n < 8 && (s = strchr(s, ';')); spr_ls_n++)
                    if (!spr_face_read(++s, &spr_ls_f[spr_ls_n])) break;
            continue;
        }
        if (spr_nk < SPR_MAXK) {
            SprKnob *k = &spr_kn[spr_nk++];
            efx_field(&line, k->key, sizeof k->key); efx_field(&line, k->label, sizeof k->label);
            efx_field(&line, t, sizeof t); k->cur = atoi(t);
            efx_field(&line, vals, sizeof vals); efx_field(&line, k->help, sizeof k->help);
            efx_field(&line, t, sizeof t); k->adv = t[0] == 'A' ? 1 : t[0] == 'P' ? 2 : 0;   /* A: the eyes, S11 portrait */
            for (k->nv = 0, s = vals; *s && k->nv < 8;) {
                char *e = strchr(s, '|');
                size_t l = e ? (size_t)(e - s) : strlen(s);
                snprintf(k->val[k->nv++], sizeof k->val[0], "%.*s", (int)(l < 19 ? l : 19), s);
                if (!e) break;
                s = e + 1;
            }
            efx_field(&line, vals, sizeof vals);
            for (i = 0, s = vals; i < 8; i++) { k->raw[i] = *s ? strtod(s, &s) : 0; if (*s == '|') s++; }
            if (k->cur < 0 || k->cur >= k->nv) k->cur = 0;
        }
    }
    free(b);
    if (own && nk == spr_nk) {                          /* an older trial's answer: the keys' knobs stay */
        spr_knobs(0, now, sizeof now); i = !strcmp(now, was[0]);
        spr_knobs(1, now, sizeof now); i &= !strcmp(now, was[1]);
        if (i && !spr_unsent) spr_unacked = 0;
        else for (i = 0; i < spr_nk; i++) spr_kn[i].cur = cur[i];
    }
    if (spr_ksel >= spr_nk || spr_kn[spr_ksel].adv != spr_adv) spr_kmove(0);
}

/* the character's files again, only those a push rewrote (all of them on a new character) */
static void spr_load(int i, int all)
{
    char rel[120], path[120];
    const char *key = spr_rows[i].key;
    int k;
    if (all) spr_unsent = spr_unacked = 0;
    for (k = 0; k < SPR_NF; k++) {
        unsigned g;
        snprintf(rel, sizeof rel, "studio/spr/%s/%s", key, SPR_FILES[k]);
        g = api_fs_gen(rel);
        if (!all && g == spr_gen_files[k]) continue;
        spr_gen_files[k] = g;
        if (k == 0) spr_read_poses(key);
        else if (k == 1) spr_read_anims(key);
        else if (k == 2) spr_read_info(key);
        else if (k == 5) spr_read_items(key);
        else if (k == 6) spr_read_look(key);
        else if (k == 8) spr_read_ref(key);
        else if (k == 14) spr_read_walk(key);
        else if (k == 16) spr_read_src(key);
        else {
            SprPics *pc = k == 3 ? &spr_ps : k == 4 ? &spr_ti : k == 7 ? &spr_tl : k == 9 ? &spr_rf :
                         k == 10 ? &spr_pp : k == 11 ? &spr_pt : k == 12 ? &spr_ls : k == 13 ? &spr_pq : k == 15 ? &spr_wk : &spr_as;
            u8 *b;
            u32 n;
            snprintf(path, sizeof path, SPR_DIR "/%s/%s", key, SPR_FILES[k]);
            if ((b = slurp(path, &n))) { spr_pics_decode(pc, b, n); free(b); }
            else spr_pics_free(pc);
            if (k == 15 && spr_wk.n && spr_wk.ncol <= 80)       /* BGR555 kept for the converter, 565 to show */
                for (n = 0; n < (u32)spr_wk.ncol; n++) {
                    u16 v = spr_wk_bgr[n] = spr_wk.pal[n];
                    spr_wk.pal[n] = (u16)((v & 31) << 11 | (v >> 5 & 31) << 6 | (v >> 9 & 32) | (v >> 10 & 31));
                }
        }
    }
    memset(spr_ti_now, 0, sizeof spr_ti_now);
    spr_loaded = i;
    if (spr_pose >= spr_np) spr_pose = spr_np ? spr_np - 1 : 0;
    if (spr_anim >= spr_na) spr_anim = -1;
    if (spr_unsent || spr_unacked) spr_look_local();    /* an older trial's pictures just landed */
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
    mkdir(ROOT "/studio", 0777); mkdir(STUDIO_OUT, 0777);
    snprintf(path, sizeof path, STUDIO_OUT "/spr-%llu-%d.json", (unsigned long long)osGetTime(), spr_sent);
    if (!(f = fopen(path, "w"))) { say("Studio sprites : écriture SD impossible"); return -1; }
    fprintf(f, "{\"studio\": \"sprites\", \"type\": \"%s\", \"key\": ", type); st_json_str(f, spr_rows[spr_loaded].key);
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

/* ---- the base look (page 2) and the animations (page 3) ---- */

static void spr_portrait(const char *type, const char *value, const char *msg);

/* a monster: the game's own FMB1 body; its look has fewer knobs, no eyes, no portrait list */
static int spr_monster(void) { return spr_loaded >= 0 && !strcmp(spr_rows[spr_loaded].fam, "FMB1"); }

static int spr_look_done(void)
{
    return spr_loaded >= 0 && (!strcmp(spr_lstate, "approved") || !strcmp(spr_rows[spr_loaded].look, "approved")
                               || spr_monster());
}

/* L or the Look button: the look page */
static void spr_open_look(void)
{
    spr_page = 2; spr_dirty_top = 1; bot_dirty = 1;
}

/* the trial the keys rest on, written for the PC: it counts the cut poses and keeps the trial
   for A; `now` before an action that reads it */
static void spr_look_send(int now)
{
    char v[300];
    if (!spr_unsent || (!now && osGetTime() - spr_tried_at < 500)) return;
    spr_knobs(spr_unsent == 2, v, sizeof v);
    if (!spr_out(spr_unsent == 2 ? "ptry" : "looktry", NULL, v, NULL)) spr_unacked = 1;
    spr_unsent = 0;
}

static void spr_look_try(int dir)
{
    SprKnob *k;
    u64 t = osGetTime();
    if (!spr_nk) return;
    k = &spr_kn[spr_ksel];
    if (k->cur + dir < 0 || k->cur + dir >= k->nv) return;
    if (spr_unsent && spr_unsent != (spr_adv == 2 ? 2 : 1)) spr_look_send(1);
    k->cur += dir;
    if (spr_adv == 2) spr_ptrying = 1; else spr_trying = 1;
    spr_unsent = spr_adv == 2 ? 2 : 1; spr_tried_at = t;
    if (!spr_look_local()) spr_look_send(1);            /* no source here: the PC draws it, as before */
    else session_log("sprites: look drawn here in %d ms", (int)(osGetTime() - t));
    spr_dirty_top = 1; bot_dirty = 1;
}

static void spr_look_reset(void)
{
    spr_look_send(1); spr_unacked = 0;                  /* the PC's next answer is the knobs' */
    if (spr_adv == 2) { if (spr_ptrying) spr_portrait("ptry", "reset", "Essai annulé : le PC renvoie le portrait en vigueur"); return; }
    if (spr_trying && !spr_out("looktry", NULL, "reset", NULL)) { spr_trying = 0; say("Essai annulé : le PC renvoie le look en vigueur"); }
    spr_dirty_top = 1; bot_dirty = 1;
}

/* S3: a look asked of the Claude session the user left open on the PC (no API credits) */
static void spr_look_claude(void)
{
    if (spr_loaded < 0) return;
    spr_look_send(1); spr_unacked = 0;
    if (spr_adv == 2) { say("Le portrait se règle à la main pour l'instant"); return; }
    if (spr_lclaude) {                                  /* his proposal, tried: A validates it */
        if (!spr_out("looktry", NULL, "claude", NULL)) { spr_trying = 1; say("Essai : le look proposé par Claude. A pour le valider"); }
        spr_dirty_top = 1; bot_dirty = 1;
        return;
    }
    if (spr_asked) { say("Déjà demandé à Claude : la session ouverte sur le PC propose le look"); return; }
    if (spr_out("ask", NULL, "look", NULL)) return;
    spr_asked = 1;
    say("Demandé à Claude : sa proposition arrive ici (« proposé par Claude »)");
    spr_dirty_top = 1; bot_dirty = 1;
}

/* S2: the look shipped today (units.LOOK) tried; A then validates it */
static void spr_look_default(void)
{
    spr_look_send(1); spr_unacked = 0;
    if (spr_adv == 2) { spr_portrait("ptry", "default", "Essai : le portrait livré. A pour le valider"); return; }
    if (spr_loaded < 0 || spr_out("looktry", NULL, "default", NULL)) return;
    spr_trying = 1;
    say("Essai : le look livré par défaut. A pour le valider");
    spr_dirty_top = 1; bot_dirty = 1;
}

/* S11: the portrait list's A, X and Y: a Studio decision, the game's portraits untouched
   until common_portraits.py takes it (ship-gate and the user's OK) */
static void spr_portrait(const char *type, const char *value, const char *msg)
{
    if (spr_loaded < 0 || spr_out(type, NULL, value, NULL)) return;
    if (!strcmp(type, "portrait")) { snprintf(spr_pstate, sizeof spr_pstate, "approved"); spr_ptrying = 0; }
    else spr_ptrying = strcmp(value, "reset") != 0;
    say(msg);
    spr_dirty_top = 1; bot_dirty = 1;
}

static void spr_look_ok(void)
{
    spr_look_send(1);                                   /* the PC approves the trial it holds */
    if (spr_adv == 2) { spr_portrait("portrait", NULL, "Portrait validé dans le Studio (le jeu le prendra avec ton OK)"); return; }
    if (spr_loaded < 0 || spr_out("look", NULL, NULL, NULL)) return;
    snprintf(spr_lstate, sizeof spr_lstate, "approved"); spr_trying = 0;
    snprintf(spr_rows[spr_loaded].look, sizeof spr_rows[0].look, "approved");
    say("Look de base validé : les animations sont ouvertes");
    spr_page = 3; spr_istep = spr_itick = 0;
    spr_dirty_top = 1; bot_dirty = 1;
}

static void spr_iscroll(void)
{
    if (spr_isel < spr_itop) spr_itop = spr_isel;
    if (spr_isel >= spr_itop + SPR_IROWS) spr_itop = spr_isel - SPR_IROWS + 1;
}

static void spr_ipick(int i)
{
    if (!spr_ni) return;
    spr_isel = i < 0 ? 0 : i >= spr_ni ? spr_ni - 1 : i;
    spr_istep = spr_itick = 0;
    spr_iscroll();
    spr_dirty_top = 1; bot_dirty = 1;
}

static int spr_item_open(const SprItem *r) { return strcmp(r->by, "user") || strcmp(r->state, "approved"); }

static int spr_items_open(void)
{
    int i, n = 0;
    for (i = 0; i < spr_ni; i++) n += spr_item_open(&spr_it[i]);
    return n;
}

/* S16: the next row from `from` going `d`; in to-do mode the ones the user decided are skipped */
static void spr_imove(int from, int d)
{
    int j = from;
    if (spr_todo) while (j >= 0 && j < spr_ni && !spr_item_open(&spr_it[j])) j += d;
    if (j < 0 || j >= spr_ni) {
        if (spr_todo) say(spr_items_open() ? "Plus rien à trier dans ce sens" : "Tout est trié pour ce personnage");
        j = spr_isel;
    }
    spr_ipick(j);
}

/* an animation's verdict of the user's: the PC writes it down to its poses */
static void spr_anim_verdict(const char *value)
{
    SprItem *it;
    if (!spr_ni) return;
    if (!spr_look_done()) { say("Valide d'abord le look de base (L) : il règle tous ses sprites"); return; }
    it = &spr_it[spr_isel];
    if (spr_out("anim", it->key, value, NULL)) return;
    snprintf(it->verdict, sizeof it->verdict, "%s", value);
    snprintf(it->state, sizeof it->state, "approved"); snprintf(it->by, sizeof it->by, "user");
    spr_imove(spr_isel + 1, 1);
}

/* Y on an animation: the pose page at its first new pose */
static void spr_iposes(void)
{
    const SprItem *it;
    int j, p;
    if (!spr_ni || !spr_it[spr_isel].npo) return;
    it = &spr_it[spr_isel];
    for (p = it->po[0], j = 0; j < it->npo; j++)
        if (it->po[j] >= 0 && it->po[j] < spr_np && !strchr(spr_p[it->po[j]].flags, 'N')) { p = it->po[j]; break; }
    spr_page = 1;
    spr_goto(p);
}

/* ---- the shared reporter (studio_rep.inc): a point or a zone on the PS1 or TI picture ---- */

static const char *const spr_rep_kinds[] = { "gris / contraste", "contour", "pixels coupés", "yeux / visage",
                                             "mauvaise pose", "pose manquante", "rythme", "autre" };
static const char *const spr_rep_ids[] = { "greys", "outline", "cut", "face", "pose", "missing", "timing", "other" };
static int spr_frozen;
static void spr_blit(const SprPics *c, int f, int x0, int y0, int s, int bg);

/* the pose on screen: the look page's first pose, the animation's step, the pose page's */
static int spr_rep_pose(void)
{
    if (spr_page == 2) return spr_nrep ? spr_rep_i[0] : -1;
    if (spr_page == 3) return spr_ni && spr_it[spr_isel].n ? spr_istep_pose[spr_isel][spr_istep] : -1;
    return spr_shown();
}

static int spr_rep_draw(int side, int *x0, int *y0, int *w, int *h, int *num, int *den)
{
    const SprPics *c = side ? (spr_page == 2 ? &spr_tl : &spr_ti) : &spr_ps;
    int f = side && spr_page == 2 ? 0 : spr_rep_pose(), s;
    if (f < 0 || f >= c->n) return 0;
    s = (REP_BAR - 8) / c->h;
    if (s > (BOT_W - 8) / c->w) s = (BOT_W - 8) / c->w;
    *w = c->w; *h = c->h; *num = s; *den = 1;
    *x0 = (BOT_W - c->w * s) / 2; *y0 = (REP_BAR - c->h * s) / 2;
    if (side) fill(*x0 - 2, *y0 - 2, c->w * s + 4, c->h * s + 4, RGB(208, 214, 190));
    spr_blit(c, f, *x0, *y0, s, -1);
    return 1;
}

static void spr_rep_context(FILE *f)
{
    int p = spr_rep_pose();
    fprintf(f, ", \"page\": \"%s\"", spr_page == 2 ? "look" : spr_page == 3 ? "anims" : "pose");
    if (p >= 0 && p < spr_np) { fputs(", \"pose\": ", f); st_json_str(f, spr_p[p].id); }
    if (spr_page == 3 && spr_ni) { fputs(", \"anim\": ", f); st_json_str(f, spr_it[spr_isel].key); }
    if (spr_page == 2) fprintf(f, ", \"trying\": %d", spr_trying);
}

static void spr_rep_sent(const char *text_, const char *kind)
{
    (void)text_; (void)kind;
    spr_sent++;
    session_log("sprites: report for %s written", spr_rows[spr_loaded].key);
}

static void spr_rep_freeze(int on) { spr_frozen = on; spr_dirty_top = 1; }

static RepMode spr_rm = { STUDIO_OUT, "", { "PS1", "TI" }, spr_rep_draw, spr_rep_context, spr_rep_kinds,
                           spr_rep_ids, 8, spr_rep_sent, spr_rep_freeze };

static void spr_report(void)
{
    if (spr_loaded < 0 || !spr_page) return;
    mkdir(ROOT "/studio", 0777); mkdir(STUDIO_OUT, 0777);
    snprintf(spr_rm.subject, sizeof spr_rm.subject, "\"studio\": \"sprites\", \"sprite\": \"%s\"", spr_rows[spr_loaded].key);
    rep_open(&spr_rm, 1);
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
    if (rep_active()) rep_close();
    if (spr_loaded >= 0) spr_look_send(1);
    spr_pics_free(&spr_ps); spr_pics_free(&spr_ti); spr_pics_free(&spr_tl); spr_pics_free(&spr_rf);
    spr_pics_free(&spr_pp); spr_pics_free(&spr_pt); spr_pics_free(&spr_ls); spr_pics_free(&spr_pq);
    spr_pics_free(&spr_as); spr_as_n = 0;
    spr_pics_free(&spr_shp); spr_shn = 0;
    spr_loaded = -1; spr_np = spr_na = 0; spr_anim = -1;
    spr_set_open("");                                     /* the PC stops preparing it */
    session_set_speed(spr_prev_speed);
    panel = P_NONE; top_dirty = 1; bot_dirty = 1;
}

static void spr_open_character(int i)
{
    spr_sel = i; spr_from_sheet = 0;
    if (!spr_rows[i].opens) { say("Monstre : son convertisseur TI arrive plus tard (corps FMB1)"); return; }
    spr_set_open(spr_rows[i].key);
    if (spr_loaded != i) { if (spr_loaded >= 0) spr_look_send(1); spr_pose = 0; spr_anim = -1; spr_isel = spr_itop = spr_ksel = 0; spr_load(i, 1); }
    spr_page = spr_look_done() && !spr_monster() ? 3 : 2;    /* the base look first (user 2026-12-20) */
    spr_istep = spr_itick = 0;
    if (spr_monster()) spr_adv = 0;
    if (!spr_ready()) say("Le PC prépare ce personnage…");
    spr_dirty_top = 1; bot_dirty = 1;
}

/* ---- the walk sheet (page 4) ---- */

static void spr_sheet_open(void)
{
    if (!spr_shn) { say("Planche de marche : le PC ne l'a pas encore envoyée"); return; }
    spr_page = 4; spr_anim = -1; spr_shpen = 0;
    spr_dirty_top = 1; bot_dirty = 1;
}

/* back from its look page: the character's walk drawn again under the knobs as they stand */
static void spr_sheet_back(void)
{
    int k, i, p, x, y, ox, oy;
    for (k = 0; k < spr_shn && strcmp(spr_sh[k].key, spr_rows[spr_loaded].key); k++) ;
    if (k < spr_shn && spr_ready() && ((spr_ti.w == SL_W && spr_ti.h == SL_H) || (spr_ti.w == SB_W && spr_ti.h == SB_W))) {
        SprCell *c = &spr_sh[k];
        ox = (spr_ti.w == SB_W ? 0 : SPR_SFX - SL_W / 2) - spr_shx;
        oy = (spr_ti.w == SB_W ? 0 : SPR_SFY - SL_FOOT) - spr_shy;
        for (i = 0; i < c->nid; i++) {
            u8 *d = spr_shp.fr + (size_t)(c->first + i) * spr_shp.w * spr_shp.h;
            const u8 *f;
            for (p = 0; p < spr_np && strcmp(spr_p[p].id, c->id[i]); p++) ;
            if (p == spr_np) continue;
            spr_fresh(p);
            f = spr_ti.fr + (size_t)p * spr_ti.w * spr_ti.h;
            memset(d, 0, (size_t)spr_shp.w * spr_shp.h);
            for (y = 0; y < spr_ti.h; y++)
                for (x = 0; x < spr_ti.w; x++)
                    if (x + ox >= 0 && x + ox < spr_shp.w && y + oy >= 0 && y + oy < spr_shp.h)
                        d[(y + oy) * spr_shp.w + x + ox] = f[y * spr_ti.w + x];
        }
        c->tried = spr_trying;
        if (!spr_trying && !strcmp(spr_lstate, "approved")) c->ok = 1;
    }
    spr_sheet_open();
}

static void spr_sheet_pick(void)
{
    int i;
    for (i = 0; i < spr_n && strcmp(spr_rows[i].key, spr_sh[spr_shsel].key); i++) ;
    if (i == spr_n) { say("Ce personnage n'est pas dans la liste de la console"); return; }
    spr_open_character(i);
    spr_open_look();
    spr_from_sheet = 1;
}

static int spr_sheet_frame(const SprCell *c)
{
    int t = (int)(spr_sht % (unsigned)c->total), k = 0;
    while (t >= c->wait[k]) t -= c->wait[k++];
    return c->fr[k];
}

/* one clock for them all; the screens are drawn again only when a sprite on them steps */
static void spr_sheet_tick(void)
{
    unsigned sig = 0;
    int k;
    spr_sht++;
    for (k = spr_shtop * SPR_SCOLS; k < spr_shn && k < spr_shtop * SPR_SCOLS + SPR_SHOWN; k++)
        sig = sig * 31 + (unsigned)spr_sheet_frame(&spr_sh[k]);
    if (sig != spr_shsig) { spr_shsig = sig; spr_dirty_top = 1; bot_dirty = 1; }
}

/* ---- drawing ---- */

#define SPR_BG(grey) ((grey) ? RGB(150, 158, 135) : RGB(208, 214, 190))        /* the maps' grey, the light LCD */

/* the frames' rectangle bx, by, bw, bh drawn at x0, y0, s times (mirrored inside it) */
static void spr_blitr(const SprPics *c, int f, int x0, int y0, int s, int bg, int mirror, int bx, int by, int bw, int bh)
{
    int x, y, i, j;
    const u8 *fr;
    if (f < 0 || f >= c->n) return;
    if (c == &spr_ti) spr_fresh(f);
    fr = c->fr + (size_t)f * c->w * c->h;
    for (y = 0; y < bh; y++)
        for (x = 0; x < bw; x++) {
            u8 k = fr[(by + y) * c->w + bx + (mirror ? bw - 1 - x : x)];
            if (!k) { if (bg >= 0) fill(x0 + x * s, y0 + y * s, s, s, (u16)bg); continue; }
            for (j = 0; j < s; j++)
                for (i = 0; i < s; i++) *at(x0 + x * s + i, y0 + y * s + j) = c->pal[k];
        }
}
static void spr_blitm(const SprPics *c, int f, int x0, int y0, int s, int bg, int mirror)
{
    spr_blitr(c, f, x0, y0, s, bg, mirror, 0, 0, c->w, c->h);
}
static void spr_blit(const SprPics *c, int f, int x0, int y0, int s, int bg) { spr_blitm(c, f, x0, y0, s, bg, 0); }

/* the sheet's rows shown: cells of cw x ch from x0, y0, the ground's grey bh high, the feet foot lower */
static void spr_sheet_draw(int x0, int y0, int cw, int ch, int bh, int foot, int s)
{
    int k, j, x, y;
    for (j = 0; j < SPR_SROWS; j++) fill(x0, y0 + j * ch, cw * SPR_SCOLS, bh, SPR_BG(!spr_shlight));
    for (k = 0; k < SPR_SHOWN && spr_shtop * SPR_SCOLS + k < spr_shn; k++) {
        int i = spr_shtop * SPR_SCOLS + k, bx = 0, by = 0, bw = spr_shp.w, b = spr_shp.h;
        x = x0 + k % SPR_SCOLS * cw; y = y0 + k / SPR_SCOLS * ch;
        if (i == spr_shsel)
            for (j = 0; j < 2; j++) {
                fill(x + j, y + j, cw - 2 * j, 1, C_ACCENT); fill(x + j, y + bh - 1 - j, cw - 2 * j, 1, C_ACCENT);
                fill(x + j, y + j, 1, bh - 2 * j, C_ACCENT); fill(x + cw - 1 - j, y + j, 1, bh - 2 * j, C_ACCENT);
            }
        x += cw / 2 - (SPR_SFX - spr_shx) * s; y += foot - (SPR_SFY - spr_shy) * s;
        for (; x < 0; x += s) bx++, bw--;                /* a wide or tall one stays on the screen */
        for (; y < 0; y += s) by++, b--;
        while (x + bw * s > tgt_w) bw--;
        while (y + b * s > SCR_H) b--;
        spr_blitr(&spr_shp, spr_sheet_frame(&spr_sh[i]), x, y, s, -1, 0, bx, by, bw, b);
    }
}

static void spr_top_sheet(void)
{
    char t[64];
    int k, l;
    spr_sheet_draw(4, 22, 56, 73, 60, 48, 2);
    for (k = 0; k < SPR_SHOWN && spr_shtop * SPR_SCOLS + k < spr_shn; k++) {
        const SprCell *c = &spr_sh[spr_shtop * SPR_SCOLS + k];
        snprintf(t, sizeof t, "%s%s", c->name, c->tried ? "*" : c->ok ? "" : "?");
        l = (int)strlen(t) - (c->tried || !c->ok);
        if (l > 2 && t[l - 2] == ' ') l -= 2;               /* « H », « F » and the mark stay, the name is cut */
        while (l > 1 && text_w(&font_small, t) > 55) {
            int e = l--;
            while (l > 0 && (t[l] & 0xC0) == 0x80) l--;     /* a whole UTF-8 letter */
            memmove(t + l, t + e, strlen(t + e) + 1);
        }
        text_c(&font_small, 4 + k % SPR_SCOLS * 56, 22 + k / SPR_SCOLS * 73 + 60, 56, t,
               spr_shtop * SPR_SCOLS + k == spr_shsel ? C_ACCENT2 : c->ok && !c->tried ? C_TXT : C_WARN);
    }
    text(&font_title, 4, 1, "Planche de marche", C_TXT);
    k = spr_shtop * SPR_SCOLS;
    snprintf(t, sizeof t, "%d à %d sur %d · ? proposé · * essai", k + 1, k + SPR_SHOWN < spr_shn ? k + SPR_SHOWN : spr_shn, spr_shn);
    text_r(&font_small, TOP_W - 4, 5, t, C_MUTED);
}

static void spr_bot_sheet(void)
{
    const SprCell *c = &spr_sh[spr_shsel];
    char t[64];
    snprintf(t, sizeof t, "Marche · %d/%d", spr_shsel + 1, spr_shn);
    header(t, C_ACCENT);
    text_r(&font_small, BOT_W - 6, 8, "taille du jeu", C_MUTED);
    spr_sheet_draw(2, 28, 45, 49, 48, 39, 1);
    text(&font_title, 6, 178, c->name, C_TXT);
    text(&font_small, 6, 180 + font_title.line, c->tried ? "essai pas encore validé" : c->ok ? "look validé" : "look proposé",
         c->ok && !c->tried ? C_OK : C_WARN);
    button(180, 184, 60, 34, "Fond", 0);
    button(246, 184, 70, 34, "Régler", 1);
    fill(0, 227, BOT_W, 13, C_SURF);
    text(&font_small, 4, 228, "A ou 2e appui régler · glisser, ▲▼, L/R défiler · SELECT fond · B", C_MUTED);
}

/* a monster's 64 x 64 FMB1 frames have wide empty margins: the rectangle every frame's
   pixels fit in, worked out once per set of frames (a human's 16 x 26 frame stays whole) */
static void spr_used(const SprPics *c, int *bx, int *by, int *bw, int *bh)
{
    static const u8 *seen; static int sn, sl = -1, r[4];
    int f, x, y, x0, y0, x1, y1;
    if (c->w <= 32 || !c->n) { *bx = *by = 0; *bw = c->w; *bh = c->h; return; }
    if (seen != c->fr || sn != c->n || sl != spr_loaded || spr_used_old) {
        spr_used_old = 0;
        x0 = c->w; y0 = c->h; x1 = y1 = -1;
        for (f = 0; f < c->n; f++) {
            const u8 *fr = c->fr + (size_t)f * c->w * c->h;
            for (y = 0; y < c->h; y++)
                for (x = 0; x < c->w; x++)
                    if (fr[y * c->w + x]) {
                        if (x < x0) x0 = x;
                        if (x > x1) x1 = x;
                        if (y < y0) y0 = y;
                        if (y > y1) y1 = y;
                    }
        }
        if (x1 < 0) { x0 = y0 = 0; x1 = c->w - 1; y1 = c->h - 1; }
        r[0] = x0; r[1] = y0; r[2] = x1 - x0 + 1; r[3] = y1 - y0 + 1;
        seen = c->fr; sn = c->n; sl = spr_loaded;
    }
    *bx = r[0]; *by = r[1]; *bw = r[2]; *bh = r[3];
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

static u16 spr_item_c(const SprItem *it)
{
    if (!strcmp(it->verdict, "-")) return C_MUTED;
    if (strcmp(it->state, "approved")) return C_WARN;
    return !strcmp(it->verdict, "kept") ? C_OK : C_DANGER;
}

static u16 spr_pose_c(int p)
{
    if (p < 0 || p >= spr_np) return C_MUTED;
    if (strchr(spr_p[p].flags, 'N')) return C_OK;
    return !strcmp(spr_p[p].verdict, "dropped") ? C_DANGER : C_WARN;
}

/* S5: ZR on the look page, the character under the look tried beside those already in the
   game, the same poses (a monster: their standing pose), to compare greys and size */
static void spr_top_cmp(void)
{
    int c, r, s = 2, cw, x0, y0 = 30, nc = 1 + spr_rf_n, rows = spr_nrep < 3 ? spr_nrep : 3;
    text(&font_title, 8, 6, "Comparaison avec les persos du jeu", C_TXT);
    if (!spr_tl.n || !spr_rf.n || spr_rf.n < spr_rf_n * spr_rf_rows) {
        text_c(&font_body, 0, 100, TOP_W, "le PC prépare la comparaison…", C_MUTED);
        return;
    }
    cw = (TOP_W - 8) / nc;
    if (cw > spr_tl.w * s + 12) cw = spr_tl.w * s + 12;
    x0 = (TOP_W - nc * cw) / 2;
    fill(x0 - 2, y0 + font_small.line, nc * cw + 4, rows * (spr_tl.h * s + 4) + 4, RGB(208, 214, 190));
    for (c = 0; c < nc; c++) {
        int x = x0 + c * cw;
        text_c(&font_small, x, y0, cw, c ? spr_rf_name[c - 1] : spr_rows[spr_loaded].name, c ? C_MUTED : C_ACCENT2);
        for (r = 0; r < rows; r++) {
            int yy = y0 + font_small.line + 4 + r * (spr_tl.h * s + 4), xx = x + (cw - spr_tl.w * s) / 2;
            if (!c) spr_blit(&spr_tl, r, xx, yy, s, -1);
            else if (r < spr_rf_rows) spr_blit(&spr_rf, (c - 1) * spr_rf_rows + r, xx, yy, s, -1);
        }
    }
    text(&font_small, 8, 240 - font_small.line - 2,
         spr_trying ? "À gauche l'essai en cours, à droite les persos déjà livrés · ZR la marche"
                    : "À gauche son look, à droite les persos déjà livrés · ZR la marche", C_MUTED);
}

/* ZR again: the walk of this character and four others, the PS1 drawing over the TI one, all
   under the knobs tried (ZL held: each one's look in force): what a still pose hides, the
   eyes jumping or the head frozen, shows here at once */
static void spr_top_walk(void)
{
    static const u8 SEQ[8] = { 0, 1, 2, 3, 4, 3, 2, 1 };
    static SprPics ti;
    static u8 fr[SL_W * SL_H], src[128 * 128];
    int c, i, x, y, s = 2, z = 3, cw, x0, y0 = 6 + font_title.line + 2, fs = spr_wk.w * spr_wk.h, fi = SEQ[spr_wk_step & 7];
    char t[200];
    text(&font_title, 8, 6, spr_wk_force ? "Marche · looks en vigueur" : "Marche · réglages essayés, pour tous", C_TXT);
    if (!spr_wk_n || spr_wk.n < spr_wk_n * SPR_WN || spr_wk.ncol < 16 * spr_wk_n) {
        text_c(&font_body, 0, 100, TOP_W, "le PC prépare la marche…", C_MUTED);
        return;
    }
    ti.n = 1; ti.ncol = 5; ti.w = SL_W; ti.h = SL_H; ti.fr = fr;
    memcpy(ti.pal, spr_tl.pal, sizeof ti.pal[0] * 5);           /* the LCD's greys */
    cw = (TOP_W - 4) / spr_wk_n;
    if (spr_wk.w * s > cw) s = 1;
    x0 = (TOP_W - cw * spr_wk_n) / 2;
    y = y0 + font_small.line + spr_wk.h * s + 2;
    fill(x0, y, cw * spr_wk_n, SL_H * z + 2, RGB(208, 214, 190));
    for (c = 0; c < spr_wk_n; c++) {
        SprLook k;
        signed char o[SL_H][SL_W];
        const u8 *f = spr_wk.fr + (size_t)(c * SPR_WN + fi) * fs;
        x = x0 + c * cw;
        text_c(&font_small, x, y0, cw, spr_wc[c].name, c ? C_MUTED : C_ACCENT2);
        spr_blit(&spr_wk, c * SPR_WN + fi, x + (cw - spr_wk.w * s) / 2, y0 + font_small.line, s, -1);
        for (i = 0; i < fs; i++) src[i] = f[i] & 15;
        if (!spr_get_look(&k, spr_wk_force ? spr_wc[c].v : NULL)
            || !spr_look_render(src, spr_wk.w, spr_wk.h, spr_wk_x, spr_wk_y, spr_wk_bgr + 16 * c, &spr_wc[c].f[fi], &k, o))
            memset(o, -1, sizeof o);
        for (i = 0; i < SL_W * SL_H; i++) fr[i] = (u8)(o[i / SL_W][i % SL_W] + 1);
        spr_blit(&ti, 0, x + (cw - SL_W * z) / 2, y + 1, z, -1);
    }
    y += SL_H * z + 4;
    if (spr_nk && y + font_small.line <= 240) {
        snprintf(t, sizeof t, "%s : %s · ZL looks en vigueur · ZR retour", spr_kn[spr_ksel].label, spr_kn[spr_ksel].val[spr_kn[spr_ksel].cur]);
        text(&font_small, 8, y, t, C_ACCENT2);
    }
}

/* S11: the portrait list's top screen: the PS1 portrait, the TI one in force and the one tried */
static void spr_top_portrait(void)
{
    char t[200];
    int s = 3, x, y = 6 + font_title.line + 8, hy = 240 - 2 * font_small.line - 6;
    snprintf(t, sizeof t, "Portrait · %s", spr_rows[spr_loaded].name);
    text(&font_title, 8, 6, t, C_TXT);
    if (!spr_pp.n || spr_pt.n != 2) { text_c(&font_body, 0, 100, TOP_W, "le PC prépare le portrait…", C_MUTED); return; }
    x = 16;
    spr_blit(&spr_pp, 0, x, y, s, -1);
    text_c(&font_small, x, y + spr_pp.h * s + 2, spr_pp.w * s, "PS1", C_MUTED);
    x += spr_pp.w * s + 24;
    fill(x - 4, y - 4, 2 * (spr_pt.w * s + 16) - 8, spr_pt.h * s + 8, RGB(208, 214, 190));
    spr_blit(&spr_pt, 0, x, y, s, -1);
    text_c(&font_small, x, y + spr_pt.h * s + 6, spr_pt.w * s, "TI en vigueur", C_MUTED);
    x += spr_pt.w * s + 16;
    spr_blit(&spr_pt, 1, x, y, s, -1);
    text_c(&font_small, x, y + spr_pt.h * s + 6, spr_pt.w * s, spr_ptrying ? "TI essai" : "TI (pas d'essai)",
           spr_ptrying ? C_ACCENT2 : C_MUTED);
    y += spr_pt.h * s + 6 + font_small.line + 8;
    snprintf(t, sizeof t, "Portrait : %s%s", !strcmp(spr_pstate, "approved") ? "validé" :
             !strcmp(spr_pstate, "proposed") ? "proposé par Claude" : "celui livré aujourd'hui",
             spr_ptrying ? " · essai en cours" : "");
    text(&font_body, x - spr_pt.w * s - 16, y, t, !strcmp(spr_pstate, "approved") && !spr_ptrying ? C_OK : C_WARN);
    y += font_body.line + 2;
    text_wrap(&font_small, x - spr_pt.w * s - 16, y, TOP_W - (x - spr_pt.w * s - 16) - 8, (hy - 4 - y) / font_small.line,
              "Une conversion validée reste une décision du Studio : le jeu ne la prend qu'avec la ship-gate et ton OK.", C_TXT);
    if (spr_nk) {
        fill(0, hy - 3, TOP_W, 240 - hy + 3, C_SURF);
        snprintf(t, sizeof t, "%s : %s", spr_kn[spr_ksel].label, spr_kn[spr_ksel].help);
        text_wrap(&font_small, 8, hy, TOP_W - 16, 2, t, C_ACCENT2);
    }
}

static void spr_top_look(void)
{
    char t[260];
    int i, s = 2, w, x0, y = 6;
    if (spr_adv == 2) { spr_top_portrait(); target(bot_img, BOT_W); return; }
    if (spr_cmp && !spr_monster()) { if (spr_cmp == 1) spr_top_cmp(); else spr_top_walk(); target(bot_img, BOT_W); return; }
    snprintf(t, sizeof t, "Reconstruction PS1 · %s", spr_rows[spr_loaded].name);   /* the name: here only */
    text(&font_title, 8, y, t, C_TXT); y += font_title.line + 6;
    if (spr_ready() && spr_nrep) {
        if (spr_monster()) s = 1;                       /* its TI poses need the room, twice their size below */
        w = spr_ps.w * s + 4;
        if (spr_nrep * w > TOP_W - 8) w = (TOP_W - 8) / spr_nrep;
        x0 = (TOP_W - spr_nrep * w) / 2;
        for (i = 0; i < spr_nrep; i++) {
            int p = spr_rep_i[i];
            spr_blit(&spr_ps, p, x0 + i * w, y, s, -1);
            if (p >= 0 && p < spr_np) {
                snprintf(t, sizeof t, "pose %s", spr_p[p].id);
                text_c(&font_small, x0 + i * w, y + spr_ps.h * s + 2, w, t, C_MUTED);
            }
        }
        y += spr_ps.h * s + font_small.line + 8;
    } else { text_c(&font_body, 0, 60, TOP_W, "le PC prépare le look…", C_MUTED); y = 130; }
    snprintf(t, sizeof t, "Look de base : %s%s", !strcmp(spr_lstate, "approved") ? "validé" :
             !strcmp(spr_lstate, "proposed") ? "proposé par Claude" : "celui livré aujourd'hui",
             spr_trying ? " · essai en cours, non validé" : spr_lclaude ? " · Claude en propose un (L)" :
             spr_asked ? " · demandé à Claude" : "");
    text(&font_body, 8, y, t, spr_look_done() && !spr_trying ? C_OK : C_WARN); y += font_body.line + 2;
    if (spr_monster() && spr_tl.n && !spr_cut_try) {     /* the look tried, large, under the PS1's poses */
        int hy = 240 - 2 * font_small.line - 6;
        s = y + spr_tl.h * 2 + 6 <= hy && spr_tl.n * spr_tl.w * 2 <= TOP_W - 8 ? 2 : 1;
        w = (TOP_W - 8) / spr_tl.n;
        if (w > spr_tl.w * s + 8) w = spr_tl.w * s + 8;
        x0 = (TOP_W - spr_tl.n * w) / 2;
        fill(x0 - 2, y, spr_tl.n * w + 4, spr_tl.h * s + 4, RGB(208, 214, 190));
        for (i = 0; i < spr_tl.n; i++) spr_blit(&spr_tl, i, x0 + i * w + (w - spr_tl.w * s) / 2, y + 2, s, -1);
        y += spr_tl.h * s + 8;
    } else if (spr_cut_n) {
        if (spr_monster()) snprintf(t, sizeof t, "Avec cet essai, %d poses sur %d sortent de son cadre : à ne pas valider", spr_cut_try, spr_cut_n);
        else if (spr_trying) snprintf(t, sizeof t, "Avec cet essai : %d poses sur %d débordent du cadre TI (%d avec le look en vigueur)",
                                 spr_cut_try, spr_cut_n, spr_cut_cur);
        else snprintf(t, sizeof t, "%d poses sur %d débordent du cadre TI 16 x 26 (pixels coupés)", spr_cut_cur, spr_cut_n);
        text(&font_small, 8, y, t, spr_cut_try > spr_cut_cur ? C_DANGER : C_MUTED);
        y += font_small.line + 4;
    }
    {   /* S1: the selected knob's help sits in a band at the screen's foot, never cut; the
           general text above takes only the lines left between them */
        int hy = 240 - 2 * font_small.line - 6, room = (hy - 4 - y) / font_small.line;
        if (room > 0)
            text_wrap(&font_small, 8, y, TOP_W - 16, room, spr_monster() ? "Vaut pour toute la famille, en combat et dans le menu. "
                      "Tant que tu ne valides rien, le jeu garde le look livré." : "Vaut pour tous ses sprites : valide-le d'abord. "
                      "En bas, les mêmes poses sur la TI. ZR : comparer aux persos du jeu, puis la marche à plusieurs.", C_TXT);
        if (spr_nk) {
            fill(0, hy - 3, TOP_W, 240 - hy + 3, C_SURF);
            snprintf(t, sizeof t, "%s : %s", spr_kn[spr_ksel].label, spr_kn[spr_ksel].help);
            text_wrap(&font_small, 8, hy, TOP_W - 16, 2, t, C_ACCENT2);
        }
    }
    target(bot_img, BOT_W);
}

static void spr_top_anims(void)
{
    char t[160];
    int x = 236, y = 8, w = TOP_W - x - 6;
    const SprItem *it = spr_ni ? &spr_it[spr_isel] : NULL;
    text(&font_small, 4, 2, "Reconstruction PS1 : l'animation jouée", C_MUTED);
    if (!spr_ready()) {
        text_c(&font_huge, 0, 70, 230, "PS1", C_SURF2);
        text_c(&font_body, 0, 120, 230, "le PC prépare les poses…", C_MUTED);
    } else if (it && it->n) {
        int p = spr_istep_pose[spr_isel][spr_istep], s = 4;
        if (spr_ps.w * s > 228 || spr_ps.h * s > 220) s = 3;
        if (spr_ps.w * s > 228 || spr_ps.h * s > 220) s = 2;
        if (p >= 0) spr_blitm(&spr_ps, p, (230 - spr_ps.w * s) / 2, (SCR_H - spr_ps.h * s) / 2 + 6, s, -1,
                              spr_istep_flip[spr_isel][spr_istep]);
    }
    if (!it) {
        text_wrap(&font_body, x, y, w, 3, "Aucune animation à décider : toutes ses poses sont déjà livrées.", C_MUTED);
        target(bot_img, BOT_W);
        return;
    }
    y += text_wrap(&font_title, x, y, w, 2, it->name, C_TXT) * font_title.line + 2;
    snprintf(t, sizeof t, "%d / %d · %s", spr_isel + 1, spr_ni, it->kind[0] == 'C' ?
             (strchr(it->kind, 'S') ? "combat et scènes" : "combat") : "scène du chapitre I");
    text(&font_small, x, y, t, C_MUTED); y += font_small.line + 4;
    if (it->uses) { snprintf(t, sizeof t, "utilisée par %d action(s)", it->uses); text(&font_body, x, y, t, C_TXT); y += font_body.line; }
    if (it->appear) { snprintf(t, sizeof t, "%d apparition(s) en scène", it->appear); text(&font_body, x, y, t, C_TXT); y += font_body.line; }
    snprintf(t, sizeof t, "%d poses : %d nouvelles", it->np, it->nnew); text(&font_body, x, y, t, C_TXT); y += font_body.line;
    if (it->nrem) { snprintf(t, sizeof t, "%d retirable(s) proposée(s)", it->nrem); text(&font_body, x, y, t, C_DANGER); y += font_body.line; }
    snprintf(t, sizeof t, "+%d o sur la TI si gardée", it->bytes); text(&font_small, x, y, t, C_MUTED); y += font_small.line + 4;
    snprintf(t, sizeof t, "%s · %s", !strcmp(it->verdict, "kept") ? "Gardée" : !strcmp(it->verdict, "dropped") ? "Écartée" : "Sans verdict",
             !strcmp(it->verdict, "-") ? "à décider" : !strcmp(it->state, "approved") ? "validée" : "proposée");
    text(&font_body, x, y, t, spr_item_c(it)); y += font_body.line + 4;
    if (!spr_look_done()) { y += text_wrap(&font_small, x, y, w, 2, "Look de base à valider d'abord (L)", C_WARN) * font_small.line + 4; }
    else if (spr_trying) { y += text_wrap(&font_small, x, y, w, 2, "Look essayé, pas encore validé (L)", C_WARN) * font_small.line + 4; }
    y += 2 + text_wrap(&font_small, x, y, w, 4, it->kind[0] == 'C' ? "Combat : poses du jeu de base, les mêmes que "
                       "celles des métiers génériques (décompilation : tables d'actions du combat)."
                       : "Scène : poses des banques d'évènements, jouées seulement en cinématique.", C_ACCENT2) * font_small.line;
    text_wrap(&font_small, x, y, w, (SCR_H - y) / font_small.line, spr_monster() ? "En bas : la même animation sur la TI (2x, "
              "corps FMB1 sans ses marges). Garder garde ses poses ; écarter les retire, sauf les livrées et celles gardées ailleurs."
              : "En bas : la même animation sur la TI (3x). "
              "Garder garde ses poses ; écarter les retire, sauf les livrées et celles gardées ailleurs.", C_MUTED);
    target(bot_img, BOT_W);
}

static void spr_draw_top(void)
{
    char t[160];
    int x = 236, y = 8, w = TOP_W - x - 6, k;
    target(studio_top, TOP_W);
    fill(0, 0, TOP_W, SCR_H, C_BG);
    if (spr_page == 4) { spr_top_sheet(); target(bot_img, BOT_W); return; }
    if (spr_page == 0) {
        const SprRow *r = &spr_rows[spr_sel];
        if (spr_faces.n && spr_n) spr_blit(&spr_faces, spr_sel, (230 - spr_faces.w * 6) / 2, 24, 6, -1);
        else text_c(&font_huge, 0, 70, 230, "PS1", C_SURF2);
        text_c(&font_small, 0, 196, 230, "reconstruction PS1, de face", C_MUTED);
        text_c(&font_body, 0, 214, 230, spr_n && !spr_rows[spr_sel].opens ? "monstre : bientôt" : "A : ouvrir le personnage", C_MUTED);
        if (spr_n) {
            const char *g = strchr(SPR_GRP, r->grp);
            text(&font_small, x, y, g ? SPR_GRP_NAME[g - SPR_GRP] : "", C_ACCENT2); y += font_small.line + 2;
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
    if (spr_page == 2) { spr_top_look(); return; }
    if (spr_page == 3) { spr_top_anims(); return; }
    if (spr_ready()) {
        int p = spr_shown(), s = 4;
        if (spr_ps.w * s > 228 || spr_ps.h * s > 232) s = 3;
        if (spr_ps.w * s > 228 || spr_ps.h * s > 232) s = 2;
        if (p >= 0) spr_blit(&spr_ps, p, (230 - spr_ps.w * s) / 2, (SCR_H - spr_ps.h * s) / 2, s, -1);
        text(&font_small, 4, 2, "Reconstruction PS1 (original)", C_MUTED);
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

/* the look page's three lists as tabs in its header (user 2026-12-24: the eyes' list was only
   on SELECT, « Je vois pas ça sur 3DS »); SELECT still goes round them */
static const char *const SPR_TABS[3] = { "Base", "Yeux", "Portrait" };
#define SPR_TAB_W 58

/* the lists of the character shown: a monster has no portrait, and eyes only where FFT draws one */
static int spr_tabs(void)
{
    int i;
    for (i = 0; i < spr_nk && spr_kn[i].adv != 1; i++) ;
    return !spr_monster() ? 3 : i < spr_nk ? 2 : 1;
}

static void spr_tab(int n)
{
    if (n >= spr_tabs()) n = 0;
    if (spr_tabs() == 1) { say("FFT ne dessine pas d'oeil à ce monstre"); return; }
    spr_adv = n; spr_kmove(0); spr_dirty_top = 1; bot_dirty = 1;
    say(n == 1 ? spr_monster() ? "Yeux : oui pour les redessiner, puis dessin et position" : "Yeux : position, couleur entre eux, taille · ZR : la marche" :
        n == 2 ? "Portrait : sa conversion en quatre gris" : "Réglages de base");
}

static void spr_bot_look(void)
{
    int i, s = 2, w, x0;
    header(spr_tabs() == 1 ? "Look" : "", C_ACCENT);
    for (i = 0; i < spr_tabs() && spr_tabs() > 1; i++) button(26 + i * (SPR_TAB_W + 3), 3, SPR_TAB_W, 20, SPR_TABS[i], spr_adv == i);
    text_r(&font_small, BOT_W - 6, 8, "Signaler · START", C_MUTED);
    if (spr_adv == 2 && spr_pt.n == 2) {               /* S11: the TI portrait tried */
        x0 = (BOT_W - spr_pt.w * s) / 2;
        fill(x0 - 4, 28, spr_pt.w * s + 8, spr_pt.h * s + 6, RGB(208, 214, 190));
        spr_blit(&spr_pt, 1, x0, 31, s, -1);
    } else if (spr_tl.n) {
        if (spr_tl.h * s > 53 || spr_tl.n * (spr_tl.w * s + 8) > BOT_W) s = 1;     /* a monster's */
        w = spr_tl.w * s + 8;
        x0 = (BOT_W - spr_tl.n * w) / 2;
        fill(x0 - 4, 28, spr_tl.n * w + 4, spr_tl.h * s + 6, RGB(208, 214, 190));
        for (i = 0; i < spr_tl.n; i++) spr_blit(&spr_tl, i, x0 + i * w, 31, s, -1);
    } else text_c(&font_small, 0, 50, BOT_W, "le PC calcule les poses TI…", C_MUTED);
    {
    int v[SPR_MAXK], nv = spr_kvis(v), top = spr_ktop(v, nv);
    for (i = 0; i < SPR_KROWS && top + i < nv; i++) {
        const SprKnob *k = &spr_kn[v[top + i]];
        int y = 88 + i * 12;
        if (v[top + i] == spr_ksel) fill(2, y - 1, BOT_W - 4, 12, C_SURF2);
        text(&font_small, 8, y, k->label, C_TXT);
        text(&font_small, 150, y, "◀", C_MUTED); text(&font_small, 302, y, "▶", C_MUTED);
        text_c(&font_small, 160, y, 140, k->cur >= 0 && k->cur < k->nv ? k->val[k->cur] : "?",
               v[top + i] == spr_ksel ? C_ACCENT2 : C_TXT);
    }
    if (top) text_r(&font_small, BOT_W - 4, 88 - 11, "▲", C_MUTED);
    if (top + SPR_KROWS < nv) text_r(&font_small, BOT_W - 16, 88 - 11, "▼", C_MUTED);
    }
    button(2, 197, 60, 28, "Valider", 3);
    button(64, 197, 60, 28, "Annuler", 0);
    button(126, 197, 60, 28, "Défaut", 0);
    if (spr_adv == 2) button(188, 197, 60, 28, "Claude", 0);   /* the portrait: by hand for now */
    else button(188, 197, 60, 28, spr_lclaude ? "Sa propo" : spr_asked ? "Demandé" : "Claude", spr_lclaude ? 3 : spr_asked ? 0 : 1);
    button(250, 197, 68, 28, "Anims", 1);
    fill(0, 227, BOT_W, 13, C_SURF);
    text(&font_small, 4, 228, spr_adv == 2 ? "A valider · X annuler · Y livré · SELECT réglages de base"
                            : spr_adv ? spr_monster() ? "A valider · X annuler · Y défaut · L Claude · SELECT base"
                                                      : "A valider · X annuler · Y défaut · L Claude · SELECT portrait"
                            : spr_tabs() == 1 ? "A valider · X annuler · Y défaut · L Claude · R anims"
                                            : "A valider · X annuler · Y défaut · L Claude · SELECT yeux", C_MUTED);
}

static void spr_bot_anims(void)
{
    const u16 LCD = RGB(208, 214, 190);
    char t[96];
    int i;
    const SprItem *it = spr_ni ? &spr_it[spr_isel] : NULL;
    if (spr_todo) snprintf(t, sizeof t, "À trier · %s · %d / %d", spr_rows[spr_loaded].name, spr_items_open(), spr_ni);
    else snprintf(t, sizeof t, "Animations · %s · %d", spr_rows[spr_loaded].name, spr_ni);
    header(t, spr_look_done() ? C_OK : C_WARN);
    text_r(&font_small, BOT_W - 6, 8, "Signaler · START", C_MUTED);
    if (it && spr_ready()) {
        /* the band above the list is 80 pixels high: a human's 16 x 26 frame plays at 3x and
           its poses at 2x; a monster's FMB1 frame, its empty margins cut, at 2x and 1x, with
           as many poses as fit */
        int p = it->n ? spr_istep_pose[spr_isel][spr_istep] : -1, bx, by, bw, bh, sb, ss, x0, dx, nf;
        spr_used(&spr_ti, &bx, &by, &bw, &bh);
        sb = bh * 3 <= 80 ? 3 : bh * 2 <= 80 ? 2 : 1; ss = sb > 1 ? sb - 1 : 1;
        x0 = 6 + bw * sb + 18; dx = bw * ss + 8; nf = (BOT_W - x0 + 8) / dx;
        if (nf > 6) nf = 6;
        fill(6, 28, bw * sb + 8, bh * sb + 6, LCD);
        if (p >= 0) spr_blitr(&spr_ti, p, 10, 31, sb, -1, spr_istep_flip[spr_isel][spr_istep], bx, by, bw, bh);
        for (i = 0; i < it->npo && i < nf; i++) {          /* its poses, small */
            int x = x0 + i * dx;
            fill(x - 2, 28, bw * ss + 4, bh * ss + 4, LCD);
            spr_blitr(&spr_ti, it->po[i], x, 30, ss, -1, 0, bx, by, bw, bh);
            fill(x - 2, 28 + bh * ss + 6, bw * ss + 4, 3, spr_pose_c(it->po[i]));
        }
        if (it->npo > nf) { snprintf(t, sizeof t, "+%d", it->npo - nf); text_r(&font_small, BOT_W - 4, 28 + bh * ss + 12, t, C_MUTED); }
        snprintf(t, sizeof t, "%dx · vert livrée, orange nouvelle, rouge retirable", ss);
        text_wrap(&font_small, x0 - 2, 28 + bh * ss + 12, BOT_W - x0 - 20, bh * ss > 48 ? 1 : 2, t, C_MUTED);
    } else if (!spr_ready()) text_c(&font_body, 0, 60, BOT_W, "le PC prépare les poses…", C_MUTED);
    for (i = 0; i < SPR_IROWS && spr_itop + i < spr_ni; i++) {
        const SprItem *r = &spr_it[spr_itop + i];
        int y = 114 + i * 13;
        if (spr_itop + i == spr_isel) fill(2, y - 1, BOT_W - 4, 13, C_SURF2);
        fill(4, y + 1, 3, 10, spr_item_c(r));
        text(&font_small, 12, y, r->name, spr_todo && !spr_item_open(r) ? C_MUTED : C_TXT);
        snprintf(t, sizeof t, "%s +%d", r->kind[0] == 'C' ? "combat" : "scène", r->nnew);
        text_r(&font_small, BOT_W - 6, y, t, C_MUTED);
    }
    button(2, 197, 76, 28, "Garder", 3);
    button(81, 197, 76, 28, "Écarter", 2);
    button(160, 197, 76, 28, "Poses", 0);
    button(239, 197, 79, 28, "◀ Look", 0);
    fill(0, 227, BOT_W, 13, C_SURF);
    text(&font_small, 4, 228, spr_todo ? "A garder · X écarter · SELECT tout voir · Y poses · L look"
                                       : "A garder · X écarter · SELECT à trier seul · Y poses · L look", C_MUTED);
}

/* the pose page's TI side: the pose at 6x and two neighbours on each side at 2x (a human's
   16 x 26 frame); a monster's frame, its margins cut, as large as fits beside the pose before
   and the one after at 1x (user 2026-12-24: at 6x the chocobo covered the whole screen) */
typedef struct { int bx, by, bw, bh, s, ss, nn, x0, dx; } SprGeo;

static void spr_geo(SprGeo *g)
{
    spr_used(&spr_ti, &g->bx, &g->by, &g->bw, &g->bh);
    g->s = 6; g->ss = 2; g->nn = 2; g->x0 = 120; g->dx = 38;
    if (spr_ti.w <= 32) return;
    g->ss = g->nn = 1; g->dx = g->bw + 8;
    while (g->s > 1 && (g->bw * g->s + 16 > BOT_W - 24 - 2 * g->dx || g->bh * g->s > 156)) g->s--;
    g->x0 = 8 + g->bw * g->s + 16 + 10;
}

/* where the i-th neighbour stands, -nn to nn (a human's keep a gap for the pose itself) */
static int spr_geo_x(const SprGeo *g, int i) { return g->x0 + (i + g->nn - (g->nn == 1 && i > 0)) * g->dx; }

static void spr_draw_bottom(void)
{
    int i;
    char t[96];
    if (rep_active()) { rep_draw(); return; }
    if (spr_page == 0) {
        snprintf(t, sizeof t, "Studio sprites · %d", spr_n);
        header(t, C_ACCENT);
        button(196, 2, 120, 21, "Planche de marche", 1);
        for (i = 0; i < SPR_ROWS && spr_top + i < spr_nvis; i++) {
            int v = spr_vis[spr_top + i], y = SPR_LIST_Y + i * SPR_ROW_H;
            const SprRow *r;
            if (v < 0) {                                     /* a group's title */
                text(&font_small, 8, y + 12, SPR_GRP_NAME[-1 - v], C_ACCENT2);
                fill(8, y + SPR_ROW_H - 4, BOT_W - 16, 1, C_BORDER);
                continue;
            }
            r = &spr_rows[v];
            if (v == spr_sel) round_rect(2, y, BOT_W - 4, SPR_ROW_H - 1, 5, C_SURF2);
            if (spr_faces.n) spr_blit(&spr_faces, v, 6, y, 1, -1);
            text(&font_body, 40, y + 4, r->name, r->opens ? C_TXT : C_MUTED);
            if (!r->opens) snprintf(t, sizeof t, "bientôt");
            else snprintf(t, sizeof t, "%d/%d · %d ok", r->kept, r->dropped, r->approved);
            text_r(&font_small, BOT_W - 30, y + 6, t, r->approved ? C_OK : C_MUTED);
            if (r->notes) circle(BOT_W - 16, y + 13, 4, C_WARN);
            else if (!strcmp(r->look, "approved")) circle(BOT_W - 16, y + 13, 4, C_OK);
        }
        fill(0, 227, BOT_W, 13, C_SURF);
        text(&font_small, 4, 228, "▲▼ choisir · A ouvrir · ◀ ▶ page · SELECT planche · B quitter", C_MUTED);
        return;
    }
    if (spr_page == 2) { spr_bot_look(); return; }
    if (spr_page == 3) { spr_bot_anims(); return; }
    if (spr_page == 4) { spr_bot_sheet(); return; }
    snprintf(t, sizeof t, "TI · %s", spr_loaded >= 0 ? spr_rows[spr_loaded].name : "");
    header(t, C_OK);
    text_r(&font_small, BOT_W - 6, 8, "Signaler · START", C_MUTED);
    if (spr_ready()) {
        int p = spr_shown(), w, y;
        SprGeo g;
        spr_geo(&g);
        w = BOT_W - g.x0 - 4; y = 56 + g.bh * g.ss;
        fill(8, 32, g.bw * g.s + 16, g.bh * g.s + 4, SPR_BG(spr_bg));
        if (p >= 0) spr_blitr(&spr_ti, p, 16, 34, g.s, -1, 0, g.bx, g.by, g.bw, g.bh);
        if (g.nn > 1) text_wrap(&font_small, g.x0, 32, w, 2, "grande : la pose TI (6x) · petites : ses voisines (2x), barre = verdict", C_MUTED);
        else { snprintf(t, sizeof t, "la pose TI (%dx), ses voisines (1x)", g.s); text_wrap(&font_small, g.x0, 30, w, 2, t, C_MUTED); }
        for (i = -g.nn; i <= g.nn; i++) {                  /* the neighbours, small */
            int k = spr_pose + i, x = spr_geo_x(&g, i);
            if (i == 0 || k < 0 || k >= spr_np) continue;
            fill(x - 2, 56, g.bw * g.ss + 4, g.bh * g.ss + 4, SPR_BG(spr_bg));
            spr_blitr(&spr_ti, k, x, 58, g.ss, -1, 0, g.bx, g.by, g.bw, g.bh);
            fill(x - 2, y + 6, g.bw * g.ss + 4, 3, spr_verdict_c(&spr_p[k]));
        }
        fill(g.x0 - 2, y + 14, w, 1, C_BORDER);
        if (spr_np) {
            const SprPose *q = &spr_p[spr_pose];
            text(&font_body, g.x0, y + 22, spr_verdict_fr(q), spr_verdict_c(q));
            if (q->warn[0]) text_wrap(&font_small, g.x0, y + 40, w, 2, q->warn, C_WARN);
        }
    } else {
        text_c(&font_body, 0, 90, BOT_W, "le PC prépare les poses…", C_MUTED);
        text_c(&font_small, 0, 112, BOT_W, "(fft-sprites sync tourne sur le PC ?)", C_MUTED);
    }
    button(2, 194, 60, 30, "Garder", 3);
    button(65, 194, 60, 30, "Écarter", 2);
    button(128, 194, 62, 30, "Valider", 1);
    button(193, 194, 56, 30, "Signaler", 0);
    button(252, 194, 66, 30, "Look OK", 0);
    fill(0, 227, BOT_W, 13, C_SURF);
    text(&font_small, 4, 228, spr_anim >= 0 ? "Y stop · L/R autre anim · ◀ ▶ pose · B liste"
                                            : "A garder · X écarter · Y anim · ▲▼ à décider · B animations", C_MUTED);
}

/* a tap on the sheet's bottom screen, once the stylus is up (a drag scrolls) */
static void spr_sheet_tap(void)
{
    int i = spr_shtop * SPR_SCOLS + (spr_shpy - 28) / 49 * SPR_SCOLS + (spr_shpx - 2) / 45;
    if (spr_shpy >= 184 && spr_shpy < 218 && spr_shpx >= 180) {
        if (spr_shpx >= 246) spr_sheet_pick(); else if (spr_shpx < 240) spr_shlight = !spr_shlight;
    } else if (spr_shpy >= 28 && spr_shpy < 28 + 49 * SPR_SROWS && spr_shpx >= 2 && spr_shpx < 2 + 45 * SPR_SCOLS && i < spr_shn) {
        if (i == spr_shsel) spr_sheet_pick(); else spr_shsel = i;
    }
    spr_dirty_top = 1; bot_dirty = 1;
}

static void spr_sheet_touch(int x, int y, int down_edge)
{
    int top, last = (spr_shn - 1) / SPR_SCOLS - SPR_SROWS + 1;
    spr_shseen = 1;
    if (down_edge) { spr_shpen = 1; spr_shdrag = 0; spr_shpx = x; spr_shpy = y; spr_shptop = spr_shtop; return; }
    if (!spr_shpen || (!spr_shdrag && abs(y - spr_shpy) < 12)) return;
    spr_shdrag = 1;
    top = spr_shptop + (spr_shpy - y) / 24;                 /* a row every 24 pixels of the finger */
    if (top > last) top = last;
    if (top < 0) top = 0;
    if (top == spr_shtop) return;
    spr_shtop = top;
    if (spr_shsel / SPR_SCOLS < top) spr_shsel = top * SPR_SCOLS + spr_shsel % SPR_SCOLS;    /* the cursor stays in view */
    if (spr_shsel / SPR_SCOLS >= top + SPR_SROWS) spr_shsel = (top + SPR_SROWS - 1) * SPR_SCOLS + spr_shsel % SPR_SCOLS;
    if (spr_shsel >= spr_shn) spr_shsel = spr_shn - 1;
    spr_dirty_top = 1; bot_dirty = 1;
}

/* each frame: a push landed (index.txt rewritten), an animation step */
static void spr_tick(void)
{
    unsigned g = api_fs_gen("studio/spr/index.txt");
    if (spr_loaded >= 0) spr_look_send(0);
    if (g != spr_gen_seen) {
        spr_gen_seen = g;
        spr_read_list();
        if (spr_loaded >= 0 && spr_loaded < spr_n) spr_load(spr_loaded, 0);
        spr_dirty_top = 1; bot_dirty = 1;
    }
    if (spr_frozen) return;                                 /* a report is open: the picture holds */
    if (spr_page == 4) {
        if (!spr_shn) { spr_page = 0; return; }              /* the PC sent a sheet with no one */
        spr_sheet_tick();
        if (spr_shseen) spr_shseen = 0;
        else if (spr_shpen) { spr_shpen = 0; if (!spr_shdrag) spr_sheet_tap(); }     /* the stylus left */
    }
    if (spr_page == 2 && spr_cmp == 2 && spr_adv != 2 && ++spr_wk_tick >= 8) {
        spr_wk_tick = 0; spr_wk_step++; spr_dirty_top = 1;
    }
    if (spr_page == 3 && spr_ni && spr_it[spr_isel].n) {        /* the animation item plays */
        int n = spr_it[spr_isel].n, w = spr_istep_wait[spr_isel][spr_istep];
        if (++spr_itick >= (w ? w : 8) + (spr_istep + 1 == n ? 30 : 0)) {
            spr_itick = 0; spr_istep = (spr_istep + 1) % n;
            spr_dirty_top = 1; bot_dirty = 1;
        }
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
    int v = 0, k;
    for (k = 0; k < spr_nvis; k++) if (spr_vis[k] == spr_sel) { v = k; break; }
    if (v > 0 && spr_vis[v - 1] < 0) v--;                /* its group's title shows with the first */
    if (v < spr_top) spr_top = v;
    for (k = v; k < spr_nvis && spr_vis[k] != spr_sel; k++) ;
    if (k >= spr_top + SPR_ROWS) spr_top = k - SPR_ROWS + 1;
    if (spr_top < 0) spr_top = 0;
}

static void spr_keys(u32 down, u32 held)
{
    if (rep_active()) { rep_keys(down, held); bot_dirty = 1; return; }
    if ((down & KEY_START) && spr_page && spr_page != 4) { spr_report(); return; }
    if (held & (KEY_DDOWN | KEY_DUP | KEY_CPAD_DOWN | KEY_CPAD_UP)) spr_rep++; else spr_rep = 0;
    if (spr_rep > 18 && !(spr_rep & 1) && (spr_page == 0 || spr_page >= 3)) {   /* held: a row every other frame */
        if (held & (KEY_DDOWN | KEY_CPAD_DOWN)) down |= KEY_DDOWN;
        else down |= KEY_DUP;
    }
    if (down & KEY_B) {
        if (spr_page == 1) { spr_page = 3; spr_anim = -1; spr_istep = spr_itick = 0; spr_dirty_top = 1; bot_dirty = 1; }
        else if (spr_from_sheet && spr_page != 4) spr_sheet_back();
        else if (spr_page) { spr_page = 0; spr_anim = -1; spr_scroll_to(); spr_dirty_top = 1; bot_dirty = 1; }
        else spr_close();
        return;
    }
    if (spr_page == 4) {
        int to = spr_shsel;
        if (down & (KEY_DDOWN | KEY_CPAD_DOWN)) to += SPR_SCOLS;
        if (down & (KEY_DUP | KEY_CPAD_UP)) to -= to < SPR_SCOLS ? 0 : SPR_SCOLS;
        if (down & (KEY_DRIGHT | KEY_CPAD_RIGHT)) to++;
        if (down & (KEY_DLEFT | KEY_CPAD_LEFT)) to--;
        if (down & KEY_R) to += SPR_SHOWN;
        if (down & KEY_L) to -= SPR_SHOWN;
        if (down & KEY_SELECT) spr_shlight = !spr_shlight;
        if (to != spr_shsel || (down & KEY_SELECT)) { spr_sheet_move(to); spr_dirty_top = 1; bot_dirty = 1; }
        if (down & KEY_A) spr_sheet_pick();
        return;
    }
    if (spr_page == 2) {
        int step = list_step(down, held);                    /* a long press runs through the settings */
        if (step) spr_kmove(step);
        if ((down & KEY_ZR) && !spr_monster()) { spr_cmp = (spr_cmp + 1) % 3; spr_dirty_top = 1; }
        spr_wk_force = (held & KEY_ZL) != 0;
        if (down & KEY_SELECT) spr_tab(spr_adv + 1);
        if (down & (KEY_DRIGHT | KEY_CPAD_RIGHT)) spr_look_try(1);
        if (down & (KEY_DLEFT | KEY_CPAD_LEFT)) spr_look_try(-1);
        if (down & KEY_A) spr_look_ok();
        if (down & KEY_X) spr_look_reset();
        if (down & KEY_Y) spr_look_default();
        if (down & KEY_L) spr_look_claude();
        if (down & KEY_R) { spr_page = 3; spr_istep = spr_itick = 0; }
        spr_dirty_top = 1; bot_dirty = 1;
        return;
    }
    if (spr_page == 3) {
        if (down & (KEY_DDOWN | KEY_CPAD_DOWN)) spr_imove(spr_isel + 1, 1);
        if (down & (KEY_DUP | KEY_CPAD_UP)) spr_imove(spr_isel - 1, -1);
        if (down & KEY_SELECT) {
            spr_todo = !spr_todo;
            say(spr_todo ? "À trier seulement : les animations déjà décidées sont sautées" : "Toutes les animations");
            if (spr_todo && spr_ni && !spr_item_open(&spr_it[spr_isel])) spr_imove(spr_isel, 1);
        }
        if (down & (KEY_DRIGHT | KEY_CPAD_RIGHT)) spr_ipick(spr_isel + SPR_IROWS);
        if (down & (KEY_DLEFT | KEY_CPAD_LEFT)) spr_ipick(spr_isel - SPR_IROWS);
        if (down & KEY_A) spr_anim_verdict("kept");
        if (down & KEY_X) spr_anim_verdict("dropped");
        if (down & KEY_Y) spr_iposes();
        if (down & KEY_L) spr_open_look();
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
    if (down & KEY_SELECT) { spr_sheet_open(); return; }
    if ((down & KEY_A) && spr_n) spr_open_character(spr_sel);
}

static void spr_touch(int x, int y, int down_edge)
{
    int i;
    if (rep_active()) { rep_touch(x, y, down_edge); return; }
    if (spr_page == 4) { spr_sheet_touch(x, y, down_edge); return; }
    if (!down_edge) return;
    if (!spr_page && y < 26 && x >= 196) { spr_sheet_open(); return; }
    if (spr_page && y < 26 && x >= BOT_W - 90) { spr_report(); return; }
    if (spr_page == 1) {
        if (y >= 194 && y < 224) {
            if (x < 63) spr_verdict("kept");
            else if (x < 126) spr_verdict("dropped");
            else if (x < 191) spr_approve();
            else if (x < 250) spr_report();
            else if (spr_loaded >= 0 && !spr_out("look", NULL, NULL, NULL)) say("Look approuvé tel quel, le PC le relève");
        } else if (y >= 56 && y < 194 && spr_ready()) {    /* a neighbour */
            SprGeo g;
            spr_geo(&g);
            for (i = -g.nn; i <= g.nn; i++)
                if (i && y < 66 + g.bh * g.ss && x >= spr_geo_x(&g, i) - 2 && x < spr_geo_x(&g, i) - 2 + g.dx) {
                    spr_goto(spr_pose + i);
                    break;
                }
        } else if (y >= 227) spr_goto(spr_pose + (x < BOT_W / 2 ? -1 : 1));
        bot_dirty = 1;
        return;
    }
    if (spr_page == 2) {
        if (y < 26 && x >= 26 && x < 26 + 3 * (SPR_TAB_W + 3)) { spr_tab((x - 26) / (SPR_TAB_W + 3)); return; }
        if (y >= 197 && y < 225) {
            if (x < 63) spr_look_ok();
            else if (x < 125) spr_look_reset();
            else if (x < 187) spr_look_default();
            else if (x < 249) spr_look_claude();
            else { spr_page = 3; spr_istep = spr_itick = 0; }
        } else if (y >= 87 && y < 87 + 12 * SPR_KROWS) {
            int v[SPR_MAXK], nv = spr_kvis(v), r = spr_ktop(v, nv) + (y - 87) / 12;
            if (r >= nv) return;
            spr_ksel = v[r];
            if (x >= 140) spr_look_try(x < 230 ? -1 : 1);
        }
        spr_dirty_top = 1; bot_dirty = 1;
        return;
    }
    if (spr_page == 3) {
        if (y >= 197 && y < 225) {
            if (x < 80) spr_anim_verdict("kept");
            else if (x < 159) spr_anim_verdict("dropped");
            else if (x < 238) spr_iposes();
            else spr_open_look();
        } else if (y >= 113 && y < 113 + 13 * SPR_IROWS) spr_ipick(spr_itop + (y - 113) / 13);
        spr_dirty_top = 1; bot_dirty = 1;
        return;
    }
    if (y < SPR_LIST_Y || y >= SPR_LIST_Y + SPR_ROWS * SPR_ROW_H) return;
    i = spr_top + (y - SPR_LIST_Y) / SPR_ROW_H;
    if (i >= spr_nvis || spr_vis[i] < 0) return;
    i = spr_vis[i];
    if (i == spr_sel) spr_open_character(i);
    else { spr_sel = i; spr_dirty_top = 1; bot_dirty = 1; }
}

/* ---- the Studios chooser: one command for every Studio (the command grid is full) ---- */

static const char *const HUB_NAMES[4] = { "Cartes", "Effets", "Sprites", "Scènes" };
static const char *const HUB_SUBS[4] = { "les cartes de combat", "les effets de combat", "les personnages et leurs poses",
                                         "cinématiques et dialogues" };

/* « À faire » (S5d, games/fft/studio/todo.py): what waits for the user in every Studio, the
   notes Claude answered and the decisions it proposed; the PC pushes studio/hub/todo.txt,
   one "studio TAB key TAB label" line each, newest first. A tap opens the item. */
#define HUB_TODO 64
#define HUB_ROWS 6                               /* rows on screen, from HUB_Y, HUB_RH apart */
#define HUB_Y 106
#define HUB_RH 20
typedef struct { char studio[8], key[16], label[80]; } HubTodo;
static HubTodo hub_todo[HUB_TODO];
static int hub_ntodo, hub_top;
static unsigned hub_gen = ~0u;

static void hub_read_todo(void)
{
    u32 n;
    char *b = (char *)slurp(ROOT "/studio/hub/todo.txt", &n), *p, *end;
    hub_gen = api_fs_gen("studio/hub/todo.txt");
    hub_ntodo = 0;
    if (!b) return;
    for (p = b, end = b + n; p < end && hub_ntodo < HUB_TODO;) {
        HubTodo *t = &hub_todo[hub_ntodo];
        char *line = p;
        while (p < end && *p != '\n') p++;
        if (p < end) *p++ = 0;
        if (!*line) continue;
        efx_field(&line, t->studio, sizeof t->studio); efx_field(&line, t->key, sizeof t->key);
        efx_field(&line, t->label, sizeof t->label);
        hub_ntodo++;
    }
    free(b);
    if (hub_top > hub_ntodo - HUB_ROWS) hub_top = hub_ntodo > HUB_ROWS ? hub_ntodo - HUB_ROWS : 0;
}

static void hub_enter(void)
{
    panel = P_HUB; hub_top = 0;
    hub_read_todo();
    bot_dirty = 1;
}

static void hub_draw_bottom(void)
{
    int i;
    char b[48];
    if (hub_gen != api_fs_gen("studio/hub/todo.txt")) hub_read_todo();   /* the PC pushed it again */
    header("Studios", C_ACCENT);
    for (i = 0; i < 4; i++) {
        int x = 4 + i * 79;
        button(x, 34, 75, 48, "", 1);
        text_c(&font_bold, x, 50, 75, HUB_NAMES[i], C_TXT);
    }
    text(&font_bold, 8, 88, "À faire", C_TXT);
    if (!hub_ntodo) text(&font_small, 76, 90, "rien n'attend ta main", C_MUTED);
    else {
        snprintf(b, sizeof b, "%d en attente%s", hub_ntodo, hub_ntodo > HUB_ROWS ? " · ▲▼ défiler" : "");
        text(&font_small, 76, 90, b, C_MUTED);
    }
    for (i = 0; i < HUB_ROWS && hub_top + i < hub_ntodo; i++) {
        const HubTodo *t = &hub_todo[hub_top + i];
        int y = HUB_Y + i * HUB_RH;
        fill(4, y, BOT_W - 8, HUB_RH - 2, C_SURF2);
        text(&font_small, 10, y + 3, t->label, C_TXT);
    }
    fill(0, 227, BOT_W, 13, C_SURF);
    text(&font_small, 4, 228, "Touche un Studio ou une ligne · B fermer", C_MUTED);
}

/* a row of « À faire »: its Studio opened on that map, person or scene */
static void hub_go(int i)
{
    const HubTodo *t;
    int k;
    if (i < 0 || i >= hub_ntodo) return;
    t = &hub_todo[i];
    panel = P_NONE; bot_dirty = 1; top_dirty = 1;
    if (!strcmp(t->studio, "maps")) {
        studio_open();
        if (panel != P_STUDIO) return;
        if (st_map != atoi(t->key)) st_ask(atoi(t->key));    /* opens at the next sync */
        else { st_page = 4; st_dirty_top = 1; }             /* its notes */
    } else if (!strcmp(t->studio, "sprites")) {
        spr_open();
        if (panel != P_SPR) return;
        for (k = 0; k < spr_n && strcmp(spr_rows[k].key, t->key); k++) {}
        if (k < spr_n) spr_open_character(k); else say("Ce personnage n'est pas dans la liste de la console");
    } else if (!strcmp(t->studio, "scenes")) {
        scn_open_id(t->key);
    }
}

static void hub_pick(int i)
{
    panel = P_NONE;
    if (i == 0) studio_open_menu();
    else if (i == 1) efx_open();
    else if (i == 2) spr_open();
    else scn_open();                            /* the Scene Studio (studio_scn.inc) */
    bot_dirty = 1; top_dirty = 1;
}

static void hub_touch(int x, int y, int down_edge)
{
    if (!down_edge) return;
    if (y >= 34 && y < 82 && x >= 4) hub_pick((x - 4) / 79 > 3 ? 3 : (x - 4) / 79);
    else if (y >= HUB_Y && y < HUB_Y + HUB_ROWS * HUB_RH) hub_go(hub_top + (y - HUB_Y) / HUB_RH);
}

static void hub_keys(u32 down)
{
    if (down & KEY_B) { panel = P_NONE; bot_dirty = 1; }
    if ((down & KEY_DDOWN) && hub_top + HUB_ROWS < hub_ntodo) { hub_top++; bot_dirty = 1; }
    if ((down & KEY_DUP) && hub_top > 0) { hub_top--; bot_dirty = 1; }
}

/* /studio?act=hub|hubpick i=|hubgo i=|spr|sprtap x= y=|sprkey k=|sprshot|sprstate: the chooser and the
   Sprite Studio for the PC (Claude's QA); every other act is the map Studio's (studio_api) */
static int spr_api(const char *act, const char *query, char *out, size_t n)
{
    char v[64], v2[16];
    const char *err = NULL;
    if (strcmp(act, "hub") && strcmp(act, "hubpick") && strcmp(act, "hubgo") && strncmp(act, "spr", 3))
        return studio_api(act, query, out, n);
    if (!strcmp(act, "hub")) { if (panel && panel != P_HUB) err = "a panel is open"; else hub_enter(); }
    else if (!strcmp(act, "hubpick") || !strcmp(act, "hubgo")) {
        if (panel != P_HUB) err = "the chooser is not open (act=hub)";
        else { query_get(query, "i", v, sizeof v); if (act[3] == 'p') hub_pick(atoi(v)); else hub_go(atoi(v)); }
    } else if (!strcmp(act, "spr")) { if (panel != P_SPR) spr_open(); if (panel != P_SPR) err = toast; }
    else if (strcmp(act, "sprstate") && panel != P_SPR && !(panel == P_HUB && !strcmp(act, "sprshot")))
        err = "the Sprite Studio is not open (act=spr)";
    else if (!strcmp(act, "sprtap")) {
        query_get(query, "x", v, sizeof v); query_get(query, "y", v2, sizeof v2);
        spr_touch(atoi(v), atoi(v2), 1);
    } else if (!strcmp(act, "sprkey")) {
        query_get(query, "k", v, sizeof v);
        if (!st_key_bit(v)) err = "k: A B X Y L R LEFT RIGHT UP DOWN SELECT START";
        else spr_keys(st_key_bit(v), 0);
    } else if (!strcmp(act, "sprrep")) {               /* a report with this text: the open one, else on the TI picture */
        char tx[300];
        int opened = !rep_active();
        query_get(query, "text", tx, sizeof tx);
        if (opened) spr_report();
        if (!rep_active()) err = "no character open on a page";
        else { err = rep_send(tx); if (opened) rep_close(); }
    } else if (!strcmp(act, "sprshot")) {
        spr_draw_top(); spr_dirty_top = 0;
        target(bot_img, BOT_W); draw_bottom(); bot_dirty = 0;
        if (studio_shot()) err = "PNG write failed";
    } else if (strcmp(act, "sprstate")) err = "act: hub hubpick spr sprtap sprkey sprrep sprshot sprstate";
    bot_dirty = 1;
    {
        const SprPose *q = spr_np ? &spr_p[spr_pose] : NULL;
        snprintf(out, n, "{\"ok\": %s%s%s%s, \"panel\": %d, \"open\": %s, \"page\": %d, \"chars\": %d, \"sel\": %d, \"key\": \"%s\", "
                 "\"poses\": %d, \"anims\": %d, \"ready\": %s, \"pose\": %d, \"id\": \"%s\", \"verdict\": \"%s\", \"state\": \"%s\", "
                 "\"anim\": %d, \"step\": %d, \"sent\": %d, \"items\": %d, \"isel\": %d, \"knobs\": %d, \"ksel\": %d, "
                 "\"look\": \"%s\", \"trying\": %d, \"todo\": %d, \"sheet\": %d, \"ssel\": %d, \"stop\": %d, \"status\": \"%s\"}",
                 err ? "false" : "true", err ? ", \"error\": \"" : "", err ? err : "", err ? "\"" : "",
                 panel, panel == P_SPR ? "true" : "false", spr_page, spr_n, spr_sel, spr_loaded >= 0 ? spr_rows[spr_loaded].key : "",
                 spr_np, spr_na, spr_ready() ? "true" : "false", spr_pose, q ? q->id : "", q ? q->verdict : "", q ? q->state : "",
                 spr_anim, spr_astep, spr_sent, spr_ni, spr_isel, spr_nk, spr_ksel, spr_lstate, spr_trying, spr_todo, spr_shn, spr_shsel, spr_shtop,
                 toast_frames > 0 ? toast : "");
    }
    return err ? 1 : 0;
}
