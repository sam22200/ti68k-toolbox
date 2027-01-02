/* The Studio's Effets page (page 8, user 2026-12-12): the water and weather effects of the
   catalogue as live tiles, three by three, each with its price on this map and what it does
   while the camera scrolls; a budget that grows with the choice; Claude's sets.

   studio/fx.txt (tds.fx_text): B limit peak animated / E per effect / P per set of Claude's.
   studio/fx/ID.fxa (fxtiles.py, once for every map): the effect's 160x100 frames in the TI's
   four greys, XOR'd with the frame before and run-length coded, and the grid tile's crop.
   A tap on a tile chooses it (a weather effect: the whole ground, the low parts, the heights,
   off); the choice goes to the PC when the page is left (outbox type fx), a set of Claude's
   at once (fxpick). The Duos tab (user 2026-12-12) shows the reviewed water duos and trios
   (effects.WATER_SETS, fx.txt C lines) as tiles of their own: a tap sets the water to that
   set, the weather left as it is; the weather sets (effects.SKY_SETS) the other way round.
   Claude's tab also draws sets at random (outbox type fxdraw, effects.redraw): another
   weather, another design, and the scroll-only option (all / scroll OK / degraded).
   Included by studio_3ds.inc. */

#define FX_MAX 96
#define FX_SETS 5
#define FX_COMBOS 32
#define FX_CACHE 12
#define FX_W 160
#define FX_H 100
#define FX_PREV_W 400                       /* the preview's film: the whole TI picture of a view */
#define FX_PREV_H 256
#define FX_FS(a) ((size_t)(a)->w * (a)->h / 4)
#define FX_CELL_W 106
#define FX_CELL_H 66
#define FX_GRID_Y 27

typedef struct {
    char menu, scroll, kind;                  /* 'w' / 't'; H L V C; a f s w */
    char id[6], name[44], what[80], why[48];  /* why: it does not suit the map (empty: it does) */
    int c[3];                                 /* cycles a frame: the whole ground (water: on), low, high */
    signed char pc;                           /* the PC's choice (0 off, 1, 2, 3) */
    char ok, dz;                              /* coherent with the map (its categorised pool); a tap's first zone */
    char lay;                                 /* water: 1 a layer (bottom, surface), 2 the map's glints ('base') */
    char rank;                                /* the user's rating (effects.RANKS): 0 top .. 2 not rated .. 4 useless */
} StFx;
typedef struct { char name[44], note[112], sel[FX_MAX + 1]; int cycles; } StFxSet;
typedef struct { char name[44], what[80], file[16], sel[FX_MAX + 1], scroll, ok, rank; int cycles; } StFxCombo;
typedef struct { char id[16]; unsigned gen; int n, ms, cx, cy, tw, th, used, missing, w, h; u8 *fr, *cov; } StFxAnim;
/* cov: the console's own film (fxfilm.c), one bit a pixel, 1 where the engine drew; NULL: all of it */

static StFx st_fx[FX_MAX];
static int st_nfx, st_fx_limit = 77280, st_fx_peak = 96600, st_fx_anim = 1;
static signed char st_fx_sel[FX_MAX];         /* the choice on the page */
static int st_fx_dirty;                       /* the page's choice differs from the PC's, not sent yet */
static StFxSet st_fxs[FX_SETS];
static StFxCombo st_fxc[FX_COMBOS];
static int st_nfxs, st_nfxc, st_fx_tab, st_fx_pg[2], st_fx_focus = -1, st_fx_cfoc = -1, st_fx_cpg, st_fx_key = -1;
/* the tabs, left to right: the baked pattern, water, its duos, weather, Claude (st_fx_tab 4, 0, 3, 1, 2) */
#define ST_FX_NTAB 5
static const struct { int x, w, tab; const char *label; } ST_FX_TABS[ST_FX_NTAB] = {
    { 76, 36, 4, "Motif" }, { 113, 27, 0, "Eau" }, { 141, 34, 3, "Duos" }, { 176, 41, 1, "Météo" }, { 218, 45, 2, "Claude" } };
/* the pattern baked in the map's water (studio/effects.py patterns, the user 2027-01-01) */
typedef struct { char id[16], name[32], what[64], on; } StFxPat;
static StFxPat st_fxm[8];
static int st_nfxm;
static StFxAnim st_fxa[FX_CACHE];
static int st_fx_use;
static const char *const ST_FX_ZONE[4] = { "", "sol", "bas", "haut" };
static char st_fx_dw[24];                     /* the random draws: the weather (fx.txt D), the scroll option */
static int st_fx_dopt;                        /* 0 all, 1 scroll OK, 2 OK or degraded */
static const char *const ST_FX_DOPT[3] = { "", "ok", "degraded" }, *const ST_FX_DOPTL[3] = { "Tout", "Scroll OK", "Dégradé" };
/* the lists (user 2026-12-14): the effects coherent with the map first, alone (0) or then every
   other (1); a chosen one always shows, so it can be taken off */
static int st_fx_all;
/* the choice stacked on the real map, drawn by the engine on the PC (studio/fxprev.py):
   studio/fxprev.fxa, named by studio/fxprev.txt with the key it was asked with */
static StFxAnim st_fxp;
static char st_fxp_key[400], st_fxp_asked[400];
static unsigned long long st_fxp_due;        /* when to ask (a burst of taps asks once) */
static int st_fxp_x, st_fxp_y;               /* the film's place in the view (the engine's camera) */
static int st_fxp_r[4] = { 0, 0, 9999, 9999 }; /* what the battle's camera reaches: outside, greyed
                                                 (user 2026-12-16: never on the calculator's screen) */
static unsigned long long st_fx_main_due;    /* the main page: when to ask the film of the view shown */
static int st_fxl_off;                        /* the console's own film failed: the PC's from now on */
static unsigned long long st_fxp_t0;          /* when the PC was asked (st_fxp_asked): the wait shown */
static char st_fxp_err[96], st_fxp_errkey[400];  /* the PC could not render st_fxp_errkey: why
                                                    (fxprev.txt's second line "!...", tds.fxprev_ask) */
static void st_fxp_ask(const signed char *sel);
/* the films of the choice in force, one per view (user 2026-12-18: turning the view filmed the
   same choice again): a view filmed once comes back at once while the map and the choice stay
   the same; another choice drops them. st_fxp then shares a slot's frames (st_fxp_shared). */
typedef struct { char key[400]; StFxAnim a; int r[4]; } StFxpSlot;
static StFxpSlot st_fxpc[4];
static int st_fxp_shared;
static void st_fxp_release(void)              /* st_fxp emptied, its frames freed unless a slot's */
{
    if (!st_fxp_shared) { free(st_fxp.fr); free(st_fxp.cov); }
    memset(&st_fxp, 0, sizeof st_fxp); st_fxp_shared = 0;
}
static int st_fxp_same_choice(const char *a, const char *b)   /* same map and choice, any view */
{
    const char *pa = strchr(a + 4, ':'), *pb = strchr(b + 4, ':');
    return pa && pb && !strncmp(a, b, 4) && !strcmp(pa, pb);
}
static int st_fxp_cached(const char *k)       /* 1: the film of key k was made, now shown */
{
    int r;
    for (r = 0; r < 4; r++)
        if (st_fxpc[r].a.fr && !strcmp(st_fxpc[r].key, k)) {
            st_fxp_release();
            st_fxp = st_fxpc[r].a; st_fxp_shared = 1;
            memcpy(st_fxp_r, st_fxpc[r].r, sizeof st_fxp_r);
            st_fxp_x = st_fxp_y = 0;
            snprintf(st_fxp_key, sizeof st_fxp_key, "%s", k);
            st_dirty_top = 1;
            return 1;
        }
    return 0;
}

static int st_fx_decode(StFxAnim *a, const u8 *b, u32 n, int big);

