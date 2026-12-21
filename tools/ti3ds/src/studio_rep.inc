/* studio_rep.inc: the Studios' shared reporter (scenes, sprites, effects), taken from the map
   Studio's notes. The map Studio keeps its own screen (its notes are pinned on the zoomed,
   scrolled view: user 2026-12-20) but writes this same shape, with "rot" for the view (S5c).
   A report is about one picture of the mode, PS1 or TI: a tap pins a point, a stroke outlines
   a zone, neither makes it a note on the whole picture. Its text is typed (✎) or dictated
   (micro, transcribed by the PC), its kind picked among the mode's. Sending writes one JSON
   file in the mode's out dir, the shape every Studio's PC side reads (studio/reports.py):
     {"type": "note", "kind": K, <subject>, "side": "ps1"|"ti", "x": X, "y": Y,
      "region": [[x, y], ...], <context>, "text": T, "from": "3ds"}
   x/y/region are in the picture's own pixels; x = -1 when no point was pinned.
   The bottom screen belongs to the reporter while it is open: the picture on top (y < REP_BAR),
   the bar below. The mode calls rep_open, then hands its draw / keys / touch to rep_draw,
   rep_keys and rep_touch while rep_active(); rep_dictated takes REC_REPORT's transcription. */

#define REP_BAR 202                       /* the bar's top: the picture above */
#define REP_PTS 64                        /* points of a stroke while drawn (halved when full) */
#define REP_KEEP 32                       /* points an outline keeps in the JSON */

typedef struct {
    const char *dir;                      /* the mode's out dir on the SD */
    char subject[96];                     /* JSON members naming the subject: "\"studio\": \"scenes\", \"scene\": \"021\"" */
    const char *sides[2];                 /* the pictures' names, "PS1" and "TI" */
    /* draws side's picture into bot_img fitted in BOT_W x REP_BAR; says where and at what
       scale: screen = x0 + picture * num / den (0 = no picture for that side) */
    int (*draw)(int side, int *x0, int *y0, int *w, int *h, int *num, int *den);
    void (*context)(FILE *f);             /* extra members, each starting with ", " */
    const char *const *kinds;             /* the mode's kinds in French, [0] the default */
    const char *const *kind_ids;          /* the same in the JSON */
    int nkinds;
    void (*sent)(const char *text, const char *kind);   /* the mode lists the report at once */
    void (*freeze)(int on);               /* the mode's clock stopped while a report is open, or NULL */
} RepMode;

static const RepMode *rep_m;
static int rep_side, rep_kind, rep_ln, rep_rn, rep_drag, rep_px = -1, rep_py = -1, rep_dx0, rep_dy0, rep_seq;
static int rep_x0, rep_y0, rep_w, rep_h, rep_num = 1, rep_den = 1;
static short rep_lx[REP_PTS], rep_ly[REP_PTS];
static char rep_text[400], rep_msg[96];

static int rep_active(void) { return rep_m != NULL; }

/* The Studios' lists (scenes, sprites, effects): up/down with a long press. One step on the
   press, then after 300 ms one every 100 ms, one every 33 ms past 1 s. -1 up, 1 down, 0 none. */
#define LIST_UP (KEY_DUP | KEY_CPAD_UP)
#define LIST_DOWN (KEY_DDOWN | KEY_CPAD_DOWN)
static int list_step(u32 down, u32 held)
{
    static unsigned long long t0, last;
    unsigned long long now = osGetTime();
    int dir = held & LIST_DOWN ? 1 : held & LIST_UP ? -1 : 0;
    if (down & (LIST_UP | LIST_DOWN)) { t0 = last = now; return down & LIST_DOWN ? 1 : -1; }
    if (!dir || now - t0 < 300 || now - last < (now - t0 > 1000 ? 33u : 100u)) return 0;
    last = now;
    return dir;
}

