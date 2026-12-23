/* The FFT Scene Studio on the 3DS (games/fft/studio/SCENE_STUDIO.md M3, user 2026-12-19:
   rip chapter I's scenes from the console, from the start of the game to Dorter). Included
   by host_3ds.c after studio_efx.inc (its FXC1 decoder efx_clip_decode, the map Studio's
   FXA1 decoder st_fx_decode and st_fx_blit).

   The PC pushes (`fft-scenes push-3ds`, studio/scenetds.py) into studio/scn/:
     list.txt   one scene a line, TAB-separated: scene, kind, chapter, map, name, PS1 film,
                TI film, the gates, open notes, proposals waiting
     S.fxc      the PS1 film, sampled (one picture in ten and each line's finished picture)
     S.fxa      the TI frame at each of those samples (the web client's timeline rule)
     S.txt      F fps n · S the samples' PS1 indices · T their TI frames · L sample, index, speaker, text, TI
                state · D key, state, value · G the gates · N id, sample, side, state, text, reply
   and the console writes one JSON file per note or decision into studio/scn/out/, which the
   PC applies to the records (the web client's) and deletes (`fft-scenes sync-3ds`).

   List page (bottom): the scenes, d-pad / touch, A plays a filmed one, B leaves.
   Player: PS1 on the top screen beside the line, TI below (x2), one clock (the PS1 film's):
   A play / pause, L/R the previous / next line, d-pad left/right one sample, X a report at this
   moment (studio_rep.inc: point or zone, kind, typed or dictated), Y the scene's page (map
   decisions, gates, notes), B back to the list.
   Scene page: d-pad the decision, A approves it, X refuses it, B back to the player; on the
   dialogues' staging (normal, face to face) left/right picks one and A chooses it; Y opens the
   crop page.
   Crop page (« Recadrage », studio/scenecrop.py): the source colours around the frame on top
   (actors ringed, the frame outlined, what the default crop measured in words), the TI window
   below; left/right the setting (cut, walls left and right, height, frame x and y), up/down
   its value. Each change asks the PC for a preview (S.crop.fxc, .fxa, .txt: "type": "crop",
   half a second after the last press), A records the crop (trim and frame, "type": "set"),
   X goes back to the crop proposed or in force, B back to the scene page. Y opens page 4.
   Outline page (« Détourage », scene_picture.outline): every object found, named P1.. (main),
   S1.. (secondary), C1.. (columns), V1.. (windows), D1.. (doors), T1.. (carpets), M1.. (set into a wall), L1.. (runs along a wall), each with its own ring style; on the bottom
   screen the list (Contour on/off, Tous les P / S / L, then each object), up/down the row,
   left/right its style (a group's sets them all; Tous les P / S / C / V / D / T / M / L); on top the outlined TI window at 2x with
   the names, the selected one in yellow (R: its name alone; L: the source colours instead,
   outlined objects tinted red); A records the outline ("type": "outline"), X back to the proposal, B to the
   crop page. */

#define SCN_MAX 160
#define SCN_DIR ROOT "/studio/scn"
#define SCN_LINES 160
#define SCN_NOTES 48
#define SCN_ROW_H 19
#define SCN_LIST_Y 30
#define SCN_ROWS 10
typedef struct { char id[8], kind, chapter, name[48], gates[72], wx[8]; int map, ps1, ti, notes, waiting; } ScnRow;
typedef struct { int k, i; char who[24], text[200], ti; } ScnLine;             /* ti: 's'ame 'd'iff 'n'one */
typedef struct { int id, k; char side[8], state[12], text[160], reply[120]; } ScnNote;
typedef struct { char key[8], state[12], value[64], author[12]; } ScnDec;

static ScnRow scn_rows[SCN_MAX];
static int scn_n, scn_sel, scn_top, scn_page;            /* page 0 the list, 1 the player, 2 the scene */
static EfxClip scn_ps;
static StFxAnim scn_ti;
static int scn_loaded = -1, scn_dirty_top = 1, scn_prev_speed = 1, scn_play, scn_k, scn_last_k = -1;
static unsigned long long scn_t0;
static int scn_k0;                                       /* the sample the clock started from */
static float scn_fps = 30;
static int scn_ns, *scn_idx;                            /* the samples' PS1 indices */
#define SCN_ANCS 162                                     /* the lines + both ends */
static int scn_anc[2 * SCN_ANCS], scn_nanc, scn_tstride = 1;   /* the TI clock: PS1 index, TI frame */
static int scn_ti_drawn = -1, scn_ps_drawn = -1, scn_ti_count, scn_ps_count, scn_ti_rate, scn_ps_rate;
static unsigned long long scn_rate_t0;                   /* frames drawn a second, each side (the API) */
static ScnLine scn_lines[SCN_LINES];
static int scn_nl;
static ScnNote scn_notes[SCN_NOTES];
static int scn_nn;
#define SCN_DECS 6                                       /* view, trim, frame, staging, weather */
static ScnDec scn_decs[SCN_DECS];
static int scn_nd, scn_dsel;
#define SCN_STAGINGS 2
static const char *const scn_stagings[SCN_STAGINGS] = { "normal", "face" };
static const char *const scn_staging_text[SCN_STAGINGS] = { "normale", "face à face" };   /* scenetds.STAGING_TEXT */
static int scn_pick = -1;                                /* the staging picked with left/right, not sent yet */
static char scn_gates[96], scn_why[240];      /* W: why no TI film yet */
static char scn_roster[200];                  /* R: who joins and leaves the party */
static unsigned scn_rx_seen;
static unsigned long long scn_rx_t;
static int scn_sent;
static time_t scn_fxc_mtime;                           /* the loaded film's, to reload a new one */
/* the crop page (page 3): its settings, the preview the PC rendered for them */
#define SCN_CROP_N 6                                   /* cut, walls left, walls right, height, frame x, y */
static const char *const scn_crop_names[SCN_CROP_N] = { "Coupe", "Murs g", "Murs d", "Hauteur", "Cadre x", "Cadre y" };
static const int scn_crop_lo[SCN_CROP_N] = { 0, 0, 0, 0, 0, 0 }, scn_crop_hi[SCN_CROP_N] = { 1, 8, 8, 40, 160, 400 };
static const int scn_crop_step[SCN_CROP_N] = { 1, 1, 1, 1, 8, 4 };
static int scn_cv[SCN_CROP_N], scn_cw = 160, scn_csel, scn_cseq, scn_cgot = -1, scn_cdirty, scn_cknown;
static unsigned long long scn_cchange;
static EfxClip scn_crop_ps;
static StFxAnim scn_crop_ti;
static char scn_cinfo[4][160], scn_cerr[160];
static int scn_cni;
/* the outline page (page 4): every object found (O: on, then key:name:style:x:y; style 0 none,
   n scn_style_text[n - 1] = scene_picture.STYLES[n - 1], scenetds.STYLE_TEXT) */
#define SCN_STYLES 10
#define SCN_OBJ 48
static const char *const scn_style_text[SCN_STYLES + 1] = { "aucun", "blanc", "gris clair", "gris foncé", "noir",
                                                             "inverse", "inverse doux", "pointillé", "dessous", "côté droit", "retiré" };
static int scn_oon, scn_oknown, scn_onum, scn_orow, scn_otop, scn_oview, scn_oall = 1;   /* R: every name, or the selected one */
static char scn_okey[SCN_OBJ][8], scn_oname[SCN_OBJ][6], scn_osel[8];
static signed char scn_ost[SCN_OBJ];
static short scn_ox[SCN_OBJ], scn_oy[SCN_OBJ];

static void scn_field(char **p, char *dst, size_t cap)
{
    size_t k = 0;
    while (**p && **p != '\t' && **p != '\n') { if (k + 1 < cap) dst[k++] = **p; (*p)++; }
    dst[k] = 0;
    if (**p == '\t') (*p)++;
}

static int scn_read_list(void)
{
    u32 n;
    char *b = (char *)slurp(SCN_DIR "/list.txt", &n), *p, *end, f[16];
    scn_n = 0;
    if (!b) return 0;
    for (p = b, end = b + n; p < end && scn_n < SCN_MAX;) {
        ScnRow *r = &scn_rows[scn_n];
        char *line = p;
        while (p < end && *p != '\n') p++;
        if (p < end) *p++ = 0;
        if (!*line) continue;
        scn_field(&line, r->id, sizeof r->id);
        scn_field(&line, f, sizeof f); r->kind = f[0];
        scn_field(&line, f, sizeof f); r->chapter = (char)atoi(f);
        scn_field(&line, f, sizeof f); r->map = atoi(f);
        scn_field(&line, r->name, sizeof r->name);
        scn_field(&line, f, sizeof f); r->ps1 = f[0] == '1';
        scn_field(&line, f, sizeof f); r->ti = f[0] == '1';
        scn_field(&line, r->gates, sizeof r->gates);
        scn_field(&line, f, sizeof f); r->notes = atoi(f);
        scn_field(&line, f, sizeof f); r->waiting = atoi(f);
        scn_field(&line, r->wx, sizeof r->wx);          /* the forced weather's badge: ☂ ⚡ ❄ */
        scn_n++;
    }
    free(b);
    return scn_n;
}