/* studio/fx.txt, at each load; the page's own choice is kept while it is not sent */
static void st_fx_load(void)
{
    char line[400];
    FILE *f;
    int i;
    static int map = -1;
    if (st_map != map) { map = st_map; st_fx_dirty = 0; st_fx_focus = st_fx_cfoc = -1; st_fx_pg[0] = st_fx_pg[1] = st_fx_cpg = 0; }
    st_nfx = st_nfxs = st_nfxc = st_nfxm = 0;
    st_fx_dw[0] = 0;
    if (!(f = fopen(ROOT "/studio/fx.txt", "r"))) return;
    while (fgets(line, sizeof line, f)) {
        char *p = line + 2;
        if (line[0] == 'B' && line[1] == '\t') {
            st_fx_limit = atoi(st_field(&p)); st_fx_peak = atoi(st_field(&p)); st_fx_anim = atoi(st_field(&p));
        } else if (line[0] == 'E' && line[1] == '\t' && st_nfx < FX_MAX) {
            StFx *e = &st_fx[st_nfx++];
            e->menu = st_field(&p)[0];
            snprintf(e->id, sizeof e->id, "%s", st_field(&p));
            snprintf(e->name, sizeof e->name, "%s", st_field(&p));
            e->scroll = st_field(&p)[0]; e->kind = st_field(&p)[0];
            for (i = 0; i < 3; i++) e->c[i] = atoi(st_field(&p));
            snprintf(e->what, sizeof e->what, "%s", st_field(&p));
            e->pc = (signed char)atoi(st_field(&p));
            snprintf(e->why, sizeof e->why, "%s", st_field(&p));
            { char *r = strpbrk(e->why, "\r\n"); if (r) *r = 0; }
            { const char *o = st_field(&p), *z = st_field(&p), *l = st_field(&p);
              e->ok = o[0] ? o[0] == '1' : !e->why[0]; e->dz = (char)(z[0] >= '1' && z[0] <= '3' ? z[0] - '0' : 1);
              e->lay = (char)(l[0] >= '0' && l[0] <= '2' ? l[0] - '0' : 0); }
            { const char *r = st_field(&p); e->rank = (char)(r[0] >= '0' && r[0] <= '4' ? r[0] - '0' : 2); }
        } else if (line[0] == 'M' && line[1] == '\t' && st_nfxm < 8) {
            StFxPat *q = &st_fxm[st_nfxm++];
            snprintf(q->id, sizeof q->id, "%s", st_field(&p));
            snprintf(q->name, sizeof q->name, "%s", st_field(&p));
            snprintf(q->what, sizeof q->what, "%s", st_field(&p));
            q->on = st_field(&p)[0] == '1';
        } else if (line[0] == 'P' && line[1] == '\t' && st_nfxs < FX_SETS) {
            StFxSet *s = &st_fxs[st_nfxs++];
            char *e;
            snprintf(s->name, sizeof s->name, "%s", st_field(&p));
            s->cycles = atoi(st_field(&p));
            snprintf(s->note, sizeof s->note, "%s", st_field(&p));
            snprintf(s->sel, sizeof s->sel, "%s", st_field(&p));
            if ((e = strpbrk(s->sel, "\r\n"))) *e = 0;
        } else if (line[0] == 'D' && line[1] == '\t') {
            const char *o;
            snprintf(st_fx_dw, sizeof st_fx_dw, "%s", st_field(&p));
            st_field(&p); o = st_field(&p);
            st_fx_dopt = o[0] == 'o' ? 1 : o[0] == 'd' ? 2 : 0;
        } else if (line[0] == 'C' && line[1] == '\t' && st_nfxc < FX_COMBOS) {
            StFxCombo *c = &st_fxc[st_nfxc++];
            char *e;
            snprintf(c->name, sizeof c->name, "%s", st_field(&p));
            c->cycles = atoi(st_field(&p));
            c->scroll = st_field(&p)[0];
            snprintf(c->file, sizeof c->file, "%s", st_field(&p));
            snprintf(c->sel, sizeof c->sel, "%s", st_field(&p));
            snprintf(c->what, sizeof c->what, "%s", st_field(&p));
            if ((e = strpbrk(c->what, "\r\n"))) *e = 0;
            { const char *o = st_field(&p); c->ok = (char)(!o[0] || o[0] == '1'); }
            { const char *r = st_field(&p); c->rank = (char)(r[0] >= '0' && r[0] <= '4' ? r[0] - '0' : 2); }
        }
    }
    fclose(f);
    if (!st_fx_dirty) for (i = 0; i < st_nfx; i++) st_fx_sel[i] = st_fx[i].pc;
    if (st_fx_focus >= st_nfx) st_fx_focus = -1;
    if (st_fx_cfoc >= st_nfxc) st_fx_cfoc = -1;
}

/* a duo is on when the water chosen is exactly its effects */
static int st_fx_combo_on(const StFxCombo *c)
{
    int k;
    for (k = 0; k < st_nfx; k++)
        if (c->sel[k] == '0' || c->sel[k] == '1') { if ((st_fx_sel[k] > 0) != (c->sel[k] == '1')) return 0; }
    return 1;
}

/* the effects of a menu as the page lists them: the coherent ones first, the others after them
   with "Tout" (a chosen one always); the i-th one's index in st_fx */
static int st_fx_nth(char menu, int k)
{
    int i, pass;
    for (pass = 0; pass < 2; pass++)
        for (i = 0; i < st_nfx; i++) {
            if (st_fx[i].menu != menu || (pass == 0) != (st_fx[i].ok != 0)) continue;
            if (!st_fx_all && !st_fx[i].ok && st_fx_sel[i] <= 0) continue;
            if (!k--) return i;
        }
    return -1;
}
static int st_fx_count(char menu) { int n = 0; while (st_fx_nth(menu, n) >= 0) n++; return n; }
static int st_fx_combo_on(const StFxCombo *c);
static int st_fxc_nth(int k)                 /* the duos, the same way */
{
    int i, pass;
    for (pass = 0; pass < 2; pass++)
        for (i = 0; i < st_nfxc; i++) {
            if ((pass == 0) != (st_fxc[i].ok != 0)) continue;
            if (!st_fx_all && !st_fxc[i].ok && !st_fx_combo_on(&st_fxc[i])) continue;
            if (!k--) return i;
        }
    return -1;
}
static int st_fxc_count(void) { int n = 0; while (st_fxc_nth(n) >= 0) n++; return n; }

/* a choice's cycles a frame: what the PC's effects.cost sums (water costs nothing when the
   map's water does not move) */
static int st_fx_cost(const signed char *sel)
{
    int i, t = 0;
    for (i = 0; i < st_nfx; i++) {
        int z = sel[i];
        if (z <= 0) continue;
        if (st_fx[i].menu == 'w') t += st_fx_anim ? st_fx[i].c[0] : 0;
        else t += st_fx[i].c[st_fx[i].kind == 's' || st_fx[i].kind == 'w' ? 0 : z - 1];
    }
    return t;
}
static int st_fx_over(int i, signed char v);
/* a tap's next state (user 2026-12-14: one tap on, the next off; a zone effect goes through
   its three zones, its own first, then off, skipping a zone the budget left cannot pay: "ne
   lister que les variantes dans notre budget restant"; off with none: its own, refused) */
static signed char st_fx_next(int i)
{
    int z = st_fx_sel[i], n = z, k;
    if (st_fx[i].menu == 'w' || st_fx[i].kind == 's' || st_fx[i].kind == 'w') return (signed char)(z <= 0);
    for (k = 0; k < 3; k++) {
        n = z <= 0 && !k ? st_fx[i].dz : n % 3 + 1;
        if (z > 0 && n == st_fx[i].dz) return 0;
        if (!st_fx_over(i, (signed char)n)) return (signed char)n;
    }
    return (signed char)(z <= 0 ? st_fx[i].dz : 0);
}
/* the map's glints ('base'): a water layer replaces them (surface.inc surf_dark, user
   2026-12-14), so a layer takes them off; without one they stay as chosen (user 2026-12-16:
   Vider and a tap take them off too, tds.fx_apply: fx_base), back: they come back (the last
   layer just went); the scales always keep them (mapstudio.scales, user 2026-12-27) */
static void st_fx_base_fix(signed char *sel, int back)
{
    int i, layer = 0;
    for (i = 0; i < st_nfx; i++) layer |= st_fx[i].lay == 1 && sel[i] > 0;
    for (i = 0; i < st_nfx; i++)
        if (st_fx[i].lay == 2 && (layer || back || st_water_tone >= 3)) sel[i] = (signed char)!layer;
}
/* the choice with effect i at state v: over the budget? */
static int st_fx_over(int i, signed char v)
{
    signed char sel[FX_MAX];
    memcpy(sel, st_fx_sel, sizeof sel);
    sel[i] = v;
    return v > 0 && st_fx_cost(sel) > st_fx_limit;
}
static int st_fx_combo_cost(int k)           /* the choice once duo k is on */
{
    signed char sel[FX_MAX];
    int i;
    memcpy(sel, st_fx_sel, sizeof sel);
    for (i = 0; i < st_nfx; i++)
        if (st_fxc[k].sel[i] == '0' || st_fxc[k].sel[i] == '1') sel[i] = (signed char)(st_fxc[k].sel[i] == '1');
    return st_fx_cost(sel);
}
static int st_fx_differs(void)
{
    int i;
    for (i = 0; i < st_nfx; i++) if (st_fx_sel[i] != st_fx[i].pc) return 1;
    return 0;
}

