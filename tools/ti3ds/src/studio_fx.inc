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
#define FX_FRAME (FX_W * FX_H / 4)
#define FX_CELL_W 106
#define FX_CELL_H 66
#define FX_GRID_Y 27

typedef struct {
    char menu, scroll, kind;                  /* 'w' / 't'; H L V C; a f s w */
    char id[6], name[44], what[80], why[48];  /* why: it does not suit the map (empty: it does) */
    int c[3];                                 /* cycles a frame: the whole ground (water: on), low, high */
    signed char pc;                           /* the PC's choice (0 off, 1, 2, 3) */
} StFx;
typedef struct { char name[44], note[112], sel[FX_MAX + 1]; int cycles; } StFxSet;
typedef struct { char name[44], what[80], file[16], sel[FX_MAX + 1], scroll; int cycles; } StFxCombo;
typedef struct { char id[16]; unsigned gen; int n, ms, cx, cy, tw, th, used, missing; u8 *fr; } StFxAnim;

static StFx st_fx[FX_MAX];
static int st_nfx, st_fx_limit = 77280, st_fx_peak = 96600, st_fx_anim = 1;
static signed char st_fx_sel[FX_MAX];         /* the choice on the page */
static int st_fx_dirty;                       /* the page's choice differs from the PC's, not sent yet */
static StFxSet st_fxs[FX_SETS];
static StFxCombo st_fxc[FX_COMBOS];
static int st_nfxs, st_nfxc, st_fx_tab, st_fx_pg[2], st_fx_focus = -1, st_fx_cfoc = -1, st_fx_cpg, st_fx_key = -1;
/* the tabs, left to right: water, its duos, weather, Claude (st_fx_tab 0, 3, 1, 2) */
static const struct { int x, w, tab; const char *label; } ST_FX_TABS[4] = {
    { 82, 36, 0, "Eau" }, { 120, 42, 3, "Duos" }, { 164, 48, 1, "Météo" }, { 214, 48, 2, "Claude" } };
static StFxAnim st_fxa[FX_CACHE];
static int st_fx_use;
static const char *const ST_FX_ZONE[4] = { "", "sol", "bas", "haut" };
static char st_fx_dw[24];                     /* the random draws: the weather (fx.txt D), the scroll option */
static int st_fx_dopt;                        /* 0 all, 1 scroll OK, 2 OK or degraded */
static const char *const ST_FX_DOPT[3] = { "", "ok", "degraded" }, *const ST_FX_DOPTL[3] = { "Tout", "Scroll OK", "Dégradé" };