/* S.txt: the clock, the lines, the decisions, the gates, the notes */
static void scn_read_text(const char *id)
{
    char path[80], *b, *p, *end, f[16];
    u32 n;
    free(scn_idx); scn_idx = NULL; scn_nanc = 0; scn_tstride = 1;
    scn_ns = scn_nl = scn_nn = scn_nd = 0; scn_gates[0] = scn_why[0] = scn_roster[0] = 0;
    snprintf(path, sizeof path, SCN_DIR "/%s.txt", id);
    if (!(b = (char *)slurp(path, &n))) return;
    for (p = b, end = b + n; p < end;) {
        char *line = p, tag;
        while (p < end && *p != '\n') p++;
        if (p < end) *p++ = 0;
        tag = line[0];
        if (!tag || line[1] != '\t') continue;
        line += 2;
        if (tag == 'F') { scn_field(&line, f, sizeof f); scn_fps = (float)atof(f); if (scn_fps < 1) scn_fps = 30;
                          scn_field(&line, f, sizeof f); scn_ns = atoi(f);
                          if (scn_ns > 0) scn_idx = calloc((size_t)scn_ns, sizeof *scn_idx); }
        else if (tag == 'S' && scn_idx) { int k = 0; char *q = line;
                          while (*q && k < scn_ns) { scn_idx[k++] = atoi(q); while (*q && *q != ',') q++; if (*q) q++; } }
        else if (tag == 'A') { char *q = line; int k = 0;
                          scn_field(&q, f, sizeof f); scn_tstride = atoi(f) > 0 ? atoi(f) : 1;
                          while (*q && k < 2 * SCN_ANCS) { scn_anc[k++] = atoi(q); while (*q && *q != ',') q++; if (*q) q++; }
                          scn_nanc = k / 2; }
        else if (tag == 'L' && scn_nl < SCN_LINES) { ScnLine *l = &scn_lines[scn_nl++];
                          scn_field(&line, f, sizeof f); l->k = atoi(f);
                          scn_field(&line, f, sizeof f); l->i = atoi(f);
                          scn_field(&line, l->who, sizeof l->who); scn_field(&line, l->text, sizeof l->text);
                          scn_field(&line, f, sizeof f); l->ti = f[0]; }
        else if (tag == 'D' && scn_nd < SCN_DECS) { ScnDec *d = &scn_decs[scn_nd++];
                          scn_field(&line, d->key, sizeof d->key); scn_field(&line, d->state, sizeof d->state);
                          scn_field(&line, d->value, sizeof d->value); scn_field(&line, d->author, sizeof d->author); }
        else if (tag == 'G') snprintf(scn_gates, sizeof scn_gates, "%s", line);
        else if (tag == 'W') snprintf(scn_why, sizeof scn_why, "%s", line);
        else if (tag == 'R') snprintf(scn_roster, sizeof scn_roster, "%s", line);
        else if (tag == 'N' && scn_nn < SCN_NOTES) { ScnNote *q = &scn_notes[scn_nn++];
                          scn_field(&line, f, sizeof f); q->id = atoi(f);
                          scn_field(&line, f, sizeof f); q->k = atoi(f);
                          scn_field(&line, q->side, sizeof q->side); scn_field(&line, q->state, sizeof q->state);
                          scn_field(&line, q->text, sizeof q->text); scn_field(&line, q->reply, sizeof q->reply); }
    }
    free(b);
}

static void scn_crop_free(void)
{
    efx_clip_free(&scn_crop_ps);
    free(scn_crop_ti.fr); memset(&scn_crop_ti, 0, sizeof scn_crop_ti);
}

static void scn_unload(void)
{
    scn_crop_free();
    efx_clip_free(&scn_ps);
    free(scn_ti.fr); memset(&scn_ti, 0, sizeof scn_ti);
    scn_loaded = -1;
}

/* the films and the words of row i; 1 when the PS1 film decoded */
static int scn_load(int i, int films)
{
    char path[80];
    u8 *b;
    u32 n;
    if (films) {
        scn_unload();
        struct stat s;
        snprintf(path, sizeof path, SCN_DIR "/%s.fxc", scn_rows[i].id);
        scn_fxc_mtime = stat(path, &s) ? 0 : s.st_mtime;
        if ((b = slurp(path, &n))) { efx_clip_decode(&scn_ps, b, n); free(b); }
        snprintf(path, sizeof path, SCN_DIR "/%s.fxa", scn_rows[i].id);
        if ((b = slurp(path, &n))) { if (!st_fx_decode(&scn_ti, b, n, 2)) scn_ti.fr = NULL; free(b); }
        scn_loaded = i;
    }
    scn_read_text(scn_rows[i].id);
    if (scn_ns > scn_ps.n) scn_ns = scn_ps.n;
    if (scn_k >= scn_ns) scn_k = scn_ns ? scn_ns - 1 : 0;
    return scn_ps.fr != NULL;
}

/* the line on screen at sample k: the last one whose picture is not after it */
static int scn_line_at(int k)
{
    int j, at = -1;
    for (j = 0; j < scn_nl; j++) if (scn_lines[j].k <= k) at = j;
    return at;
}

/* the clock: playing, the sample whose PS1 index the time has reached */
static int scn_now(void)
{
    int k = scn_k;
    if (scn_play && scn_ns && scn_idx) {
        float t = scn_idx[scn_k0] + (float)(osGetTime() - scn_t0) * scn_fps / 1000.0f;
        k = scn_k0;
        while (k + 1 < scn_ns && scn_idx[k + 1] <= t) k++;
        if (k + 1 >= scn_ns) scn_play = 0;
    }
    return k;
}

/* the PS1 picture index the clock is at, fractional while playing */
static float scn_time(void)
{
    if (!scn_idx || !scn_ns) return 0;
    if (scn_play) {
        float t = scn_idx[scn_k0] + (float)(osGetTime() - scn_t0) * scn_fps / 1000.0f;
        return t < scn_idx[scn_ns - 1] ? t : scn_idx[scn_ns - 1];
    }
    return scn_idx[scn_k < scn_ns ? scn_k : scn_ns - 1];
}

/* the TI frame at the clock: the film at its own rate, linear between the anchors (each line
   both sides open, scenes.timeline), not the frame of the nearest PS1 sample */
static int scn_ti_frame(void)
{
    float t = scn_time(), f;
    int j;
    if (!scn_ti.n) return 0;
    f = scn_nanc ? scn_anc[2 * scn_nanc - 1] : t;
    for (j = 0; j + 1 < scn_nanc; j++)
        if (t <= scn_anc[2 * j + 2]) {
            float p0 = scn_anc[2 * j], p1 = scn_anc[2 * j + 2];
            f = scn_anc[2 * j + 1];
            if (p1 > p0 && t > p0) f += (scn_anc[2 * j + 3] - scn_anc[2 * j + 1]) * (t - p0) / (p1 - p0);
            break;
        }
    j = (int)(f + 0.5f) / scn_tstride;
    return j < 0 ? 0 : j >= scn_ti.n ? scn_ti.n - 1 : j;
}

static void scn_seek(int k)
{
    scn_k = k < 0 ? 0 : k >= scn_ns ? (scn_ns ? scn_ns - 1 : 0) : k;
    scn_k0 = scn_k; scn_t0 = osGetTime();
    scn_dirty_top = 1; bot_dirty = 1;
}

/* tag: "-crop" names a crop preview's request, so the PC drops the older ones of a burst
   unread (scenetds.pull) */
static int scn_out_tagged(const char *json_body, const char *tag)
{
    char path[160];
    FILE *f;
    mkdir(ROOT "/studio", 0777); mkdir(STUDIO_OUT, 0777);
    snprintf(path, sizeof path, STUDIO_OUT "/scn-%s-%llu-%d%s.json", scn_rows[scn_sel].id,
             (unsigned long long)osGetTime(), scn_sent, tag);
    if (!(f = fopen(path, "w"))) { say("Studio scènes : écriture impossible sur la SD"); return -1; }
    fprintf(f, "{\"studio\": \"scenes\", \"scene\": \"%s\", %s, \"from\": \"3ds\"}\n", scn_rows[scn_sel].id, json_body);
    fclose(f);
    scn_sent++;
    session_log("scenes: %s written", path);
    return 0;
}