/* a choice as the PC reads it: water '1,24d', weather '38:low,52b' */
static void st_fx_strings(const signed char *sel, char *w, int ws, char *t, int ts)
{
    static const char *const zone[4] = { "", "all", "low", "high" };
    int i, nw = 0, nt = 0;
    w[0] = t[0] = 0;
    for (i = 0; i < st_nfx; i++) {
        if (sel[i] <= 0) continue;
        if (st_fx[i].menu == 'w') nw += snprintf(w + nw, ws - nw, "%s%s", nw ? "," : "", st_fx[i].id);
        else if (st_fx[i].kind == 's' || st_fx[i].kind == 'w') nt += snprintf(t + nt, ts - nt, "%s%s", nt ? "," : "", st_fx[i].id);
        else nt += snprintf(t + nt, ts - nt, "%s%s:%s", nt ? "," : "", st_fx[i].id, zone[sel[i]]);
        if (nw >= ws || nt >= ts) break;
    }
}
/* the preview's key for a choice on the view shown (tds.fxprev_ask writes the same) */
static void st_fxp_key_rot(const signed char *sel, int rot, char *k, int n)
{
    char w[300], t[300];
    st_fx_strings(sel, w, sizeof w, t, sizeof t);
    snprintf(k, n, "%03d:%d:%s:%s", st_map, rot, w, t);
}
static void st_fxp_key_of(const signed char *sel, char *k, int n) { st_fxp_key_rot(sel, st_rot, k, n); }
/* the console films it itself (host_3ds.c fl_service, user 2026-12-16) when the PC has pushed
   the map's battle and plan (fxprev.push: studio/fxprev/NNN/), and no timeline records (a film
   swaps the calculator): 1 asked. A choice made while a film runs waits for it (st_fxl_want). */
static signed char st_fxl_want[FX_MAX], st_fxl_sel[FX_MAX];   /* (st_fxl_sel: the film's choice) */
static int st_fxl_wanted;
static int st_fxl_void;                       /* the film under way is of a map since changed: thrown away */
/* what the films must be of (map.txt fxkey=, fxprev._key: the map's look, water, units...), "?"
   from a change made here until the PC's push names it, "" with an older Studio. A film or a
   battle of another route shows the map as it was (user 2026-12-27: Lenalia's water stayed grey
   after its scales were approved, the console filming the battle it held) */
static char st_fxp_route[24];
static unsigned st_fxp_gen = ~0u;             /* fxprev.txt's writes when it was read */
static void st_fxp_route_set(const char *route)
{
    int i, same = !strcmp(route, st_fxp_route), named = st_fxp_route[0] == '?' && strcmp(route, "?");
    snprintf(st_fxp_route, sizeof st_fxp_route, "%s", route);
    if (same || named) return;                /* named: the films were dropped when it changed */
    st_fxp_release();
    for (i = 0; i < 4; i++) { free(st_fxpc[i].a.fr); free(st_fxpc[i].a.cov); memset(&st_fxpc[i], 0, sizeof st_fxpc[i]); }
    st_fxp_key[0] = st_fxp_asked[0] = 0; st_fxp_gen = ~0u;
    st_fxl_wanted = 0;
    if (fl.state != FL_IDLE) { st_fxl_void = 1; fl.cancel = 1; }
    st_dirty_top = 1;
}
static int st_fxl_fresh(const char *path)     /* the console's plan is of the route in force */
{
    char line[96], key[24] = "";
    FILE *f;
    if (!st_fxp_route[0]) return 1;
    if (!(f = fopen(path, "r"))) return 0;
    while (!key[0] && fgets(line, sizeof line, f)) sscanf(line, "key %23s", key);
    fclose(f);
    return !strcmp(key, st_fxp_route);
}
/* rot: the view to film; bg: ahead of time (the other kept views, user 2026-12-18: "tu peux
   pas le mettre en cache"), the view shown left as it is */
static int st_fxl_ask(const signed char *sel, const char *k, int rot, int bg)
{
    char plan[64], path[120], w[300], t[300];
    struct stat sb;
    snprintf(plan, sizeof plan, "studio/fxprev/%03d/plan.txt", st_map);
    snprintf(path, sizeof path, ROOT "/%s", plan);
    if (stat(path, &sb) || session_recording() || !st_fxl_fresh(path)) return 0;
    if (fl.state == FL_ASKED || fl.state == FL_RUN) {
        if (bg) return 0;
        memcpy(st_fxl_want, sel, sizeof st_fxl_want); st_fxl_wanted = 1;
        if (strcmp(k, fl.key)) fl.cancel = 1;
        snprintf(st_fxp_asked, sizeof st_fxp_asked, "%s", k);
        return 1;
    }
    st_fx_strings(sel, w, sizeof w, t, sizeof t);
    LightLock_Lock(&emu_lock);
    fxfilm_free(fl.film); fl.film = NULL;
    snprintf(fl.plan, sizeof fl.plan, "%s", plan);
    snprintf(fl.key, sizeof fl.key, "%s", k);
    snprintf(fl.water, sizeof fl.water, "%s", w);
    snprintf(fl.weather, sizeof fl.weather, "%s", t);
    fl.rot = rot; fl.frames = config_get_int("fxfilm_frames", 60); fl.cancel = 0;
    fl.state = FL_ASKED;
    LightLock_Unlock(&emu_lock);
    memcpy(st_fxl_sel, sel, sizeof st_fxl_sel);
    if (!bg) snprintf(st_fxp_asked, sizeof st_fxp_asked, "%s", k);
    st_dirty_top = 1;
    return 1;
}
/* the console's film, when the emulation thread has made it: into st_fxp */
static void st_fxl_poll(void)
{
    int st = fl.state;
    if (st != FL_DONE && st != FL_FAILED) return;
    LightLock_Lock(&emu_lock);
    if (st_fxl_void) st = FL_FAILED;
    else if (fl.state == FL_DONE && fl.film) {
        FxFilm *f = fl.film;
        StFxpSlot *c = &st_fxpc[fl.rot & 3];
        StFxAnim *a = &c->a;
        int i, show = (fl.rot & 3) == st_rot;   /* a view filmed ahead stays in its slot */
        if (show) st_fxp_release();
        for (i = 0; i < 4; i++)               /* another choice's films go; this view's is new */
            if (i == (fl.rot & 3) || (st_fxpc[i].a.fr && !st_fxp_same_choice(st_fxpc[i].key, fl.key))) {
                if (st_fxp_shared && st_fxp.fr == st_fxpc[i].a.fr) st_fxp_release();
                free(st_fxpc[i].a.fr); free(st_fxpc[i].a.cov); memset(&st_fxpc[i], 0, sizeof st_fxpc[i]);
            }
        a->fr = f->fr; a->cov = f->cov; a->w = f->w; a->h = f->h; a->n = f->n;
        a->ms = 70; a->tw = f->w < FX_W ? f->w : FX_W; a->th = f->h < FX_H ? f->h : FX_H;
        c->r[0] = f->rx0; c->r[1] = f->ry0; c->r[2] = f->rx1; c->r[3] = f->ry1;
        snprintf(c->key, sizeof c->key, "%s", fl.key);
        f->fr = f->cov = NULL; fxfilm_free(f); fl.film = NULL;
        if (show) {
            char m[64];
            st_fxp_cached(c->key);
            snprintf(m, sizeof m, "Effets filmés en %.1f s", fl.ms / 1000.0);
            st_say(m);
        }
    } else if (fl.state == FL_FAILED && strcmp(fl.err, "cancelled")) {
        char m[140];
        session_log("fxfilm failed: %s", fl.err);
        snprintf(m, sizeof m, "Film de la console impossible (%.80s) : le PC calcule", fl.err);
        st_say(m);
        st_fxp_asked[0] = 0;                     /* the PC is asked next time (st_fxp_ask) */
        st_fxl_off = 1;
    }
    fl.state = FL_IDLE; st_fxl_void = 0;
    LightLock_Unlock(&emu_lock);
    st_dirty_top = 1;
    /* the choice made while that film ran: st_fxl_ask named it asked, so it must be forgotten
       or st_fxp_ask returns at once and nothing ever films it (user 2026-12-20: Miroir de la
       rive chosen while a view was filmed ahead stayed on "se calcule…") */
    if (st_fxl_wanted) { st_fxl_wanted = 0; st_fxp_asked[0] = 0; st_fxp_ask(st_fxl_want); }
    else if (st == FL_DONE) {                 /* the other kept views of the same choice, ahead */
        int r, i;
        for (i = 1; i < 4; i++) {
            char k[400];
            int have = 0, j;
            r = (st_rot + i) & 3;
            if (!st_w[1][r]) continue;
            st_fxp_key_rot(st_fxl_sel, r, k, sizeof k);
            for (j = 0; j < 4; j++) have |= st_fxpc[j].a.fr && !strcmp(st_fxpc[j].key, k);
            if (!have && st_fxl_ask(st_fxl_sel, k, r, 1)) break;
        }
    }
}

/* an effect over a baked pattern the map does not have (studio/effects.py NEEDS): the views bake the shore's reflection, a battle
   only the PC builds (fxprev.route mirror=True); the console's own battle (fxprev.push) has
   none, so its film would ripple plain water (user 2026-12-20: "ça ne rend pas du tout un
   mirroir") */
static int st_fx_mirrored(const signed char *sel)
{
    int i, own = 0;                           /* what the pushed battle has baked: 1 the shore, 2 pebbles */
    for (i = 0; i < st_nfxm; i++)
        if (st_fxm[i].on) own = !strncmp(st_fxm[i].id, "mirror", 6) ? 1 : strstr(st_fxm[i].id, "pebbles") ? 2 : 0;
    for (i = 0; i < st_nfx; i++)
        if (sel[i] > 0 && st_fx[i].menu == 'w'
            && ((own != 1 && !strncmp(st_fx[i].id, "29", 2)) || (own != 2 && (!strcmp(st_fx[i].id, "11") || !strcmp(st_fx[i].id, "32"))))) return 1;
    return 0;
}