static void rep_open(const RepMode *m, int side)
{
    rep_m = m;
    rep_side = side && m->sides[1] ? 1 : 0;
    if (m->freeze) m->freeze(1);
    rep_kind = 0; rep_ln = rep_rn = rep_drag = 0; rep_px = rep_py = -1; rep_text[0] = 0;
    snprintf(rep_msg, sizeof rep_msg, "Touche l'image : un point, ou détoure une zone");
    bot_dirty = 1;
}

static void rep_close(void)
{
    if (recording == REC_REPORT) { MICU_StopSampling(); micExit(); recording = REC_NONE; }
    if (rep_m && rep_m->freeze) rep_m->freeze(0);
    rep_m = NULL;
    bot_dirty = 1;
}

/* screen -> picture pixel; 0 off the picture */
static int rep_at(int sx, int sy, int *ix, int *iy)
{
    *ix = (sx - rep_x0) * rep_den / rep_num;
    *iy = (sy - rep_y0) * rep_den / rep_num;
    return sx >= rep_x0 && sy >= rep_y0 && *ix < rep_w && *iy < rep_h;
}

static void rep_to_screen(int ix, int iy, int *sx, int *sy)
{
    *sx = rep_x0 + ix * rep_num / rep_den;
    *sy = rep_y0 + iy * rep_num / rep_den;
}

static void rep_line(int x0, int y0, int x1, int y1, u16 c)
{
    int n = abs(x1 - x0) > abs(y1 - y0) ? abs(x1 - x0) : abs(y1 - y0), t;
    for (t = 0; t <= n; t++) {
        int x = x0 + (n ? (x1 - x0) * t / n : 0), y = y0 + (n ? (y1 - y0) * t / n : 0);
        if (y < REP_BAR - 1) { pset(x, y, c); pset(x + 1, y, c); pset(x, y + 1, c); }
    }
}

static void json_put_str(FILE *f, const char *s)
{
    fputc('"', f);
    for (; *s; s++) {
        if (*s == '"' || *s == '\\') fputc('\\', f);
        fputc((unsigned char)*s < 32 ? ' ' : *s, f);
    }
    fputc('"', f);
}

/* the report on disk; NULL = written */
static const char *rep_send(const char *text_)
{
    char path[300];
    FILE *f;
    int i, step = rep_rn > REP_KEEP ? (rep_rn + REP_KEEP - 1) / REP_KEEP : 1;
    const char *kind = rep_m->kind_ids[rep_kind];
    if (!text_[0]) return "note vide";
    mkdir(rep_m->dir, 0777);
    snprintf(path, sizeof path, "%s/rep-%llu-%d.json", rep_m->dir, (unsigned long long)osGetTime(), rep_seq++);
    if (!(f = fopen(path, "w"))) return "écriture SD impossible";
    fprintf(f, "{\"type\": \"note\", \"kind\": \"%s\", %s, \"side\": \"%s\", \"x\": %d, \"y\": %d",
            kind, rep_m->subject, rep_side == 2 ? "both" : rep_side ? "ti" : "ps1", rep_px, rep_py);
    if (rep_px >= 0 && rep_rn >= 3) {
        fputs(", \"region\": [", f);
        for (i = 0; i < rep_rn; i += step) fprintf(f, "%s[%d, %d]", i ? ", " : "", rep_lx[i], rep_ly[i]);
        fputs("]", f);
    }
    if (rep_m->context) rep_m->context(f);
    fputs(", \"text\": ", f);
    json_put_str(f, text_);
    fputs(", \"from\": \"3ds\"}\n", f);
    fclose(f);
    session_log("report: %s (%s) written", path, kind);
    if (rep_m->sent) rep_m->sent(text_, kind);
    rep_px = rep_py = -1; rep_rn = rep_ln = 0; rep_text[0] = 0;
    return NULL;
}