static int scn_out(const char *json_body) { return scn_out_tagged(json_body, ""); }

static void scn_note(const char *given)
{
    char text[400] = "", body[700], *q;
    const char *s;
    int line = scn_line_at(scn_k);
    if (given) snprintf(text, sizeof text, "%s", given);
    else edit_field(text, sizeof text, "Note sur ce moment de la scène", 1);
    if (!text[0]) return;
    q = body + snprintf(body, sizeof body, "\"type\": \"note\", \"t\": %d, \"line\": %d, \"side\": \"both\", \"text\": \"",
                        scn_idx && scn_k < scn_ns ? scn_idx[scn_k] : -1, line);
    for (s = text; *s && q < body + sizeof body - 4; s++) {
        if (*s == '"' || *s == '\\') *q++ = '\\';
        *q++ = (unsigned char)*s < 32 ? ' ' : *s;
    }
    *q++ = '"'; *q = 0;
    if (!scn_out(body)) {
        if (scn_nn < SCN_NOTES) {                   /* shown at once; the PC's push replaces it */
            ScnNote *n = &scn_notes[scn_nn++];
            memset(n, 0, sizeof *n); n->k = scn_k;
            snprintf(n->side, sizeof n->side, "both"); snprintf(n->state, sizeof n->state, "envoi");
            snprintf(n->text, sizeof n->text, "%s", text);
        }
        say("Note envoyée au PC");
    }
}

static void scn_decide(const char *state)
{
    char body[160];
    ScnDec *d;
    if (scn_dsel < 0 || scn_dsel >= scn_nd) return;
    d = &scn_decs[scn_dsel];
    if (!strcmp(d->key, "staging") && scn_pick >= 0 && !strcmp(state, "approved")) {
        snprintf(body, sizeof body, "\"type\": \"decision\", \"key\": \"staging\", \"value\": \"%s\", \"state\": \"approved\"",
                 scn_stagings[scn_pick]);
        if (!scn_out(body)) {
            snprintf(d->value, sizeof d->value, "%s", scn_staging_text[scn_pick]);
            snprintf(d->state, sizeof d->state, "approved"); snprintf(d->author, sizeof d->author, "user");
            say("Présentation choisie");
        }
        scn_pick = -1; bot_dirty = 1;
        return;
    }
    snprintf(body, sizeof body, "\"type\": \"decision\", \"key\": \"%s\", \"state\": \"%s\"", d->key, state);
    if (!scn_out(body)) {
        snprintf(d->state, sizeof d->state, "%s", !strcmp(state, "approved") ? "approved" : "rejected");
        say(!strcmp(state, "approved") ? "Décision validée" : "Décision refusée");
    }
    bot_dirty = 1; scn_dirty_top = 1;
}

/* S.crop.txt and its pictures: the preview the PC rendered (V seq, cut, walls l, r, hmax, x,
   y, w · I words · E refused); the settings are taken from the answer to the last request
   only, when nothing has changed since */
static void scn_crop_load(void)
{
    char path[80], *b, *p, *end, f[16];
    u32 n;
    int seq = -1, v[SCN_CROP_N + 1], k;
    u8 *pic;
    const char *id = scn_rows[scn_sel].id;
    snprintf(path, sizeof path, SCN_DIR "/%s.crop.txt", id);
    if (!(b = (char *)slurp(path, &n))) return;
    scn_cni = 0; scn_cerr[0] = 0;
    for (p = b, end = b + n; p < end;) {
        char *line = p, tag;
        while (p < end && *p != '\n') p++;
        if (p < end) *p++ = 0;
        tag = line[0];
        if (!tag || line[1] != '\t') continue;
        line += 2;
        if (tag == 'V') {
            scn_field(&line, f, sizeof f); seq = atoi(f);
            for (k = 0; k <= SCN_CROP_N && *line; k++) { scn_field(&line, f, sizeof f); v[k] = atoi(f); }
            if (seq == scn_cseq && !scn_cdirty && k == SCN_CROP_N + 1) {
                for (k = 0; k < SCN_CROP_N; k++) scn_cv[k] = v[k];
                scn_cw = v[SCN_CROP_N]; scn_cknown = 1;
            }
        }
        else if (tag == 'I' && scn_cni < 4) snprintf(scn_cinfo[scn_cni++], sizeof scn_cinfo[0], "%s", line);
        else if (tag == 'O' && seq == scn_cseq && !scn_cdirty) {
            scn_field(&line, f, sizeof f); scn_oon = atoi(f);
            for (scn_onum = 0; *line && scn_onum < SCN_OBJ;) {     /* key:name:style:x:y,... */
                char *e = line, *q[5];
                int m = 0;
                while (*e && *e != ',') e++;
                if (*e) *e++ = 0;
                for (q[m++] = line; *line && m < 5; line++) if (*line == ':') { *line = 0; q[m++] = line + 1; }
                if (m == 5) {
                    snprintf(scn_okey[scn_onum], sizeof scn_okey[0], "%s", q[0]);
                    snprintf(scn_oname[scn_onum], sizeof scn_oname[0], "%s", q[1]);
                    scn_ost[scn_onum] = atoi(q[2]) < 0 || atoi(q[2]) > SCN_STYLES ? 0 : atoi(q[2]);
                    scn_ox[scn_onum] = atoi(q[3]); scn_oy[scn_onum] = atoi(q[4]);
                    scn_onum++;
                }
                line = e;
            }
            scn_oknown = 1;
        }
        else if (tag == 'E') snprintf(scn_cerr, sizeof scn_cerr, "%s", line);
    }
    free(b);
    scn_cgot = seq;
    if (scn_cerr[0]) return;                       /* refused: the last pictures stay */
    scn_crop_free();
    snprintf(path, sizeof path, SCN_DIR "/%s.crop.fxc", id);
    if ((pic = slurp(path, &n))) { if (!efx_clip_decode(&scn_crop_ps, pic, n)) scn_crop_ps.fr = NULL; free(pic); }
    snprintf(path, sizeof path, SCN_DIR "/%s.crop.fxa", id);
    if ((pic = slurp(path, &n))) { if (!st_fx_decode(&scn_crop_ti, pic, n, 0)) scn_crop_ti.fr = NULL; free(pic); }
}

/* the outline settings, appended to a request: on, the object selected, every style */
static void scn_outline_json(char *b, size_t cap)
{
    size_t n = strlen(b);
    int i;
    n += snprintf(b + n, cap - n, ", \"outline\": %d, \"sel\": \"%s\", \"styles\": \"", scn_oon, scn_page == 4 ? scn_osel : "");
    for (i = 0; i < scn_onum && n + 16 < cap; i++) n += snprintf(b + n, cap - n, "%s%s:%d", i ? "," : "", scn_okey[i], scn_ost[i]);
    if (n + 2 < cap) { b[n++] = '"'; b[n] = 0; }
}

/* a preview asked for: these settings, or (values 0) the crop proposed or in force */
static void scn_crop_ask(int values)
{
    char body[1000];
    scn_cseq++;
    if (values) {
        snprintf(body, sizeof body, "\"type\": \"crop\", \"seq\": %d, \"cut\": %d, \"walls\": [%d, %d], \"hmax\": %d, "
                 "\"x\": %d, \"y\": %d, \"w\": %d", scn_cseq, scn_cv[0], scn_cv[1], scn_cv[2], scn_cv[3], scn_cv[4], scn_cv[5], scn_cw);
        if (scn_oknown) scn_outline_json(body, sizeof body);
    }
    else snprintf(body, sizeof body, "\"type\": \"crop\", \"seq\": %d", scn_cseq);
    scn_out_tagged(body, "-crop");
    scn_cdirty = 0;
    bot_dirty = 1; scn_dirty_top = 1;
}

static void scn_crop_open(void)
{
    scn_page = 3; scn_csel = 1; scn_cknown = 0; scn_cni = 0; scn_cerr[0] = 0;
    scn_oknown = 0; scn_onum = 0; scn_osel[0] = 0;
    scn_crop_ask(0);
    scn_crop_load();                               /* the last preview while the PC answers */
    scn_dirty_top = 1; bot_dirty = 1;
}

static void scn_crop_change(int k, int dir)
{
    int v;
    if (!scn_cknown || k < 0 || k >= SCN_CROP_N) return;
    v = scn_cv[k] + dir * scn_crop_step[k];
    scn_cv[k] = v < scn_crop_lo[k] ? scn_crop_lo[k] : v > scn_crop_hi[k] ? scn_crop_hi[k] : v;
    scn_cdirty = 1; scn_cchange = osGetTime();
    bot_dirty = 1;
}

/* the outline page's rows: 0 Contour, then a row per group present (P, S, L), then the
   objects; ROW_G (letter) or the object's index */