/* ask for the choice drawn on the real map, once per choice: the console's film, else the PC */
static void st_fxp_ask(const signed char *sel)
{
    char k[400], w[300], t[300], r[8];
    st_fxp_key_of(sel, k, sizeof k);
    if (!strcmp(k, st_fxp_asked) || !strcmp(k, st_fxp_key) || st_fxp_cached(k)) return;
    if (!st_fxl_off && !st_fx_mirrored(sel) && st_fxl_ask(sel, k, st_rot, 0)) return;
    st_fx_strings(sel, w, sizeof w, t, sizeof t);
    snprintf(r, sizeof r, "%d", st_rot);
    if (!st_out("fxprev", "water", w, "weather", t, 0, r)) {
        snprintf(st_fxp_asked, sizeof st_fxp_asked, "%s", k);
        if (!strcmp(k, st_fxp_errkey)) st_fxp_errkey[0] = 0;   /* asked again: its failure is old */
        st_fxp_t0 = osGetTime();
        st_dirty_top = 1;
    }
}
/* studio/fxprev.fxa when it is new; 1 when it is the film of this choice */
static int st_fxp_ready(const signed char *sel)
{
    unsigned g = api_fs_gen("studio/fxprev.txt");
    char k[400];
    st_fxl_poll();
    if (g != st_fxp_gen) {
        FILE *f = fopen(ROOT "/studio/fxprev.txt", "r");
        u32 n;
        u8 *b;
        st_fxp_gen = g;
        st_fxp_key[0] = 0;
        st_fxp_release();
        if (f) {
            char c[128];                         /* the camera's line, or the PC's "!why" */
            if (fgets(st_fxp_key, sizeof st_fxp_key, f)) { char *e = strpbrk(st_fxp_key, "\r\n"); if (e) *e = 0; }
            st_fxp_x = st_fxp_y = 0;
            st_fxp_r[0] = st_fxp_r[1] = 0; st_fxp_r[2] = st_fxp_r[3] = 9999;
            if (fgets(c, sizeof c, f)) {
                if (c[0] == '!') {               /* the PC could not render it: why, no film */
                    char *e = strpbrk(c, "\r\n");
                    if (e) *e = 0;
                    snprintf(st_fxp_errkey, sizeof st_fxp_errkey, "%s", st_fxp_key);
                    snprintf(st_fxp_err, sizeof st_fxp_err, "%s", c + 1);
                    st_fxp_key[0] = 0;
                } else sscanf(c, "%d %d %d %d %d %d", &st_fxp_x, &st_fxp_y,
                              &st_fxp_r[0], &st_fxp_r[1], &st_fxp_r[2], &st_fxp_r[3]);
            }
            if (st_fxp_route[0] && st_fxp_route[0] != '?') {   /* the third line: its route */
                char *e;
                if (!fgets(c, sizeof c, f)) c[0] = 0;
                if ((e = strpbrk(c, "\r\n"))) *e = 0;
                if (strcmp(c, st_fxp_route)) st_fxp_key[0] = 0;
            }
            fclose(f);
        }
        if (st_fxp_key[0] && (b = slurp(ROOT "/studio/fxprev.fxa", &n))) { if (!st_fx_decode(&st_fxp, b, n, 1)) st_fxp_key[0] = 0; free(b); }
    }
    st_fxp_key_of(sel, k, sizeof k);
    return st_fxp.fr && !strcmp(k, st_fxp_key);
}

/* the page's choice to the PC */
static void st_fx_send(void)
{
    char w[300], t[300];
    int i;
    if (!st_fx_dirty || !st_fx_differs()) { st_fx_dirty = 0; return; }
    st_fx_strings(st_fx_sel, w, sizeof w, t, sizeof t);
    if (!st_out("fx", "water", w, "weather", t, 0, NULL)) {
        for (i = 0; i < st_nfx; i++) st_fx[i].pc = st_fx_sel[i];
        st_fx_dirty = 0;
        st_say("Effets envoyés au PC");
    }
}

/* ---- the animations: studio/fx/ID.fxa, decoded whole, the last FX_CACHE kept ---- */
/* big: the preview's film (fxprev.py), any size up to FX_PREV_W x FX_PREV_H; else a tile, 160x100 */
static int st_fx_decode(StFxAnim *a, const u8 *b, u32 n, int big)
{
    u32 i = 20;
    int k, w, h, fr;
    u32 fs;
    if (n < 20 || memcmp(b, "FXA1", 4)) return 0;
    w = b[4] | b[5] << 8; h = b[6] | b[7] << 8; fr = b[8] | b[9] << 8;
    a->ms = b[10] | b[11] << 8; a->cx = b[12] | b[13] << 8; a->cy = b[14] | b[15] << 8;
    a->tw = b[16] | b[17] << 8; a->th = b[18] | b[19] << 8;
    if (big == 1 ? w <= 0 || w > FX_PREV_W || w & 3 || h <= 0 || h > FX_PREV_H : w != FX_W || h != FX_H) return 0;
    /* big 2: a scene's TI film (studio_scn.inc), up to 1200 frames = 4.8 MB */
    if (fr <= 0 || fr > (big == 2 ? 1200 : 240) || a->ms < 20 || a->cx + a->tw > w || a->cy + a->th > h) return 0;
    a->w = w; a->h = h; fs = (u32)w * h / 4;
    if (!(a->fr = malloc((size_t)fr * fs))) return 0;
    for (k = 0; k < fr; k++) {
        u8 *d = a->fr + (size_t)k * fs;
        u32 len, o = 0, j, end;
        if (i + 4 > n) goto bad;
        len = b[i] | b[i + 1] << 8 | b[i + 2] << 16 | (u32)b[i + 3] << 24;
        i += 4; end = i + len;
        if (end > n) goto bad;
        for (j = i; j < end && o < fs;) {
            u32 c = b[j++], m;
            if (c < 128) { m = c + 1; if (j + m > end || o + m > fs) goto bad; memcpy(d + o, b + j, m); j += m; }
            else { m = c - 126; if (o + m > fs) goto bad; memset(d + o, 0, m); }
            o += m;
        }
        if (o != fs) goto bad;
        if (k) for (o = 0; o < fs; o++) d[o] ^= d[(int)o - (int)fs];
        i = end;
    }
    a->n = fr;
    return 1;
bad:
    free(a->fr); a->fr = NULL;
    return 0;
}

static StFxAnim *st_fx_anim_of(const char *id)
{
    char rel[60], path[120];
    StFxAnim *a = NULL;
    unsigned gen;
    int i;
    snprintf(rel, sizeof rel, "studio/fx/%s.fxa", id);
    gen = api_fs_gen(rel);
    for (i = 0; i < FX_CACHE; i++)
        if (!strcmp(st_fxa[i].id, id)) { a = &st_fxa[i]; break; }
    if (a && a->gen == gen && (a->fr || a->missing)) { a->used = ++st_fx_use; return a->fr ? a : NULL; }
    if (!a) {                                 /* the slot used longest ago */
        a = &st_fxa[0];
        for (i = 1; i < FX_CACHE; i++) if (st_fxa[i].used < a->used) a = &st_fxa[i];
    }
    free(a->fr);
    memset(a, 0, sizeof *a);
    snprintf(a->id, sizeof a->id, "%s", id);
    a->gen = gen; a->used = ++st_fx_use;
    {
        u32 n;
        u8 *b;
        snprintf(path, sizeof path, ROOT "/%s", rel);
        b = slurp(path, &n);
        if (!b || !st_fx_decode(a, b, n, 0)) a->missing = 1;
        free(b);
    }
    return a->fr ? a : NULL;
}

/* frame f of an animation, from (sx, sy) w x h, at (x, y) scaled by s */
static void st_fx_blit(const StFxAnim *a, int f, int sx, int sy, int w, int h, int x, int y, int s)
{
    const u8 *fr = a->fr + (size_t)(f % a->n) * FX_FS(a);
    int i, j, u, v;
    for (j = 0; j < h; j++) {
        const u8 *row = fr + (sy + j) * (a->w / 4);
        for (i = 0; i < w; i++) {
            int px = sx + i;
            u16 c = st_c565[row[px >> 2] >> (6 - 2 * (px & 3)) & 3];
            if (s == 1) pset(x + i, y + j, c);
            else for (v = 0; v < s; v++) for (u = 0; u < s; u++) pset(x + i * s + u, y + j * s + v, c);
        }
    }
}
static int st_fx_frame(const StFxAnim *a) { return (int)((osGetTime() / (unsigned long long)a->ms) % (unsigned long long)a->n); }