static void rep_tap(int x, int y)
{
    int ix, iy;
    rep_rn = 0;
    if (rep_side == 2) rep_side = 0;              /* a point belongs to the picture shown */
    if (!rep_at(x, y, &ix, &iy)) {
        rep_px = rep_py = -1;
        snprintf(rep_msg, sizeof rep_msg, "Hors de l'image : la note portera sur toute l'image");
    } else {
        rep_px = ix; rep_py = iy;
        snprintf(rep_msg, sizeof rep_msg, "Point %d,%d (%s) : ✎ pour écrire, micro pour dicter", ix, iy, rep_m->sides[rep_side]);
    }
    bot_dirty = 1;
}

/* a stroke on the picture: a short one is a tap, a longer one outlines a zone */
static void rep_stroke(int x, int y, int down_edge)
{
    int ix, iy;
    if (down_edge) { rep_drag = 1; rep_ln = 0; rep_dx0 = x; rep_dy0 = y; }
    if (!rep_drag || !rep_at(x, y, &ix, &iy)) return;
    if (rep_ln && abs(ix - rep_lx[rep_ln - 1]) + abs(iy - rep_ly[rep_ln - 1]) < 3) return;
    if (rep_ln == REP_PTS) {
        int i;
        for (i = 0; i < REP_PTS / 2; i++) { rep_lx[i] = rep_lx[2 * i]; rep_ly[i] = rep_ly[2 * i]; }
        rep_ln = REP_PTS / 2;
    }
    rep_lx[rep_ln] = (short)ix; rep_ly[rep_ln++] = (short)iy;
    if (rep_ln > 2) bot_dirty = 1;
}

static void rep_stroke_end(void)
{
    int i, x0 = 9999, x1 = -1, y0 = 9999, y1 = -1;
    long sx = 0, sy = 0;
    rep_drag = 0;
    for (i = 0; i < rep_ln; i++) {
        if (rep_lx[i] < x0) x0 = rep_lx[i];
        if (rep_lx[i] > x1) x1 = rep_lx[i];
        if (rep_ly[i] < y0) y0 = rep_ly[i];
        if (rep_ly[i] > y1) y1 = rep_ly[i];
        sx += rep_lx[i]; sy += rep_ly[i];
    }
    if (rep_ln < 4 || (x1 - x0 < 8 && y1 - y0 < 8)) { rep_ln = 0; rep_tap(rep_dx0, rep_dy0); return; }
    rep_rn = rep_ln; rep_ln = 0;
    rep_px = (int)(sx / rep_rn); rep_py = (int)(sy / rep_rn);
    snprintf(rep_msg, sizeof rep_msg, "Zone détourée : ✎ ou micro pour la décrire, B l'efface");
    bot_dirty = 1;
}

static void rep_draw(void)
{
    int i, ax, ay, bx, by, n = rep_ln >= 2 ? rep_ln : rep_rn;
    const short *xs = rep_lx, *ys = rep_ly;
    char t[64];
    fill(0, 0, BOT_W, SCR_H, C_BG);
    if (!rep_m->draw(rep_side & 1, &rep_x0, &rep_y0, &rep_w, &rep_h, &rep_num, &rep_den)) {
        rep_w = rep_h = 0;
        text_c(&font_body, 0, 90, BOT_W, "pas d'image de ce côté", C_MUTED);
    }
    for (i = 0; i + 1 < n; i++) {                /* the stroke as drawn, never closed */
        rep_to_screen(xs[i], ys[i], &ax, &ay);
        rep_to_screen(xs[i + 1], ys[i + 1], &bx, &by);
        rep_line(ax, ay, bx, by, C_PEN);
    }
    if (rep_px >= 0 && rep_rn < 3) {
        rep_to_screen(rep_px, rep_py, &ax, &ay);
        circle(ax, ay, 4, C_PEN);
    }
    fill(0, REP_BAR, BOT_W, SCR_H - REP_BAR, C_SURF);
    text_wrap(&font_small, 4, REP_BAR + 1, BOT_W - 8, 1,
              recording == REC_REPORT ? "Enregistrement… touche le micro pour arrêter"
              : BUSY(JOB_TRANSCRIBE) ? "Transcription sur le PC…" : rep_msg,
              recording == REC_REPORT ? C_DANGER : C_MUTED);
    button(2, REP_BAR + 12, 44, 24, "✎", 0);
    button(49, REP_BAR + 12, 38, 24, "", recording == REC_REPORT ? 2 : 0);
    icon(I_MIC, 60, REP_BAR + 16, C_TXT, recording == REC_REPORT ? C_DANGER : RGB(36, 39, 47));
    snprintf(t, sizeof t, "◀ %s ▶", rep_m->kinds[rep_kind]);
    button(90, REP_BAR + 12, 138, 24, t, 0);
    if (rep_m->sides[1]) button(231, REP_BAR + 12, 44, 24, rep_side == 2 ? "Les 2" : rep_m->sides[rep_side], 0);
    button(278, REP_BAR + 12, 40, 24, "Fin", 0);
}