static const char *scn_okind(char l)            /* what a letter names, for its group row */
{
    switch (l) {
    case 'P': return "principaux"; case 'S': return "secondaires"; case 'C': return "colonnes";
    case 'V': return "vitres"; case 'D': return "portes"; case 'T': return "tapis";
    case 'M': return "au mur"; default: return "lambris";
    }
}

static int scn_ogroups(char *g)                 /* g: 8 letters at most */
{
    int i, n = 0;
    const char *l;
    for (l = "PSCVDTML"; *l; l++)
        for (i = 0; i < scn_onum; i++) if (scn_oname[i][0] == *l) { g[n++] = *l; break; }
    return n;
}
static int scn_orows(void) { char g[8]; return 1 + scn_ogroups(g) + scn_onum; }
/* the style a group shows: its objects' common one, -1 mixed */
static int scn_ogroup_style(char letter)
{
    int i, st = -2;
    for (i = 0; i < scn_onum; i++)
        if (scn_oname[i][0] == letter) { if (st == -2) st = scn_ost[i]; else if (st != scn_ost[i]) return -1; }
    return st < 0 ? 0 : st;
}
static void scn_orow_select(int r)
{
    char g[8];
    int ng = scn_ogroups(g), n = scn_orows();
    scn_orow = r < 0 ? 0 : r >= n ? n - 1 : r;
    if (scn_orow < scn_otop) scn_otop = scn_orow;
    if (scn_orow >= scn_otop + 12) scn_otop = scn_orow - 11;
    r = scn_orow - 1 - ng;
    snprintf(scn_osel, sizeof scn_osel, "%s", r >= 0 && r < scn_onum ? scn_okey[r] : "");
    scn_cdirty = 1; scn_cchange = osGetTime();     /* the selected one boxed on the PC's picture */
    bot_dirty = 1; scn_dirty_top = 1;
}
/* left/right on a row: the outline on/off, a group's style for all of it, an object's style;
   a style turns the outline on */
static void scn_outline_change(int dir)
{
    char g[8];
    int ng, i, r = scn_orow, st;
    if (!scn_oknown) return;
    ng = scn_ogroups(g);
    if (r == 0) scn_oon ^= 1;
    else if (r <= ng) {
        st = scn_ogroup_style(g[r - 1]);
        st = ((st < 0 ? 0 : st) + dir + SCN_STYLES + 1) % (SCN_STYLES + 1);
        for (i = 0; i < scn_onum; i++) if (scn_oname[i][0] == g[r - 1]) scn_ost[i] = st;
        scn_oon = 1;
    } else if ((i = r - 1 - ng) < scn_onum) {
        scn_ost[i] = (scn_ost[i] + dir + SCN_STYLES + 1) % (SCN_STYLES + 1);
        scn_oon = 1;
    }
    scn_cdirty = 1; scn_cchange = osGetTime();
    bot_dirty = 1; scn_dirty_top = 1;
}

static void scn_outline_save(void)
{
    char body[1000];
    if (!scn_cknown || !scn_oknown) { say("Détourage : en attente du PC"); return; }
    snprintf(body, sizeof body, "\"type\": \"outline\", \"cut\": %d, \"walls\": [%d, %d], \"hmax\": %d, \"x\": %d, \"y\": %d, \"w\": %d",
             scn_cv[0], scn_cv[1], scn_cv[2], scn_cv[3], scn_cv[4], scn_cv[5], scn_cw);
    scn_outline_json(body, sizeof body);
    if (!scn_out(body)) say(scn_oon ? "Détourage enregistré" : "Détourage enregistré : aucun");
}

static void scn_outline_open(void)
{
    if (!scn_cknown) { say("Détourage : en attente du PC"); return; }
    scn_page = 4; scn_otop = 0; scn_oview = 0;
    scn_orow_select(scn_orow);
}

static void scn_crop_save(void)
{
    char body[1000];
    if (!scn_cknown) { say("Recadrage : en attente du PC"); return; }
    snprintf(body, sizeof body, "\"type\": \"set\", \"cut\": %d, \"walls\": [%d, %d], \"hmax\": %d, \"x\": %d, \"y\": %d, \"w\": %d",
             scn_cv[0], scn_cv[1], scn_cv[2], scn_cv[3], scn_cv[4], scn_cv[5], scn_cw);
    if (!scn_out(body)) say("Recadrage enregistré (murs, hauteur et cadre)");
}

static void scn_open(void)
{
    scn_read_list();
    if (!scn_n) { say("Studio scènes : aucune liste (fft-scenes push-3ds sur le PC)"); return; }
    if (scn_sel >= scn_n) scn_sel = 0;
    scn_page = 0; scn_play = 0;
    scn_rx_seen = api_studio_rx;
    scn_prev_speed = session_speed() ? session_speed() : 1;
    session_set_speed(0);                        /* the calculator pauses meanwhile */
    panel = P_SCN; scn_dirty_top = 1; bot_dirty = 1;
}

static void scn_close(void)
{
    if (rep_active()) rep_close();
    scn_unload();
    free(scn_idx); scn_idx = NULL; scn_nanc = 0; scn_ns = 0;
    session_set_speed(scn_prev_speed);
    panel = P_NONE; top_dirty = 1; bot_dirty = 1;
}

static void scn_enter(int i)
{
    scn_sel = i;
    if (!scn_rows[i].ps1) { say("Pas encore filmée : fft-scenes record S sur le PC"); return; }
    if (scn_loaded != i) { scn_k = 0; scn_load(i, 1); }
    if (!scn_ps.fr) { say("Film illisible : renvoyer depuis le PC"); return; }
    scn_page = 1; scn_play = 0; scn_seek(scn_k);
}

/* the hub's « À faire »: the Studio opened on that scene's player */
static void scn_open_id(const char *id)
{
    int k;
    scn_open();
    if (panel != P_SCN) return;
    for (k = 0; k < scn_n && strcmp(scn_rows[k].id, id); k++) {}
    if (k < scn_n) scn_enter(k); else say("Cette scène n'est pas dans la liste de la console");
}

static void scn_scroll_to(void)
{
    if (scn_sel < scn_top) scn_top = scn_sel;
    if (scn_sel >= scn_top + SCN_ROWS) scn_top = scn_sel - SCN_ROWS + 1;
}

/* the PC wrote into studio/: once it has been quiet a second (0.2 s on the « Recadrage » page,
   whose S.crop.txt is written last), read the words again (and the films when this scene's
   changed size) */
static void scn_refresh(void)
{
    char keep[8];
    int i;
    if (api_studio_rx == scn_rx_seen) return;
    if (!scn_rx_t) { scn_rx_t = osGetTime(); return; }
    if (osGetTime() - scn_rx_t < (scn_page >= 3 ? 200 : 1000)) return;
    scn_rx_seen = api_studio_rx; scn_rx_t = 0;
    snprintf(keep, sizeof keep, "%s", scn_n ? scn_rows[scn_sel].id : "");
    scn_read_list();
    for (i = 0; i < scn_n; i++) if (!strcmp(scn_rows[i].id, keep)) scn_sel = i;
    if (scn_page >= 3) scn_crop_load();
    if (scn_page) {
        int films = scn_loaded != scn_sel;
        char path[80];
        struct stat s;
        snprintf(path, sizeof path, SCN_DIR "/%s.fxc", scn_rows[scn_sel].id);
        if (!stat(path, &s) && s.st_mtime != scn_fxc_mtime) films = 1;
        scn_load(scn_sel, films);
    }
    scn_dirty_top = 1; bot_dirty = 1;
}

/* ---- drawing ---- */

static u16 scn_state_colour(const char *s)
{
    return !strcmp(s, "approved") || !strcmp(s, "shipped") ? C_OK : !strcmp(s, "proposed") ? C_WARN
         : !strcmp(s, "rejected") ? C_DANGER : C_MUTED;
}

static const char *scn_state_word(const char *s)
{
    return !strcmp(s, "approved") ? "validée" : !strcmp(s, "shipped") ? "livrée" : !strcmp(s, "proposed") ? "proposée"
         : !strcmp(s, "rejected") ? "refusée" : s;
}