/* the scroll state, a badge: ❄ held, ◐ lightened, ✓ live, · baked in the view */
static void st_fx_badge(int x, int y, char scroll)
{
    const char *s = scroll == 'H' ? "❄" : scroll == 'L' ? "◐" : scroll == 'V' ? "✓" : "·";
    u16 bg = scroll == 'H' ? RGB(60, 110, 200) : scroll == 'L' ? RGB(210, 130, 20) : scroll == 'V' ? C_OK : RGB(90, 90, 96);
    round_rect(x, y, 15, 13, 5, bg);
    text_c(&font_small, x, y, 15, s, RGB(255, 255, 255));
}
static const char *st_fx_scroll_fr(char scroll)
{
    return scroll == 'H' ? "❄ gelé au scroll" : scroll == 'L' ? "◐ allégé au scroll" : scroll == 'V' ? "✓ vivant au scroll" : "cuit dans la vue";
}
static void st_fx_k(char *t, size_t n, int cycles) { snprintf(t, n, "%dk", (cycles + 500) / 1000); }

/* the budget as a bar: the choice's cycles against the limit (a proposal's) and the peak's free cycles */
static void st_fx_bar(int x, int y, int w, int h, int cost, int vertical)
{
    int max = st_fx_peak * 3 / 2, fillw = (int)((long long)cost * (vertical ? h : w) / max);
    u16 c = cost <= st_fx_limit ? C_OK : cost <= st_fx_peak ? C_WARN : C_DANGER;
    int lim = (int)((long long)st_fx_limit * (vertical ? h : w) / max), pk = (int)((long long)st_fx_peak * (vertical ? h : w) / max);
    if (fillw > (vertical ? h : w)) fillw = vertical ? h : w;
    fill(x, y, w, h, RGB(40, 43, 52));
    if (vertical) {
        fill(x, y + h - fillw, w, fillw, c);
        fill(x - 3, y + h - lim, w + 6, 1, C_TXT); fill(x - 3, y + h - pk, w + 6, 2, C_DANGER);
    } else {
        fill(x, y, fillw, h, c);
        fill(x + lim, y - 2, 1, h + 4, C_TXT); fill(x + pk, y - 2, 2, h + 4, C_DANGER);
    }
}

/* the footer of the Eau, Duos and Météo tabs: the pages, the lists (Cohérents / Tout), Vider,
   the budget */
static void st_fx_footer(int pg, int pages)
{
    char t[60];
    int cost = st_fx_cost(st_fx_sel), i, any = 0;
    for (i = 0; i < st_nfx; i++) any |= st_fx_sel[i] > 0;   /* the glints too (user 2026-12-16) */
    fill(0, 225, BOT_W, 15, C_BG);
    text(&font_small, 4, 227, pages > 1 ? "◀" : "", C_TXT);
    snprintf(t, sizeof t, "%d/%d", pg + 1, pages ? pages : 1);
    text(&font_small, 16, 227, t, C_MUTED);
    button(46, 225, 62, 15, st_fx_all ? "Tout" : "Cohérents", st_fx_all ? 0 : 1);
    button(111, 225, 44, 15, "Vider", any ? 3 : 0);
    st_fx_bar(160, 231, 70, 6, cost, 0);
    st_fx_k(t, sizeof t, cost);
    snprintf(t + strlen(t), sizeof t - strlen(t), "/%dk%s", (st_fx_limit + 500) / 1000, st_fx_dirty && st_fx_differs() ? "●" : "");
    text(&font_small, 234, 227, t, cost <= st_fx_limit ? C_TXT : C_WARN);
    text_r(&font_small, BOT_W - 4, 227, pages > 1 ? "▶" : "", C_TXT);
}
/* a tap on the footer: 1 when it took it; *pg turned in pages */
static int st_fx_footer_touch(int x, int y, int *pg, int pages)
{
    int i;
    if (y < 225) return 0;
    if (hit(x, y, 46, 225, 62, 15)) { st_fx_all ^= 1; st_fx_pg[0] = st_fx_pg[1] = st_fx_cpg = 0; return 1; }
    if (hit(x, y, 111, 225, 44, 15)) {        /* everything off at once, the glints too */
        for (i = 0; i < st_nfx; i++) st_fx_sel[i] = 0;
        st_fx_base_fix(st_fx_sel, 0);
        st_fx_dirty = 1; st_dirty_top = 1;
        st_fxp_due = osGetTime() + 600;
        st_say("Tous les effets retirés, reflets compris");
        return 1;
    }
    if (pages > 1 && (x < 46 || x >= 296)) *pg = (*pg + (x < 46 ? pages - 1 : 1)) % pages;
    return 1;
}
/* the user's rating on a tile (effects.RANKS; not rated: nothing) */
static void st_fx_rank(int x, int y, int r)
{
    static const char *const label[5] = { "top", "moyen", "", "bof", "inutile" };
    int w = text_w(&font_small, label[r]) + 8;
    round_rect(x, y, w, 13, 5, r == 0 ? C_OK : r == 1 ? RGB(90, 110, 150) : C_WARN);
    text(&font_small, x + 4, y, label[r], RGB(20, 20, 24));
}
/* a tile greyed: choosing it would go over the budget */
static void st_fx_grey(int x0, int y0)
{
    int x, y;
    for (y = y0 + 2; y < y0 + FX_CELL_H - 18; y++)
        for (x = x0 + 2 + (y & 1); x < x0 + FX_CELL_W - 4; x += 2) pset(x, y, RGB(70, 72, 80));
    round_rect(x0 + 24, y0 + 22, 56, 14, 5, RGB(20, 20, 24));
    text_c(&font_small, x0 + 24, y0 + 22, 56, "budget", C_WARN);
}