/* PS1 -> TI -> both (a note on the whole of both pictures) -> PS1 */
static void rep_next_side(void)
{
    rep_side = (rep_side + 1) % 3;
    rep_px = rep_py = -1; rep_rn = 0;            /* a point belongs to the picture it was put on */
    snprintf(rep_msg, sizeof rep_msg, rep_side == 2 ? "Note sur les deux images, sans point"
             : "Touche l'image : un point, ou détoure une zone");
}

static void rep_write(void)
{
    const char *err;
    edit_field(rep_text, sizeof rep_text, rep_px < 0 ? "Toute l'image : ce qui ne va pas" : "Ce qui ne va pas ici", 1);
    if (!rep_text[0]) return;
    err = rep_send(rep_text);
    snprintf(rep_msg, sizeof rep_msg, "%s", err ? err : "Note écrite, le PC la relève");
    bot_dirty = 1;
}

static void rep_dictated(const char *t)
{
    const char *err = rep_send(t);
    snprintf(rep_msg, sizeof rep_msg, "%s", err ? err : "Note dictée, le PC la relève");
    bot_dirty = 1;
}

static void rep_touch(int x, int y, int down_edge)
{
    if (y < REP_BAR && recording != REC_REPORT && (down_edge || rep_drag)) { rep_stroke(x, y, down_edge); return; }
    if (!down_edge) return;
    if (recording == REC_REPORT) { mic_stop(); bot_dirty = 1; return; }
    if (y < REP_BAR + 10) return;
    if (hit(x, y, 2, REP_BAR + 12, 44, 24)) rep_write();
    else if (hit(x, y, 49, REP_BAR + 12, 38, 24)) mic_start(REC_REPORT);
    else if (hit(x, y, 90, REP_BAR + 12, 138, 24))
        rep_kind = (rep_kind + (x < 159 ? rep_m->nkinds - 1 : 1)) % rep_m->nkinds;
    else if (hit(x, y, 231, REP_BAR + 12, 44, 24) && rep_m->sides[1]) rep_next_side();
    else if (hit(x, y, 278, REP_BAR + 12, 40, 24)) { rep_close(); return; }
    bot_dirty = 1;
}

/* B erases the point or zone, then leaves; L/R the kind; X writes; Y swaps the side */
static void rep_keys(u32 down, u32 held)
{
    if (rep_drag && !(held & KEY_TOUCH)) rep_stroke_end();
    if (down & KEY_B) {
        if (recording == REC_REPORT) mic_stop();
        else if (rep_px >= 0) { rep_px = rep_py = -1; rep_rn = 0; snprintf(rep_msg, sizeof rep_msg, "Point retiré"); }
        else { rep_close(); return; }
    }
    if (down & KEY_R) rep_kind = (rep_kind + 1) % rep_m->nkinds;
    if (down & KEY_L) rep_kind = (rep_kind + rep_m->nkinds - 1) % rep_m->nkinds;
    if (down & KEY_X) rep_write();
    if ((down & KEY_Y) && rep_m->sides[1]) rep_next_side();
    if (down & (KEY_B | KEY_L | KEY_R | KEY_X | KEY_Y)) bot_dirty = 1;
}