static void scn_side(int x, int y, int w)
{
    const ScnRow *r = &scn_rows[scn_sel];
    char t[120];
    int j = scn_line_at(scn_k), q, here = 0;
    snprintf(t, sizeof t, "%s · %s", r->id, r->name);
    y += text_wrap(&font_body, x, y, w, 2, t, C_TXT) * font_body.line + 2;
    snprintf(t, sizeof t, "carte %d · %d/%d", r->map, scn_k + 1, scn_ns);
    text(&font_small, x, y, t, C_MUTED); y += font_small.line + 6;
    if (j >= 0) {
        const ScnLine *l = &scn_lines[j];
        snprintf(t, sizeof t, "Réplique %d/%d", j + 1, scn_nl);
        text(&font_small, x, y, t, C_ACCENT2); y += font_small.line;
        text(&font_title, x, y, l->who[0] ? l->who : "-", C_TXT); y += font_title.line + 2;
        y += text_wrap(&font_small, x, y, w, 8, l->text, C_TXT) * font_small.line + 4;
        text(&font_small, x, y, l->ti == 's' ? "TI : même texte" : l->ti == 'd' ? "TI : texte différent" : "TI : absente",
             l->ti == 's' ? C_OK : l->ti == 'd' ? C_WARN : C_MUTED);
        y += font_small.line + 4;
    } else { text(&font_small, x, y, "avant la première réplique", C_MUTED); y += font_small.line + 4; }
    for (q = 0; q < scn_nn; q++) if (scn_notes[q].k == scn_k || (j >= 0 && scn_notes[q].k >= scn_lines[j].k
                                     && (j + 1 >= scn_nl || scn_notes[q].k < scn_lines[j + 1].k))) here++;
    if (here) { snprintf(t, sizeof t, "%d note(s) ici · Y la scène", here); text(&font_small, x, y, t, C_WARN); }
    text(&font_small, x, SCR_H - 2 * font_small.line - 2, scn_play ? "A pause · L/R réplique" : "A lire · L/R réplique",
         C_MUTED);
    text(&font_small, x, SCR_H - font_small.line - 2, "X note · Y scène · B liste", C_MUTED);
}

static void scn_draw_top(void)
{
    int x, y;
    target(studio_top, TOP_W);
    fill(0, 0, TOP_W, SCR_H, C_BG);
    if (scn_page == 4 && !scn_oview) {             /* the outline: the TI window at 2x, the names */
        int i;
        if (scn_crop_ti.fr && scn_crop_ti.n) st_fx_blit(&scn_crop_ti, 0, 0, 0, FX_W, FX_H, (TOP_W - 2 * FX_W) / 2, 20, 2);
        else text_c(&font_body, 0, 110, TOP_W, "Aperçu en cours de calcul sur le PC…", C_MUTED);
        for (i = 0; i < scn_onum; i++) {
            int on = !strcmp(scn_okey[i], scn_osel), w = text_w(&font_small, scn_oname[i]);
            int lx = (TOP_W - 2 * FX_W) / 2 + 2 * scn_ox[i] - w / 2, ly = 20 + 2 * scn_oy[i] - 6;
            if (scn_ox[i] < 0 || scn_ox[i] >= FX_W || scn_oy[i] < 0 || scn_oy[i] >= FX_H || (!on && !scn_oall)) continue;
            round_rect(lx - 2, ly, w + 4, 12, 3, on ? C_ACCENT : scn_ost[i] ? RGB(200, 30, 50) : RGB(40, 40, 48));
            text(&font_small, lx, ly, scn_oname[i], RGB(255, 255, 255));
        }
        text(&font_small, 4, 2, scn_oall ? "TI détourée · L : couleurs PS1 · R : le nom choisi seul" : "TI détourée · L : couleurs PS1 · R : tous les noms", C_MUTED);
        target(bot_img, BOT_W);
        return;
    }
    if (scn_page >= 3) {                           /* the crop: the source colours around the frame */
        int i, band = scn_cni * font_small.line + 4;
        if (scn_crop_ps.fr) {
            int ox = (TOP_W - scn_crop_ps.w) / 2, oy = (SCR_H - scn_crop_ps.h) / 2;
            for (y = 0; y < scn_crop_ps.h; y++)
                for (x = 0; x < scn_crop_ps.w; x++) {
                    u16 c = scn_crop_ps.pal[scn_crop_ps.fr[y * scn_crop_ps.w + x]];
                    *at(ox + x, oy + y) = oy + y < band ? (u16)((c >> 1) & 0x7BEF) : c;   /* darkened under the words */
                }
        } else text_c(&font_body, 0, 110, TOP_W, "Aperçu en cours de calcul sur le PC…", C_MUTED);
        for (i = 0; i < scn_cni; i++) text(&font_small, 4, 2 + i * font_small.line, scn_cinfo[i], RGB(255, 255, 255));
        target(bot_img, BOT_W);
        return;
    }
    if (scn_page >= 1 && scn_ps.fr) {
        const u8 *fr;
        int k = scn_k < scn_ps.n ? scn_k : scn_ps.n - 1, oy = (SCR_H - scn_ps.h) / 2;
        if (k != scn_ps_drawn) { scn_ps_drawn = k; scn_ps_count++; }
        fr = scn_ps.fr + (size_t)k * scn_ps.w * scn_ps.h;
        for (y = 0; y < scn_ps.h; y++)
            for (x = 0; x < scn_ps.w; x++) *at(x, oy + y) = scn_ps.pal[fr[y * scn_ps.w + x]];
        text(&font_small, 4, 2, "PS1 original", RGB(255, 255, 255));
        scn_side(scn_ps.w + 6, 6, TOP_W - scn_ps.w - 10);
    } else {
        const ScnRow *r = scn_n ? &scn_rows[scn_sel] : NULL;
        text_c(&font_huge, 0, 60, 256, "Scènes", C_SURF2);
        if (r) {
            char t[120];
            snprintf(t, sizeof t, "%s · %s", r->id, r->name);
            text_wrap(&font_body, 264, 10, TOP_W - 270, 3, t, C_TXT);
            snprintf(t, sizeof t, "%s · chapitre %d · carte %d", r->kind == 'b' ? "combat" : "scène", r->chapter, r->map);
            text(&font_small, 264, 10 + 3 * font_body.line + 4, t, C_MUTED);
            text_wrap(&font_small, 264, 14 + 3 * font_body.line + font_small.line + 4, TOP_W - 270, 4, r->gates, C_TXT);
            text_c(&font_body, 0, 120, 256, r->ps1 ? "A : lire la scène" : "pas encore filmée", C_MUTED);
        }
    }
    target(bot_img, BOT_W);
}

static void scn_timeline(int y)
{
    int j, x;
    fill(0, y, BOT_W, SCR_H - y, C_SURF);
    if (!scn_ns) return;
    fill(4, y + 6, BOT_W - 8, 2, C_BORDER);
    for (j = 0; j < scn_nl; j++) {                 /* the lines: ticks on the bar */
        x = 4 + (int)((long)scn_lines[j].k * (BOT_W - 8) / (scn_ns > 1 ? scn_ns - 1 : 1));
        fill(x, y + 3, 1, 8, C_ACCENT2);
    }
    for (j = 0; j < scn_nn; j++) if (scn_notes[j].k >= 0) {
        x = 4 + (int)((long)scn_notes[j].k * (BOT_W - 8) / (scn_ns > 1 ? scn_ns - 1 : 1));
        fill(x - 1, y + 1, 3, 3, C_WARN);
    }
    x = 4 + (int)((long)scn_k * (BOT_W - 8) / (scn_ns > 1 ? scn_ns - 1 : 1));
    fill(x - 1, y + 2, 3, 10, C_TXT);
}