/* ---- the bottom screen ---- */
static void studio_draw_fx(void)
{
    char t[120];
    int i;
    header("Effets", C_ACCENT);
    for (i = 0; i < ST_FX_NTAB; i++) button(ST_FX_TABS[i].x, 3, ST_FX_TABS[i].w, 20, ST_FX_TABS[i].label, st_fx_tab == ST_FX_TABS[i].tab ? 1 : 0);
    button(264, 3, 52, 20, "Retour", 0);
    if (!st_nfx) {
        text_wrap(&font_body, 10, 40, 300, 3, "Pas de catalogue d'effets pour cette carte : le PC ne l'a pas encore envoyé.", C_MUTED);
        return;
    }
    if (st_fx_tab == 4) {                    /* the baked pattern: one a map */
        for (i = 0; i < st_nfxm; i++) {
            int y = 30 + i * 27;
            round_border(4, y, 312, 25, 6, st_fxm[i].on ? C_BORDER : C_SURF, st_fxm[i].on ? C_OK : C_BORDER);
            text(&font_bold, 10, y + 5, st_fxm[i].name, st_fxm[i].on ? C_OK : C_TXT);
            text_wrap(&font_small, 136, y + 6, 176, 1, st_fxm[i].what, C_MUTED);
        }
        text_wrap(&font_small, 8, 222, 304, 1, "Peint dans l'eau des vues : toujours là, sans coût.", C_MUTED);
        return;
    }
    if (st_fx_tab == 2) {                    /* Claude's sets (effects.propose): preview, then pick */
        int now = -1;
        if (!st_nfxs) {
            text_wrap(&font_body, 10, 36, 300, 2, "Aucune proposition d'effets sur cette carte.", C_MUTED);
            if (st_ask_fx) text_wrap(&font_body, 10, 80, 300, 2, "● Demandées à Claude : la session ouverte les calcule.", C_ACCENT);
            else button(60, 80, 200, 30, "Demander à Claude", 1);
        }
        for (i = 0; i < st_nfxs; i++) {      /* is a set the PC's choice? */
            int k, same = 1;
            for (k = 0; k < st_nfx && same; k++) same = (st_fxs[i].sel[k] - '0') == st_fx[k].pc;
            if (same) now = i;
        }
        for (i = 0; i < st_nfxs; i++) {
            int rh = 34, y = 29 + i * rh, by = y + 2;
            int on = 1, k;
            for (k = 0; k < st_nfx && on; k++) on = (st_fxs[i].sel[k] - '0') == st_fx_sel[k];
            round_border(4, y, 312, rh - 3, 6, on ? C_BORDER : C_SURF, i == now ? C_OK : C_BORDER);
            st_fx_k(t, sizeof t, st_fxs[i].cycles);
            text_wrap(&font_bold, 10, y + 1, 150, 1, st_fxs[i].name, C_TXT);
            text_r(&font_small, 200, y + 3, t, st_fxs[i].cycles <= st_fx_limit ? C_OK : C_WARN);
            text_wrap(&font_small, 10, y + 17, 192, 1, i == now ? "✓ en vigueur" : st_fxs[i].note, i == now ? C_OK : C_MUTED);
            button(208, by, 48, 26, "Voir", on ? 1 : 0);
            button(260, by, 52, 26, "Choisir", 3);
        }
        if (st_nfxs) button(8, 204, 64, 28, st_ask_fx ? "● Claude" : "Refaire", 0);
        button(76, 204, 84, 28, st_fx_dw[0] ? st_fx_dw : "Météo", 0);   /* the random draws */
        button(164, 204, 60, 28, "Design", 0);
        button(228, 204, 84, 28, ST_FX_DOPTL[st_fx_dopt], st_fx_dopt ? 1 : 0);
        return;
    }
    if (st_fx_tab == 3) {                    /* the water duos and trios: a tile each */
        int nc = st_fxc_count(), pages = (nc + 8) / 9;
        if (st_fx_cpg >= pages) st_fx_cpg = pages ? pages - 1 : 0;
        if (!nc) text_wrap(&font_body, 10, 40, 300, 3, st_nfxc ? "Aucun duo cohérent avec cette carte : touche « Tout »." : "Pas de duos d'effets envoyés par le PC.", C_MUTED);
        for (i = 0; i < 9 && st_fx_cpg * 9 + i < nc; i++) {
            int ci = st_fxc_nth(st_fx_cpg * 9 + i);
            const StFxCombo *c = &st_fxc[ci];
            int x0 = 1 + (i % 3) * FX_CELL_W, y0 = FX_GRID_Y + (i / 3) * FX_CELL_H, on = st_fx_combo_on(c), w;
            StFxAnim *a;
            fill(x0, y0, FX_CELL_W - 2, FX_CELL_H - 2, on ? C_OK : C_BORDER);
            fill(x0 + 2, y0 + 2, FX_CELL_W - 6, FX_CELL_H - 6, RGB(255, 255, 255));
            if ((a = st_fx_anim_of(c->file)))
                st_fx_blit(a, st_fx_frame(a), a->cx, a->cy, FX_CELL_W - 6, FX_CELL_H - 6 < a->th ? FX_CELL_H - 6 : a->th, x0 + 2, y0 + 2, 1);
            else text_c(&font_small, x0, y0 + 20, FX_CELL_W - 2, "pas d'aperçu", C_MUTED);
            st_fx_badge(x0 + 3, y0 + 3, c->scroll);
            st_fx_k(t, sizeof t, st_fx_anim ? c->cycles : 0);
            w = text_w(&font_small, t) + 8;
            round_rect(x0 + FX_CELL_W - 6 - w, y0 + 3, w, 13, 5, RGB(20, 20, 24));
            text(&font_small, x0 + FX_CELL_W - 2 - w, y0 + 3, t, c->cycles <= st_fx_limit ? C_TXT : C_WARN);
            if (!on && st_fx_combo_cost(ci) > st_fx_limit) st_fx_grey(x0, y0);
            fill(x0 + 2, y0 + FX_CELL_H - 17, FX_CELL_W - 6, 13, RGB(20, 20, 24));
            text_wrap(&font_small, x0 + 4, y0 + FX_CELL_H - 18, FX_CELL_W - 10, 1, c->name, c->ok ? C_TXT : C_WARN);
            if (c->rank != 2) st_fx_rank(x0 + 3, y0 + FX_CELL_H - 32, c->rank);
        }
        st_fx_footer(st_fx_cpg, pages);
        return;
    }
    {
        char menu = st_fx_tab ? 't' : 'w';
        int n = st_fx_count(menu), pages = (n + 8) / 9, pg = st_fx_pg[st_fx_tab];
        if (!n) text_wrap(&font_body, 10, 40, 300, 3, "Aucun effet cohérent avec cette carte ici : touche « Tout ».", C_MUTED);
        if (pg >= pages) pg = st_fx_pg[st_fx_tab] = pages ? pages - 1 : 0;
        for (i = 0; i < 9; i++) {
            int e = st_fx_nth(menu, pg * 9 + i), x0 = 1 + (i % 3) * FX_CELL_W, y0 = FX_GRID_Y + (i / 3) * FX_CELL_H;
            const StFx *q;
            StFxAnim *a;
            int z;
            if (e < 0) break;
            q = &st_fx[e]; z = st_fx_sel[e];
            fill(x0, y0, FX_CELL_W - 2, FX_CELL_H - 2, z > 0 ? C_OK : C_BORDER);
            fill(x0 + 2, y0 + 2, FX_CELL_W - 6, FX_CELL_H - 6, RGB(255, 255, 255));
            if ((a = st_fx_anim_of(q->id)))
                st_fx_blit(a, st_fx_frame(a), a->cx, a->cy, FX_CELL_W - 6, FX_CELL_H - 6 < a->th ? FX_CELL_H - 6 : a->th, x0 + 2, y0 + 2, 1);
            else text_c(&font_small, x0, y0 + 20, FX_CELL_W - 2, "pas d'aperçu", C_MUTED);
            st_fx_badge(x0 + 3, y0 + 3, q->scroll);
            /* a zone effect off: the price of the zone a tap gives it (st_fx_next, the budget's) */
            st_fx_k(t, sizeof t, q->menu == 'w' && !st_fx_anim ? 0 : q->c[q->menu == 'w' || q->kind == 's' || q->kind == 'w' ? 0 : (z > 0 ? z : st_fx_next(e)) - 1]);
            {
                int w = text_w(&font_small, t) + 8;
                round_rect(x0 + FX_CELL_W - 6 - w, y0 + 3, w, 13, 5, RGB(20, 20, 24));
                text(&font_small, x0 + FX_CELL_W - 2 - w, y0 + 3, t, C_TXT);
            }
            if (z <= 0 && st_fx_over(e, st_fx_next(e))) st_fx_grey(x0, y0);
            fill(x0 + 2, y0 + FX_CELL_H - 17, FX_CELL_W - 6, 13, RGB(20, 20, 24));
            {   /* a zone effect: its zone, or the one a tap gives (muted) */
                int zn = q->menu == 't' && q->kind != 's' && q->kind != 'w' ? (z > 0 ? z : q->kind == 'a' ? st_fx_next(e) : 0) : 0;
                text_wrap(&font_small, x0 + 4, y0 + FX_CELL_H - 18, FX_CELL_W - 10 - (zn ? 24 : 0), 1, q->name, q->ok ? C_TXT : C_WARN);
                if (zn) text_r(&font_small, x0 + FX_CELL_W - 6, y0 + FX_CELL_H - 18, ST_FX_ZONE[zn], z > 0 ? C_OK : C_MUTED);
            }
            if (q->rank != 2) st_fx_rank(x0 + 3, y0 + FX_CELL_H - 32, q->rank);
        }
        st_fx_footer(pg, pages);
    }
}

/* the main page's reminder (user 2026-12-16): the effects in force on this map, in one line
   over the TI picture's foot -- the glints too, or that they are off */
/* the glints off (« reflets non »: decision fx_base, or a layer in their place): the surface
   alone, but on the scales (tone 3, 4), which always keep them (mapstudio.scales). The wait before the engine's film moved them two seconds (user 2026-12-27) */
static int st_wmode(void)
{
    int i;
    if ((st_water == 1 || st_water == 2) && st_water_tone < 3)
        for (i = 0; i < st_nfx; i++)
            if (st_fx[i].lay == 2) return (st_page == 8 ? st_fx_sel[i] : st_fx[i].pc) > 0 ? st_water : 5;
    return st_water;
}
static void st_fx_reminder(int x, int y, int w)
{
    char t[240];
    int i, n = 0, glints = -1;
    if (!st_nfx) return;
    n = snprintf(t, sizeof t, "Effets : ");
    for (i = 0; i < st_nfx && n < (int)sizeof t - 2; i++) {
        if (st_fx[i].lay == 2) { glints = st_fx[i].pc > 0; continue; }
        if (st_fx[i].pc > 0) n += snprintf(t + n, sizeof t - n, "%s%s", n > 9 ? ", " : "", st_fx[i].name);
    }
    if (n == 9) n += snprintf(t + n, sizeof t - n, "aucun");
    if (glints >= 0 && n < (int)sizeof t - 2) snprintf(t + n, sizeof t - n, " · reflets %s", glints ? "oui" : "non");
    round_rect(x, y, w, 15, 5, RGB(20, 20, 24));
    text_wrap(&font_small, x + 5, y + 1, w - 10, 1, t, C_TXT);
}

/* ---- the top screen: the whole TI view with the choice drawn by the engine on it, the effect
   touched last named, the budget standing up (user 2026-12-14: "la version dézoomée pour qu'on
   voie tout", L / R turning it at once: the view's picture until its film comes, no tile) ---- */
/* the engine drew something in the film of this choice (cov NULL: the whole picture) */
static int st_fxp_drew(void)
{
    u32 i, n = ((u32)st_fxp.w * st_fxp.h + 7) / 8;
    if (!st_fxp.cov) return 1;
    for (i = 0; i < n; i++) if (st_fxp.cov[i]) return 1;
    return 0;
}