/* studio/fx.txt, at each load; the page's own choice is kept while it is not sent */
static void st_fx_load(void)
{
    char line[400];
    FILE *f;
    int i;
    static int map = -1;
    if (st_map != map) { map = st_map; st_fx_dirty = 0; st_fx_focus = st_fx_cfoc = -1; st_fx_pg[0] = st_fx_pg[1] = st_fx_cpg = 0; }
    st_nfx = st_nfxs = st_nfxc = 0;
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

/* the effects of a menu: the i-th one's index in st_fx */
static int st_fx_count(char menu) { int i, n = 0; for (i = 0; i < st_nfx; i++) n += st_fx[i].menu == menu; return n; }
static int st_fx_nth(char menu, int k)
{
    int i;
    for (i = 0; i < st_nfx; i++) if (st_fx[i].menu == menu && !k--) return i;
    return -1;
}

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
static int st_fx_differs(void)
{
    int i;
    for (i = 0; i < st_nfx; i++) if (st_fx_sel[i] != st_fx[i].pc) return 1;
    return 0;
}

/* the page's choice to the PC: water '1,24d', weather '38:low,52b' */
static void st_fx_send(void)
{
    static const char *const zone[4] = { "", "all", "low", "high" };
    char w[300], t[300];
    int i, nw = 0, nt = 0;
    w[0] = t[0] = 0;
    if (!st_fx_dirty || !st_fx_differs()) { st_fx_dirty = 0; return; }
    for (i = 0; i < st_nfx; i++) {
        if (st_fx_sel[i] <= 0) continue;
        if (st_fx[i].menu == 'w') nw += snprintf(w + nw, sizeof w - nw, "%s%s", nw ? "," : "", st_fx[i].id);
        else if (st_fx[i].kind == 's' || st_fx[i].kind == 'w') nt += snprintf(t + nt, sizeof t - nt, "%s%s", nt ? "," : "", st_fx[i].id);
        else nt += snprintf(t + nt, sizeof t - nt, "%s%s:%s", nt ? "," : "", st_fx[i].id, zone[st_fx_sel[i]]);
        if (nw >= (int)sizeof w || nt >= (int)sizeof t) break;
    }
    if (!st_out("fx", "water", w, "weather", t, 0, NULL)) {
        for (i = 0; i < st_nfx; i++) st_fx[i].pc = st_fx_sel[i];
        st_fx_dirty = 0;
        st_say("Effets envoyés au PC");
    }
}

/* ---- the animations: studio/fx/ID.fxa, decoded whole, the last FX_CACHE kept ---- */
static int st_fx_decode(StFxAnim *a, const u8 *b, u32 n)
{
    u32 i = 20;
    int k, w, h, fr;
    if (n < 20 || memcmp(b, "FXA1", 4)) return 0;
    w = b[4] | b[5] << 8; h = b[6] | b[7] << 8; fr = b[8] | b[9] << 8;
    a->ms = b[10] | b[11] << 8; a->cx = b[12] | b[13] << 8; a->cy = b[14] | b[15] << 8;
    a->tw = b[16] | b[17] << 8; a->th = b[18] | b[19] << 8;
    if (w != FX_W || h != FX_H || fr <= 0 || fr > 240 || a->ms < 20 || a->cx + a->tw > FX_W || a->cy + a->th > FX_H) return 0;
    if (!(a->fr = malloc((size_t)fr * FX_FRAME))) return 0;
    for (k = 0; k < fr; k++) {
        u8 *d = a->fr + (size_t)k * FX_FRAME;
        u32 len, o = 0, j, end;
        if (i + 4 > n) goto bad;
        len = b[i] | b[i + 1] << 8 | b[i + 2] << 16 | (u32)b[i + 3] << 24;
        i += 4; end = i + len;
        if (end > n) goto bad;
        for (j = i; j < end && o < FX_FRAME;) {
            u32 c = b[j++], m;
            if (c < 128) { m = c + 1; if (j + m > end || o + m > FX_FRAME) goto bad; memcpy(d + o, b + j, m); j += m; }
            else { m = c - 126; if (o + m > FX_FRAME) goto bad; memset(d + o, 0, m); }
            o += m;
        }
        if (o != FX_FRAME) goto bad;
        if (k) for (o = 0; o < FX_FRAME; o++) d[o] ^= d[(int)o - FX_FRAME];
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
        if (!b || !st_fx_decode(a, b, n)) a->missing = 1;
        free(b);
    }
    return a->fr ? a : NULL;
}

/* frame f of an animation, from (sx, sy) w x h, at (x, y) scaled by s */
static void st_fx_blit(const StFxAnim *a, int f, int sx, int sy, int w, int h, int x, int y, int s)
{
    const u8 *fr = a->fr + (size_t)(f % a->n) * FX_FRAME;
    int i, j, u, v;
    for (j = 0; j < h; j++) {
        const u8 *row = fr + (sy + j) * (FX_W / 4);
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

/* ---- the bottom screen ---- */
static void studio_draw_fx(void)
{
    char t[120];
    int i;
    header("Effets", C_ACCENT);
    for (i = 0; i < 4; i++) button(ST_FX_TABS[i].x, 3, ST_FX_TABS[i].w, 20, ST_FX_TABS[i].label, st_fx_tab == ST_FX_TABS[i].tab ? 1 : 0);
    button(264, 3, 52, 20, "Retour", 0);
    if (!st_nfx) {
        text_wrap(&font_body, 10, 40, 300, 3, "Pas de catalogue d'effets pour cette carte : le PC ne l'a pas encore envoyé.", C_MUTED);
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
        int cost = st_fx_cost(st_fx_sel), pages = (st_nfxc + 8) / 9;
        if (st_fx_cpg >= pages) st_fx_cpg = pages ? pages - 1 : 0;
        if (!st_nfxc) text_wrap(&font_body, 10, 40, 300, 3, "Pas de duos d'effets envoyés par le PC.", C_MUTED);
        for (i = 0; i < 9 && st_fx_cpg * 9 + i < st_nfxc; i++) {
            int ci = st_fx_cpg * 9 + i;
            const StFxCombo *c = &st_fxc[ci];
            int x0 = 1 + (i % 3) * FX_CELL_W, y0 = FX_GRID_Y + (i / 3) * FX_CELL_H, on = st_fx_combo_on(c), w;
            StFxAnim *a;
            fill(x0, y0, FX_CELL_W - 2, FX_CELL_H - 2, on ? C_OK : ci == st_fx_cfoc ? C_ACCENT : C_BORDER);
            fill(x0 + 2, y0 + 2, FX_CELL_W - 6, FX_CELL_H - 6, RGB(255, 255, 255));
            if ((a = st_fx_anim_of(c->file)))
                st_fx_blit(a, st_fx_frame(a), a->cx, a->cy, FX_CELL_W - 6, FX_CELL_H - 6 < a->th ? FX_CELL_H - 6 : a->th, x0 + 2, y0 + 2, 1);
            else text_c(&font_small, x0, y0 + 20, FX_CELL_W - 2, "pas d'aperçu", C_MUTED);
            st_fx_badge(x0 + 3, y0 + 3, c->scroll);
            st_fx_k(t, sizeof t, st_fx_anim ? c->cycles : 0);
            w = text_w(&font_small, t) + 8;
            round_rect(x0 + FX_CELL_W - 6 - w, y0 + 3, w, 13, 5, RGB(20, 20, 24));
            text(&font_small, x0 + FX_CELL_W - 2 - w, y0 + 3, t, c->cycles <= st_fx_limit ? C_TXT : C_WARN);
            fill(x0 + 2, y0 + FX_CELL_H - 17, FX_CELL_W - 6, 13, RGB(20, 20, 24));
            text_wrap(&font_small, x0 + 4, y0 + FX_CELL_H - 18, FX_CELL_W - 10, 1, c->name, C_TXT);
        }
        fill(0, 226, BOT_W, 14, C_BG);
        text(&font_small, 6, 227, pages > 1 ? "◀" : "", C_TXT);
        text_r(&font_small, BOT_W - 6, 227, pages > 1 ? "▶" : "", C_TXT);
        snprintf(t, sizeof t, "%d/%d", st_fx_cpg + 1, pages ? pages : 1);
        text(&font_small, 24, 227, t, C_MUTED);
        st_fx_bar(64, 231, 170, 6, cost, 0);
        st_fx_k(t, sizeof t, cost);
        snprintf(t + strlen(t), sizeof t - strlen(t), " / %dk%s", (st_fx_limit + 500) / 1000, st_fx_dirty && st_fx_differs() ? " ●" : "");
        text(&font_small, 240, 227, t, cost <= st_fx_limit ? C_TXT : C_WARN);
        return;
    }
    {
        char menu = st_fx_tab ? 't' : 'w';
        int n = st_fx_count(menu), pages = (n + 8) / 9, pg = st_fx_pg[st_fx_tab], cost = st_fx_cost(st_fx_sel);
        if (pg >= pages) pg = st_fx_pg[st_fx_tab] = pages ? pages - 1 : 0;
        for (i = 0; i < 9; i++) {
            int e = st_fx_nth(menu, pg * 9 + i), x0 = 1 + (i % 3) * FX_CELL_W, y0 = FX_GRID_Y + (i / 3) * FX_CELL_H;
            const StFx *q;
            StFxAnim *a;
            int z;
            if (e < 0) break;
            q = &st_fx[e]; z = st_fx_sel[e];
            fill(x0, y0, FX_CELL_W - 2, FX_CELL_H - 2, z > 0 ? C_OK : e == st_fx_focus ? C_ACCENT : C_BORDER);
            fill(x0 + 2, y0 + 2, FX_CELL_W - 6, FX_CELL_H - 6, RGB(255, 255, 255));
            if ((a = st_fx_anim_of(q->id)))
                st_fx_blit(a, st_fx_frame(a), a->cx, a->cy, FX_CELL_W - 6, FX_CELL_H - 6 < a->th ? FX_CELL_H - 6 : a->th, x0 + 2, y0 + 2, 1);
            else text_c(&font_small, x0, y0 + 20, FX_CELL_W - 2, "pas d'aperçu", C_MUTED);
            st_fx_badge(x0 + 3, y0 + 3, q->scroll);
            st_fx_k(t, sizeof t, q->menu == 'w' && !st_fx_anim ? 0 : q->c[q->kind == 's' || q->kind == 'w' || z <= 0 ? 0 : z - 1]);
            {
                int w = text_w(&font_small, t) + 8;
                round_rect(x0 + FX_CELL_W - 6 - w, y0 + 3, w, 13, 5, RGB(20, 20, 24));
                text(&font_small, x0 + FX_CELL_W - 2 - w, y0 + 3, t, C_TXT);
            }
            fill(x0 + 2, y0 + FX_CELL_H - 17, FX_CELL_W - 6, 13, RGB(20, 20, 24));
            text_wrap(&font_small, x0 + 4, y0 + FX_CELL_H - 18, FX_CELL_W - 10 - (z > 0 && q->menu == 't' ? 24 : 0), 1, q->name, q->why[0] ? C_WARN : C_TXT);
            if (z > 0 && q->menu == 't' && q->kind != 's' && q->kind != 'w')
                text_r(&font_small, x0 + FX_CELL_W - 6, y0 + FX_CELL_H - 18, ST_FX_ZONE[z], C_OK);
        }
        fill(0, 226, BOT_W, 14, C_BG);
        text(&font_small, 6, 227, pages > 1 ? "◀" : "", C_TXT);
        text_r(&font_small, BOT_W - 6, 227, pages > 1 ? "▶" : "", C_TXT);
        snprintf(t, sizeof t, "%d/%d", pg + 1, pages ? pages : 1);
        text(&font_small, 24, 227, t, C_MUTED);
        st_fx_bar(64, 231, 170, 6, cost, 0);
        st_fx_k(t, sizeof t, cost);
        snprintf(t + strlen(t), sizeof t - strlen(t), " / %dk%s", (st_fx_limit + 500) / 1000, st_fx_dirty && st_fx_differs() ? " ●" : "");
        text(&font_small, 240, 227, t, cost <= st_fx_limit ? C_TXT : C_WARN);
    }
}

/* ---- the top screen: the effect touched last, at x2, and the budget standing up ---- */
static void st_fx_top(void)
{
    char t[160];
    int cost = st_fx_cost(st_fx_sel);
    const StFxCombo *cb = st_fx_tab == 3 && st_fx_cfoc >= 0 ? &st_fxc[st_fx_cfoc] : NULL;
    const StFx *q = !cb && st_fx_focus >= 0 ? &st_fx[st_fx_focus] : NULL;
    StFxAnim *a = cb ? st_fx_anim_of(cb->file) : q ? st_fx_anim_of(q->id) : NULL;
    fill(0, 0, TOP_W, SCR_H, C_BG);
    if (cb) {
        if (a) st_fx_blit(a, st_fx_frame(a), 0, 0, FX_W, FX_H, 0, 0, 2);
        else text_wrap(&font_body, 20, 80, 280, 3, "Pas d'aperçu pour ce duo.", C_MUTED);
        st_fx_k(t, sizeof t, st_fx_anim ? cb->cycles : 0);
        snprintf(t + strlen(t), sizeof t - strlen(t), " · %s%s", st_fx_scroll_fr(cb->scroll), !st_fx_anim ? " · eau immobile ici" : "");
        text_wrap(&font_bold, 6, 203, 230, 1, cb->name, C_TXT);
        text_r(&font_small, 318, 205, t, cb->scroll == 'H' ? RGB(120, 170, 255) : cb->scroll == 'L' ? C_WARN : C_OK);
        text_wrap(&font_small, 6, 222, 312, 1, cb->what, C_MUTED);
    }
    else if (a) st_fx_blit(a, st_fx_frame(a), 0, 0, FX_W, FX_H, 0, 0, 2);
    else text_wrap(&font_body, 20, 80, 280, 3, q ? "Pas d'aperçu pour cet effet." : "Touche une tuile : son effet s'anime ici en grand, et le choisit.", C_MUTED);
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
    st_fx_bar(350, 20, 24, 168, cost, 1);
    st_fx_k(t, sizeof t, cost);
    text_c(&font_bold, 324, 192, 76, t, cost <= st_fx_limit ? C_OK : cost <= st_fx_peak ? C_WARN : C_DANGER);
    snprintf(t, sizeof t, "limite %dk", (st_fx_limit + 500) / 1000);
    text_c(&font_small, 324, 210, 76, t, C_MUTED);
    snprintf(t, sizeof t, "pic %dk", (st_fx_peak + 500) / 1000);
    text_c(&font_small, 324, 224, 76, t, C_DANGER);
}

/* ---- touch, keys ---- */
static void st_fx_leave(void) { st_fx_send(); }

static void studio_touch_fx(int x, int y)
{
    int i;
    for (i = 0; i < 4; i++)
        if (hit(x, y, ST_FX_TABS[i].x, 3, ST_FX_TABS[i].w, 20)) { st_fx_tab = ST_FX_TABS[i].tab; st_dirty_top = 1; return; }
    if (hit(x, y, 264, 3, 52, 20)) { st_fx_leave(); st_page = 0; st_dirty_top = 1; return; }
    if (st_fx_tab == 3) {                    /* a duo: the water set to it; tapped again when on, the water off */
        if (y >= FX_GRID_Y && y < FX_GRID_Y + 3 * FX_CELL_H && x < 3 * FX_CELL_W) {
            int c = (x - 1) / FX_CELL_W, r = (y - FX_GRID_Y) / FX_CELL_H, k = st_fx_cpg * 9 + r * 3 + c, on;
            if (k >= st_nfxc) return;
            on = st_fx_combo_on(&st_fxc[k]);
            if (k != st_fx_cfoc && on) { st_fx_cfoc = k; st_dirty_top = 1; return; }   /* the one on: shown first */
            st_fx_cfoc = k;
            for (i = 0; i < st_nfx; i++)
                if (st_fxc[k].sel[i] == '0' || st_fxc[k].sel[i] == '1') st_fx_sel[i] = (signed char)(!on && st_fxc[k].sel[i] == '1');
            st_fx_dirty = 1;
            st_dirty_top = 1;
        } else if (y >= 226 && st_nfxc > 9) {   /* the pages: ◀ left half, ▶ right half */
            int pages = (st_nfxc + 8) / 9;
            st_fx_cpg = (st_fx_cpg + (x < BOT_W / 2 ? pages - 1 : 1)) % pages;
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
                return;
            }
        }
        return;
    }
    if (y >= 226) {                          /* the pages: ◀ left half, ▶ right half */
        char menu = st_fx_tab ? 't' : 'w';
        int pages = (st_fx_count(menu) + 8) / 9;
        if (pages > 1) st_fx_pg[st_fx_tab] = (st_fx_pg[st_fx_tab] + (x < BOT_W / 2 ? pages - 1 : 1)) % pages;
        return;
    }
    if (y >= FX_GRID_Y && y < FX_GRID_Y + 3 * FX_CELL_H && x < 3 * FX_CELL_W) {
        int c = (x - 1) / FX_CELL_W, r = (y - FX_GRID_Y) / FX_CELL_H;
        int e = st_fx_nth(st_fx_tab ? 't' : 'w', st_fx_pg[st_fx_tab] * 9 + r * 3 + c);
        if (e < 0) return;
        if (e != st_fx_focus && st_fx_sel[e] > 0) { st_fx_focus = e; st_dirty_top = 1; return; }   /* a chosen one: shown first */
        st_fx_focus = e;
        if (st_fx[e].menu == 'w' || st_fx[e].kind == 's' || st_fx[e].kind == 'w') st_fx_sel[e] = (signed char)!st_fx_sel[e];
        else st_fx_sel[e] = (signed char)((st_fx_sel[e] + 1) % 4);   /* the ground, the low parts, the heights, off */
        st_fx_dirty = 1;
        st_dirty_top = 1;
    }
}

static void studio_keys_fx(u32 down)
{
    unsigned long long k = osGetTime() / 70;
    if ((int)(k & 0x7FFFFFFF) != st_fx_key) {   /* the tiles' next frame (the GIFs' 70 ms) */
        st_fx_key = (int)(k & 0x7FFFFFFF);
        if (st_fx_tab != 2) bot_dirty = 1;
        if (st_fx_focus >= 0 || (st_fx_tab == 3 && st_fx_cfoc >= 0)) st_dirty_top = 1;
    }
    if (st_fx_tab == 3 && st_nfxc > 9 && (down & (KEY_DLEFT | KEY_DRIGHT))) {
        int pages = (st_nfxc + 8) / 9;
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
        while (i < 3 && ST_FX_TABS[i].tab != st_fx_tab) i++;
        st_fx_tab = ST_FX_TABS[(i + (down & KEY_DUP ? 3 : 1)) % 4].tab;
        bot_dirty = 1; st_dirty_top = 1;
    }
}