static void scn_draw_scene_page(void)
{
    char t[160];
    int i, y = 30;
    snprintf(t, sizeof t, "Scène %s · carte %d", scn_rows[scn_sel].id, scn_rows[scn_sel].map);
    header(t, C_ACCENT);
    text(&font_small, 6, y, scn_gates[0] ? scn_gates : "portes : inconnues", C_MUTED); y += font_small.line + 4;
    if (scn_roster[0]) {                            /* the census's party changes */
        snprintf(t, sizeof t, "Équipe : %s", scn_roster);
        y += text_wrap(&font_small, 6, y, BOT_W - 12, 2, t, C_ACCENT2) * font_small.line + 4;
    }
    if (!scn_nd) { text(&font_small, 6, y, "Aucune décision (vue, rognage, cadre, dialogues) pour l'instant.", C_MUTED);
                   y += font_small.line + 4; }
    for (i = 0; i < scn_nd; i++) {
        const ScnDec *d = &scn_decs[i];
        int on = i == scn_dsel;
        if (on) round_rect(2, y - 1, BOT_W - 4, 17, 5, C_SURF2);
        text(&font_body, 8, y, !strcmp(d->key, "view") ? "Vue" : !strcmp(d->key, "trim") ? "Rognage"
                               : !strcmp(d->key, "staging") ? "Dialogues" : !strcmp(d->key, "weather") ? "Météo" : "Cadre", C_TXT);
        if (on && !strcmp(d->key, "staging") && scn_pick >= 0) {
            char p[48];
            snprintf(p, sizeof p, "< %s >  A", scn_staging_text[scn_pick]);
            text(&font_small, 76, y + 2, p, C_ACCENT);
        } else text(&font_small, 76, y + 2, d->value, C_TXT);
        if (!strcmp(d->author, "default")) text_r(&font_small, BOT_W - 8, y + 2, "par défaut", C_MUTED);
        else if (!strcmp(d->author, "disc")) text_r(&font_small, BOT_W - 8, y + 2, "imposée (disque)", C_MUTED);
        else text_r(&font_small, BOT_W - 8, y + 2, scn_state_word(d->state), scn_state_colour(d->state));
        y += 18;
    }
    y += 4;
    snprintf(t, sizeof t, "Notes · %d", scn_nn);
    text(&font_small, 6, y, t, C_ACCENT2); y += font_small.line + 2;
    for (i = scn_nn - 1; i >= 0 && y < 214; i--) {
        const ScnNote *n = &scn_notes[i];
        snprintf(t, sizeof t, "%s %s", n->k >= 0 ? "▶" : "·", n->text);
        y += text_wrap(&font_small, 8, y, BOT_W - 16, 2, t, !strcmp(n->state, "open") ? C_WARN : C_TXT) * font_small.line;
        if (n->reply[0] && y < 214) { snprintf(t, sizeof t, "  Claude : %s", n->reply);
                                      y += text_wrap(&font_small, 8, y, BOT_W - 16, 2, t, C_MUTED) * font_small.line; }
        y += 2;
    }
    fill(0, 227, BOT_W, 13, C_SURF);
    text(&font_small, 4, 228, "▲▼ décision · ◀▶ dialogues · A valider · X refuser · Y recadrer · B", C_MUTED);
}

static void scn_draw_bottom(void)
{
    int i;
    char t[96];
    if (rep_active()) { rep_draw(); return; }
    if (scn_page == 2) { scn_draw_scene_page(); return; }
    if (scn_page == 4) {                           /* the outline: every object and its style */
        char g[8];
        int ng = scn_ogroups(g), n = scn_orows(), r, y, waiting = scn_cdirty || scn_cgot != scn_cseq;
        fill(0, 0, BOT_W, 26, C_SURF);
        fill(0, 26, BOT_W, 1, C_BORDER);
        snprintf(t, sizeof t, "Détourage %s · %s", scn_rows[scn_sel].id,
                 scn_cerr[0] ? scn_cerr : !scn_oknown ? "lecture sur le PC…" : waiting ? "calcul sur le PC…" : "à jour");
        text(&font_small, 4, 1, t, scn_cerr[0] ? C_DANGER : waiting ? C_WARN : C_OK);
        text(&font_small, 4, 13, "▲▼ objet · ◀▶ style · L TI/PS1 · R noms · A enregistrer · X proposition · B", C_MUTED);
        if (!scn_oknown) { text_c(&font_body, 0, 110, BOT_W, "Objets en lecture sur le PC…", C_MUTED); return; }
        if (!scn_onum) text_c(&font_body, 0, 120, BOT_W, "Aucun meuble trouvé dans cette coupe", C_MUTED);
        for (r = scn_otop, y = 30; r < n && y < 222; r++, y += 16) {
            int on = r == scn_orow, st, i = r - 1 - ng;
            char v[40];
            if (on) round_rect(2, y - 1, BOT_W - 4, 16, 5, C_SURF2);
            if (r == 0) {
                text(&font_body, 8, y, "Contour", C_TXT);
                snprintf(v, sizeof v, "%s", scn_oon ? "oui" : "non (rien de dessiné)");
            } else if (r <= ng) {
                int k, c = 0;
                for (k = 0; k < scn_onum; k++) c += scn_oname[k][0] == g[r - 1];
                snprintf(v, sizeof v, "Tous les %c · %s (%d)", g[r - 1], scn_okind(g[r - 1]), c);
                text(&font_body, 8, y, v, C_TXT);
                st = scn_ogroup_style(g[r - 1]);
                snprintf(v, sizeof v, "%s", st < 0 ? "mixte" : scn_style_text[st]);
            } else {
                text(&font_body, 8, y, scn_oname[i], C_TXT);
                text(&font_small, 52, y + 2, scn_okey[i], C_MUTED);
                if (scn_ox[i] < 0 || scn_ox[i] >= FX_W || scn_oy[i] < 0 || scn_oy[i] >= FX_H) text(&font_small, 92, y + 2, "hors cadre", C_BORDER);
                snprintf(v, sizeof v, "%s", scn_style_text[scn_ost[i] % (SCN_STYLES + 1)]);
            }
            if (on) { char w[48]; snprintf(w, sizeof w, "◀ %s ▶", v); text_r(&font_small, BOT_W - 8, y + 2, w, C_ACCENT); }
            else text_r(&font_small, BOT_W - 8, y + 2, v, r && !scn_oon ? C_BORDER : C_TXT);
        }
        fill(0, 227, BOT_W, 13, C_SURF);
        snprintf(t, sizeof t, "%d objets trouvés sur la carte", scn_onum);
        text(&font_small, 4, 228, t, C_MUTED);
        return;
    }
    if (scn_page == 3) {
        int k, x = 4, waiting = scn_cdirty || scn_cgot != scn_cseq;
        fill(0, 0, BOT_W, 26, C_SURF);
        fill(0, 26, BOT_W, 1, C_BORDER);
        snprintf(t, sizeof t, "Recadrage %s · %s", scn_rows[scn_sel].id,
                 scn_cerr[0] ? scn_cerr : !scn_cknown ? "lecture sur le PC…" : waiting ? "calcul sur le PC…" : "à jour");
        text(&font_small, 4, 1, t, scn_cerr[0] ? C_DANGER : waiting ? C_WARN : C_OK);
        text(&font_small, 4, 13, "◀▶ réglage · ▲▼ valeur · Y détourage · A enregistrer · X proposition · B", C_MUTED);
        if (scn_crop_ti.fr && scn_crop_ti.n) st_fx_blit(&scn_crop_ti, 0, 0, 0, FX_W, FX_H, 0, 27, 2);
        fill(0, 227, BOT_W, 13, C_SURF);
        for (k = 0; k < SCN_CROP_N; k++) {
            char v[24];
            if (k == 0) snprintf(v, sizeof v, "%s", scn_cv[0] ? "oui" : "non");
            else if (k == 3 && !scn_cv[3]) snprintf(v, sizeof v, "-");
            else snprintf(v, sizeof v, "%d", scn_cv[k]);
            snprintf(t, sizeof t, "%s %s", scn_crop_names[k], scn_cknown ? v : "?");
            if (k == scn_csel) round_rect(x - 2, 227, text_w(&font_small, t) + 4, 13, 4, C_ACCENT);
            text(&font_small, x, 228, t, k == scn_csel ? C_TXT : (k >= 1 && k <= 3 && !scn_cv[0]) ? C_BORDER : C_MUTED);
            x += text_w(&font_small, t) + 8;
        }
        return;
    }
    if (scn_page == 1) {
        snprintf(t, sizeof t, "TI · %s", scn_rows[scn_sel].name);
        header(t, C_OK);
        if (scn_ti.fr && scn_ti.n) {
            int f = scn_ti_frame();
            if (f != scn_ti_drawn) { scn_ti_drawn = f; scn_ti_count++; }
            st_fx_blit(&scn_ti, f, 0, 0, FX_W, FX_H, 0, 27, 2);
        } else text_wrap(&font_body, 16, 60, BOT_W - 32, 8, scn_why[0] ? scn_why : "Pas encore de scène TI.", C_MUTED);
        scn_timeline(227);
        return;
    }
    snprintf(t, sizeof t, "Studio scènes · %d", scn_n);
    header(t, C_ACCENT);
    for (i = 0; i < SCN_ROWS && scn_top + i < scn_n; i++) {
        const ScnRow *r = &scn_rows[scn_top + i];
        int y = SCN_LIST_Y + i * SCN_ROW_H, on = scn_top + i == scn_sel;
        if (on) round_rect(2, y, BOT_W - 4, SCN_ROW_H - 1, 5, C_SURF2);
        text(&font_small, 6, y + 4, r->id, C_MUTED);
        snprintf(t, sizeof t, "%s%s", r->kind == 'b' ? "Combat · " : "", r->name);
        text(&font_body, 34, y + 2, t, r->ps1 ? C_TXT : C_MUTED);
        if (r->notes) { snprintf(t, sizeof t, "%d", r->notes); text_r(&font_small, BOT_W - 40, y + 4, t, C_WARN); }
        if (r->waiting) text_r(&font_small, BOT_W - 26, y + 4, "?", C_WARN);
        if (r->wx[0]) text_r(&font_body, BOT_W - 58, y + 2, r->wx, C_ACCENT2);
        if (r->ps1) text(&font_body, BOT_W - 20, y + 2, "▶", r->ti ? C_OK : C_ACCENT2);
    }
    fill(0, 227, BOT_W, 13, C_SURF);
    text(&font_small, 4, 228, "▲▼ choisir · A lire · ◀ ▶ page · B quitter", C_MUTED);
}