static void st_fx_top(void)
{
    char t[160];
    int cost = st_fx_cost(st_fx_sel);
    const StFxCombo *cb = st_fx_tab == 3 && st_fx_cfoc >= 0 ? &st_fxc[st_fx_cfoc] : NULL;
    const StFx *q = !cb && st_fx_focus >= 0 ? &st_fx[st_fx_focus] : NULL;
    int map = st_fxp_ready(st_fx_sel), any = 0, i, y, z = st_zoom, sy = st_sy;
    fill(0, 0, TOP_W, SCR_H, C_BG);
    for (i = 0; i < st_nfx; i++) any |= st_fx_sel[i] > 0 && st_fx[i].lay != 2;
    st_zoom = 1; st_sy = st_sy_mid();         /* the whole view, whatever the main page's zoom */
    fill(0, 0, 320, 202, RGB(255, 255, 255));
    st_picture(1, 0, 0, 320, 202);            /* st_fx_live lays the film of this page's choice on it */
    st_zoom = z; st_sy = sy;
    if (fl.state == FL_ASKED || fl.state == FL_RUN) {   /* the console films the choice */
        snprintf(t, sizeof t, "Film %d %%", fl.pct);
        round_rect(246, 186, 70, 14, 5, RGB(40, 40, 48));
        text_c(&font_small, 246, 186, 70, t, RGB(255, 255, 255));
    }
    if (cb) {
        st_fx_k(t, sizeof t, st_fx_anim ? cb->cycles : 0);
        snprintf(t + strlen(t), sizeof t - strlen(t), " · %s%s", st_fx_scroll_fr(cb->scroll), !st_fx_anim ? " · eau immobile ici" : "");
        text_wrap(&font_bold, 6, 203, 230, 1, cb->name, C_TXT);
        text_r(&font_small, 318, 205, t, cb->scroll == 'H' ? RGB(120, 170, 255) : cb->scroll == 'L' ? C_WARN : C_OK);
        text_wrap(&font_small, 6, 222, 312, 1, cb->what, C_MUTED);
    }
    {                                          /* what the picture is */
        int drew = map && any && st_fxp_drew();  /* user 2026-12-18: nothing drawn said "Rendu du moteur" */
        char k[400], b[160];
        int bad = 0;
        st_fxp_key_of(st_fx_sel, k, sizeof k);
        if (map) snprintf(b, sizeof b, "%s", !any ? "Rendu du moteur · sans effet" : drew ? "Rendu du moteur sur cette vue"
                                             : "Rendu du moteur · rien de dessiné sur cette vue");
        else if (!strcmp(k, st_fxp_errkey))      /* never a wait that cannot end (user 2026-12-20) */
            bad = 1, snprintf(b, sizeof b, "Rendu du moteur impossible : %.110s", st_fxp_err);
        else if ((fl.state == FL_ASKED || fl.state == FL_RUN) && !strcmp(k, fl.key))
            snprintf(b, sizeof b, "Image de la vue · la console filme le rendu du moteur…");
        else if (!strcmp(k, st_fxp_asked))
            snprintf(b, sizeof b, "Image de la vue · le PC calcule le rendu du moteur… %d s",
                     (int)((osGetTime() - st_fxp_t0) / 1000));
        else snprintf(b, sizeof b, "Image de la vue · le rendu du moteur se calcule…");
        while (text_w(&font_small, b) > 304 && strlen(b) > 40) {   /* the picture's width, whole UTF-8 characters */
            size_t n = strlen(b) - 1;
            while (n && ((unsigned char)b[n] & 0xC0) == 0x80) n--;
            b[n] = 0;
        }
        int w = text_w(&font_small, b);
        round_rect(4, 4, w + 12, 16, 7, bad ? RGB(150, 30, 30) : drew || (map && !any) ? RGB(20, 90, 50)
                                        : map ? RGB(150, 90, 0) : RGB(20, 20, 24));
        text(&font_small, 10, 5, b, C_TXT);
    }
    fill(0, 202, 320, SCR_H - 202, C_BG);
    if (q) {
        int z = st_fx_sel[st_fx_focus];
        st_fx_k(t, sizeof t, q->menu == 'w' && !st_fx_anim ? 0 : q->c[q->kind == 's' || q->kind == 'w' || z <= 0 ? 0 : z - 1]);
        snprintf(t + strlen(t), sizeof t - strlen(t), " · %s%s", st_fx_scroll_fr(q->scroll),
                 q->menu == 'w' && !st_fx_anim ? " · eau immobile ici" : "");
        text_wrap(&font_bold, 6, 203, 230, 1, q->name, C_TXT);
        text_r(&font_small, 318, 205, t, q->scroll == 'H' ? RGB(120, 170, 255) : q->scroll == 'L' ? C_WARN : C_OK);
        if (q->why[0]) {                       /* a hint, never a filter: it stays selectable */
            snprintf(t, sizeof t, "Déconseillé ici : %s", q->why);
            text_wrap(&font_small, 6, 222, 312, 1, t, C_WARN);
        } else text_wrap(&font_small, 6, 222, 312, 1, q->what, C_MUTED);
    }
    /* the budget: the bar grows with the choice; the white mark is a proposal's limit, the red one the peak */
    text_c(&font_small, 324, 2, 76, "Budget", C_TXT);
    st_fx_bar(350, 18, 24, 64, cost, 1);
    st_fx_k(t, sizeof t, cost);
    snprintf(t + strlen(t), sizeof t - strlen(t), "/%dk", (st_fx_limit + 500) / 1000);
    text_c(&font_small, 322, 84, 80, t, cost <= st_fx_limit ? C_OK : cost <= st_fx_peak ? C_WARN : C_DANGER);
    /* every effect on (user 2026-12-14: "voir à un endroit tous les effets activés") */
    for (i = 0, y = 0; i < st_nfx; i++) y += st_fx_sel[i] > 0;
    snprintf(t, sizeof t, "Actifs : %d", y);
    fill(324, 101, 76, 1, C_BORDER);
    text_c(&font_small, 324, 103, 76, t, C_TXT);
    for (i = 0, y = 118; i < st_nfx && y <= 226; i++) {
        char n[48];
        if (st_fx_sel[i] <= 0) continue;
        if (st_fx[i].menu == 't' && st_fx[i].kind != 's' && st_fx[i].kind != 'w')
            snprintf(n, sizeof n, "%s (%s)", st_fx[i].name, ST_FX_ZONE[st_fx_sel[i]]);
        else snprintf(n, sizeof n, "%s", st_fx[i].name);
        text_wrap(&font_small, 326, y, 72, 1, n, st_fx[i].menu == 'w' ? RGB(140, 190, 255) : C_OK);
        y += 13;
    }
    if (!any) text_c(&font_small, 324, 120, 76, "aucun", C_MUTED);
}

/* the main page after the Effets page (user 2026-12-14: back on the map's main screen "avec
   les effets sélectionnés qui run", no screen of its own): the TI picture carries the engine's
   film of the choice in force where its window stands (fxprev.overlay: the picture's pixels
   but where the effects draw). st_fx_live: the frame to draw of the film of the PC's choice on
   this view, -1 while it has not come. */
static int st_fx_live(void)
{
    signed char pc[FX_MAX];
    int i;
    if (!st_nfx) return -1;
    if (st_page == 8) return st_fxp_ready(st_fx_sel) ? st_fx_frame(&st_fxp) : -1;   /* the page's own choice */
    for (i = 0; i < st_nfx; i++) pc[i] = st_fx[i].pc;
    return st_fxp_ready(pc) ? st_fx_frame(&st_fxp) : -1;
}
/* outside what the battle's camera reaches (the film shown): the picture's pixel greyed */
static int st_fx_unseen(int ix, int iy)
{
    return ix < st_fxp_r[0] || iy < st_fxp_r[1] || ix >= st_fxp_r[2] || iy >= st_fxp_r[3];
}
/* the film's pixel at view pixel (ix, iy), or -1 outside its window */
static int st_fx_live_px(int ix, int iy, int f)
{
    int u = ix - st_fxp_x, v = iy - st_fxp_y;
    if (u < 0 || v < 0 || u >= st_fxp.w || v >= st_fxp.h) return -1;
    if (st_fxp.cov && !(st_fxp.cov[(v * st_fxp.w + u) >> 3] & 0x80 >> ((v * st_fxp.w + u) & 7))) return -1;
    return st_c565[st_fxp.fr[(size_t)f * FX_FS(&st_fxp) + v * (st_fxp.w / 4) + (u >> 2)] >> (6 - 2 * (u & 3)) & 3];
}
/* the main page asks the film of the view shown (L / R turn it), once the choice settles */
static void st_fx_main_keys(void)
{
    signed char pc[FX_MAX];
    char k[400];
    int i;
    if (!st_nfx) return;
    for (i = 0; i < st_nfx; i++) pc[i] = st_fx[i].pc;
    st_fxp_key_of(pc, k, sizeof k);
    if (!strcmp(k, st_fxp_asked) || !strcmp(k, st_fxp_key) || st_fxp_cached(k)) { st_fx_main_due = 0; return; }
    if (!st_fx_main_due) st_fx_main_due = osGetTime() + 600;
    else if (osGetTime() >= st_fx_main_due) { st_fx_main_due = 0; st_fxp_ask(pc); }
}

/* ---- touch, keys ---- */
static void st_fx_leave(void) { st_fx_send(); st_fxp_ask(st_fx_sel); }   /* the main page plays it (st_fx_live) */