/* each frame: the clock, and the PC's pushes */
static void scn_tick(void)
{
    scn_refresh();
    if (scn_page >= 3 && scn_cdirty && osGetTime() - scn_cchange >= 250) scn_crop_ask(1);
    if (scn_page == 1 && scn_play) {
        int k = scn_now();
        if (k != scn_k || !scn_play) { scn_k = k; scn_dirty_top = 1; bot_dirty = 1; }
    }
    if (scn_k != scn_last_k) { scn_last_k = scn_k; scn_dirty_top = 1; bot_dirty = 1; }
    if (scn_page == 1 && scn_ti.n && !rep_active() && scn_ti_frame() != scn_ti_drawn) bot_dirty = 1;
    if (osGetTime() - scn_rate_t0 >= 1000) {
        scn_ti_rate = scn_ti_count; scn_ps_rate = scn_ps_count;
        scn_ti_count = scn_ps_count = 0; scn_rate_t0 = osGetTime();
    }
}

static void scn_line_jump(int dir)
{
    int j = scn_line_at(scn_k), t;
    scn_play = 0;
    if (dir > 0) t = j + 1 < scn_nl ? j + 1 : j;
    else t = j >= 0 && scn_lines[j].k < scn_k ? j : j - 1;
    if (t >= 0 && t < scn_nl) scn_seek(scn_lines[t].k);
    else if (dir < 0) scn_seek(0);
}

/* ---- the shared reporter (studio_rep.inc): X on a moment, a point or a zone on PS1 or TI ---- */
static const char *const scn_rep_kinds[] = { "mal placé", "mauvaise pose", "mauvais sprite", "mauvais moment",
                                             "texte", "cadrage", "autre" };
static const char *const scn_rep_ids[] = { "misplaced", "pose", "sprite", "timing", "text", "framing", "other" };
static RepMode scn_rep = { STUDIO_OUT, "", { "PS1", "TI" }, NULL, NULL, scn_rep_kinds, scn_rep_ids, 7, NULL };

/* PS1 256x240 at 5/6 (213x200), TI 160x100 at x2 (320x200), both centred above the bar */
static int scn_rep_draw(int side, int *x0, int *y0, int *w, int *h, int *num, int *den)
{
    int x, y;
    if (side == 0) {
        const u8 *fr;
        int k;
        if (!scn_ps.fr) return 0;
        k = scn_k < scn_ps.n ? scn_k : scn_ps.n - 1;
        fr = scn_ps.fr + (size_t)k * scn_ps.w * scn_ps.h;
        *w = scn_ps.w; *h = scn_ps.h; *num = 5; *den = 6;
        *x0 = (BOT_W - *w * 5 / 6) / 2; *y0 = 0;
        for (y = 0; y < *h * 5 / 6 && y < REP_BAR; y++)
            for (x = 0; x < *w * 5 / 6; x++) *at(*x0 + x, y) = scn_ps.pal[fr[(y * 6 / 5) * scn_ps.w + x * 6 / 5]];
        return 1;
    }
    if (!scn_ti.fr || !scn_ti.n) return 0;
    {
        *w = FX_W; *h = FX_H; *num = 2; *den = 1; *x0 = 0; *y0 = 1;
        st_fx_blit(&scn_ti, scn_ti_frame(), 0, 0, FX_W, FX_H, 0, 1, 2);
    }
    return 1;
}

static void scn_rep_context(FILE *f)
{
    fprintf(f, ", \"t\": %d, \"line\": %d", scn_idx && scn_k < scn_ns ? scn_idx[scn_k] : -1, scn_line_at(scn_k));
}

static void scn_rep_sent(const char *text_, const char *kind)
{
    if (scn_nn < SCN_NOTES) {                   /* shown at once; the PC's push replaces it */
        ScnNote *n = &scn_notes[scn_nn++];
        memset(n, 0, sizeof *n); n->k = scn_k;
        snprintf(n->side, sizeof n->side, "%s", rep_side == 2 ? "both" : rep_side ? "ti" : "ps1"); snprintf(n->state, sizeof n->state, "envoi");
        snprintf(n->text, sizeof n->text, "[%s] %s", kind, text_);
    }
}

static void scn_report(int side)
{
    snprintf(scn_rep.subject, sizeof scn_rep.subject, "\"studio\": \"scenes\", \"scene\": \"%s\"", scn_rows[scn_sel].id);
    scn_rep.draw = scn_rep_draw; scn_rep.context = scn_rep_context; scn_rep.sent = scn_rep_sent;
    scn_play = 0;
    rep_open(&scn_rep, side);
}
static void scn_keys(u32 down, u32 held)
{
    int step;
    if (rep_active()) { rep_keys(down, held); return; }
    if (scn_page == 4) {
        if (down & KEY_B) { scn_page = 3; scn_osel[0] = 0; scn_cdirty = 1; scn_cchange = osGetTime(); scn_dirty_top = 1; bot_dirty = 1; return; }
        step = list_step(down, held);              /* a long press repeats */
        if (step) scn_orow_select(scn_orow + step);
        if (down & (KEY_DRIGHT | KEY_CPAD_RIGHT)) scn_outline_change(1);
        if (down & (KEY_DLEFT | KEY_CPAD_LEFT)) scn_outline_change(-1);
        if (down & KEY_L) { scn_oview ^= 1; scn_dirty_top = 1; }
        if (down & KEY_R) { scn_oall ^= 1; scn_dirty_top = 1; }
        if (down & KEY_A) scn_outline_save();
        if (down & KEY_X) { scn_oknown = 0; scn_onum = 0; scn_crop_ask(1); }   /* the outline proposed or in force */
        return;
    }
    if (scn_page == 3) {
        if (down & KEY_B) { scn_page = 2; scn_dirty_top = 1; bot_dirty = 1; return; }
        if (down & KEY_Y) { scn_outline_open(); return; }
        if (down & (KEY_DRIGHT | KEY_CPAD_RIGHT)) { scn_csel = (scn_csel + 1) % SCN_CROP_N; bot_dirty = 1; }
        if (down & (KEY_DLEFT | KEY_CPAD_LEFT)) { scn_csel = (scn_csel + SCN_CROP_N - 1) % SCN_CROP_N; bot_dirty = 1; }
        step = list_step(down, held);              /* a long press repeats */
        if (step) scn_crop_change(scn_csel, -step);
        if (down & KEY_A) scn_crop_save();
        if (down & KEY_X) { scn_cknown = 0; scn_oknown = 0; scn_onum = 0; scn_crop_ask(0); }
        return;
    }
    if (scn_page == 2) {
        if (down & KEY_B) { scn_page = 1; scn_dirty_top = 1; bot_dirty = 1; return; }
        if (down & KEY_Y) { scn_crop_open(); return; }
        if (down & (KEY_DDOWN | KEY_CPAD_DOWN)) { scn_dsel = scn_dsel + 1 < scn_nd ? scn_dsel + 1 : scn_dsel; scn_pick = -1; bot_dirty = 1; }
        if (down & (KEY_DUP | KEY_CPAD_UP)) { scn_dsel = scn_dsel > 0 ? scn_dsel - 1 : 0; scn_pick = -1; bot_dirty = 1; }
        if ((down & (KEY_DLEFT | KEY_DRIGHT | KEY_CPAD_LEFT | KEY_CPAD_RIGHT)) && scn_dsel >= 0 && scn_dsel < scn_nd
            && !strcmp(scn_decs[scn_dsel].key, "staging")) {
            int i, cur = 0;
            for (i = 0; i < SCN_STAGINGS; i++) if (!strcmp(scn_decs[scn_dsel].value, scn_staging_text[i])) cur = i;
            if (scn_pick < 0) scn_pick = cur;
            scn_pick = (scn_pick + (down & (KEY_DLEFT | KEY_CPAD_LEFT) ? SCN_STAGINGS - 1 : 1)) % SCN_STAGINGS;
            bot_dirty = 1;
        }
        if (down & KEY_A) scn_decide("approved");
        if (down & KEY_X) scn_decide("rejected");
        return;
    }
    if (scn_page == 1) {
        if (down & KEY_B) { scn_play = 0; scn_page = 0; scn_scroll_to(); scn_dirty_top = 1; bot_dirty = 1; return; }
        if (down & KEY_A) { if (scn_play) { scn_k = scn_now(); scn_play = 0; }
                            else { if (scn_k + 1 >= scn_ns) scn_k = 0; scn_play = 1; scn_seek(scn_k); }
                            scn_dirty_top = 1; }
        if (down & KEY_R) scn_line_jump(1);
        if (down & KEY_L) scn_line_jump(-1);
        if (down & (KEY_DRIGHT | KEY_CPAD_RIGHT)) { scn_play = 0; scn_seek(scn_k + 1); }
        if (down & (KEY_DLEFT | KEY_CPAD_LEFT)) { scn_play = 0; scn_seek(scn_k - 1); }
        if (down & KEY_X) { scn_report(1); scn_dirty_top = 1; }
        if (down & KEY_Y) { scn_play = 0; scn_page = 2; scn_dsel = 0; bot_dirty = 1; scn_out("\"type\": \"warm\""); }
        return;
    }
    if (down & KEY_B) { scn_close(); return; }
    step = list_step(down, held);                       /* a long press scrolls fast */
    if (step > 0) scn_sel = scn_sel + 1 < scn_n ? scn_sel + 1 : scn_sel;
    if (step < 0) scn_sel = scn_sel > 0 ? scn_sel - 1 : 0;
    if (down & (KEY_DRIGHT | KEY_R)) scn_sel = scn_sel + SCN_ROWS < scn_n ? scn_sel + SCN_ROWS : scn_n - 1;
    if (down & (KEY_DLEFT | KEY_L)) scn_sel = scn_sel > SCN_ROWS ? scn_sel - SCN_ROWS : 0;
    if (step || down & (KEY_DRIGHT | KEY_DLEFT | KEY_L | KEY_R)) {
        scn_scroll_to(); scn_dirty_top = 1; bot_dirty = 1;
    }
    if (down & KEY_A) scn_enter(scn_sel);
}