static void studio_touch_fx(int x, int y)
{
    int i, back;
    for (i = 0; i < ST_FX_NTAB; i++)
        if (hit(x, y, ST_FX_TABS[i].x, 3, ST_FX_TABS[i].w, 20)) { st_fx_tab = ST_FX_TABS[i].tab; st_dirty_top = 1; return; }
    if (hit(x, y, 264, 3, 52, 20)) { st_fx_leave(); st_page = 0; st_dirty_top = 1; return; }
    if (st_fx_tab == 4) {                    /* a pattern: the PC bakes it, and takes off what does not play over it */
        i = (y - 30) / 27;
        if (y < 30 || i >= st_nfxm || st_fxm[i].on) return;
        st_fx_send();                        /* (the page's effects first: the PC pairs both) */
        if (st_out("pattern", "value", st_fxm[i].id, NULL, NULL, 0, NULL)) { st_say("écriture SD impossible"); return; }
        for (back = 0; back < st_nfxm; back++) st_fxm[back].on = back == i;
        st_fxp_route_set("?");
        st_say("Motif envoyé : le PC refait l'eau des vues");
        st_dirty_top = 1;
        return;
    }
    if (st_fx_tab == 3) {                    /* a duo: one tap sets the water to it, the next takes it off */
        int nc = st_fxc_count();
        if (st_fx_footer_touch(x, y, &st_fx_cpg, (nc + 8) / 9)) return;
        if (y >= FX_GRID_Y && y < FX_GRID_Y + 3 * FX_CELL_H && x < 3 * FX_CELL_W) {
            int c = (x - 1) / FX_CELL_W, r = (y - FX_GRID_Y) / FX_CELL_H, k = st_fxc_nth(st_fx_cpg * 9 + r * 3 + c), on;
            if (k < 0) return;
            on = st_fx_combo_on(&st_fxc[k]);
            for (i = 0, back = 0; i < st_nfx; i++) back |= on && st_fx[i].lay == 1 && st_fxc[k].sel[i] == '1';
            if (!on && st_fx_combo_cost(k) > st_fx_limit) { st_say("Budget dépassé : retire un effet d'abord"); return; }
            st_fx_cfoc = k;
            for (i = 0; i < st_nfx; i++)
                if (st_fxc[k].sel[i] == '0' || st_fxc[k].sel[i] == '1') st_fx_sel[i] = (signed char)(!on && st_fxc[k].sel[i] == '1');
            st_fx_base_fix(st_fx_sel, back);     /* its layer gone: the glints back */
            st_fx_dirty = 1;
            st_dirty_top = 1;
            st_fxp_due = osGetTime() + 600;
        }
        return;
    }
    if (st_fx_tab == 2) {
        if (!st_nfxs && !st_ask_fx && hit(x, y, 60, 80, 200, 30)) {
            if (!st_out("ask", "what", "effects", NULL, NULL, 0, NULL)) { st_ask_fx = 1; st_say("Demandé à Claude : la session ouverte propose cinq jeux d'effets"); }
            return;
        }
        if (hit(x, y, 76, 204, 84, 28) || hit(x, y, 164, 204, 60, 28) || hit(x, y, 228, 204, 84, 28)) {
            const char *what = hit(x, y, 76, 204, 84, 28) ? "weather" : "design";
            if (hit(x, y, 228, 204, 84, 28)) st_fx_dopt = (st_fx_dopt + 1) % 3;
            if (!st_out("fxdraw", "what", what, "scroll", ST_FX_DOPT[st_fx_dopt], 0, NULL))
                st_say(what[0] == 'w' ? "Tirage : une autre météo" : "Tirage : un autre design");
            st_dirty_top = 1;
            return;
        }
        if (st_nfxs && hit(x, y, 8, 204, 64, 28) && !st_ask_fx) {
            if (!st_out("ask", "what", "effects", NULL, NULL, 0, NULL)) { st_ask_fx = 1; st_say("Demandé à Claude : de nouveaux jeux d'effets"); }
            return;
        }
        for (i = 0; i < st_nfxs; i++) {
            int y0 = 29 + i * 34, k;
            if (hit(x, y, 208, y0 + 2, 48, 26) || hit(x, y, 260, y0 + 2, 52, 26)) {
                for (k = 0; k < st_nfx; k++) st_fx_sel[k] = (signed char)(st_fxs[i].sel[k] ? st_fxs[i].sel[k] - '0' : 0);
                st_fx_base_fix(st_fx_sel, 0);
                for (k = 0; k < st_nfx && st_fx_sel[k] <= 0; k++) {}
                st_fx_focus = k < st_nfx ? k : -1;
                st_dirty_top = 1;
                if (hit(x, y, 260, y0 + 2, 52, 26)) {
                    char n[8];
                    snprintf(n, sizeof n, "%d", i);
                    if (!st_out("fxpick", "i", n, NULL, NULL, 0, NULL)) {
                        for (k = 0; k < st_nfx; k++) st_fx[k].pc = st_fx_sel[k];
                        st_fx_dirty = 0;
                        snprintf(st_confirm, sizeof st_confirm, "Effets « %s » en vigueur", st_fxs[i].name);
                    }
                } else st_fx_dirty = 1;
                st_fxp_due = osGetTime() + 600;
                return;
            }
        }
        return;
    }
    if (st_fx_footer_touch(x, y, &st_fx_pg[st_fx_tab], (st_fx_count(st_fx_tab ? 't' : 'w') + 8) / 9)) return;
    if (y >= FX_GRID_Y && y < FX_GRID_Y + 3 * FX_CELL_H && x < 3 * FX_CELL_W) {
        int c = (x - 1) / FX_CELL_W, r = (y - FX_GRID_Y) / FX_CELL_H;
        int e = st_fx_nth(st_fx_tab ? 't' : 'w', st_fx_pg[st_fx_tab] * 9 + r * 3 + c);
        signed char v;
        if (e < 0) return;
        if (st_fx[e].lay == 2) {              /* the glints: on takes the layers off; off, the map ships without */
            if (st_fx_sel[e] > 0 && st_water_tone >= 3) { st_say("Les écailles gardent toujours leurs reflets"); return; }
            if (st_fx_sel[e] > 0) st_fx_sel[e] = 0;
            else {
                for (i = 0; i < st_nfx; i++) if (st_fx[i].lay == 1) st_fx_sel[i] = 0;
                st_fx_base_fix(st_fx_sel, 1);
            }
            st_fx_focus = e; st_fx_dirty = 1; st_dirty_top = 1; st_fxp_due = osGetTime() + 600;
            return;
        }
        v = st_fx_next(e);                    /* one tap on, the next off; a zone effect: its zones, then off */
        if (st_fx_sel[e] <= 0 && st_fx_over(e, v)) { st_say("Budget dépassé : retire un effet d'abord"); return; }
        if (v > 0 && st_fx_over(e, v)) v = 0; /* a dearer zone than the budget allows: off */
        st_fx_focus = e;
        back = st_fx[e].lay == 1 && st_fx_sel[e] > 0 && v <= 0;   /* a layer off: the glints back */
        st_fx_sel[e] = v;
        st_fx_base_fix(st_fx_sel, back);
        st_fx_dirty = 1;
        st_dirty_top = 1;
        st_fxp_due = osGetTime() + 600;
    }
}

static void studio_keys_fx(u32 down)
{
    unsigned long long k = osGetTime() / 70;
    if ((int)(k & 0x7FFFFFFF) != st_fx_key) {   /* the tiles' next frame (the GIFs' 70 ms) */
        st_fx_key = (int)(k & 0x7FFFFFFF);
        if (st_fx_tab != 2 && st_fx_tab != 4) bot_dirty = 1;
        st_dirty_top = 1;                     /* the top's film: the tile's, or the map's */
    }
    if (st_fxp_due && osGetTime() >= st_fxp_due) { st_fxp_due = 0; st_fxp_ask(st_fx_sel); }
    else if (!st_fxp_due && st_nfx) {        /* another view (L / R) or a choice from elsewhere: ask again */
        char k[400];
        st_fxp_key_of(st_fx_sel, k, sizeof k);
        if (strcmp(k, st_fxp_asked) && strcmp(k, st_fxp_key) && !st_fxp_cached(k)) st_fxp_due = osGetTime() + 600;
    }
    if (st_fx_tab == 3 && st_fxc_count() > 9 && (down & (KEY_DLEFT | KEY_DRIGHT))) {
        int pages = (st_fxc_count() + 8) / 9;
        st_fx_cpg = (st_fx_cpg + (down & KEY_DLEFT ? pages - 1 : 1)) % pages;
        bot_dirty = 1;
    }
    if (st_fx_tab < 2 && (down & (KEY_DLEFT | KEY_DRIGHT))) {
        int pages = (st_fx_count(st_fx_tab ? 't' : 'w') + 8) / 9;
        if (pages > 1) st_fx_pg[st_fx_tab] = (st_fx_pg[st_fx_tab] + (down & KEY_DLEFT ? pages - 1 : 1)) % pages;
        bot_dirty = 1;
    }
    if (down & (KEY_DUP | KEY_DDOWN)) {      /* the tabs in their order on the screen */
        int i = 0;
        while (i < ST_FX_NTAB - 1 && ST_FX_TABS[i].tab != st_fx_tab) i++;
        st_fx_tab = ST_FX_TABS[(i + (down & KEY_DUP ? ST_FX_NTAB - 1 : 1)) % ST_FX_NTAB].tab;
        bot_dirty = 1; st_dirty_top = 1;
    }
}