static void scn_touch(int x, int y, int down_edge)
{
    int i;
    if (rep_active()) { rep_touch(x, y, down_edge); return; }
    if (!down_edge) return;
    if (scn_page == 3) {                           /* the settings' bar: pick one */
        int k, x0 = 4;
        if (y < 227) return;
        for (k = 0; k < SCN_CROP_N; k++) {
            char t[40], v[24];
            if (k == 0) snprintf(v, sizeof v, "%s", scn_cv[0] ? "oui" : "non");
            else if (k == 3 && !scn_cv[3]) snprintf(v, sizeof v, "-");
            else snprintf(v, sizeof v, "%d", scn_cv[k]);
            snprintf(t, sizeof t, "%s %s", scn_crop_names[k], scn_cknown ? v : "?");
            if (x < x0 + text_w(&font_small, t) + 4) { scn_csel = k; bot_dirty = 1; return; }
            x0 += text_w(&font_small, t) + 8;
        }
        return;
    }
    if (scn_page == 2) {
        int row = (y - 30 - font_small.line - 4) / 18;
        if (row >= 0 && row < scn_nd) { scn_dsel = row; bot_dirty = 1; }
        return;
    }
    if (scn_page == 1) {
        if (y >= 227 && scn_ns > 1) { scn_play = 0; scn_seek((x - 4) * (scn_ns - 1) / (BOT_W - 8)); }
        else scn_keys(KEY_A, 0);
        return;
    }
    if (y < SCN_LIST_Y || y >= SCN_LIST_Y + SCN_ROWS * SCN_ROW_H) return;
    i = scn_top + (y - SCN_LIST_Y) / SCN_ROW_H;
    if (i >= scn_n) return;
    if (i == scn_sel) scn_enter(i);
    else { scn_sel = i; scn_dirty_top = 1; bot_dirty = 1; }
}

/* POST /studio?act=scn[&scene=S][&do=close|line+|line-|play|page|note:TEXT|report|report:TEXT|approve:KEY|reject:KEY|staging:V
   |crop|crop:K:D (setting K up D steps, the change sent at once)|crop-save|crop-reset|outline (page 4)|outline:R:D (row R, its style D steps)|outline-save]: Claude's QA (Azahar), without the command grid */
static int scn_api(const char *query, char *out, size_t n)
{
    char v[24], d[120];
    int i;
    if (panel != P_SCN) scn_open();
    if (panel != P_SCN) { snprintf(out, n, "{\"ok\": false, \"error\": \"no studio/scn/list.txt\"}"); return 409; }
    if (query_get(query, "scene", v, sizeof v))
        for (i = 0; i < scn_n; i++) if (!strcmp(scn_rows[i].id, v)) { scn_page = 0; scn_enter(i); }
    if (query_get(query, "do", d, sizeof d)) {
        if (!strcmp(d, "close")) scn_close();
        else if (!strcmp(d, "line+")) scn_line_jump(1);
        else if (!strcmp(d, "line-")) scn_line_jump(-1);
        else if (!strcmp(d, "play")) scn_keys(KEY_A, 0);
        else if (!strcmp(d, "page")) { scn_page = 2; bot_dirty = 1; scn_out("\"type\": \"warm\""); }
        else if (!strncmp(d, "note:", 5) && scn_page) scn_note(d + 5);
        else if (!strcmp(d, "report") && scn_page) scn_report(1);      /* open only: the stylus in Azahar */
        else if (!strncmp(d, "report:", 7) && scn_page) {   /* the open report as it is, else one on the TI picture */
            const char *err;
            int opened = !rep_active();
            if (opened) scn_report(1);
            err = rep_send(d + 7);
            if (opened) rep_close();
            if (err) { snprintf(out, n, "{\"ok\": false, \"error\": \"%s\"}", err); return 400; }
        }
        else if (!strncmp(d, "approve:", 8) || !strncmp(d, "reject:", 7)) {
            const char *key = strchr(d, ':') + 1;
            for (i = 0; i < scn_nd; i++) if (!strcmp(scn_decs[i].key, key)) { scn_dsel = i; scn_decide(d[0] == 'a' ? "approved" : "rejected"); }
        }
        else if (!strcmp(d, "crop")) scn_crop_open();
        else if (!strncmp(d, "crop:", 5) && scn_page == 3) {
            int k = atoi(d + 5), dv = strchr(d + 5, ':') ? atoi(strchr(d + 5, ':') + 1) : 0;
            scn_csel = k; scn_crop_change(k, dv);
            if (scn_cdirty) scn_crop_ask(1);
        }
        else if (!strcmp(d, "crop-save") && scn_page == 3) scn_crop_save();
        else if (!strcmp(d, "crop-reset") && scn_page == 3) { scn_cknown = 0; scn_crop_ask(0); }
        else if (!strcmp(d, "outline") && scn_page == 3) scn_outline_open();
        else if (!strncmp(d, "outline:", 8) && scn_page == 4) {    /* outline:ROW:DIR */
            int r = atoi(d + 8), dv = strchr(d + 8, ':') ? atoi(strchr(d + 8, ':') + 1) : 0;
            scn_orow_select(r);
            if (dv) scn_outline_change(dv);
            if (scn_cdirty) scn_crop_ask(1);
        }
        else if (!strcmp(d, "outline-save") && scn_page == 4) scn_outline_save();
        else if (!strncmp(d, "staging:", 8)) {          /* choose a staging as the left/right + A would */
            for (i = 0; i < scn_nd; i++) if (!strcmp(scn_decs[i].key, "staging")) scn_dsel = i;
            for (i = 0; i < SCN_STAGINGS; i++) if (!strcmp(d + 8, scn_stagings[i])) scn_pick = i;
            if (scn_pick >= 0) scn_decide("approved");
        }
    }
    snprintf(out, n, "{\"ok\": true, \"panel\": %d, \"page\": %d, \"scene\": \"%s\", \"sample\": %d, \"samples\": %d, "
             "\"line\": %d, \"lines\": %d, \"ps1_frames\": %d, \"ti_frames\": %d, \"ps1_fps\": %d, \"ti_fps\": %d, \"ti_frame\": %d, \"notes\": %d, \"decisions\": %d, \"scenes\": %d, "
             "\"crop\": {\"seq\": %d, \"got\": %d, \"known\": %d, \"values\": [%d, %d, %d, %d, %d, %d], \"error\": \"%s\", \"ps1\": %d, \"ti\": %d}}",
             panel == P_SCN, scn_page, scn_n ? scn_rows[scn_sel].id : "", scn_k, scn_ns, scn_line_at(scn_k), scn_nl,
             scn_ps.n, scn_ti.n, scn_ps_rate, scn_ti_rate, scn_ti_drawn, scn_nn, scn_nd, scn_n,
             scn_cseq, scn_cgot, scn_cknown, scn_cv[0], scn_cv[1], scn_cv[2], scn_cv[3], scn_cv[4], scn_cv[5], scn_cerr,
             scn_crop_ps.fr != NULL, scn_crop_ti.fr != NULL);
    return 200;
}
