/* The FFT map Studio on the 3DS (games/fft/STUDIO_PLAN.md P2, "A 3DS client"): included by
   host_3ds.c after its drawing toolkit. The PC pushes one map (`fft-studio push-3ds N`):
     studio/map.txt                 key=value: map, name, light, head (the verdict's line)
     studio/ps1-R.bin, ti-R.bin     the four views: "T3TH" u16 w, h, RGB565 little-endian rows
     studio/notes.txt               pins already on the map: id TAB view TAB x TAB y TAB state TAB text
     studio/props.txt               proposals waiting: key TAB value TAB author TAB note
     studio/trial.txt               Rip + test's last result, one line (trial.py headline)
     studio/ship.txt                Livrer's state (studio/ship.py): state TAB line, then its rows
     studio/looks.txt               looks proposed side by side (look.propose): name TAB wire TAB note
     studio/asks.txt                requests to the open Claude session still waiting (ms.ask): what TAB note id
     studio/maps.txt                the maps it may ask for: map TAB light TAB name
     studio/scenes.txt              Cartes > Scènes: the maps only scenes use (tds.scenes_list):
                                    map TAB name TAB chapter TAB 'id ch.N trigger' joined by ';'
     studio/lk-R.bin                each view's look kit (lookkit.h): a Look tap redraws the
                                    TI views here, the PC's pixels, before the PC answers
   The PS1 view is on the top screen and the TI view on the bottom one (X swaps them at any
   time); L/R turn the view, Y zooms both x2 around the same point, the d-pad pans, SELECT
   shows the whole map at once (the four PS1 views on top, the four TI ones below; a touch
   opens one). A touch on the bottom picture pins a point; the note is typed (A or the
   pencil) or dictated (the microphone, SamWhispers through the paired gateway) and says
   which side it is about (PS1 or TI: both pictures are pixel-aligned, so one point means the
   same place on both). Without a point the note is about the whole map (x = y = -1); a
   stroke around something outlines it (a region: the PC lists what is inside). Décis.
   shows the map's sheet on the top screen (studio/info.txt: story, light and why, every
   concession, rip state), the rip state buttons, Notes (every note of the map, sent at
   once, answered by the PC) and Cartes (the whole catalogue, studio/maps.txt; its Scènes
   button lists the maps only scenes use, studio/scenes.txt: a touch shows the map's scenes
   on the top screen, nothing is ripped). ZL/ZR
   ask for the previous/next map, the C-stick zooms, START recentres.
   Each note, decision and rip state the user gives is written as one file in studio/out/,
   which the PC collects (`fft-studio pull-3ds`, or `serve --3ds`) and deletes: nothing is
   appended to a file the PC may be reading. The sync (`fft-studio sync`, `serve --3ds`)
   makes the two clients interchangeable: what the web client or Claude changes is pushed
   again (only the files that changed) and the open map reloads in place, the view kept;
   another map is asked for from Décis. > Cartes (an "open" file the sync answers).
   /studio?act=... (api.c) drives every action, so Claude checks the mode without a stylus. */

#include "lookkit.h"

#define ST_MAXH 240
#define ST_PINS 64
#define ST_PROPS 8
#define ST_MAPS 128
#define ST_REG 32                            /* points kept of an outline */
#define ST_INFO 24                           /* lines of the map sheet */
#define ST_SCN 48                            /* Cartes > Scènes (tds.ST_SCN) */
#define ST_SCN_SC 6                          /* the scenes kept a map (tds.ST_SCN_SCENES) */
typedef struct { int map, nsc; char name[44], chap[4], sc[ST_SCN_SC][32], rip[ST_SCN_SC][4]; } StScn;
typedef struct { int id, rot, x, y, rn, asked; short rx[ST_REG], ry[ST_REG]; char kind[4], state[12], text[120]; } StPin;
static int st_ask_notes, st_ask_looks;          /* asks.txt: every note / looks asked of Claude, waiting */
typedef struct { int map; char light[8], name[44], state[16], pack[8], pics[8]; } StMap;   /* pics: L P T X R, then W O N (tds.maps_list) */
#define ST_TR 14                              /* the trial's Résultat rows (trial.report) */
typedef struct { char level, label[32], value[152]; } StRow;
typedef struct { char key[24], value[64], author[24], note[120], wire[200]; } StProp;   /* wire: a look's, for avant | après */
typedef struct { char name[44], note[112]; LookParams lp; int ok; } StAlt;   /* a look proposed */
#define ST_ALTS 4
static StAlt st_alts[ST_ALTS];
static int st_prop_on = -1;                  /* a proposal shown "après" on the Décisions page */
static int st_prop_wet = -1, st_prop_tone;   /* a water proposal's preview: the water and tone it replaced */
static int st_lit_one;                         /* Look Plus: the lighting of the view shown alone (user 2026-12-11) */
static int st_prop_pic(int i);
static int st_dec_top(void);
static int st_nalts, st_alt_on = -1;         /* the looks proposed, the one previewed here (-1 none) */
/* the blind duel (studio/duel.txt, games/fft/studio/duel.py): page 6, one look on each screen,
   never named; the votes go to the PC one by one, the last one adopts the winner there */
#define ST_DC 6
#define ST_DR 40
static char st_dname[ST_DC][44];
static LookParams st_dlp[ST_DC];
static int st_dok[ST_DC], st_nd, st_ndr, st_dround = -1;   /* candidates, rounds, the round drawn */
static unsigned char st_dra[ST_DR], st_drb[ST_DR], st_drrot[ST_DR], st_drleft[ST_DR];
static char st_dv[ST_DR + 2];                /* the votes: 'L' top, 'R' bottom, '=' tie */
static unsigned st_did;                      /* the draw's id: a vote names it (duel.vote draw=) */
static unsigned char *st_dg[2];              /* the round's two pictures, greys (window rows) */
static u16 *st_img[2][4];                    /* [0] PS1, [1] TI; row-major RGB565 */
static int st_w[2][4], st_h[2][4];
static u16 studio_top[TOP_W * SCR_H];
static int st_map = -1, st_rot, st_swap, st_zoom = 1, st_cx = 160, st_cy = 100, st_page, st_side = 1;
/* each view slid sideways so the map sits in the middle (screen x = image x + st_ox): the game
   anchors maps to the canvas's right edge (Nelveska: 80 white pixels on the left); notes keep
   the picture's own coordinates (mapstudio.centre_shift, user 2026-12-09) */
static int st_ox[4];
static int st_pin_x = -1, st_pin_y = -1, st_prev_speed = 1, st_sent, st_npins, st_nprops;
static char st_name[64], st_light[16], st_head[200], st_status[120], st_text[400], st_look[128];
static int st_quit_ask;                       /* B / Fermer asked once: a second press (A or B) closes */
static StPin st_pins[ST_PINS];
static StProp st_props[ST_PROPS];
static StMap st_maps[ST_MAPS];
static int st_nmaps, st_want = -1, st_maps_top, st_notes_top;
static StScn st_scn[ST_SCN];
static int st_nscn, st_scn_mode, st_scn_on = -1;   /* Cartes lists the scene maps; the one shown on top */
static char st_info[ST_INFO][200];
static int st_ninfo;
static short st_lx[64], st_ly[64];           /* the outline being drawn, then the one a note will carry */
static int st_ln, st_drag, st_rn, st_dx0, st_dy0;
static int st_dirty_top = 1;
static char st_trial[120];                  /* Rip + test's last result (studio/trial.txt) */
static int st_trial_wait;                   /* a trial asked here: say its result when it comes */
static StRow st_tr[ST_TR];                  /* its Résultat page */
static int st_ntr;
#define ST_SR 6                               /* Livrer's rows (ship.report), under the trial's */
static char st_ship[120], st_ship_state[12]; /* Livrer: the map into its chapter's package (ship.txt) */
static int st_ship_wait, st_ship_arm;         /* asked here: say the end; the first press's frame */
static StRow st_sr[ST_SR];
static int st_nsr;
static char st_news[140];                   /* what the reload says instead of "Mis à jour" */
static int st_busy, st_tick;                /* requests the PC has not answered yet; a frame count */
static int st_busy_age, st_stale;           /* frames the count has not moved; the PC went silent */
static char st_look_q[160];                 /* the Look taps of the last second, sent as one */
static int st_look_at, st_look_n;
static int st_look_here = 1;                 /* every tap of the queue drawn here (no PC picture to wait for) */
static time_t st_recv_t, st_send_t;          /* the last map received from the PC, the last request written */
extern volatile unsigned api_studio_rx;     /* api.c: files the PC wrote into studio/ */
static unsigned st_rx_seen;
static int st_rx_until;                     /* the ▼ shown until this tick */
static int st_saving;                        /* of the requests pending, those only saved by the PC: the
                                                picture is the console's already (user 2026-12-10) */
static int st_ez = 1;                       /* SELECT's eight views: zoom x1..x4 ... */
static float st_ecx = .5f, st_ecy = .5f;    /* ... and their common centre (a share of each view) */
static LookKit st_kit[4];                   /* the views' look kits (studio/lk-R.bin) */
static const u16 st_c565[4] = { 0xFFFF, 0xAD55, 0x52AA, 0x0000 };   /* the TI's greys 255 170 85 0 */
static int st_wtiles;                       /* map.txt wtiles=: the map's water tiles (the Look page's water row) */
static int st_keep = 15;                    /* map.txt keep=: the views the map ships, a bit each (decision orientations) */
static int st_water, st_water_tone, st_water_key = -1;  /* map.txt water= (0 none 1 still 2 rapid 3 static
                                               4 falls) and watertone= (0 texture 1 light 2 dark 3 scales-light
                                               4 scales-dark): played over the TI picture */
#define ST_TONES 5
static const char *const ST_TONE_ID[ST_TONES] = { "texture", "light", "dark", "scales-light", "scales-dark" };
static const char *const ST_TONE_FR[ST_TONES] = { "Eau texturée", "Eau claire", "Eau sombre", "Écailles cl.", "Écailles fo." };
static int st_tone_of(const char *v)
{
    int i;
    for (i = 1; i < ST_TONES; i++) if (!strcmp(v, ST_TONE_ID[i])) return i;
    return 0;
}
/* the Look page's tone button: claire, sombre, écailles claires, foncées (the scales back
   2026-12-27; the texture and the baked bottoms retired 2026-12-18) */
static int st_tone_next(int t)
{
    return t >= 1 && t < ST_TONES - 1 ? t + 1 : 1;
}
static LookParams st_lp_force;             /* the look in force, back after a proposed look's preview */
static LookParams st_lp, st_lp_seed;        /* the look in force (map.txt lookp=), the map's starting one */
static int st_lp_ok, st_lp_seed_ok;         /* the kits compute them (the default percentiles) */
static LookParams st_lp_sent;               /* the look the PC holds, as last pushed or sent */
static int st_lp_dirty, st_lp_dirty_at, st_lp_taps;   /* Look taps drawn here and not sent yet: the
                                               state goes once a minute, when it changed (user 2026-12-10) */
#define ST_SNAP_FRAMES 3600                  /* a minute at 60 frames a second */
/* a state sent and not yet in a push: a push that still carries the PC's previous look (a
   request answered before the PC read the state) keeps the console's look and pictures, until
   a push brings the look sent, a request whose answer is the PC's look (a step the PC computes,
   undo, redo, a decision, Recevoir), another map or 45 s (user 2026-12-16: back from Look,
   the previous look came back for a few seconds) */
static LookParams st_lp_flight;
static int st_lp_flying, st_lp_flying_at;
#define ST_FLIGHT_FRAMES (45 * 60)
static int st_sy, st_status_left;            /* zoom 1: first image row on a short area; frames the status stays */
#define ST_BAR 206                           /* the bottom screen's button bar */
#define ST_STATUS_FRAMES 240                 /* 4 s, then the status strip leaves the picture */

static void st_say(const char *m) { snprintf(st_status, sizeof st_status, "%s", m); st_status_left = ST_STATUS_FRAMES; bot_dirty = 1; }
static int st_ask_fx;                        /* the Effets page (studio_fx.inc, page 8): Claude asked for sets */
static void st_fx_load(void);
static void st_fx_reminder(int x, int y, int w);
static void studio_draw_fx(void);
static int st_wmode(void);              /* studio_fx.inc: the water's mode drawn here, 5 without its glints */
static int st_fx_live(void);             /* studio_fx.inc: the frame of the engine's film of the choice in force, -1 */
static int st_fx_live_px(int ix, int iy, int f);
static int st_fx_unseen(int ix, int iy);
static int st_fxp_r[4];
static void st_fx_main_keys(void);
static void st_fxp_route_set(const char *route);
static int st_live_f = -1;               /* st_picture: the film's frame drawn on the TI picture, -1 none */
static void st_fx_top(void);
static void st_look_step(const char *what, const char *said);
static void st_look_flush(void);
static void st_look_snap(void);
static int st_look_more;                     /* the Look page's sets (below) */
static int st_look_ps1;                      /* the Look page: X held shows the PS1 views (user 2026-12-16, X since 2026-12-18) */
static int st_look_grid;                     /* the Look page: Y held shows the four views large, 2x2 (user 2026-12-18) */
static void st_el_overlay(int area_w, int area_h, int x0, int y0);
static void st_quit(void);

/* zoom 1: where the image's row 0 lands in an area of height area_h (centred when it fits,
   else scrolled by st_sy: the d-pad or the circle pad, START back to the top) */
static int st_row0(int area_h, int h)
{
    int max = h - area_h;
    if (max <= 0) return (area_h - h) / 2;
    return -(st_sy < 0 ? 0 : st_sy > max ? max : st_sy);
}

#define ST_ZMAX 4                            /* x4: a TI pixel is 8 x 8 screen pixels */

static int st_bot_h(void) { return st_h[st_swap ? 0 : 1][st_rot]; }
/* zoom 1: one scroll for both screens, as far as the taller overflow needs (a picture taller
   than the top screen scrolls too, user 2026-12-09); each screen clamps it in st_row0 */
static int st_sy_max(void)
{
    int b = st_bot_h() - ST_BAR, t = st_h[st_swap ? 1 : 0][st_rot] - SCR_H;
    return b > t ? (b > 0 ? b : 0) : (t > 0 ? t : 0);
}
static int st_sy_mid(void) { return st_sy_max() / 2; }

/* zoom in or out around the middle of what the bottom screen shows */
static void st_set_zoom(int z)
{
    if (z < 1) z = 1;
    if (z > ST_ZMAX) z = ST_ZMAX;
    if (z == st_zoom) return;
    if (st_zoom == 1) { st_cx = BOT_W / 2 - st_ox[st_rot]; st_cy = ST_BAR / 2 - st_row0(ST_BAR, st_bot_h()); }
    st_zoom = z;
    if (z == 1) {
        st_sy = st_cy - ST_BAR / 2;
        if (st_sy > st_sy_max()) st_sy = st_sy_max();
        if (st_sy < 0) st_sy = 0;
    }
    st_dirty_top = 1; bot_dirty = 1;
}

/* the Look page always opens on the whole view (user 2026-12-18: entered at x2, it showed
   nothing of the look) */
static void st_open_look(void)
{
    st_page = 5;
    st_set_zoom(1);
    st_dirty_top = 1;
}

/* a magnetic anchor: a move that reaches or crosses c stops on it (and holds a moment) */
static int st_detent(int prev, int now, int c, int *held_on)
{
    if (prev != c && ((prev < c) != (now < c) || abs(now - c) <= 3)) { *held_on = 1; return c; }
    return now;
}

/* the bottom picture is the side a note is about: TI unless the screens are swapped */
static void st_swap_screens(void)
{
    st_swap = !st_swap;
    st_side = !st_swap;
    st_say(st_side ? "En bas : la TI (les notes portent sur elle)" : "En bas : la PS1 (les notes portent sur elle)");
    st_dirty_top = 1;
}

/* what studio_load holds of each picture and kit: the file's writes when it was read
   (api_fs_gen), and whether a local look has redrawn a TI picture since */
static unsigned st_gimg[2][4], st_gkit[4];
static int st_img_local[4];

static void st_free(void)
{
    int k, r;
    for (k = 0; k < 2; k++) for (r = 0; r < 4; r++) { free(st_img[k][r]); st_img[k][r] = NULL; st_w[k][r] = st_h[k][r] = 0; }
    for (r = 0; r < 4; r++) lookkit_free(&st_kit[r]);
}

/* map.txt's lookp= / lookseed= (look.wire): style;contrast;brightness;shadow;colour;rim;
   outline;local;pal:step,...  -- 1 when the kits compute it */
static int st_parse_look(const char *v, LookParams *p)
{
    char *e;
    int local;
    memset(p, 0, sizeof *p);
    p->fold = 3;                          /* a fold's line full unless the wire says otherwise */
    p->relight = .5;                      /* look.DEFAULT's */
    p->relight_view = -1;                 /* by facing */
    p->under = 3;                         /* the underside black (look.DEFAULT, user 2026-12-11) */
    p->style = (int)strtol(v, &e, 10); if (*e != ';') return 0; v = e + 1;
    p->contrast = strtod(v, &e); if (*e != ';') return 0; v = e + 1;
    p->brightness = strtod(v, &e); if (*e != ';') return 0; v = e + 1;
    p->shadow = strtod(v, &e); if (*e != ';') return 0; v = e + 1;
    p->colour = strtod(v, &e); if (*e != ';') return 0; v = e + 1;
    p->rim = (int)strtol(v, &e, 10); if (*e != ';') return 0; v = e + 1;
    p->outline = (int)strtol(v, &e, 10); if (*e != ';') return 0; v = e + 1;
    p->matter = strtod(v, &e); if (*e != ';') return 0; v = e + 1;
    p->crisp = strtod(v, &e); if (*e != ';') return 0; v = e + 1;
    p->light = strtod(v, &e); if (*e != ';') return 0; v = e + 1;
    p->seams = (int)strtol(v, &e, 10); if (*e != ';') return 0; v = e + 1;
    p->features = (int)strtol(v, &e, 10); if (*e != ';') return 0; v = e + 1;
    local = (int)strtol(v, &e, 10); if (*e != ';') return 0; v = e + 1;
    while (*v && *v != '\n' && *v != ';' && p->noff < LK_OFFS) {
        p->offp[p->noff] = (int)strtol(v, &e, 10); if (*e != ':') break; v = e + 1;
        p->offs[p->noff++] = (int)strtol(v, &e, 10); v = *e == ',' ? e + 1 : e;
    }
    /* one element's own treatment: P3=2,C1=0 */
    while (*v && *v != '\n' && *v != ';') v++;
    if (*v == ';') v++;
    while (*v && *v != '\n' && p->nel < LK_ELS) {
        const char *kinds = "PFC", *kc = strchr(kinds, *v);
        if (!kc || !*v) break;
        p->elk[p->nel] = (int)(kc - kinds);
        p->eln[p->nel] = (int)strtol(v + 1, &e, 10); if (*e != '=') break; v = e + 1;
        p->elt[p->nel++] = (int)strtol(v, &e, 10); v = *e == ',' ? e + 1 : e;
    }
    /* the volumes: 0 off, 1 silhouettes, 2 and folds */
    while (*v && *v != '\n' && *v != ';') v++;
    if (*v == ';') p->volumes = atoi(++v);
    /* a fold's line: 1 or 2 greys, 3 full */
    while (*v && *v != '\n' && *v != ';') v++;
    if (*v == ';') p->fold = atoi(++v);
    /* the relight: 0 the PS1's lighting .. 1 the wall facings equalised */
    while (*v && *v != '\n' && *v != ';') v++;
    if (*v == ';') p->relight = strtod(++v, NULL);
    /* the master view: -1 by facing, 0-3 every view's walls lit as that view's */
    while (*v && *v != '\n' && *v != ';') v++;
    if (*v == ';') p->relight_view = atoi(++v);
    /* a view's own lighting: R:relight:relight_view,... (look views) */
    while (*v && *v != '\n' && *v != ';') v++;
    if (*v == ';') {
        v++;
        while (*v >= '0' && *v <= '3') {
            int r = *v - '0';
            if (v[1] != ':') break;
            p->vrelight[r] = strtod(v + 2, &e);
            if (*e != ':') break;
            p->vview[r] = (int)strtol(e + 1, &e, 10);
            p->vset[r] = 1;
            v = *e == ',' ? e + 1 : e;
        }
    }
    /* the underside's grey: 0 absent .. 3 black */
    while (*v && *v != '\n' && *v != ';') v++;
    if (*v == ';') p->under = atoi(++v);
    /* the grey thresholds: 0 the whole geometry, 1 without the underside */
    while (*v && *v != '\n' && *v != ';') v++;
    if (*v == ';') p->thresholds = atoi(++v);
    /* the rules of 2026-12-22: unify (0..1), blocks (0-3), trees (0, 1) */
    while (*v && *v != '\n' && *v != ';') v++;
    if (*v == ';') p->unify = strtod(++v, NULL);
    while (*v && *v != '\n' && *v != ';') v++;
    if (*v == ';') p->blocks = atoi(++v);
    while (*v && *v != '\n' && *v != ';') v++;
    if (*v == ';') p->trees = atoi(++v);
    /* the map's outer edge: 0 no line beside water, 1 a line everywhere (2026-12-27) */
    while (*v && *v != '\n' && *v != ';') v++;
    if (*v == ';') p->edge = atoi(++v);
    return local;
}

/* the four TI views drawn again from their kits with st_lp (a Look tap): 1 when they were */
static int st_local_look(void)
{
    int r, x, y, done = 0;
    if (!st_lp_ok) return 0;
    for (r = 0; r < 4; r++) {
        LookKit *k = &st_kit[r];
        unsigned char *g;
        if (!k->W || !st_img[1][r] || k->W != st_w[1][r] || k->rows != st_h[1][r]) continue;
        if (!(g = malloc((size_t)k->W * k->rows))) continue;
        if (!lookkit_render(k, &st_lp, g)) {
            for (y = 0; y < k->rows; y++)
                for (x = 0; x < k->W; x++) st_img[1][r][y * k->W + x] = st_c565[lookkit_pixel(k, g, x, y)];
            st_img_local[r] = 1;
            done++;
        }
        free(g);
    }
    if (done) { st_dirty_top = 1; bot_dirty = 1; }
    return done == 4;
}

/* a look in one line for the Look page while the PC has not answered (look.describe) */
/* two looks the same (user 2026-12-10: the proposed look in force marked and named); the
   knobs' doubles compared to a hundredth, the PC rounds them so */
static int st_lp_same(const LookParams *a, const LookParams *b)
{
    int i;
#define ST_D(f) (fabs(a->f - b->f) > 0.005)
    if (a->style != b->style || a->rim != b->rim || a->outline != b->outline || a->seams != b->seams
        || a->features != b->features || a->volumes != b->volumes || a->fold != b->fold || a->relight_view != b->relight_view
        || a->under != b->under || a->thresholds != b->thresholds || a->blocks != b->blocks || a->trees != b->trees || a->edge != b->edge
        || ST_D(unify) || ST_D(contrast) || ST_D(brightness) || ST_D(shadow) || ST_D(colour) || ST_D(matter) || ST_D(crisp) || ST_D(light) || ST_D(relight)
        || a->noff != b->noff || a->nel != b->nel) return 0;
#undef ST_D
    for (i = 0; i < a->noff; i++) if (a->offp[i] != b->offp[i] || a->offs[i] != b->offs[i]) return 0;
    for (i = 0; i < a->nel; i++) if (a->elk[i] != b->elk[i] || a->eln[i] != b->eln[i] || a->elt[i] != b->elt[i]) return 0;
    for (i = 0; i < 4; i++)
        if (a->vset[i] != b->vset[i] || (a->vset[i] && (a->vview[i] != b->vview[i] || fabs(a->vrelight[i] - b->vrelight[i]) > 0.005))) return 0;
    return 1;
}

/* the proposed look the look in force is (a preview aside: the look before it), -1 none */
static int st_alt_now(void)
{
    const LookParams *in = st_alt_on >= 0 || st_prop_on >= 0 ? &st_lp_force : &st_lp;
    int i;
    for (i = 0; i < st_nalts; i++) if (st_alts[i].ok && st_lp_same(in, &st_alts[i].lp)) return i;
    return -1;
}

/* the Look pages' reminder line: the proposed look in force by name, then its knobs */
static const char *st_look_line(const char *none)
{
    static char t[200];
    int a = st_alt_now();
    if (!st_look[0]) return none;
    if (a >= 0) snprintf(t, sizeof t, "En vigueur : « %s » · %s", st_alts[a].name, st_look);
    else if (st_nalts) snprintf(t, sizeof t, "En vigueur : réglé à la main · %s", st_look);
    else return st_look;
    return t;
}

static void st_describe(void)
{
    static const char *names[4] = { "c2", "c2-light", "flat", "bank" };
    char t[128];
    int n = snprintf(t, sizeof t, "%s · contraste %.2f · luminosité %+g", names[st_lp.style & 3], st_lp.contrast, st_lp.brightness);
    if (st_lp.shadow != 0 && n < (int)sizeof t) n += snprintf(t + n, sizeof t - n, " · ombres %+g", st_lp.shadow);
    if (st_lp.colour != 0 && n < (int)sizeof t) n += snprintf(t + n, sizeof t - n, " · couleurs %+g", st_lp.colour);
    if (st_lp.matter != 0 && n < (int)sizeof t) n += snprintf(t + n, sizeof t - n, " · matières %g", st_lp.matter);
    if (st_lp.crisp != 0 && n < (int)sizeof t) n += snprintf(t + n, sizeof t - n, " · aplats %g", st_lp.crisp);
    if (st_lp.light != 0 && n < (int)sizeof t) n += snprintf(t + n, sizeof t - n, " · lumière %+g", st_lp.light);
    if (st_lp.relight != .5 && n < (int)sizeof t) n += snprintf(t + n, sizeof t - n, " · éclairage %d %%", (int)(st_lp.relight * 100 + .5));
    if (st_lp.relight_view >= 0 && n < (int)sizeof t) n += snprintf(t + n, sizeof t - n, " · vue %d maîtresse", st_lp.relight_view);
    if (st_lp.seams && n < (int)sizeof t) n += snprintf(t + n, sizeof t - n, st_lp.seams == 2 ? " · traits eau" : st_lp.seams == 3 ? " · traits eau+50" : " · traits");
    if (st_lp.volumes && n < (int)sizeof t) n += snprintf(t + n, sizeof t - n, " · volumes %s", st_lp.volumes == 2 ? "+ plis" : "silh.");
    if (st_lp.volumes == 2 && st_lp.fold < 3 && n < (int)sizeof t) n += snprintf(t + n, sizeof t - n, " %d gris", st_lp.fold);
    if (st_lp.features && n < (int)sizeof t) n += snprintf(t + n, sizeof t - n, " · éléments %s", st_lp.features == 2 ? "aplat" : "contour");
    if (st_lp.nel && n < (int)sizeof t) n += snprintf(t + n, sizeof t - n, " · %d élément%s réglé%s", st_lp.nel, st_lp.nel > 1 ? "s" : "", st_lp.nel > 1 ? "s" : "");
    snprintf(st_look, sizeof st_look, "%s", t);
}

static char *st_field(char **p)
{
    char *s = *p, *t;
    if (!s) return (char *)"";
    t = strchr(s, '\t');
    if (t) { *t = 0; *p = t + 1; } else { t = strchr(s, '\n'); if (t) *t = 0; *p = NULL; }
    return s;
}

/* map.txt, the eight pictures, the pins and the proposals: 0, or why not */
static const char *studio_load(void)
{
    static const char *kinds[2] = { "ps1", "ti" };
    char path[200], line[400], route[24] = "";
    FILE *f;
    int k, r, held;
    int keep = st_lp_dirty, prev_map = st_map, ok_was = st_lp_ok;   /* taps not sent yet (or sent and */
    LookParams lp_was = st_lp, force_was = st_lp_force;            /* not pushed back): the PC's     */
                                                                   /* lookp= does not undo them      */
    st_name[0] = st_light[0] = st_head[0] = 0;
    st_map = -1;
    st_lp_ok = st_lp_seed_ok = 0;
    st_water = st_water_tone = st_wtiles = 0;
    st_keep = 15;
    if (!(f = fopen(ROOT "/studio/map.txt", "r"))) return "rien de poussé : sur le PC, fft-studio push-3ds N";
    while (fgets(line, sizeof line, f)) {
        char *v = strchr(line, '='), *e;
        if (!v) continue;
        *v++ = 0;
        if ((e = strchr(v, '\n'))) *e = 0;
        if (!strcmp(line, "map")) st_map = atoi(v);
        else if (!strcmp(line, "name")) snprintf(st_name, sizeof st_name, "%s", v);
        else if (!strcmp(line, "light")) snprintf(st_light, sizeof st_light, "%s", v);
        else if (!strcmp(line, "head")) snprintf(st_head, sizeof st_head, "%s", v);
        else if (!strcmp(line, "look")) snprintf(st_look, sizeof st_look, "%s", v);
        else if (!strcmp(line, "lookp")) { st_lp_ok = st_parse_look(v, &st_lp); st_lp_force = st_lp_sent = st_lp; st_alt_on = -1; }
        else if (!strcmp(line, "water")) {
            static const char *modes[5] = { "none", "still", "rapid", "static", "falls" };
            for (st_water = 4; st_water > 0 && strcmp(v, modes[st_water]); st_water--) ;
        }
        else if (!strcmp(line, "watertone")) st_water_tone = st_tone_of(v);
        else if (!strcmp(line, "wtiles")) st_wtiles = atoi(v);
        else if (!strcmp(line, "fxkey")) snprintf(route, sizeof route, "%s", v);
        else if (!strcmp(line, "keep")) {
            const char *c;
            for (st_keep = 0, c = v; *c; c++) if (*c >= '0' && *c <= '3') st_keep |= 1 << (*c - '0');
            if (!st_keep) st_keep = 15;
        }
        else if (!strcmp(line, "lookseed")) st_lp_seed_ok = st_parse_look(v, &st_lp_seed);
    }
    fclose(f);
    st_fxp_route_set(route);
    if (st_map != prev_map) st_lp_flying = 0;
    else if (st_lp_flying && st_lp_ok && st_lp_same(&st_lp, &st_lp_flight)) st_lp_flying = 0;   /* the PC has it */
    held = (keep || st_lp_flying) && st_map == prev_map;
    if (held) { st_lp = lp_was; st_lp_force = force_was; st_lp_ok = ok_was; st_describe(); }
    if (held && st_lp_flying) st_lp_sent = st_lp_flight;    /* (lookp= set it to the PC's previous look) */
    else st_lp_dirty = st_lp_taps = 0;
    /* only what the push changed is read again (user 2026-12-10: a reload froze the console
       ~1 s for eight pictures and four kits; a note re-sends text only, a look the four TI
       pictures): a picture or kit is kept while its file has had no write since it was read,
       a TI picture also while no local look has redrawn it */
    for (k = 0; k < 2; k++)
        for (r = 0; r < 4; r++) {
            u32 n;
            u8 *b;
            int w, h;
            unsigned gen;
            snprintf(path, sizeof path, "studio/%s-%d.bin", kinds[k], r);
            gen = api_fs_gen(path);
            if (k == 1 && held && st_img[k][r] && st_img_local[r]) continue;   /* the taps' picture, drawn here */
            if (st_img[k][r] && gen == st_gimg[k][r] && !(k == 1 && st_img_local[r])) continue;
            free(st_img[k][r]); st_img[k][r] = NULL; st_w[k][r] = st_h[k][r] = 0;
            if (k == 1) st_img_local[r] = 0;
            snprintf(path, sizeof path, ROOT "/studio/%s-%d.bin", kinds[k], r);
            if (!(b = slurp(path, &n))) continue;
            st_gimg[k][r] = gen;
            w = b[4] | b[5] << 8; h = b[6] | b[7] << 8;
            if (n == 8u + (u32)w * h * 2 && !memcmp(b, "T3TH", 4) && w == 320 && h <= ST_MAXH
                && (st_img[k][r] = malloc((size_t)w * h * 2))) {
                memcpy(st_img[k][r], b + 8, (size_t)w * h * 2);
                st_w[k][r] = w; st_h[k][r] = h;
            }
            free(b);
        }
    for (r = 0; r < 4; r++) {                /* the slide that centres each view: the PS1 picture's drawn columns */
        const u16 *px = st_img[0][r];
        int w = st_w[0][r], h = st_h[0][r], x, y, x0 = -1, x1 = -1;
        st_ox[r] = 0;
        if (!px) continue;
        for (x = 0; x < w; x++)
            for (y = 0; y < h; y++)
                if (px[y * w + x] != 0xFFFF) { if (x0 < 0) x0 = x; x1 = x; break; }
        if (x0 >= 0) { int d = w - (x0 + x1 + 1); st_ox[r] = d >= 0 ? d / 2 : -((1 - d) / 2); }   /* floor, as Python's // */
    }
    for (r = 0; r < 4; r++) {                /* the look kits: a failure only costs the local looks */
        u32 n;
        u8 *b;
        const char *why;
        unsigned gen;
        snprintf(path, sizeof path, "studio/lk-%d.bin", r);
        gen = api_fs_gen(path);
        if (st_kit[r].W && gen == st_gkit[r]) continue;
        lookkit_free(&st_kit[r]);
        st_gkit[r] = gen;
        snprintf(path, sizeof path, ROOT "/studio/lk-%d.bin", r);
        if (!(b = slurp(path, &n))) continue;
        if ((why = lookkit_parse(b, n, &st_kit[r]))) session_log("studio: lk-%d.bin %s", r, why);
        else st_kit[r].rot = r;                  /* a look's per-view lighting */
        free(b);
    }
    st_npins = 0;
    if ((f = fopen(ROOT "/studio/notes.txt", "r"))) {
        while (st_npins < ST_PINS && fgets(line, sizeof line, f)) {
            char *p = line, *view;
            StPin *q = &st_pins[st_npins];
            q->asked = 0;
            q->id = atoi(st_field(&p));
            view = st_field(&p);
            snprintf(q->kind, sizeof q->kind, "%.3s", view);
            q->rot = strchr(view, ':') ? atoi(strchr(view, ':') + 1) : 0;
            q->x = atoi(st_field(&p)); q->y = atoi(st_field(&p));
            snprintf(q->state, sizeof q->state, "%s", st_field(&p));
            snprintf(q->text, sizeof q->text, "%s", st_field(&p));
            {   /* the outline: x,y;x,y;... */
                char *r = st_field(&p);
                q->rn = 0;
                while (r && *r && q->rn < ST_REG) {
                    q->rx[q->rn] = (short)atoi(r);
                    r = strchr(r, ','); if (!r) break;
                    q->ry[q->rn++] = (short)atoi(++r);
                    r = strchr(r, ';'); if (r) r++;
                }
            }
            st_npins++;
        }
        fclose(f);
    }
    st_ask_notes = st_ask_looks = st_ask_fx = 0;
    if ((f = fopen(ROOT "/studio/asks.txt", "r"))) {   /* "Claude": waiting on the open session */
        while (fgets(line, sizeof line, f)) {
            char *p = line, *what = st_field(&p);
            int i, n = atoi(st_field(&p));
            if (!strcmp(what, "notes")) st_ask_notes = 1;
            else if (!strcmp(what, "looks")) st_ask_looks = 1;
            else if (!strcmp(what, "effects")) st_ask_fx = 1;
            else if (!strcmp(what, "note")) for (i = 0; i < st_npins; i++) if (st_pins[i].id == n) st_pins[i].asked = 1;
        }
        fclose(f);
    }
    st_nprops = 0;
    if ((f = fopen(ROOT "/studio/props.txt", "r"))) {
        while (st_nprops < ST_PROPS && fgets(line, sizeof line, f)) {
            char *p = line;
            StProp *q = &st_props[st_nprops++];
            snprintf(q->key, sizeof q->key, "%s", st_field(&p));
            snprintf(q->value, sizeof q->value, "%s", st_field(&p));
            snprintf(q->author, sizeof q->author, "%s", st_field(&p));
            snprintf(q->note, sizeof q->note, "%s", st_field(&p));
            snprintf(q->wire, sizeof q->wire, "%s", st_field(&p));
        }
        fclose(f);
    }
    {                                           /* Rip + test's result: said once if asked here */
        static char at[40];                     /* the trial's date: a new one is said */
        char was[sizeof at], *e;
        snprintf(was, sizeof was, "%s", at);
        st_trial[0] = at[0] = 0;
        st_ntr = 0;
        if ((f = fopen(ROOT "/studio/trial.txt", "r"))) {
            if (!fgets(st_trial, sizeof st_trial, f) || !fgets(at, sizeof at, f)) at[0] = 0;
            while (st_ntr < ST_TR && fgets(line, sizeof line, f)) {   /* level TAB label TAB value */
                char *p = line;
                StRow *q = &st_tr[st_ntr++];
                q->level = st_field(&p)[0];
                snprintf(q->label, sizeof q->label, "%s", st_field(&p));
                snprintf(q->value, sizeof q->value, "%s", st_field(&p));
            }
            fclose(f);
        }
        if ((e = strpbrk(st_trial, "\r\n"))) *e = 0;
        if ((e = strpbrk(at, "\r\n"))) *e = 0;
        if (st_trial_wait && st_trial[0] && strcmp(was, at)) {
            snprintf(st_news, sizeof st_news, "Essai TI : %s", st_trial);   /* said by the reload */
            st_trial_wait = 0;
        }
    }
    {                                           /* Livrer's state: its end said once if asked here */
        char was[sizeof st_ship_state], *e;
        snprintf(was, sizeof was, "%s", st_ship_state);
        st_ship[0] = 0; snprintf(st_ship_state, sizeof st_ship_state, "none");
        st_nsr = 0;
        if ((f = fopen(ROOT "/studio/ship.txt", "r"))) {
            if (fgets(line, sizeof line, f)) {
                char *p = line;
                snprintf(st_ship_state, sizeof st_ship_state, "%s", st_field(&p));
                snprintf(st_ship, sizeof st_ship, "%s", st_field(&p));
            }
            while (st_nsr < ST_SR && fgets(line, sizeof line, f)) {
                char *p = line;
                StRow *q = &st_sr[st_nsr++];
                q->level = st_field(&p)[0];
                snprintf(q->label, sizeof q->label, "%s", st_field(&p));
                snprintf(q->value, sizeof q->value, "%s", st_field(&p));
            }
            fclose(f);
        }
        if ((e = strpbrk(st_ship, "\r\n"))) *e = 0;
        if ((e = strpbrk(st_ship_state, "\r\n"))) *e = 0;
        if (st_ship_wait && strcmp(st_ship_state, "running") && strcmp(st_ship_state, was) && st_ship[0]) {
            snprintf(st_news, sizeof st_news, "Livraison : %s", st_ship);
            st_ship_wait = 0;
        }
    }
    st_prop_on = st_prop_wet = -1;
    st_nalts = 0;
    if ((f = fopen(ROOT "/studio/looks.txt", "r"))) {
        while (st_nalts < ST_ALTS && fgets(line, sizeof line, f)) {
            char *p = line;
            StAlt *q = &st_alts[st_nalts++];
            snprintf(q->name, sizeof q->name, "%s", st_field(&p));
            q->ok = st_parse_look(st_field(&p), &q->lp) != 0;
            snprintf(q->note, sizeof q->note, "%s", st_field(&p));
        }
        fclose(f);
    }
    st_fx_load();                             /* the Effets page: prices, scroll states, Claude's sets */
    st_nd = st_ndr = 0; st_dv[0] = 0; st_dround = -1; st_did = 0;
    if ((f = fopen(ROOT "/studio/duel.txt", "r"))) {
        while (fgets(line, sizeof line, f)) {
            char *p = line + 2, *e;
            if (line[0] == 'C' && line[1] == '\t' && st_nd < ST_DC) {
                snprintf(st_dname[st_nd], sizeof st_dname[0], "%s", st_field(&p));
                st_dok[st_nd] = st_parse_look(st_field(&p), &st_dlp[st_nd]) != 0;
                st_nd++;
            } else if (line[0] == 'R' && st_ndr < ST_DR) {
                int a, b, r, l;
                if (sscanf(p, "%d %d %d %d", &a, &b, &r, &l) == 4 && a < ST_DC && b < ST_DC && r < 4) {
                    st_dra[st_ndr] = a; st_drb[st_ndr] = b; st_drrot[st_ndr] = r; st_drleft[st_ndr] = l; st_ndr++;
                }
            } else if (line[0] == 'I') {
                st_did = (unsigned)strtoul(p, NULL, 10);
            } else if (line[0] == 'V') {
                snprintf(st_dv, sizeof st_dv, "%s", p);
                if ((e = strpbrk(st_dv, "\r\n"))) *e = 0;
            }
        }
        fclose(f);
    }
    st_nmaps = 0;
    if ((f = fopen(ROOT "/studio/maps.txt", "r"))) {
        while (st_nmaps < ST_MAPS && fgets(line, sizeof line, f)) {
            char *p = line;
            StMap *q = &st_maps[st_nmaps++];
            q->map = atoi(st_field(&p));
            snprintf(q->light, sizeof q->light, "%s", st_field(&p));
            snprintf(q->name, sizeof q->name, "%s", st_field(&p));
            snprintf(q->state, sizeof q->state, "%s", st_field(&p));
            snprintf(q->pack, sizeof q->pack, "%s", st_field(&p));
            snprintf(q->pics, sizeof q->pics, "%s", st_field(&p));
        }
        fclose(f);
    }
    st_nscn = 0;
    if ((f = fopen(ROOT "/studio/scenes.txt", "r"))) {
        while (st_nscn < ST_SCN && fgets(line, sizeof line, f)) {
            char *p = line, *sc, *e;
            int k;
            StScn *q = &st_scn[st_nscn++];
            q->map = atoi(st_field(&p));
            snprintf(q->name, sizeof q->name, "%s", st_field(&p));
            snprintf(q->chap, sizeof q->chap, "%s", st_field(&p));
            sc = st_field(&p);
            for (q->nsc = 0; *sc && q->nsc < ST_SCN_SC; sc = e ? e + 1 : sc + strlen(sc)) {
                if ((e = strchr(sc, ';'))) *e = 0;
                q->rip[q->nsc][0] = 0;
                snprintf(q->sc[q->nsc++], sizeof q->sc[0], "%s", sc);
            }
            sc = st_field(&p);                      /* each scene's rip state: P, T, R or - */
            for (k = 0; *sc && k < q->nsc; sc = e ? e + 1 : sc + strlen(sc), k++) {
                if ((e = strchr(sc, ';'))) *e = 0;
                snprintf(q->rip[k], sizeof q->rip[0], "%s", sc);
            }
        }
        fclose(f);
    }
    if (st_scn_on >= st_nscn) st_scn_on = -1;
    st_ninfo = 0;
    if ((f = fopen(ROOT "/studio/info.txt", "r"))) {
        while (st_ninfo < ST_INFO && fgets(st_info[st_ninfo], sizeof st_info[0], f)) {
            char *e = strchr(st_info[st_ninfo], '\n');
            if (e) *e = 0;
            st_ninfo++;
        }
        fclose(f);
    }
    if (st_map < 0 || !st_img[0][0] || !st_img[1][0]) return "poussée incomplète : refais fft-studio push-3ds N";
    st_recv_t = time(NULL);
    return NULL;
}

/* ---- what the user gives, one file each for the PC ---- */
static void st_json_str(FILE *f, const char *s)
{
    fputc('"', f);
    for (; *s; s++) {
        if (*s == '"' || *s == '\\') { fputc('\\', f); fputc(*s, f); }
        else if ((unsigned char)*s < 32) fputc(' ', f);
        else fputc(*s, f);
    }
    fputc('"', f);
}

/* THE STUDIOS' ONE OUTBOX (S5b, games/fft/studio/STUDIO_CORE.md): every mode writes its
   requests in studio/out/, each with a "studio" member the PC's round for that Studio takes
   (tds.pull_outbox). The maps' files start with the map's number, the sprites' with "spr-",
   the scenes' with "scn-", the shared reporter's with "rep-". */
#define STUDIO_OUT ROOT "/studio/out"
#define ST_MINE(name) ((name)[0] >= '0' && (name)[0] <= '9')

static int st_out(const char *type, const char *k1, const char *v1, const char *k2, const char *v2,
                  int with_point, const char *text_)
{
    char path[200];
    FILE *f;
    if (st_lp_dirty && strcmp(type, "lookset")) st_look_snap();   /* the look's state first: the requests keep their order */
    if (!strcmp(type, "look") || !strcmp(type, "undo") || !strcmp(type, "redo") || !strcmp(type, "decision")
        || !strcmp(type, "refresh") || !strcmp(type, "duel")) st_lp_flying = 0;   /* its answer: the PC's look */
    mkdir(ROOT "/studio", 0777); mkdir(ROOT "/studio/out", 0777);
    snprintf(path, sizeof path, ROOT "/studio/out/%03d-%llu-%d.json", st_map, (unsigned long long)osGetTime(), st_sent);
    if (!(f = fopen(path, "w"))) return -1;
    fprintf(f, "{\"studio\": \"maps\", \"type\": \"%s\", \"map\": %d", type, st_map);
    if (k1) { fprintf(f, ", \"%s\": ", k1); st_json_str(f, v1); }
    if (k2) { fprintf(f, ", \"%s\": ", k2); st_json_str(f, v2); }
    if (with_point)                              /* the shared reporter's shape (studio_rep.inc, S5c): side, x, y, region */
        fprintf(f, ", \"side\": \"%s\", \"rot\": %d, \"x\": %d, \"y\": %d", st_side ? "ti" : "ps1", st_rot, st_pin_x, st_pin_y);
    if (with_point && st_rn >= 3 && st_pin_x >= 0) {
        int i;
        fputs(", \"region\": [", f);
        for (i = 0; i < st_rn; i++) fprintf(f, "%s[%d, %d]", i ? ", " : "", st_lx[i], st_ly[i]);
        fputs("]", f);
    }
    if (text_) { fputs(", \"text\": ", f); st_json_str(f, text_); }
    fputs(", \"from\": \"3ds\"}\n", f);
    fclose(f);
    st_sent++;
    st_send_t = time(NULL);
    session_log("studio: %s for map %d written", type, st_map);
    st_busy++; bot_dirty = 1;                    /* the spinner, at once */
    return 0;
}

/* leaving the Studio: the requests the PC has not taken yet are dropped (a map asked for, a
   look step, a decision: user 2026-12-09), except the notes, which are the user's words */
static void st_cancel(void)
{
    DIR *d = opendir(ROOT "/studio/out");
    struct dirent *e;
    char path[300], head[64];
    st_look_q[0] = 0; st_look_n = 0; st_look_here = 1; st_want = -1; st_busy = 0; st_stale = 0; st_saving = 0;
    st_lp_dirty = st_lp_taps = 0; st_lp_flying = 0;
    if (!d) return;
    while ((e = readdir(d))) {
        FILE *f;
        if (!ST_MINE(e->d_name)) continue;          /* the other Studios' requests stay */
        snprintf(path, sizeof path, ROOT "/studio/out/%s", e->d_name);
        if (!(f = fopen(path, "r"))) continue;
        head[fread(head, 1, sizeof head - 1, f)] = 0;
        fclose(f);
        if (!strstr(head, "\"type\": \"note\"")) remove(path);
    }
    closedir(d);
}

static int st_pending(void)
{
    DIR *d = opendir(ROOT "/studio/out");
    struct dirent *e;
    int n = 0;
    if (!d) return 0;
    while ((e = readdir(d))) if (ST_MINE(e->d_name)) n++;
    closedir(d);
    return n;
}

/* the note on the pinned point: kind fix, darker or lighter (the last two move the material's
   grey on the PC at once) */
static const char *studio_note(const char *text_, const char *kind)
{
    StPin *q;
    if (!text_[0]) return "note vide";
    if (st_out("note", "kind", kind, NULL, NULL, 1, text_)) return "écriture SD impossible";
    if (st_npins < ST_PINS) {                       /* a general note: x = -1, listed, not drawn */
        int i, step = st_rn > ST_REG ? (st_rn + ST_REG - 1) / ST_REG : 1;
        q = &st_pins[st_npins++];
        q->id = 0; q->rot = st_rot; q->x = st_pin_x; q->y = st_pin_y; q->rn = 0;
        if (st_pin_x >= 0 && st_rn >= 3)
            for (i = 0; i < st_rn && q->rn < ST_REG; i += step) { q->rx[q->rn] = st_lx[i]; q->ry[q->rn++] = st_ly[i]; }
        snprintf(q->kind, sizeof q->kind, "%s", st_side ? "ti" : "ps1");
        snprintf(q->state, sizeof q->state, "new");
        snprintf(q->text, sizeof q->text, "%s", text_);
    }
    st_pin_x = st_pin_y = -1; st_rn = 0;
    st_text[0] = 0;
    st_dirty_top = 1;
    return NULL;
}

/* ---- drawing ---- */
static u16 st_pin_colour(const StPin *q)
{
    return !strcmp(q->state, "new") ? C_PEN : !strcmp(q->state, "open") ? C_WARN
         : !strcmp(q->state, "answered") ? C_ACCENT2 : C_OK;
}

static const char *st_state_fr(const char *st)
{
    return !strcmp(st, "new") ? "envoyée" : !strcmp(st, "open") ? "ouverte" : !strcmp(st, "answered") ? "répondue"
         : !strcmp(st, "done") ? "réglée" : st;
}

/* image point -> screen point on a picture area (x0, y0, w, h) at the current zoom */
static void st_to_screen(int area_w, int area_h, int x0, int y0, int ix, int iy, int *sx, int *sy)
{
    if (st_zoom == 1) { *sx = x0 + ix + st_ox[st_rot]; *sy = y0 + iy; return; }
    *sx = x0 + (ix - (st_cx - area_w / (2 * st_zoom))) * st_zoom;
    *sy = y0 + (iy - (st_cy - area_h / (2 * st_zoom))) * st_zoom;
}

static void st_line(int x0, int y0, int x1, int y1, u16 c)
{
    int n = abs(x1 - x0) > abs(y1 - y0) ? abs(x1 - x0) : abs(y1 - y0), t;
    for (t = 0; t <= n; t++) {
        int x = x0 + (n ? (x1 - x0) * t / n : 0), y = y0 + (n ? (y1 - y0) * t / n : 0);
        pset(x, y, c); pset(x + 1, y, c); pset(x, y + 1, c);
    }
}

/* an outline in image pixels, closed unless it is still being drawn */
static void st_outline(const short *xs, const short *ys, int n, int area_w, int area_h, int x0, int y0, u16 c)
{                                                /* the stroke as drawn: never closed (user 2026-12-09) */
    int i, ax, ay, bx, by;
    for (i = 0; i + 1 < n; i++) {
        st_to_screen(area_w, area_h, x0, y0, xs[i], ys[i], &ax, &ay);
        st_to_screen(area_w, area_h, x0, y0, xs[i + 1], ys[i + 1], &bx, &by);
        st_line(ax, ay, bx, by, c);
    }
}

/* the duel's points (duel.scores: a win 1, a tie half) and its ranking (duel.ranking: the
   points, then the rounds between the tied ones, then the proposal order) */
static void st_duel_points(float *pts, int only_pts_eq, float eq, const float *all)
{
    int i, n = (int)strlen(st_dv);
    for (i = 0; i < st_nd; i++) pts[i] = 0;
    for (i = 0; i < n && i < st_ndr; i++) {
        int a = st_dra[i], b = st_drb[i], right = st_drleft[i] == a ? b : a;
        if (only_pts_eq && (all[a] != eq || all[b] != eq)) continue;
        if (st_dv[i] == '=') { pts[a] += .5f; pts[b] += .5f; }
        else pts[st_dv[i] == 'L' ? st_drleft[i] : right] += 1;
    }
}
static void st_duel_rank(int *order, float *pts)
{
    float head[ST_DC], sub[ST_DC];
    int i, j;
    st_duel_points(pts, 0, 0, NULL);
    for (i = 0; i < st_nd; i++) { st_duel_points(sub, 1, pts[i], pts); head[i] = sub[i]; order[i] = i; }
    for (i = 1; i < st_nd; i++)
        for (j = i; j > 0; j--) {
            int a = order[j - 1], b = order[j];
            if (pts[b] > pts[a] || (pts[b] == pts[a] && head[b] > head[a])) { order[j - 1] = b; order[j] = a; }
            else break;
        }
}

/* the round's two looks drawn from the view's kit: 1 when they are ready */
static int st_duel_draw(void)
{
    int k = (int)strlen(st_dv), s, x, y;
    const LookKit *kt;
    if (k >= st_ndr) return 0;
    if (st_dround == k) return 1;
    kt = &st_kit[st_drrot[k]];
    if (!kt->W) return 0;
    for (s = 0; s < 2; s++) {
        int c = s ? (st_drleft[k] == st_dra[k] ? st_drb[k] : st_dra[k]) : st_drleft[k];
        unsigned char *g = malloc((size_t)kt->W * kt->rows);
        free(st_dg[s]);
        st_dg[s] = malloc((size_t)kt->W * kt->rows);
        if (!g || !st_dg[s] || !st_dok[c] || lookkit_render(kt, &st_dlp[c], g)) { free(g); return 0; }
        for (y = 0; y < kt->rows; y++)
            for (x = 0; x < kt->W; x++) st_dg[s][y * kt->W + x] = (unsigned char)lookkit_pixel(kt, g, x, y);
        free(g);
    }
    st_dround = k;
    return 1;
}

/* one of the round's pictures at x1 (0 the top screen's, 1 the bottom's), the water playing */
static void st_duel_pic(int s, int x0, int y0, int area_w, int area_h)
{
    int k = (int)strlen(st_dv), rot = st_drrot[k < st_ndr ? k : 0], x, y, r0, wm = st_wmode();
    const LookKit *kt = &st_kit[rot];
    char t[48];
    if (!st_duel_draw()) { text_c(&font_body, x0, y0 + area_h / 2 - 8, area_w, "vue pas encore reçue du PC", C_MUTED); return; }
    r0 = st_row0(area_h, kt->rows);
    for (y = 0; y < area_h; y++) {
        int iy = y - r0;
        if (iy < 0 || iy >= kt->rows) continue;
        for (x = 0; x < area_w; x++) {
            int ix = x - st_ox[rot], g;
            if (ix < 0 || ix >= kt->W) { pset(x0 + x, y0 + y, RGB(255, 255, 255)); continue; }
            g = st_dg[s][iy * kt->W + ix];
            if (wm) g = lookkit_water(kt, g, ix, iy, st_tick >> 1, wm, st_water_tone);
            pset(x0 + x, y0 + y, st_c565[g]);
        }
    }
    snprintf(t, sizeof t, "%s · manche %d / %d · vue %d", s ? "▼ En bas" : "▲ En haut", k + 1, st_ndr, rot);
    round_rect(x0 + 4, y0 + 4, text_w(&font_small, t) + 12, 16, 7, RGB(20, 20, 24));
    text(&font_small, x0 + 10, y0 + 5, t, C_TXT);
}

static void st_duel_vote(const char *v)
{
    int k = (int)strlen(st_dv);
    char w[32];
    if (!strcmp(v, "start")) { if (!st_out("duel", "vote", "start", NULL, NULL, 0, NULL)) st_say("Duel demandé au PC"); return; }
    if (!strcmp(v, "undo")) {
        if (!k || k >= st_ndr) return;
        st_dv[k - 1] = 0;
        snprintf(w, sizeof w, "%u/undo", st_did);
        if (!st_out("duel", "vote", w, NULL, NULL, 0, NULL)) st_say("Dernier vote annulé");
    } else {
        if (k >= st_ndr) return;
        snprintf(w, sizeof w, "%u/%d:%s", st_did, k, v);
        if (st_out("duel", "vote", w, NULL, NULL, 0, NULL)) { st_say("écriture SD impossible"); return; }
        st_dv[k] = v[0]; st_dv[k + 1] = 0;
        st_say(k + 1 == st_ndr ? "Duel fini : le PC adopte le gagnant" : v[0] == '=' ? "Égalité" : v[0] == 'L' ? "Celle du haut" : "Celle du bas");
    }
    st_dirty_top = 1; bot_dirty = 1;
}

static void studio_draw_duel(void)
{
    int k = (int)strlen(st_dv), i, order[ST_DC];
    float pts[ST_DC];
    char t[120];
    if (st_ndr && k < st_ndr) {
        st_duel_pic(1, 0, 0, BOT_W, ST_BAR);
        fill(0, ST_BAR, BOT_W, SCR_H - ST_BAR, C_BG);
        button(4, ST_BAR + 4, 100, 30, "▲ Celle du haut", 3);
        button(108, ST_BAR + 4, 52, 30, "Égal", 0);
        button(164, ST_BAR + 4, 100, 30, "Celle du bas ▼", 3);
        button(268, ST_BAR + 4, 48, 30, "↶", 0);
        return;
    }
    fill(0, 0, BOT_W, SCR_H, C_BG);
    header("Duel à l'aveugle", C_ACCENT);
    button(262, 3, 54, 20, "Retour", 0);
    if (!st_ndr) {
        text_wrap(&font_body, 10, 36, 300, 3, "Pas de duel sur cette carte. Les looks proposés et le C2 par défaut, deux par deux sans leur nom : le gagnant devient le look.", C_MUTED);
        button(60, 110, 200, 30, st_nalts ? "Lancer un duel" : "Aucun look proposé", st_nalts ? 3 : 1);
        return;
    }
    st_duel_rank(order, pts);
    snprintf(t, sizeof t, "Gagnant : %s, adopté par le PC (annulable).", st_dname[order[0]]);
    text_wrap(&font_bold, 10, 30, 300, 2, t, C_TXT);
    for (i = 0; i < st_nd; i++) {
        snprintf(t, sizeof t, "%d. %s · %g pt%s", i + 1, st_dname[order[i]], pts[order[i]], pts[order[i]] > 1 ? "s" : "");
        text_wrap(&font_body, 10, 66 + i * 22, 300, 1, t, i ? C_MUTED : C_TXT);
    }
    button(60, 204, 200, 28, "Relancer un duel", 0);
}

/* the water's frame (lookkit_water, the TI's 30 fps from the console's 60) on a TI pixel */
static const LookKit *st_wkit;
static int st_wkit_mode;                 /* st_wmode, taken once a picture */
static u16 st_wpx(const u16 *px, int w, int ix, int iy)
{
    u16 c = px[iy * w + ix];
    int g;
    if (!st_wkit) return c;
    for (g = 0; g < 3 && st_c565[g] != c; g++) ;
    return st_c565[lookkit_water(st_wkit, g, ix, iy, st_tick >> 1, st_wkit_mode, st_water_tone)];
}
static u16 st_px_live(const u16 *px, int w, int ix, int iy)
{
    int c = st_fx_live_px(ix, iy, st_live_f);
    u16 p = c >= 0 ? (u16)c : st_wkit ? st_wpx(px, w, ix, iy) : px[iy * w + ix];
    /* out of the battle camera's reach: halfway to mid grey (RGB565 halves per channel) */
    return st_fx_unseen(ix, iy) ? (u16)(((p >> 1) & 0x7BEF) + 0x4208) : p;
}
#define ST_PX(px, w, ix, iy) (st_live_f >= 0 ? st_px_live(px, w, ix, iy) : st_wkit ? st_wpx(px, w, ix, iy) : (px)[(iy) * (w) + (ix)])

static void st_picture(int k, int x0, int y0, int area_w, int area_h)
{
    const u16 *px = st_img[k][st_rot];
    int w = st_w[k][st_rot], h = st_h[k][st_rot], x, y, i;
    const LookKit *wk = &st_kit[st_rot];
    st_wkit_mode = st_wmode();
    st_wkit = k == 1 && st_water && wk->W == w && wk->rows == h ? wk : NULL;
    /* the main page: the effects in force, drawn by the engine (user 2026-12-14), in place of the
       Studio's own water animation, the film's window laid where the engine's camera stood */
    st_live_f = -1;
    if (k == 1 && (st_page == 0 || st_page == 8) && (st_live_f = st_fx_live()) >= 0) st_wkit = NULL;
    if (!px) { text_c(&font_body, x0, y0 + area_h / 2 - 8, area_w, "pas d'image pour cette vue", C_MUTED); return; }
    if (st_zoom == 1) {
        int r0 = st_row0(area_h, h);
        for (y = 0; y < area_h; y++) {
            int iy = y - r0;
            if (iy < 0 || iy >= h) continue;
            for (x = 0; x < area_w; x++) {
                int ix = x - st_ox[st_rot];
                pset(x0 + x, y0 + y, ix >= 0 && ix < w ? ST_PX(px, w, ix, iy) : RGB(255, 255, 255));
            }
        }
    } else {
        int sx0 = st_cx - area_w / (2 * st_zoom), sy0 = st_cy - area_h / (2 * st_zoom);
        for (y = 0; y < area_h; y++)
            for (x = 0; x < area_w; x++) {
                int ix = sx0 + x / st_zoom, iy = sy0 + y / st_zoom;
                pset(x0 + x, y0 + y, ix >= 0 && ix < w && iy >= 0 && iy < h ? ST_PX(px, w, ix, iy) : RGB(255, 255, 255));
            }
    }
    if (st_page == 8) return;                    /* the Effets page: the effects alone, no notes */
    if (st_page == 5) {                          /* the Look page: the picture alone, no notes */
        if (st_look_more == 2 && k == 0) st_el_overlay(area_w, area_h, x0, y0 + (st_zoom == 1 ? st_row0(area_h, h) : 0));
        return;
    }
    for (i = 0; i < st_npins; i++) {
        const StPin *q = &st_pins[i];
        int sx, sy, mine = !strcmp(q->kind, k ? "ti" : "ps1");
        char n[8];
        if (q->rot != st_rot || q->x < 0) continue;
        if (q->rn >= 2) st_outline(q->rx, q->ry, q->rn, area_w, area_h, x0, y0 + (st_zoom == 1 ? st_row0(area_h, h) : 0),
                                   st_pin_colour(q));
        st_to_screen(area_w, area_h, x0, y0 + (st_zoom == 1 ? st_row0(area_h, h) : 0), q->x, q->y, &sx, &sy);
        circle(sx, sy, mine ? 4 : 3, st_pin_colour(q));
        if (!mine) circle(sx, sy, 1.5f, RGB(255, 255, 255));
        if (q->id) { snprintf(n, sizeof n, "%d", q->id); text(&font_small, sx + 5, sy - 7, n, C_INK); }
    }
    if (st_ln >= 2 || st_rn >= 3)
        st_outline(st_lx, st_ly, st_drag ? st_ln : st_rn, area_w, area_h, x0,
                   y0 + (st_zoom == 1 ? st_row0(area_h, h) : 0), C_PEN);
    if (st_pin_x >= 0) {
        int sx, sy;
        st_to_screen(area_w, area_h, x0, y0 + (st_zoom == 1 ? st_row0(area_h, h) : 0), st_pin_x, st_pin_y, &sx, &sy);
        fill(sx - 6, sy, 13, 1, C_PEN); fill(sx, sy - 6, 1, 13, C_PEN);
    }
}

/* one view fitted into a cell (nearest pixel), its number, the current view framed */
static void st_thumb(int k, int r, int x0, int y0, int cw, int ch)
{
    const u16 *px = st_img[k][r];
    int w = st_w[k][r], h = st_h[k][r], tw, th, ox, oy, x, y;
    float step;
    char t[16];
    if (!px) { text_c(&font_small, x0, y0 + ch / 2 - 6, cw, "—", C_MUTED); return; }
    step = (float)w / cw > (float)h / ch ? (float)w / cw : (float)h / ch;
    if (step < 1) step = 1;
    if (st_ez > 1) {                    /* zoomed: every view on the same centre, the cell filled */
        float s2 = step / st_ez, ix0 = st_ecx * w - st_ox[r] - cw * s2 / 2, iy0 = st_ecy * h - ch * s2 / 2;
        for (y = 0; y < ch; y++) {
            int iy = (int)(iy0 + y * s2);
            for (x = 0; x < cw; x++) {
                int ix = (int)(ix0 + x * s2);
                if (ix >= 0 && iy >= 0 && ix < w && iy < h) pset(x0 + x, y0 + y, px[iy * w + ix]);
            }
        }
    } else {
        tw = (int)(w / step); th = (int)(h / step);
        ox = x0 + (cw - tw) / 2; oy = y0 + (ch - th) / 2;
        for (y = 0; y < th; y++)
            for (x = 0; x < tw; x++) {
                int ix = (int)(x * step) - st_ox[r];
                pset(ox + x, oy + y, ix >= 0 && ix < w ? px[(int)(y * step) * w + ix] : RGB(255, 255, 255));
            }
    }
    snprintf(t, sizeof t, st_ez > 1 ? "%s %d · x%d" : "%s %d", k ? "TI" : "PS1", r, st_ez);
    round_rect(x0 + 2, y0 + 2, text_w(&font_small, t) + 10, 15, 6, RGB(20, 20, 24));
    text(&font_small, x0 + 7, y0 + 2, t, C_TXT);
    if (r == st_rot) {
        fill(x0, y0, cw, 2, C_PEN); fill(x0, y0 + ch - 2, cw, 2, C_PEN);
        fill(x0, y0, 2, ch, C_PEN); fill(x0 + cw - 2, y0, 2, ch, C_PEN);
    }
}

/* the map's sheet on the top screen (Décis., Notes, Cartes): what the console only reads */
static void studio_close(void);

/* Cartes > Scènes: the first scene of map row i filmed in the Scene Studio (its PS1 film on
   the SD), -1 when none is */
static int st_scene_filmed(int i)
{
    int k;
    for (k = 0; k < st_scn[i].nsc; k++) if (strchr(st_scn[i].rip[k], 'P')) return k;
    return -1;
}

/* the bridge to the Scene Studio (user 2026-12-21: « quand je clique sur 062 bah ça ne l'ouvre
   pas »): the button « Ouvrir la scène » opens the map's first filmed scene there. A second
   touch rips the map, as a combat map's touch does (user 2026-12-24: « J'aimerais pouvoir
   ripper la map / vue ») */
static void st_scene_open(int i)
{
    char id[8];
    int k = st_scene_filmed(i);
    if (k < 0) {
        st_say("Aucune scène de cette carte n'est filmée : fft-scenes record S sur le PC");
        return;
    }
    snprintf(id, sizeof id, "%.*s", (int)strcspn(st_scn[i].sc[k], " "), st_scn[i].sc[k]);
    studio_close();
    scn_open_id(id);
    if (panel == P_SCN) {
        char m[80];
        snprintf(m, sizeof m, "Studio scènes : %s, ouverte depuis la carte %03d", id, st_scn[i].map);
        say(m);
    }
}

/* Cartes > Scènes: the scene map touched, its scenes and how far each is ripped */
static void st_scene_sheet(void)
{
    char t[80];
    int i, y = 8;
    const StScn *q = &st_scn[st_scn_on];
    fill(0, 0, TOP_W, SCR_H, C_BG);
    snprintf(t, sizeof t, "%03d %s", q->map, q->name);
    y += 16 * text_wrap(&font_bold, 12, y, TOP_W - 24, 1, t, C_TXT) + 2;
    snprintf(t, sizeof t, "Chapitre %s · carte de scène, sans combat", q->chap);
    y += 14 * text_wrap(&font_small, 12, y, TOP_W - 24, 1, t, C_MUTED) + 5;
    snprintf(t, sizeof t, "%d scène(s) sur cette carte :", q->nsc);
    y += 14 * text_wrap(&font_small, 12, y, TOP_W - 24, 1, t, C_MUTED);
    for (i = 0; i < q->nsc; i++) {
        const char *r = q->rip[i];
        snprintf(t, sizeof t, "%s · %s", q->sc[i], strchr(r, 'P') && strchr(r, 'T') ? "filmée PS1 et TI"
                 : strchr(r, 'P') ? "filmée PS1" : strchr(r, 'R') ? "fiche, pas de film" : "pas encore rippée");
        y += 14 * text_wrap(&font_small, 20, y, TOP_W - 32, 1, t, strchr(r, 'P') ? C_TXT : C_MUTED);
    }
    y += 8 + 14 * text_wrap(&font_small, 12, y + 8, TOP_W - 24, 3, "Touche-la encore : elle s'ouvre dans le ripper, sur la vue de ses scènes. Le look que tu y règles devient le leur.", C_ACCENT);
    if (st_scene_filmed(st_scn_on) < 0) text_wrap(&font_small, 12, y + 4, TOP_W - 24, 2, "Aucune scène filmée pour l'instant (fft-scenes record S sur le PC).", C_MUTED);
}

static void st_sheet(void)
{
    int i, y = 8;
    if (st_page == 2 && st_scn_mode && st_scn_on >= 0) { st_scene_sheet(); return; }
    fill(0, 0, TOP_W, SCR_H, C_BG);
    if (!st_ninfo) { text_wrap(&font_body, 12, 12, TOP_W - 24, 3, "Pas de fiche : refais un envoi depuis le PC.", C_MUTED); return; }
    for (i = 0; i < st_ninfo && y < SCR_H - 12; i++) {
        const char *l = st_info[i];
        if (!l[0]) { y += 5; continue; }
        if (l[0] == '#') { y += 16 * text_wrap(&font_bold, 12, y, TOP_W - 24, 1, l + 2, C_TXT) + 2; continue; }
        if (l[0] == '!') {
            u16 c = !strncmp(l + 2, "VERT", 4) ? C_OK : !strncmp(l + 2, "ROUGE", 5) ? C_DANGER : C_WARN;
            circle(16, y + 7, 4, c);
            y += 14 * text_wrap(&font_small, 26, y, TOP_W - 38, 2, l + 2, c);
            continue;
        }
        y += 14 * text_wrap(&font_small, l[0] == '-' ? 20 : 12, y, TOP_W - (l[0] == '-' ? 32 : 24), 3, l, l[0] == '-' ? C_TXT : C_MUTED);
    }
}

/* SELECT: the whole map at once, before deciding (the four PS1 views on the top screen,
   the four TI ones on the bottom, each 2 x 2) */
static void st_ensemble(int k, int x0, int y0, int w, int h)
{
    int r;
    for (r = 0; r < 4; r++) st_thumb(k, r, x0 + (r & 1) * (w / 2), y0 + (r >> 1) * (h / 2), w / 2, h / 2);
}

static void studio_draw_top(void)
{
    char t[120];
    int k = st_swap ? 1 : 0;
    target(studio_top, TOP_W);
    fill(0, 0, TOP_W, SCR_H, RGB(255, 255, 255));
    if (st_page == 3) {
        st_ensemble(st_swap ? 1 : 0, 0, 0, TOP_W, SCR_H);   /* X swaps here too */
        target(bot_img, BOT_W);
        return;
    }
    if ((st_page == 5 || st_page == 8) && st_look_grid) {   /* Look and Effets, Y held: the four TI
                                                (Look: X too, the PS1's) views large, 0 1 / 2 3, x2 on
                                                their middle (user 2026-12-18: "un peu petit") */
        int r, ez = st_ez;
        float cx = st_ecx, cy = st_ecy;
        st_ez = 2; st_ecx = st_ecy = .5f;
        for (r = 0; r < 4; r++) st_thumb(st_page == 5 && st_look_ps1 ? 0 : 1, r, (r & 1) * 200, (r >> 1) * 120, 200, 120);
        st_ez = ez; st_ecx = cx; st_ecy = cy;
        fill(200, 0, 1, SCR_H, RGB(20, 20, 24));
        fill(0, 120, TOP_W, 1, RGB(20, 20, 24));
        target(bot_img, BOT_W);
        return;
    }
    if (st_page == 8 && st_look_ps1) {       /* Effets, X held: the PS1's view, as Look */
        int z = st_zoom, sy = st_sy;
        st_zoom = 1; st_sy = st_sy_mid();
        st_picture(0, 0, 0, 320, 202);
        st_zoom = z; st_sy = sy;
        snprintf(t, sizeof t, "PS1 · vue %d", st_rot);
        round_rect(4, 4, text_w(&font_small, t) + 12, 16, 7, RGB(20, 20, 24));
        text(&font_small, 10, 5, t, C_TXT);
        target(bot_img, BOT_W);
        return;
    }
    if (st_page == 8) { st_fx_top(); target(bot_img, BOT_W); return; }   /* Effets: the tile touched, at x2 */
    if (st_page == 6) {                       /* the duel: the round's other look */
        if (st_ndr && (int)strlen(st_dv) < st_ndr) st_duel_pic(0, 40, 0, 320, SCR_H);
        else text_c(&font_body, 0, SCR_H / 2 - 8, TOP_W, "Duel à l'aveugle", C_MUTED);
        target(bot_img, BOT_W);
        return;
    }
    if (st_page == 5) k = st_look_more == 2 || st_look_ps1 ? 0 : 1;   /* the Look page: the TI view above its knobs (X held: the PS1's),
                                                          the PS1 one with its elements named */
    if (st_page == 1 && st_dec_top()) {       /* a proposal changes the picture: the TI view, avant | après */
        const char *on = st_prop_on >= 0 ? st_props[st_prop_on].key : NULL;
        int w;
        st_picture(1, 0, 0, TOP_W, SCR_H);
        if (on) snprintf(t, sizeof t, "Après : %s proposé · vue %d", on, st_rot);
        else snprintf(t, sizeof t, "Avant : en vigueur · vue %d (touche Après)", st_rot);
        w = text_w(&font_small, t);
        round_rect(4, 4, w + 12, 16, 7, on ? RGB(150, 90, 0) : RGB(20, 20, 24));
        text(&font_small, 10, 5, t, C_TXT);
        target(bot_img, BOT_W);
        return;
    }
    if (st_page == 1 || st_page == 2 || st_page == 4 || st_page == 7) {
        st_sheet();
        target(bot_img, BOT_W);
        return;
    }
    if (st_page == 5 && st_zoom == 1) {      /* Look: the view in force large, the three others in
                                                the right column (user 2026-12-16) */
        int r, i = 0, ez = st_ez;
        st_picture(k, 0, 0, 320, SCR_H);
        st_ez = 1;
        for (r = 0; r < 4; r++) if (r != st_rot) st_thumb(k, r, 320, 80 * i++, 80, 80);
        st_ez = ez;
        fill(320, 0, 1, SCR_H, RGB(20, 20, 24));
    } else if (st_zoom == 1) st_picture(k, 40, 0, 320, SCR_H);
    else st_picture(k, 0, 0, TOP_W, SCR_H);
    if (k == 1 && st_page == 0) st_fx_reminder(44, SCR_H - 18, 312);   /* X swapped: the TI on top */
    snprintf(t, sizeof t, "%s · vue %d%s", k ? "TI" : "PS1", st_rot, st_zoom > 1 ? (st_zoom == 2 ? " · x2" : st_zoom == 3 ? " · x3" : " · x4") : "");
    round_rect(4, 4, text_w(&font_small, t) + 12, 16, 7, RGB(20, 20, 24));
    text(&font_small, 10, 5, t, C_TXT);
    snprintf(t, sizeof t, "%03d %s", st_map, st_name);
    {
        int w = text_w(&font_small, t), al = st_alt_now(), rx = st_page == 5 && st_zoom == 1 ? 320 : TOP_W;
        round_rect(rx - w - 16, 4, w + 12, 16, 7, RGB(20, 20, 24));
        text(&font_small, rx - w - 10, 5, t, C_TXT);
        if (st_nalts) {                          /* the look in force, always in sight (user 2026-12-10) */
            snprintf(t, sizeof t, al >= 0 ? "Look : « %s »" : "Look : %s", al >= 0 ? st_alts[al].name : "réglé à la main");
            w = text_w(&font_small, t);
            round_rect(rx - w - 16, 22, w + 12, 16, 7, RGB(20, 20, 24));
            text(&font_small, rx - w - 10, 23, t, al >= 0 ? C_OK : C_MUTED);
        }
    }
    target(bot_img, BOT_W);
}

static void studio_draw_decisions(void)
{
    char t[200];
    int i;
    header("Décisions", C_ACCENT);
    button(138, 3, 58, 20, "Notes", 0);
    button(200, 3, 58, 20, "Cartes", 0);
    button(262, 3, 54, 20, "Retour", 0);
    if (!st_nprops) text_wrap(&font_body, 10, 36, 300, 2, "Aucune proposition en attente sur cette carte.", C_MUTED);
    else if (st_nprops > 3) { snprintf(t, sizeof t, "+ %d autres (web)", st_nprops - 3); text(&font_small, 10, 142, t, C_MUTED); }
    for (i = 0; i < st_nprops && i < 3; i++) {
        int y = 32 + i * 38;
        round_border(4, y, 312, 34, 6, C_SURF, C_BORDER);
        int cmp = st_prop_pic(i);                       /* a look or the water: avant | après, on the top screen */
        snprintf(t, sizeof t, "%s = %s", st_props[i].key, st_props[i].value);
        text_wrap(&font_bold, 10, y + 2, cmp ? 162 : 220, 1, t, C_TXT);
        text_wrap(&font_small, 10, y + 18, cmp ? 162 : 220, 1, st_props[i].note[0] ? st_props[i].note : st_props[i].author, C_MUTED);
        if (cmp) button(176, y + 4, 54, 26, st_prop_on == i ? "Avant" : "Après", st_prop_on == i ? 1 : 0);
        button(234, y + 4, 38, 26, "✓", 3);
        button(276, y + 4, 38, 26, "✕", 2);
    }
    /* the views the map ships, decided before Validée and Rip + test (user 2026-12-10) */
    text(&font_bold, 10, 160, "Vues gardées", C_TXT);
    for (i = 0; i < 4; i++) {
        char d[4];
        snprintf(d, sizeof d, "%d", i);
        button(150 + 42 * i, 154, 38, 24, d, st_keep >> i & 1 ? 3 : 0);
    }
    snprintf(t, sizeof t, "Essai TI : %s", st_trial[0] ? st_trial : "pas encore lancé");
    if (st_ntr) {                             /* a trial ran: its line opens the Résultat page */
        round_border(4, 182, 208, 20, 5, C_SURF, C_BORDER);
        text_wrap(&font_small, 10, 185, 184, 1, t, C_TXT);
        text(&font_bold, 198, 183, "▶", C_ACCENT);
    } else text_wrap(&font_small, 8, 186, 204, 1, t, C_MUTED);
    button(216, 182, 100, 20, "Rip + test", 0);
    button(4, 204, 76, 28, "Rippée", 0);
    button(82, 204, 76, 28, "Validée ✓", 3);
    button(160, 204, 76, 28, "À revoir", 2);
    {                                         /* Livrer: its label is the ship's state (user 2026-12-11) */
        int run = !strcmp(st_ship_state, "running") || st_ship_wait, ok = !strcmp(st_ship_state, "ok"),
            bad = !strcmp(st_ship_state, "failed"), armed = st_ship_arm && st_tick - st_ship_arm < 60 * 4;
        button(238, 204, 78, 28, armed ? "Confirmer ?" : run ? "Livraison…" : ok ? "Livrée ★" : bad ? "Relivrer ✕" : "Livrer ★",
               armed ? 2 : ok ? 3 : bad ? 2 : 0);
    }
}

/* Résultat: the last Rip + test, row by row (trial.report, user 2026-12-10: "un endroit où on
   lise le résultat réel") -- a dot per row: green holds, orange to watch, red fails */
static void studio_draw_result(void)
{
    int i, y = 30;
    header("Résultat · essai TI", C_ACCENT);
    button(262, 3, 54, 20, "Retour", 0);
    if (!st_ntr && !st_nsr) text_wrap(&font_body, 10, 36, 300, 2, "Pas encore d'essai : Décis. → Rip + test.", C_MUTED);
    for (i = 0; i < st_nsr + st_ntr && y < 226; i++) {        /* Livrer's rows first, then the trial's */
        const StRow *q = i < st_nsr ? &st_sr[i] : &st_tr[i - st_nsr];
        u16 c = q->level == 'o' ? C_OK : q->level == 'w' ? C_WARN : q->level == 'b' ? C_DANGER : C_MUTED;
        int n = text_w(&font_small, q->value) > 214 ? 2 : 1;
        if (y + 13 * n > 238) break;
        circle(9, y + 7, 3, c);
        text_wrap(&font_bold, 16, y, 84, 1, q->label, C_TXT);
        text_wrap(&font_small, 102, y + 1, 214, n, q->value, q->level == 'b' ? C_DANGER : C_TXT);
        y += 13 * n + 2;
    }
}

#define ST_TAB_X 26                           /* the Cartes header's tabs: Combats | Scènes */
#define ST_TAB_W 68
#define ST_MAP_ROWS 6                         /* rows of two maps on the Cartes page (the sync buttons below) */
#define ST_NOTE_ROWS 4

static void st_scroll_buttons(void)
{
    button(170, 3, 40, 20, "▲", 0);
    button(214, 3, 40, 20, "▼", 0);
    button(262, 3, 54, 20, "Retour", 0);
}

static void st_hhmm(char *t, size_t n, time_t w)
{
    struct tm *tm = w ? localtime(&w) : NULL;
    if (tm) strftime(t, n, "%H:%M:%S", tm); else snprintf(t, n, "—");
}

/* the list's pictos (user 2026-12-10), the web's too: the rip state, the looks proposed
   (filled: decisions waiting), the last Rip + test, the original's forced weather (W rain, O
   storm, N snow: user 2026-12-19); drawn from the right, the name before them */
static int st_map_pictos(const StMap *q, int right, int y)
{
    static const char *states[6][2] = { { "en cours", "✎" }, { "à revoir", "⚑" }, { "rippée", "⚒" },
                                        { "validée", "✓" }, { "livrée", "★" }, { "à faire", "" } };
    const u16 cols[6] = { C_WARN, C_DANGER, RGB(94, 168, 255), C_OK, RGB(255, 209, 102), C_MUTED };
    int i, x = right;
    const char *wx = strchr(q->pics, 'W') ? "☂" : strchr(q->pics, 'O') ? "⚡" : strchr(q->pics, 'N') ? "❄" : NULL;
    if (wx) {                                                  /* the forced weather (tds.maps_list) */
        x -= 12;
        text(&font_bold, x, y, wx, RGB(94, 168, 255));
        x -= 2;
    }
    if (strchr(q->pics, 'T') || strchr(q->pics, 'X')) {        /* the trial: TI on green or red */
        int ok = strchr(q->pics, 'T') != NULL, w = text_w(&font_small, "TI") + 8;
        x -= w;
        round_rect(x, y + 1, w, 14, 6, ok ? C_OK : C_DANGER);
        text(&font_small, x + 4, y + 1, "TI", RGB(255, 255, 255));
        x -= 3;
    }
    if (strchr(q->pics, 'L') || strchr(q->pics, 'P')) {        /* the looks proposed, decisions waiting */
        int wait = strchr(q->pics, 'P') != NULL;
        x -= 14;
        if (wait) round_rect(x - 1, y + 1, 15, 14, 6, C_ACCENT);
        text(&font_bold, x + 1, y, "✦", wait ? RGB(255, 255, 255) : C_ACCENT);
        x -= 2;
    }
    for (i = 0; i < 6 && strcmp(q->state, states[i][0]); i++) {}
    if (i < 5) { x -= 13; text(&font_bold, x, y, states[i][1], cols[i]); }
    return x;
}

static int st_list_n(void) { return st_scn_mode ? st_nscn : st_nmaps; }

/* Cartes > Scènes (user 2026-12-21): the maps only the story's scenes use, before any rip;
   a touch shows the map's scenes on the top screen */
static void studio_draw_scene_maps(void)
{
    char t[64];
    int i;
    for (i = st_maps_top; i < st_nscn && i < st_maps_top + 2 * ST_MAP_ROWS; i++) {
        int j = i - st_maps_top, x = 4 + (j & 1) * 158, y = 30 + (j >> 1) * 26, w;
        const StScn *q = &st_scn[i];
        round_border(x, y, 154, 23, 5, i == st_scn_on ? RGB(40, 52, 70) : C_SURF, i == st_scn_on ? C_PEN : C_BORDER);
        snprintf(t, sizeof t, "%d sc.", q->nsc);
        w = text_w(&font_small, t);
        text(&font_small, x + 150 - w, y + 4, t, C_MUTED);
        snprintf(t, sizeof t, "%03d %s", q->map, q->name);
        text_wrap(&font_small, x + 6, y + 4, 140 - w, 1, t, C_TXT);
    }
}

static void studio_draw_maps(void)
{
    char t[64];
    int i, n = st_list_n();
    header("", C_ACCENT);                       /* the two lists as tabs, their sizes in them */
    st_scroll_buttons();
    snprintf(t, sizeof t, "Combats %d", st_nmaps);
    button(ST_TAB_X, 3, ST_TAB_W, 20, t, !st_scn_mode);
    snprintf(t, sizeof t, "Scènes %d", st_nscn);
    button(ST_TAB_X + ST_TAB_W + 4, 3, ST_TAB_W, 20, t, st_scn_mode);
    if (!n) text_wrap(&font_body, 10, 36, 300, 2, "Aucune liste : refais un envoi depuis le PC.", C_MUTED);
    if (st_scn_mode) studio_draw_scene_maps();
    else for (i = st_maps_top; i < st_nmaps && i < st_maps_top + 2 * ST_MAP_ROWS; i++) {
        int j = i - st_maps_top, x = 4 + (j & 1) * 158, y = 30 + (j >> 1) * 26, left;
        const StMap *q = &st_maps[i];
        u16 c = !strcmp(q->light, "green") ? C_OK : !strcmp(q->light, "red") ? C_DANGER : C_WARN;
        round_border(x, y, 154, 23, 5, q->map == st_map ? RGB(40, 52, 70) : C_SURF, q->map == st_want ? C_PEN : C_BORDER);
        circle(x + 10, y + 11, 4, c);
        left = st_map_pictos(q, x + 151, y + 4);
        snprintf(t, sizeof t, "%03d %s", q->map, q->name);
        text_wrap(&font_small, x + 18, y + 4, left - x - 20, 1, t, !strcmp(q->state, "à faire") ? C_MUTED : C_TXT);
    }
    if (st_scn_mode && st_scn_on >= 0) {        /* the scene map touched: its rip, its scene */
        button(4, 190, 102, 24, "Ripper la vue", 1);
        button(110, 190, 102, 24, "Ouvrir la scène", 0);
    } else {   /* the sync by hand (user 2026-12-10), with its times: what is waiting goes now, the map comes back whole */
        char a[24], b[24];
        st_hhmm(a, sizeof a, st_recv_t); st_hhmm(b, sizeof b, st_send_t);
        button(4, 190, 102, 24, "▲ Envoyer au PC", st_pending() ? 1 : 0);
        button(110, 190, 102, 24, "▼ Recevoir du PC", 0);
        snprintf(t, sizeof t, "reçu %s", a); text(&font_small, 218, 189, t, C_MUTED);
        snprintf(t, sizeof t, "envoyé %s", b); text(&font_small, 218, 201, t, C_MUTED);
    }
    text(&font_small, 8, 222, st_want >= 0 ? "Demandée au PC : elle s'ouvre à la prochaine synchro"
         : st_scn_mode ? "Touche une carte : ses scènes en haut · encore : le ripper"
         : "✎ en cours ⚑ à revoir ⚒ rippée ✓ validée ★ livrée ✦ looks TI essai", C_MUTED);
}

static int q_open(const StPin *q) { return q->id && !strcmp(q->state, "open"); }

/* Notes: every note of this map, newest first, with its state (new = not yet answered by
   the PC); a touch goes to its view; "Claude" asks the open session for one note, the
   bottom button for every open note (ms.ask) */
static void studio_draw_notes(void)
{
    char t[160];
    int i, row = 0;
    snprintf(t, sizeof t, "Notes · %d", st_npins);
    header(t, C_ACCENT);
    st_scroll_buttons();
    if (!st_npins) text_wrap(&font_body, 10, 36, 300, 3, "Aucune note sur cette carte. Pose un point, détoure une zone, ou écris sans point pour toute la carte.", C_MUTED);
    for (i = st_npins - 1 - st_notes_top; i >= 0 && row < ST_NOTE_ROWS; i--, row++) {
        const StPin *q = &st_pins[i];
        int y = 30 + row * 46;
        round_border(4, y, 312, 43, 6, C_SURF, C_BORDER);
        circle(14, y + 10, 4, st_pin_colour(q));
        if (q->id) snprintf(t, sizeof t, "#%d · ", q->id); else t[0] = 0;
        snprintf(t + strlen(t), sizeof t - strlen(t), "%s vue %d · %s · %s", !strcmp(q->kind, "ti") ? "TI" : "PS1",
                 q->rot, q->x < 0 ? "toute la carte" : q->rn >= 3 ? "zone" : "point", st_state_fr(q->state));
        if (q_open(q)) {                               /* one note to the open Claude session */
            if (q->asked || st_ask_notes) text(&font_small, 236, y + 2, "● à Claude", C_ACCENT);
            else button(258, y + 2, 54, 18, "Claude", 0);
        }
        text_wrap(&font_small, 24, y + 2, q_open(q) ? 208 : 286, 1, t, C_MUTED);
        text_wrap(&font_small, 24, y + 16, 286, 2, q->text, C_TXT);
    }
    {
        int open = 0;
        char b[48];
        for (i = 0; i < st_npins; i++) open += q_open(&st_pins[i]);
        if (st_ask_notes) text(&font_small, 8, 216, "● Toutes les notes demandées à Claude", C_ACCENT);
        else if (open) {
            snprintf(b, sizeof b, "Toutes à Claude (%d)", open);
            button(4, 212, 150, 22, b, 0);
            text(&font_small, 160, 216, "touche une note : sa vue", C_MUTED);
        } else text(&font_small, 8, 216, "Envoyées au PC à l'écriture · touche une note pour aller sur sa vue", C_MUTED);
    }
}

static void st_ask(int m)
{
    char v[8];
    snprintf(v, sizeof v, "%d", m);
    if (st_out("open", "want", v, NULL, NULL, 0, NULL)) { st_say("écriture SD impossible"); return; }
    st_want = m;
    st_say("Carte demandée au PC : elle s'ouvre à la prochaine synchro");
}

/* A: the TI look, the rip strategy of this map (the TI view on the top screen) */
/* the decor's white silhouette in force: the look's own, else the kits' default (on for a
   map not shipped) */
static int st_outline_on(void) { return st_lp.outline >= 0 ? st_lp.outline : st_kit[st_rot].outline; }
/* st_look_more: 0 base, 1 Plus, 2 Éléments, 3 the proposed looks, 4 Traits; on that page the elements picked (the target),
   else the group (0 every element, 1 P, 2 F, 3 C), and the first cell shown */
static unsigned char st_el_pick[256];
static int st_el_npick, st_el_grp, st_el_top;
#define ST_EL_CELLS 12
#define ST_NTREAT 6                          /* look.TREATMENTS */
static const char *st_treat_fr[ST_NTREAT] = { "rien", "contour", "aplat", "sombre", "clair", "contraste" };
static const char *st_treat_btn[ST_NTREAT + 1] = { "auto", "rien", "cont.", "aplat", "foncé", "clair", "contr." };
static const char *st_treat_wire[ST_NTREAT] = { "off", "contour", "fill", "dark", "light", "contrast" };

/* an element's own treatment in the console's look, -1 none (the features knob's) */
static int st_el_own(int kind, int num)
{
    int j;
    for (j = 0; j < st_lp.nel; j++) if (st_lp.elk[j] == kind && st_lp.eln[j] == num) return st_lp.elt[j];
    return -1;
}

static void st_el_name(const LookKit *k, int i, char *t, int n)
{
    snprintf(t, n, "%c%d", "PFC"[k->elkind[i] % 3], k->elnum[i]);
}

/* the elements over the PS1 view (the Éléments page): each one's edge in its kind's colour,
   the one picked in the pen's, and its name at its top-left corner */
static void st_el_overlay(int area_w, int area_h, int x0, int y0)
{
    const u16 col[3] = { RGB(230, 40, 40), RGB(40, 110, 255), RGB(245, 150, 20) };
    const LookKit *k = &st_kit[st_rot];
    short bx[256], by[256];
    int x, y, i, s = st_zoom;
    if (!k->nel || !k->elem) return;
    for (i = 0; i < 256; i++) bx[i] = by[i] = 32767;
    for (y = 0; y < k->rows; y++)
        for (x = 0; x < k->W; x++) {
            unsigned j = (unsigned)(k->top + y) * k->W + x;
            int e = k->elem[j], sx, sy;
            if (!e) continue;
            if (y < by[e] || (y == by[e] && x < bx[e])) { by[e] = (short)y; bx[e] = (short)x; }
            if (!(k->marks[j] & 8)) continue;
            st_to_screen(area_w, area_h, x0, y0, x, y, &sx, &sy);
            if (sx < 0 || sy < 0 || sx >= TOP_W || sy >= SCR_H) continue;
            fill(sx, sy, s, s, st_el_pick[e - 1] ? C_PEN : col[k->elkind[e - 1] % 3]);
        }
    for (i = 0; i < (int)k->nel; i++) {
        char t[8];
        int sx, sy;
        if (bx[i + 1] == 32767) continue;
        st_el_name(k, i, t, sizeof t);
        st_to_screen(area_w, area_h, x0, y0, bx[i + 1], by[i + 1], &sx, &sy);
        sy -= 12;
        if (sx < 0 || sy < 0 || sx >= TOP_W - 20 || sy >= SCR_H - 12) continue;
        round_rect(sx - 1, sy, text_w(&font_small, t) + 4, 12, 3, st_el_pick[i] ? C_PEN : RGB(20, 20, 24));
        text(&font_small, sx + 1, sy - 1, t, C_TXT);
    }
}

/* an element's or a kind's own treatment in the console's look (num 0: the kind), -1 none */
static int st_el_ownk(int kind, int num)
{
    int j;
    for (j = 0; j < st_lp.nel; j++) if (st_lp.elk[j] == kind && st_lp.eln[j] == num) return st_lp.elt[j];
    return -1;
}

/* the Éléments page (Look ▶ Plus ▶ Éléments): a target -- every element, a kind, or the
   elements picked (in the grid or on the PS1 view above) -- then a treatment */
static void studio_draw_elements(void)
{
    static const char *grp[4] = { "Tous", "Tous P", "Tous F", "Tous C" };
    const LookKit *k = &st_kit[st_rot];
    char t[96];
    int i, cur;
    for (i = 0; i < 4; i++) button(8 + i * 78, 26, 74, 22, grp[i], !st_el_npick && st_el_grp == i ? 1 : 0);
    /* the target's treatment now: 0 auto, else 1 + an index of look.TREATMENTS */
    if (st_el_npick) cur = -2;
    else if (st_el_grp) cur = st_el_ownk(st_el_grp - 1, 0) + 1;
    else cur = st_lp.features + 1;
    for (i = st_el_grp || st_el_npick ? 0 : 1; i <= ST_NTREAT; i++)
        button(8 + i * 44, 52, 42, 22, st_treat_btn[i], cur == i ? 1 : 0);
    if (!k->nel) text_wrap(&font_small, 10, 84, 300, 2, "Aucune porte, fenêtre ni colombage repéré sur cette vue.", C_MUTED);
    if (st_el_top >= (int)k->nel) st_el_top = 0;
    for (i = st_el_top; i < (int)k->nel && i < st_el_top + ST_EL_CELLS; i++) {
        int c = i - st_el_top, own = st_el_own(k->elkind[i], k->elnum[i]);
        char n[8];
        st_el_name(k, i, n, sizeof n);
        snprintf(t, sizeof t, "%s %s", n, own < 0 ? "auto" : st_treat_fr[own]);
        button(8 + (c % 3) * 104, 80 + (c / 3) * 25, 100, 22, t, st_el_pick[i] ? 2 : own >= 0 ? 1 : 0);
    }
    button(8, 184, 44, 24, "◀", 0); button(56, 184, 44, 24, "▶", 0);
    button(108, 184, 100, 24, "↶ Annuler", 0); button(212, 184, 100, 24, "↷ Rétablir", 0);
    if (st_el_npick) {
        int n = 0;
        t[0] = 0;
        for (i = 0; i < (int)k->nel && n < 60; i++)
            if (st_el_pick[i]) { char e[8]; st_el_name(k, i, e, sizeof e); n += snprintf(t + n, sizeof t - n, "%s%s", n ? ", " : "", e); }
    } else snprintf(t, sizeof t, "%s", st_el_grp ? (st_el_grp == 1 ? "toutes les portes" : st_el_grp == 2 ? "toutes les fenêtres" : "tous les colombages") : "tous les éléments");
    {
        char line[140];
        snprintf(line, sizeof line, "Cible : %s · vue %d, %u éléments%s", t, st_rot, k->nel, k->nel > ST_EL_CELLS ? " (◀ ▶)" : "");
        text_wrap(&font_small, 10, 212, 300, 1, line, C_MUTED);
    }
    text_wrap(&font_small, 10, 225, 300, 1, "P porte · F fenêtre · C colombage. Touche-les, puis un traitement.", C_MUTED);
}

/* the Look page's three tabs, and the value each knob stands at beside its buttons (user
   2026-12-27: « mettre le chiffre sur lequel on a réglé juste à côté ») */
static const struct { int more, x, w; const char *t; } st_look_tabs[3] = {
    { 0, 66, 40, "Base" }, { 1, 109, 40, "Plus" }, { 4, 152, 46, "Traits" } };
static void st_value(int y, const char *t, int set)
{
    text(&font_bold, 144 - text_w(&font_bold, t), y, t, set ? C_ACCENT : C_MUTED);
}
static void st_steps(int y, double v)                /* a knob in steps, 0 its rest; + raises it */
{
    char t[12];
    int n = (int)floor(v + .5);
    snprintf(t, sizeof t, n > 0 ? "+%d" : n < 0 ? "−%d" : "%d", n < 0 ? -n : n);
    st_value(y, t, n != 0);
}
static void st_percent(int y, double v)
{
    char t[12];
    snprintf(t, sizeof t, "%d %%", (int)floor(v * 100 + .5));
    st_value(y, t, v > .005);
}

/* the « Traits » tab: the knobs the user turns most, one row each, spaced, every choice its
   own button with the one in force lit (user 2026-12-27: they stood too close, a missed tap
   moved the neighbour). Row r's cell i of n; the same rectangles are drawn and hit. */
enum { ST_TR_SEAMS, ST_TR_EDGE, ST_TR_VOLUMES, ST_TR_SCOPE, ST_TR_LIGHT, ST_TR_MASTER };
static int st_tr_x(int i, int n) { return 94 + i * 220 / n; }
static int st_tr_w(int n) { return 220 / n - 4; }
static int st_tr_y(int r) { return 28 + r * 32; }
#define ST_TR_H 26
static int st_tr_hit(int x, int y, int r, int n)     /* the cell touched, -1 none */
{
    int i;
    for (i = 0; i < n; i++) if (hit(x, y, st_tr_x(i, n), st_tr_y(r), st_tr_w(n), ST_TR_H)) return i;
    return -1;
}
static void st_tr_row(int r, const char *label, int n, const char *const *t, int on)
{
    int i;
    text(&font_bold, 8, st_tr_y(r) + 5, label, C_TXT);
    for (i = 0; i < n; i++) button(st_tr_x(i, n), st_tr_y(r), st_tr_w(n), ST_TR_H, t[i], i == on);
}
static void studio_draw_traits(void)
{
    static const char *const seams[4] = { "sans", "eau", "+ 50 %", "tout" };
    static const char *const vol[5] = { "non", "silh.", "1 gris", "2 gris", "plein" };
    static const char *const master[5] = { "—", "0", "1", "2", "3" };
    static const unsigned char seam_at[4] = { 0, 3, 1, 2 };   /* look.SEAMS: off, all, water, water-half */
    const char *edge[4];
    char v0[20], pc[12];
    const char *scope[3];
    int own = st_lit_one && st_lp.vset[st_rot];
    double rl = own ? st_lp.vrelight[st_rot] : st_lp.relight;
    int rv = own ? st_lp.vview[st_rot] : st_lp.relight_view;
    st_tr_row(ST_TR_SEAMS, "Traits", 4, seams, seam_at[st_lp.seams & 3]);
    edge[0] = st_outline_on() ? "✓ décor" : "✕ décor";        /* the decor's white silhouette */
    edge[1] = st_lp.edge ? "bord : partout" : "bord : sauf eau";   /* the map's outer edge (look edge) */
    st_tr_row(ST_TR_EDGE, "Contour", 2, edge, -1);
    st_tr_row(ST_TR_VOLUMES, "Volumes", 5, vol, st_lp.volumes == 2 ? 1 + st_lp.fold : st_lp.volumes);
    snprintf(v0, sizeof v0, "vue %d%s", st_rot, st_lp.vset[st_rot] ? " ●" : "");
    scope[0] = "toutes"; scope[1] = v0; scope[2] = "✕ commun";
    st_tr_row(ST_TR_SCOPE, "Éclairage", own ? 3 : 2, scope, st_lit_one ? 1 : 0);
    text(&font_bold, 8, st_tr_y(ST_TR_LIGHT) + 5, "PS1 / égal", C_TXT);
    button(st_tr_x(0, 3), st_tr_y(ST_TR_LIGHT), st_tr_w(3), ST_TR_H, "− PS1", 0);
    button(st_tr_x(2, 3), st_tr_y(ST_TR_LIGHT), st_tr_w(3), ST_TR_H, "+ égal", 0);
    snprintf(pc, sizeof pc, "%d %%", (int)floor(rl * 100 + .5));
    text(&font_bold, st_tr_x(1, 3) + (st_tr_w(3) - text_w(&font_bold, pc)) / 2, st_tr_y(ST_TR_LIGHT) + 5, pc, C_ACCENT);
    st_tr_row(ST_TR_MASTER, "Vue maître", 5, master, rv + 1);
    text_wrap(&font_small, 8, 222, 304, 1, st_look_line("réglage en vigueur"), C_MUTED);
}

static void studio_draw_look(void)
{
    int tab;
    header("Look", C_ACCENT);
    for (tab = 0; tab < 3; tab++)
        button(st_look_tabs[tab].x, 3, st_look_tabs[tab].w, 20, st_look_tabs[tab].t, st_look_tabs[tab].more == st_look_more);
    if (st_look_more == 4) { button(202, 3, 27, 20, "↶", 0); button(232, 3, 27, 20, "↷", 0); }
    else button(202, 3, 57, 20, "Défaut", 0);
    button(262, 3, 54, 20, "Retour", 0);
    if (st_look_more == 2) { studio_draw_elements(); return; }
    if (st_look_more == 4) { studio_draw_traits(); return; }
    if (st_look_more == 3) {                 /* the looks proposed (look.propose): preview, then pick */
        int i;
        if (!st_nalts) {
            text_wrap(&font_body, 10, 36, 300, 2, "Aucun look proposé sur cette carte.", C_MUTED);
            if (st_ask_looks) text_wrap(&font_body, 10, 80, 300, 2, "● Demandés à Claude : la session ouverte les calcule.", C_ACCENT);
            else button(60, 80, 200, 30, "Demander à Claude", 1);
        }
        for (i = 0; i < st_nalts; i++) {     /* four looks: a line of note each */
            int rh = st_nalts > 3 ? 38 : 51, y = 28 + i * rh, by = y + (rh - 30) / 2;
            int now = i == st_alt_now(), tw = now ? text_w(&font_small, "✓ en vigueur") + 10 : 0;
            round_border(4, y, 312, rh - 4, 6, st_alt_on == i ? C_BORDER : C_SURF, now ? C_OK : C_BORDER);
            text_wrap(&font_bold, 10, y + 3, 196 - tw, 1, st_alts[i].name, C_TXT);
            if (now) {                       /* the look in force is this one (user 2026-12-10) */
                round_rect(204 - tw, y + 4, tw, 14, 6, C_OK);
                text(&font_small, 209 - tw, y + 4, "✓ en vigueur", RGB(255, 255, 255));
            }
            text_wrap(&font_small, 10, y + 20, 196, st_nalts > 3 ? 1 : 2, st_alts[i].note, C_MUTED);
            button(208, by, 48, 26, "Voir", st_alt_on == i ? 1 : 0);
            button(260, by, 52, 26, "Choisir", 3);
        }
        button(8, 184, 76, 24, "En vigueur", 0); button(88, 184, 46, 24, "↶", 0);
        if (st_nalts) button(138, 184, 86, 24, st_ask_looks ? "● Claude…" : "Refaire", 0);   /* new looks asked */
        button(228, 184, 84, 24, "Duel ▶", st_nalts ? 3 : 1);
        text_wrap(&font_small, 10, 212, 300, 1, st_look_line("réglage en vigueur"), C_MUTED);
        text_wrap(&font_small, 10, 225, 300, 1, "Voir : aperçu ici. Choisir : le look. Duel : à l'aveugle.", C_MUTED);
        return;
    }
    if (st_look_more) {                      /* the PS1-side transforms (look.py: crisp, light, seams, features, relight) */
        text(&font_bold, 10, 35, "Aplats", C_TXT); st_percent(35, st_lp.crisp);
        button(150, 28, 78, 28, "− moins", 0); button(234, 28, 78, 28, "+ plus", 0);
        text(&font_bold, 10, 71, "Lumière", C_TXT);          /* + from the left */
        {
            char t[12];
            int n = (int)floor(fabs(st_lp.light) + .5);
            snprintf(t, sizeof t, !n ? "0" : st_lp.light > 0 ? "◀ %d" : "%d ▶", n);
            st_value(71, t, n != 0);
        }
        button(150, 64, 78, 28, "◀ gauche", 0); button(234, 64, 78, 28, "droite ▶", 0);
        text(&font_bold, 10, 107, "Dessous de la carte", C_TXT);    /* look under */
        button(150, 100, 162, 28, st_lp.under == 3 ? "noir" : st_lp.under == 2 ? "gris foncé" : st_lp.under == 1 ? "gris clair" : "absent", 0);
        text(&font_bold, 10, 143, "Éléments", C_TXT);          /* doors, windows, timber: their own page */
        button(150, 136, 162, 28, "Portes, fenêtres… ▶", 0);
        button(8, 184, 70, 24, "↶", 0); button(82, 184, 70, 24, "↷", 0);
        if (st_wtiles) {                     /* the water's animation: its tone, then its pace */
            button(156, 184, 100, 24, ST_TONE_FR[st_water_tone], 0);
            button(260, 184, 52, 24, st_water == 2 ? "rapide" : st_water == 1 ? "lente" : st_water == 4 ? "cascade"
                                    : st_water == 3 ? "figée" : "aucune", 0);
        }
        text_wrap(&font_small, 10, 212, 300, 1, st_look_line("réglage en vigueur : renvoie la carte depuis le PC"), C_MUTED);
        text_wrap(&font_small, 10, 225, 300, 1, "Transformations du PS1 avant les 4 gris : calculées ici.", C_MUTED);
        return;
    }
    text(&font_bold, 10, 31, "Contraste", C_TXT); st_steps(31, (0.65 - st_lp.contrast) * 10);
    button(150, 26, 78, 24, "− moins", 0); button(234, 26, 78, 24, "+ plus", 0);
    text(&font_bold, 10, 57, "Luminosité", C_TXT); st_steps(57, st_lp.brightness);
    button(150, 52, 78, 24, "− sombre", 0); button(234, 52, 78, 24, "+ clair", 0);
    text(&font_bold, 10, 83, "Ombres", C_TXT); st_steps(83, st_lp.shadow);
    button(150, 78, 78, 24, "− noires", 0); button(234, 78, 78, 24, "+ claires", 0);
    text(&font_bold, 10, 109, "Couleurs", C_TXT); st_steps(109, st_lp.colour);
    button(150, 104, 78, 24, "− fondues", 0); button(234, 104, 78, 24, "+ séparées", 0);
    text(&font_bold, 10, 135, "Matières", C_TXT); st_percent(135, st_lp.matter);             /* look.materials: doors, roofs, timber */
    button(150, 130, 78, 24, "− fondues", 0); button(234, 130, 78, 24, "+ séparées", 0);
    text(&font_bold, 10, 161, "Style", C_TXT);
    button(84, 156, 74, 24, "C2", st_lp.style == LK_C2); button(162, 156, 74, 24, "C2 clair", st_lp.style == LK_C2_LIGHT); button(240, 156, 74, 24, "Plat", st_lp.style == LK_FLAT);
    button(8, 184, 98, 24, "↶ Annuler", 0); button(110, 184, 98, 24, "↷ Rétablir", 0);
    { char t[24]; snprintf(t, sizeof t, "Proposés (%d)", st_nalts); button(212, 184, 100, 24, t, st_nalts ? 1 : 0); }
    text_wrap(&font_small, 10, 212, 300, 1, st_look_line("réglage en vigueur : renvoie la carte depuis le PC"), C_MUTED);
    text_wrap(&font_small, 10, 225, 300, 1, "Chaque réglage redessine les vues TI ici, puis part au PC (annulable).", C_MUTED);
}

/* the spinner: while the PC prepares a map or applies a request, the answer comes with the
   next sync round (a few seconds on the console's Wi-Fi) -- user 2026-12-09 */
static void st_spinner(void)
{
    char t[64];
    int i, w, x, y = ST_BAR - 22, up = st_busy && !st_stale, down = st_tick < st_rx_until;
    int long_ = st_busy_age > 60 * 3;           /* three seconds without an answer: then say what */
    if (!up && !down) return;
    t[0] = 0;
    if (up && st_want >= 0) snprintf(t, sizeof t, "Le PC prépare la carte %03d…", st_want);   /* important */
    else if (up && st_trial_wait) snprintf(t, sizeof t, "Rip + test en cours sur le PC…");
    else if (up && long_) snprintf(t, sizeof t, st_busy <= st_saving ? "Sauvegarde sur le PC (%d)…" : "Le PC applique (%d)…", st_busy);
    if (!t[0]) {                                /* the usual: an arrow, nothing to read (user 2026-12-10) */
        w = (up && down ? 30 : 18); x = BOT_W - w - 4;
        round_rect(x, y + 2, w, 16, 7, RGB(20, 20, 24));
        if (up) text(&font_small, x + 5, y + 3, "▲", C_ACCENT);
        if (down) text(&font_small, x + (up ? 17 : 5), y + 3, "▼", C_OK);
        return;
    }
    w = text_w(&font_small, t) + 34; x = BOT_W - w - 4;
    round_rect(x, y, w, 18, 8, RGB(20, 20, 24));
    for (i = 0; i < 8; i++) {
        static const signed char dx[8] = { 0, 4, 6, 4, 0, -4, -6, -4 }, dy[8] = { -6, -4, 0, 4, 6, 4, 0, -4 };
        circle(x + 13 + dx[i], y + 9 + dy[i], 1.5f, i == (st_tick / 4) % 8 ? C_TXT : RGB(80, 84, 96));
    }
    text(&font_small, x + 26, y + 2, t, C_TXT);
}

static void studio_draw_page(void);
static void studio_draw_bottom(void) { studio_draw_page(); st_spinner(); }

static void studio_draw_page(void)
{
    int k = st_swap ? 0 : 1;
    fill(0, 0, BOT_W, SCR_H, RGB(255, 255, 255));
    if (st_page == 1) { fill(0, 0, BOT_W, SCR_H, C_BG); studio_draw_decisions(); return; }
    if (st_page == 2) { fill(0, 0, BOT_W, SCR_H, C_BG); studio_draw_maps(); return; }
    if (st_page == 4) { fill(0, 0, BOT_W, SCR_H, C_BG); studio_draw_notes(); return; }
    if (st_page == 5) { fill(0, 0, BOT_W, SCR_H, C_BG); studio_draw_look(); return; }
    if (st_page == 6) { studio_draw_duel(); return; }
    if (st_page == 7) { fill(0, 0, BOT_W, SCR_H, C_BG); studio_draw_result(); return; }
    if (st_page == 8) { fill(0, 0, BOT_W, SCR_H, C_BG); studio_draw_fx(); return; }
    if (st_page == 3) {
        st_ensemble(st_swap ? 0 : 1, 0, 0, BOT_W, ST_BAR);
        fill(0, ST_BAR, BOT_W, SCR_H - ST_BAR, C_BG);
        text_c(&font_small, 0, ST_BAR + 6, BOT_W, "Ensemble · touche une vue pour l'ouvrir · SELECT revient", C_MUTED);
        text_c(&font_small, 0, ST_BAR + 20, BOT_W, "C-stick/Y zoom · stick : les 8 vues ensemble · X échange · START recentre", C_MUTED);
        return;
    }
    st_picture(k, 0, 0, BOT_W, ST_BAR);
    if (k == 1) st_fx_reminder(2, ST_BAR - 17, BOT_W - 4);   /* the effects in force (the TI side) */
    if ((st_status[0] && st_status_left > 0) || recording == REC_STUDIO || BUSY(JOB_TRANSCRIBE)) {
        const char *s = recording == REC_STUDIO ? "Enregistrement… touche le micro pour arrêter"
                      : BUSY(JOB_TRANSCRIBE) ? "Transcription sur le PC…" : st_status;
        round_rect(2, 2, BOT_W - 4, 18, 6, RGB(20, 20, 24));
        text_wrap(&font_small, 8, 4, BOT_W - 16, 1, s, recording == REC_STUDIO ? C_DANGER : C_TXT);
    }
    fill(0, ST_BAR, BOT_W, SCR_H - ST_BAR, C_BG);
    button(2, ST_BAR + 4, 56, 30, "✎ Note", st_pin_x >= 0 ? 1 : 0);
    button(61, ST_BAR + 4, 38, 30, "", recording == REC_STUDIO ? 2 : 0);
    icon(I_MIC, 72, ST_BAR + 12, C_TXT, recording == REC_STUDIO ? C_DANGER : RGB(36, 39, 47));
    button(102, ST_BAR + 4, 50, 30, "Look", 0);
    button(155, ST_BAR + 4, 56, 30, "Effets", 0);
    button(214, ST_BAR + 4, 56, 30, st_nprops ? "Décis. !" : "Décis.", st_nprops ? 1 : 0);
    button(273, ST_BAR + 4, 45, 30, "Fermer", 0);
}

/* ---- opening, closing ---- */
static void studio_open(void)
{
    const char *err;
    int was = panel == P_STUDIO ? st_map : -1;
    if (panel && panel != P_STUDIO) { say("Ferme d'abord le panneau ouvert"); return; }
    err = studio_load();
    if (err) { say(err); return; }
    if (panel != P_STUDIO) {
        st_prev_speed = session_speed() ? session_speed() : 1;
        session_set_speed(0);
    }
    panel = P_STUDIO;
    if (was == st_map) {                     /* the PC refreshed the same map: the view stays */
        if (st_page == 2) st_page = 0;
        if (st_news[0]) st_say(st_news);           /* else the ▼ said it (user 2026-12-10) */
        st_news[0] = 0;
    } else {
        st_trial_wait = st_ship_wait = st_ship_arm = 0; st_news[0] = 0;
        st_page = 0; st_zoom = 1; st_sy = 0; st_pin_x = st_pin_y = -1; st_status[0] = 0; st_status_left = ST_STATUS_FRAMES;
        if (st_rot > 3 || !st_img[0][st_rot]) st_rot = 0;
        if (!(st_keep >> st_rot & 1))                /* a scene map: the view its scenes are seen from */
            for (st_rot = 0; st_rot < 3 && !(st_keep >> st_rot & 1); st_rot++) {}
        st_sy = st_sy_mid();                         /* opens on the middle of the map */
        snprintf(st_status, sizeof st_status, "%03d %s · %s · fiche complète : Décis.", st_map, st_name, st_light);
    }
    st_want = -1;
    session_log("studio opened: map %d %s", st_map, st_name);
    st_dirty_top = 1; bot_dirty = 1;
}

/* the HOME menu's Studio: the map list first, unless the map left open is being ripped */
static void studio_open_menu(void)
{
    int i;
    studio_open();
    if (panel != P_STUDIO) return;
    for (i = 0; i < st_nmaps && st_maps[i].map != st_map; i++) {}
    if (i == st_nmaps || (strcmp(st_maps[i].state, "en cours") && strcmp(st_maps[i].state, "à revoir"))) { st_page = 2; st_status_left = 0; st_dirty_top = 1; bot_dirty = 1; }
}

static void studio_close(void)
{
    if (recording == REC_STUDIO) { MICU_StopSampling(); micExit(); recording = REC_NONE; }
    session_set_speed(st_prev_speed);
    panel = P_NONE;
    top_dirty = 1; bot_dirty = 1;
}

static void st_clamp(void)
{
    int w = st_img[0][st_rot] ? st_w[0][st_rot] : 320, h = st_img[0][st_rot] ? st_h[0][st_rot] : 200;
    if (st_cx < 0) st_cx = 0;
    if (st_cx > w) st_cx = w;
    if (st_cy < 0) st_cy = 0;
    if (st_cy > h) st_cy = h;
}

static void st_set_rot(int r)
{
    st_rot = (r + 4) % 4; st_pin_x = st_pin_y = -1; st_rn = st_ln = 0;
    memset(st_el_pick, 0, sizeof st_el_pick); st_el_npick = 0; st_el_top = 0;   /* an element's index is its view's */
    if (st_zoom == 1) st_sy = st_sy_mid();
    st_dirty_top = 1; bot_dirty = 1;
}

/* a touch on the bottom picture: the image point under it */
/* a bottom-screen point -> the image pixel under it: 1 when inside the picture */
static int st_image_at(int x, int y, int *ix, int *iy)
{
    int k = st_swap ? 0 : 1, h = st_h[k][st_rot], w = st_w[k][st_rot];
    if (st_zoom == 1) { *ix = x - st_ox[st_rot]; *iy = y - st_row0(ST_BAR, h); }
    else { *ix = st_cx - BOT_W / (2 * st_zoom) + x / st_zoom; *iy = st_cy - ST_BAR / (2 * st_zoom) + y / st_zoom; }
    return *ix >= 0 && *iy >= 0 && *ix < w && *iy < h;
}

static void st_tap(int x, int y)
{
    int ix, iy;
    if (!st_image_at(x, y, &ix, &iy)) { st_say("Hors de l'image : la note portera sur toute la carte"); st_pin_x = st_pin_y = -1; st_rn = 0; st_dirty_top = 1; return; }
    st_rn = 0;
    st_pin_x = ix; st_pin_y = iy;
    {
        char m[96];
        snprintf(m, sizeof m, "Point %d,%d (%s) : ✎ pour écrire, micro pour dicter", ix, iy, st_side ? "TI" : "PS1");
        st_say(m);
    }
    st_dirty_top = 1;
}

/* a stroke on the picture: a short one is a tap (a point), a longer one outlines a zone */
static void st_stroke(int x, int y, int down_edge)
{
    int ix, iy;
    if (down_edge) { st_drag = 1; st_ln = 0; st_dx0 = x; st_dy0 = y; }
    if (!st_drag || !st_image_at(x, y, &ix, &iy)) return;
    if (st_ln && abs(ix - st_lx[st_ln - 1]) + abs(iy - st_ly[st_ln - 1]) < 3) return;
    if (st_ln == 64) {                               /* full: keep every other point */
        int i;
        for (i = 0; i < 32; i++) { st_lx[i] = st_lx[2 * i]; st_ly[i] = st_ly[2 * i]; }
        st_ln = 32;
    }
    st_lx[st_ln] = (short)ix; st_ly[st_ln++] = (short)iy;
    if (st_ln > 2) { st_dirty_top = 1; bot_dirty = 1; }
}

static void st_stroke_end(void)
{
    int i, x0 = 9999, x1 = -1, y0 = 9999, y1 = -1;
    long sx = 0, sy = 0;
    st_drag = 0;
    for (i = 0; i < st_ln; i++) {
        if (st_lx[i] < x0) x0 = st_lx[i];
        if (st_lx[i] > x1) x1 = st_lx[i];
        if (st_ly[i] < y0) y0 = st_ly[i];
        if (st_ly[i] > y1) y1 = st_ly[i];
        sx += st_lx[i]; sy += st_ly[i];
    }
    if (st_ln < 4 || (x1 - x0 < 8 && y1 - y0 < 8)) { st_ln = 0; st_tap(st_dx0, st_dy0); return; }
    st_rn = st_ln; st_ln = 0;
    st_pin_x = (int)(sx / st_rn); st_pin_y = (int)(sy / st_rn);
    st_say("Zone détourée : ✎ ou micro pour la décrire, B l'efface");
    st_dirty_top = 1; bot_dirty = 1;
}

/* a choice that matters (a look picked, the map validated): back to the picture at once, the
   spinner turning, "pending" said until the PC has taken the request, then "done" (user
   2026-12-10) */
static char st_confirm[120];
static void st_back_waiting(const char *pending, const char *done)
{
    st_page = 0; st_look_more = 0;
    snprintf(st_confirm, sizeof st_confirm, "%s", done);
    st_say(pending);
    st_status_left = 60 * 60;                    /* held until the PC answers */
    st_dirty_top = 1; bot_dirty = 1;
}

/* a proposal the picture shows (user 2026-12-10: see what a decision does before deciding):
   a look, or the water's animation or tone */
static int st_prop_pic(int i)
{
    if (i < 0 || i >= st_nprops) return 0;
    if (st_props[i].wire[0]) return st_lp_ok;
    return st_wtiles && (!strcmp(st_props[i].key, "water") || !strcmp(st_props[i].key, "water_tone"));
}

/* the Décisions page shows the TI view on the top screen while a proposal there changes it */
static int st_dec_top(void)
{
    int i;
    for (i = 0; i < st_nprops && i < 3; i++) if (st_prop_pic(i)) return 1;
    return 0;
}

/* the preview off: the look and the water in force again */
static void st_prop_off(void)
{
    if (st_prop_on < 0) return;
    if (st_prop_wet >= 0) { st_water = st_prop_wet; st_water_tone = st_prop_tone; st_prop_wet = -1; st_water_key = -1; }
    else { st_lp = st_lp_force; st_local_look(); }
    st_prop_on = -1; st_dirty_top = 1;
}

/* Après on proposal i: the picture as it would be */
static int st_prop_show(int i)
{
    const StProp *q = &st_props[i];
    if (q->wire[0]) {
        LookParams lp;
        if (!st_parse_look(q->wire, &lp)) return 0;
        st_lp = lp; st_prop_on = i; st_dirty_top = 1;
        return st_local_look();
    }
    st_prop_wet = st_water; st_prop_tone = st_water_tone; st_prop_on = i;
    if (!strcmp(q->key, "water_tone")) st_water_tone = st_tone_of(q->value);
    else {
        static const char *modes[5] = { "none", "still", "rapid", "static", "falls" };
        int m;
        for (m = 4; m > 0 && strcmp(q->value, modes[m]); m--) ;
        st_water = m;
    }
    st_water_key = -1; st_dirty_top = 1;
    return 1;
}

static void st_decide(int i, const char *state)
{
    char key[24];
    if (i < 0 || i >= st_nprops) return;
    snprintf(key, sizeof key, "%s", st_props[i].key);
    st_prop_off();
    st_out("decision", "key", st_props[i].key, "state", state, 0, NULL);
    memmove(&st_props[i], &st_props[i + 1], sizeof *st_props * (size_t)(st_nprops - i - 1));
    st_nprops--;
    if (strcmp(state, "approved")) { st_say("Proposition rejetée"); return; }
    {                                           /* back to the picture: the PC applies it and */
        char said[96], done[96];                /* pushes the new pictures (user 2026-12-10)  */
        snprintf(said, sizeof said, "« %s » approuvé : le PC l'applique…", key);
        snprintf(done, sizeof done, "✓ « %s » approuvé, image à jour", key);
        st_back_waiting(said, done);
    }
}

/* the Look page's water setting (user 2026-12-10): the tone goes round the four
   (st_tone_next; the PS1 texture and the baked bottoms retired 2026-12-18),
   the pace lente <-> rapide; played here at once, the PC records both (decisions water_tone,
   water) */
static void st_water_set(int tone, int pace)
{
    char v[32], said[64];
    snprintf(v, sizeof v, "%s/%s", ST_TONE_ID[tone], pace == 2 ? "rapid" : "still");
    if (st_out("water", "value", v, NULL, NULL, 0, NULL)) { st_say("écriture SD impossible"); return; }
    st_saving++;                                 /* the animation is the console's: the PC only saves it */
    st_water = pace; st_water_tone = tone; st_water_key = -1; st_dirty_top = 1;
    st_fxp_route_set("?");
    snprintf(said, sizeof said, "%s, %s", ST_TONE_FR[tone], pace == 2 ? "rapide" : "lente");
    st_say(said);
}

#include "studio_fx.inc"

static void studio_touch(int x, int y, int down_edge)
{
    const char *err;
    if (st_page == 0 && y < ST_BAR && recording != REC_STUDIO && (down_edge || st_drag)) { st_stroke(x, y, down_edge); return; }
    if (!down_edge) return;
    if (st_page == 8) { studio_touch_fx(x, y); bot_dirty = 1; return; }
    if (st_page == 6) {
        int k = (int)strlen(st_dv);
        if (st_ndr && k < st_ndr) {
            if (hit(x, y, 4, ST_BAR + 4, 100, 30)) st_duel_vote("L");
            else if (hit(x, y, 108, ST_BAR + 4, 52, 30)) st_duel_vote("=");
            else if (hit(x, y, 164, ST_BAR + 4, 100, 30)) st_duel_vote("R");
            else if (hit(x, y, 268, ST_BAR + 4, 48, 30)) st_duel_vote("undo");
        } else if (hit(x, y, 262, 3, 54, 20)) st_open_look();
        else if ((!st_ndr && st_nalts && hit(x, y, 60, 110, 200, 30)) || (st_ndr && hit(x, y, 60, 204, 200, 28))) st_duel_vote("start");
        bot_dirty = 1;
        return;
    }
    if (st_page == 3) {
        if (y < ST_BAR) { st_set_rot((x >= BOT_W / 2) + 2 * (y >= ST_BAR / 2)); st_page = 0; st_dirty_top = 1; }
        bot_dirty = 1;
        return;
    }
    if (st_page == 2) {
        int i;
        if (hit(x, y, 262, 3, 54, 20)) { st_page = 0; st_dirty_top = 1; }
        if (hit(x, y, 170, 3, 40, 20) && st_maps_top > 0) st_maps_top -= 2 * ST_MAP_ROWS;
        if (hit(x, y, 214, 3, 40, 20) && st_maps_top + 2 * ST_MAP_ROWS < st_list_n()) st_maps_top += 2 * ST_MAP_ROWS;
        if (st_maps_top < 0) st_maps_top = 0;
        for (i = 0; i < 2; i++)                       /* the tabs: Combats | Scènes */
            if (hit(x, y, ST_TAB_X + i * (ST_TAB_W + 4), 3, ST_TAB_W, 20) && st_scn_mode != i) {
                st_scn_mode = i; st_maps_top = 0; st_dirty_top = 1;
                bot_dirty = 1;
                return;
            }
        for (i = st_maps_top; i < st_list_n() && i < st_maps_top + 2 * ST_MAP_ROWS; i++) {
            int j = i - st_maps_top;
            if (!hit(x, y, 4 + (j & 1) * 158, 30 + (j >> 1) * 26, 154, 23)) continue;
            if (st_scn_mode && st_scn_on != i) {
                st_scn_on = i; st_dirty_top = 1;
                st_say("Touche-la encore pour la ripper");
            } else st_ask(st_scn_mode ? st_scn[i].map : st_maps[i].map);
            break;
        }
        if (st_scn_mode && st_scn_on >= 0) {
            if (hit(x, y, 4, 190, 102, 24)) st_ask(st_scn[st_scn_on].map);
            if (hit(x, y, 110, 190, 102, 24)) st_scene_open(st_scn_on);
            bot_dirty = 1;
            return;
        }
        if (hit(x, y, 4, 190, 102, 24)) {             /* Envoyer: the taps queued go now, the PC takes them in 2 s */
            int n;
            st_look_flush();
            n = st_pending();
            st_say(n ? "Envoyé : le PC relève les envois en attente (toutes les 2 s)" : "Rien en attente : tout est déjà sur le PC");
        }
        if (hit(x, y, 110, 190, 102, 24) && st_map >= 0) {   /* Recevoir: the PC sends the map again, whole */
            st_look_flush();
            if (!st_out("refresh", NULL, NULL, NULL, NULL, 0, NULL)) st_say("Demandé au PC : la carte revient entière à la prochaine synchro");
        }
        bot_dirty = 1;
        return;
    }
    if (st_page == 5) {
        if (hit(x, y, 262, 3, 54, 20)) { st_page = 0; st_dirty_top = 1; }
        else if (st_look_more == 4 ? hit(x, y, 202, 3, 27, 20) : 0) { if (!st_out("undo", NULL, NULL, NULL, NULL, 0, NULL)) st_say("Annulé : le PC renvoie la carte"); }
        else if (st_look_more == 4 ? hit(x, y, 232, 3, 27, 20) : 0) { if (!st_out("redo", NULL, NULL, NULL, NULL, 0, NULL)) st_say("Rétabli : le PC renvoie la carte"); }
        else if (st_look_more != 4 && hit(x, y, 202, 3, 57, 20)) st_look_step("reset", "Tout par défaut");
        else if (y < 26) {
            int i;
            for (i = 0; i < 3; i++)
                if (hit(x, y, st_look_tabs[i].x, 3, st_look_tabs[i].w, 20)) {
                    if (st_look_more == 3 && st_alt_on >= 0) { st_lp = st_lp_force; st_alt_on = -1; st_local_look(); st_describe(); }
                    st_look_more = st_look_tabs[i].more; st_dirty_top = 1;
                }
        }
        else if (st_look_more == 3) {
            int i;
            if (!st_nalts && !st_ask_looks && hit(x, y, 60, 80, 200, 30)) {   /* looks proposed, by Claude */
                if (st_out("ask", "what", "looks", NULL, NULL, 0, NULL)) st_say("écriture SD impossible");
                else { st_ask_looks = 1; st_say("Looks demandés à Claude"); }
            }
            for (i = 0; i < st_nalts; i++) {
                int rh = st_nalts > 3 ? 38 : 51, yy = 28 + i * rh + (rh - 30) / 2 - 10;
                char said[96];
                if (hit(x, y, 208, yy + 10, 48, 26) && st_alts[i].ok) {
                    st_lp = st_alts[i].lp; st_alt_on = i;
                    if (st_local_look()) st_describe();
                    snprintf(said, sizeof said, "Aperçu : %s (pas encore choisi)", st_alts[i].name);
                    st_say(said);
                }
                if (hit(x, y, 260, yy + 10, 52, 26)) {
                    char w[16];
                    snprintf(w, sizeof w, "pick=%d", i);
                    char done[120];
                    snprintf(said, sizeof said, "Look « %s » choisi : le PC l'enregistre…", st_alts[i].name);
                    snprintf(done, sizeof done, "✓ Look « %s » enregistré sur le PC", st_alts[i].name);
                    st_alt_on = -1;
                    st_look_step(w, said);
                    st_look_flush();                 /* at once: the spinner follows it */
                    st_back_waiting(said, done);
                }
            }
            if (hit(x, y, 8, 184, 76, 24)) { st_lp = st_lp_force; st_alt_on = -1; if (st_local_look()) st_describe(); st_say("Look en vigueur"); }
            if (hit(x, y, 88, 184, 46, 24)) { if (!st_out("undo", NULL, NULL, NULL, NULL, 0, NULL)) st_say("Annulé : le PC renvoie la carte"); }
            if (st_nalts && !st_ask_looks && hit(x, y, 138, 184, 86, 24)) {   /* new looks by Claude (user 2026-12-10) */
                if (st_out("ask", "what", "looks", NULL, NULL, 0, NULL)) st_say("écriture SD impossible");
                else { st_ask_looks = 1; bot_dirty = 1; st_say("Nouveaux looks demandés à Claude"); }
            }
            if (hit(x, y, 228, 184, 84, 24)) {      /* the duel: the one under way, else ask the PC */
                if (st_alt_on >= 0) { st_lp = st_lp_force; st_alt_on = -1; st_local_look(); st_describe(); }
                if (!st_ndr || (int)strlen(st_dv) >= st_ndr) { if (st_nalts) st_duel_vote("start"); }
                st_page = 6; st_sy = 0; st_dirty_top = 1;
            }
        }
        else if (st_look_more == 2) {
            const LookKit *k = &st_kit[st_rot];
            int i;
            char w[200], said[96], n[8];
            for (i = 0; i < 4; i++)
                if (hit(x, y, 8 + i * 78, 26, 74, 22)) { st_el_grp = i; memset(st_el_pick, 0, sizeof st_el_pick); st_el_npick = 0; st_dirty_top = 1; }
            for (i = st_el_grp || st_el_npick ? 0 : 1; i <= ST_NTREAT; i++) {
                int j, nw = 0;
                if (!hit(x, y, 8 + i * 44, 52, 42, 22)) continue;
                w[0] = 0;
                if (!st_el_npick && !st_el_grp)          /* every element: the features knob */
                    snprintf(w, sizeof w, "features=%s", st_treat_wire[i - 1]);
                else if (!st_el_npick)                    /* a kind: el:P=dark */
                    snprintf(w, sizeof w, "el:%c=%s", "PFC"[st_el_grp - 1], i ? st_treat_wire[i - 1] : "auto");
                else                                      /* the elements picked, one step each */
                    for (j = 0; j < (int)k->nel; j++) {
                        if (!st_el_pick[j]) continue;
                        st_el_name(k, j, n, sizeof n);
                        if (nw + 24 >= (int)sizeof w) break;
                        nw += snprintf(w + nw, sizeof w - nw, "%sel:%s=%s", nw ? "," : "", n, i ? st_treat_wire[i - 1] : "auto");
                    }
                snprintf(said, sizeof said, "%s : %s", st_el_npick ? "Éléments choisis" : st_el_grp ? "Groupe" : "Tous",
                         i ? st_treat_fr[i - 1] : "auto");
                if (w[0]) {                               /* a step per element, one request */
                    char *q = w, *c;
                    do { c = strchr(q, ','); if (c) *c = 0; st_look_step(q, said); q = c ? c + 1 : NULL; } while (q);
                }
            }
            for (i = st_el_top; i < (int)k->nel && i < st_el_top + ST_EL_CELLS; i++) {
                int c = i - st_el_top;
                if (!hit(x, y, 8 + (c % 3) * 104, 80 + (c / 3) * 25, 100, 22)) continue;
                st_el_pick[i] = !st_el_pick[i];
                st_el_npick += st_el_pick[i] ? 1 : -1;
                st_dirty_top = 1;
            }
            if (hit(x, y, 8, 184, 44, 24) && st_el_top > 0) st_el_top -= ST_EL_CELLS;
            if (hit(x, y, 56, 184, 44, 24) && st_el_top + ST_EL_CELLS < (int)k->nel) st_el_top += ST_EL_CELLS;
            if (st_el_top < 0) st_el_top = 0;
            if (hit(x, y, 108, 184, 100, 24)) { if (!st_out("undo", NULL, NULL, NULL, NULL, 0, NULL)) st_say("Annulé : le PC renvoie la carte"); }
            if (hit(x, y, 212, 184, 100, 24)) { if (!st_out("redo", NULL, NULL, NULL, NULL, 0, NULL)) st_say("Rétabli : le PC renvoie la carte"); }
        }
        else if (st_look_more == 4) {
            static const char *const seams[4] = { "seams=off", "seams=water", "seams=water-half", "seams=all" };
            static const char *const seams_fr[4] = { "Sans traits de matières", "Traits sur l'eau uniquement", "Traits : eau + autres à 50 %", "Traits partout (100 %)" };
            static const char *const vol_fr[5] = { "Sans traits de volumes", "Volumes : silhouettes", "Volumes + plis, 1 gris", "Volumes + plis, 2 gris", "Volumes + plis, plein" };
            int own = st_lit_one && st_lp.vset[st_rot], c;
            char w[16], said[96];
            if ((c = st_tr_hit(x, y, ST_TR_SEAMS, 4)) >= 0) st_look_step(seams[c], seams_fr[c]);
            else if ((c = st_tr_hit(x, y, ST_TR_EDGE, 2)) == 0)
                st_look_step(st_outline_on() ? "outline=off" : "outline=on",
                             st_outline_on() ? "Sans contour blanc du décor" : "Contour blanc du décor (arbustes, cactus)");
            else if (c == 1) st_look_step(st_lp.edge ? "edge=0" : "edge=1", st_lp.edge ? "Bord : sans trait côté eau" : "Bord : trait partout");
            else if ((c = st_tr_hit(x, y, ST_TR_VOLUMES, 5)) >= 0) {
                if (c >= 2) { snprintf(w, sizeof w, "fold=%d", c - 1); st_look_step(w, vol_fr[c]); }
                st_look_step(c == 0 ? "volumes=off" : c == 1 ? "volumes=sil" : "volumes=folds", vol_fr[c]);
            }
            else if ((c = st_tr_hit(x, y, ST_TR_SCOPE, own ? 3 : 2)) >= 0) {
                if (c == 2) {                       /* the shown view back to the common lighting */
                    snprintf(w, sizeof w, "common@%d", st_rot);
                    snprintf(said, sizeof said, "Vue %d : l'éclairage commun", st_rot);
                    st_look_step(w, said);
                } else {
                    st_lit_one = c;
                    if (c) snprintf(said, sizeof said, "Éclairage de la vue %d seule (L/R : une autre vue)", st_rot);
                    else snprintf(said, sizeof said, "Éclairage de toutes les vues");
                    st_say(said);
                }
            }
            else if ((c = st_tr_hit(x, y, ST_TR_LIGHT, 3)) == 0 || c == 2) {
                if (st_lit_one) snprintf(w, sizeof w, "relight@%d%c", st_rot, c ? '+' : '-');
                else snprintf(w, sizeof w, c ? "relight+" : "relight-");
                snprintf(said, sizeof said, "%s%s", st_lit_one ? "Cette vue : " : "",
                         c ? "murs à l'ombre éclaircis (égalisé)" : "éclairage plus proche du PS1");
                st_look_step(w, said);
            }
            else if ((c = st_tr_hit(x, y, ST_TR_MASTER, 5)) >= 0) {     /* the master view: none, 0-3 */
                if (st_lit_one) snprintf(w, sizeof w, "master@%d=%d", st_rot, c - 1);
                else snprintf(w, sizeof w, "master=%d", c - 1);
                if (!c) snprintf(said, sizeof said, "%sPlus de vue maîtresse : éclairage par orientation", st_lit_one ? "Cette vue : " : "");
                else snprintf(said, sizeof said, "%sVue %d maîtresse", st_lit_one ? "Cette vue : " : "", c - 1);
                st_look_step(w, said);
            }
        }
        else if (st_look_more) {
            if (hit(x, y, 150, 28, 78, 28)) st_look_step("crisp-", "Moins d'aplats");
            else if (hit(x, y, 234, 28, 78, 28)) st_look_step("crisp+", "Plus d'aplats (textures moins grises)");
            else if (hit(x, y, 150, 64, 78, 28)) st_look_step("light+", "Lumière vers la gauche");
            else if (hit(x, y, 234, 64, 78, 28)) st_look_step("light-", "Lumière vers la droite");
            else if (hit(x, y, 150, 100, 162, 28)) {        /* the underside's grey: noir -> foncé -> clair -> absent */
                static const char *fr[4] = { "Dessous absent", "Dessous gris clair", "Dessous gris foncé", "Dessous noir" };
                char w[12];
                int nu = st_lp.under == 0 ? 3 : st_lp.under - 1;
                snprintf(w, sizeof w, "under=%d", nu);
                st_look_step(w, fr[nu]);
            }
            else if (hit(x, y, 150, 136, 162, 28)) { st_look_more = 2; st_dirty_top = 1; }
            else if (hit(x, y, 8, 184, 70, 24)) { if (!st_out("undo", NULL, NULL, NULL, NULL, 0, NULL)) st_say("Annulé : le PC renvoie la carte"); }
            else if (hit(x, y, 82, 184, 70, 24)) { if (!st_out("redo", NULL, NULL, NULL, NULL, 0, NULL)) st_say("Rétabli : le PC renvoie la carte"); }
            else if (st_wtiles && hit(x, y, 156, 184, 100, 24)) st_water_set(st_tone_next(st_water_tone), st_water == 2 ? 2 : 1);
            else if (st_wtiles && hit(x, y, 260, 184, 52, 24)) st_water_set(st_water_tone ? st_water_tone : 1, st_water == 2 ? 1 : 2);
        }
        else if (hit(x, y, 150, 26, 78, 24)) st_look_step("contrast-", "Moins de contraste");
        else if (hit(x, y, 234, 26, 78, 24)) st_look_step("contrast+", "Plus de contraste");
        else if (hit(x, y, 150, 52, 78, 24)) st_look_step("brightness-", "Plus sombre");
        else if (hit(x, y, 234, 52, 78, 24)) st_look_step("brightness+", "Plus clair");
        else if (hit(x, y, 150, 78, 78, 24)) st_look_step("shadow-", "Ombres plus noires");
        else if (hit(x, y, 234, 78, 78, 24)) st_look_step("shadow+", "Ombres plus claires");
        else if (hit(x, y, 150, 104, 78, 24)) st_look_step("colour-", "Couleurs plus fondues");
        else if (hit(x, y, 234, 104, 78, 24)) st_look_step("colour+", "Couleurs plus séparées");
        else if (hit(x, y, 150, 130, 78, 24)) st_look_step("matter-", "Matières plus fondues");
        else if (hit(x, y, 234, 130, 78, 24)) st_look_step("matter+", "Matières plus séparées (portes, toits, colombages)");
        else if (hit(x, y, 84, 156, 74, 24)) st_look_step("style=c2", "Style C2");
        else if (hit(x, y, 162, 156, 74, 24)) st_look_step("style=c2-light", "Style C2 clair");
        else if (hit(x, y, 240, 156, 74, 24)) st_look_step("style=flat", "Style plat");
        else if (hit(x, y, 8, 184, 98, 24)) { if (!st_out("undo", NULL, NULL, NULL, NULL, 0, NULL)) st_say("Annulé : le PC renvoie la carte"); }
        else if (hit(x, y, 110, 184, 98, 24)) { if (!st_out("redo", NULL, NULL, NULL, NULL, 0, NULL)) st_say("Rétabli : le PC renvoie la carte"); }
        else if (hit(x, y, 212, 184, 100, 24)) { st_look_more = 3; st_dirty_top = 1; }
        bot_dirty = 1;
        return;
    }
    if (st_page == 7) {
        if (hit(x, y, 262, 3, 54, 20)) { st_page = 1; bot_dirty = 1; }
        return;
    }
    if (st_page == 4) {
        int row;
        if (hit(x, y, 262, 3, 54, 20)) { st_page = 1; bot_dirty = 1; return; }
        if (hit(x, y, 170, 3, 40, 20) && st_notes_top > 0) st_notes_top -= ST_NOTE_ROWS;
        if (hit(x, y, 214, 3, 40, 20) && st_notes_top + ST_NOTE_ROWS < st_npins) st_notes_top += ST_NOTE_ROWS;
        if (st_notes_top < 0) st_notes_top = 0;
        {
            int i, open = 0;
            for (i = 0; i < st_npins; i++) open += q_open(&st_pins[i]);
            if (open && !st_ask_notes && hit(x, y, 4, 212, 150, 22)) {   /* every open note to Claude */
                if (st_out("ask", "what", "notes", NULL, NULL, 0, NULL)) st_say("écriture SD impossible");
                else { st_ask_notes = 1; st_say("Toutes les notes demandées à Claude"); }
                bot_dirty = 1;
                return;
            }
        }
        for (row = 0; row < ST_NOTE_ROWS; row++) {
            int i = st_npins - 1 - st_notes_top - row;
            if (i < 0) break;
            if (q_open(&st_pins[i]) && !st_pins[i].asked && !st_ask_notes && hit(x, y, 258, 30 + row * 46 + 2, 54, 18)) {
                char v[12];
                snprintf(v, sizeof v, "%d", st_pins[i].id);
                if (st_out("ask", "what", "note", "note", v, 0, NULL)) st_say("écriture SD impossible");
                else { st_pins[i].asked = 1; st_say("Note demandée à Claude : la session ouverte y répond"); }
                break;
            }
            if (hit(x, y, 4, 30 + row * 46, 312, 43)) { st_set_rot(st_pins[i].rot); st_page = 0; break; }
        }
        bot_dirty = 1;
        return;
    }
    if (st_page == 1) {
        int i;
        if (hit(x, y, 262, 3, 54, 20) || hit(x, y, 138, 3, 58, 20) || hit(x, y, 200, 3, 58, 20)) st_prop_off();
        if (hit(x, y, 262, 3, 54, 20)) { st_page = 0; st_dirty_top = 1; }
        if (hit(x, y, 138, 3, 58, 20)) { st_page = 4; st_notes_top = 0; bot_dirty = 1; return; }
        if (hit(x, y, 200, 3, 58, 20)) {               /* the catalogue opens on the current map */
            int i;
            st_page = 2;
            st_scn_mode = 0;
            for (i = 0; i < st_nmaps && st_maps[i].map != st_map; i++) {}
            if (i == st_nmaps) {                       /* a scene map: its own list */
                for (i = 0; i < st_nscn && st_scn[i].map != st_map; i++) {}
                if (i < st_nscn) { st_scn_mode = 1; st_scn_on = i; }
            }
            st_maps_top = i < st_list_n() ? i / (2 * ST_MAP_ROWS) * (2 * ST_MAP_ROWS) : 0;
            bot_dirty = 1;
            return;
        }
        for (i = 0; i < 4; i++)                       /* a view kept or dropped, never none */
            if (hit(x, y, 150 + 42 * i, 154, 38, 24)) {
                int k = st_keep ^ 1 << i, j, n = 0;
                char v[12], said[64];
                if (!k) { st_say("Il faut garder au moins une vue"); break; }
                for (j = 0; j < 4; j++) if (k >> j & 1) n += snprintf(v + n, sizeof v - n, "%s%d", n ? "," : "", j);
                if (st_out("views", "value", v, NULL, NULL, 0, NULL)) { st_say("écriture SD impossible"); break; }
                st_saving++; st_keep = k; bot_dirty = 1;
                snprintf(said, sizeof said, "Vues gardées : %s", v);
                st_say(said);
                break;
            }
        for (i = 0; i < st_nprops && i < 3; i++) {
            int yy = 32 + i * 38;
            if (st_prop_pic(i) && hit(x, y, 176, yy + 4, 54, 26)) {   /* seen on the top screen */
                int was = st_prop_on;
                st_prop_off();
                if (was == i) st_say("Avant : ce qui est en vigueur");
                else st_say(st_prop_show(i) ? "Après : la proposition (pas encore approuvée), en haut" : "Aperçu impossible ici");
                bot_dirty = 1; break;
            }
            if (hit(x, y, 234, yy + 4, 38, 26)) { st_decide(i, "approved"); break; }
            if (hit(x, y, 276, yy + 4, 38, 26)) { st_decide(i, "rejected"); break; }
        }
        if ((st_ntr || st_nsr) && hit(x, y, 4, 182, 208, 20)) { st_page = 7; bot_dirty = 1; return; }   /* the Résultat page */
        if (hit(x, y, 216, 182, 100, 20) && !st_out("trial", NULL, NULL, NULL, NULL, 0, NULL)) {
            st_trial_wait = 1;                       /* the line is said when trial.txt changes */
            st_back_waiting("Rip + test : le PC rippe la carte et joue 6 contre 6 (~30 s)…", "");
        }
        if (hit(x, y, 4, 204, 76, 28) && !st_out("progress", "state", "ripped", NULL, NULL, 0, NULL))
            st_back_waiting("Carte rippée : le PC l'enregistre…", "✓ Carte rippée, enregistrée sur le PC");
        if (hit(x, y, 82, 204, 76, 28) && !st_out("progress", "state", "approved", NULL, NULL, 0, NULL))
            st_back_waiting("Carte validée : le PC l'enregistre…", "✓ Carte validée, enregistrée sur le PC");
        if (hit(x, y, 160, 204, 76, 28) && !st_out("progress", "state", "rejected", NULL, NULL, 0, NULL))
            st_back_waiting("Carte à revoir : le PC l'enregistre…", "✓ Carte à revoir, enregistrée sur le PC");
        if (hit(x, y, 238, 204, 78, 28)) {          /* Livrer: twice, it rebuilds the chapter's package */
            if (!strcmp(st_ship_state, "running") || st_ship_wait) st_say("Livraison déjà en cours sur le PC…");
            else if (!st_ship_arm || st_tick - st_ship_arm >= 60 * 4) {
                st_ship_arm = st_tick;
                st_say("Livrer : la carte entre dans le paquet du chapitre (quelques minutes). Appuie encore pour confirmer.");
            } else {
                st_ship_arm = 0;
                if (st_out("ship", NULL, NULL, NULL, NULL, 0, NULL)) st_say("écriture SD impossible");
                else {
                    st_ship_wait = 1;              /* the line is said when ship.txt ends */
                    st_say("Livraison lancée : le PC rippe, empaquette et vérifie…");
                }
            }
        }
        bot_dirty = 1;
        return;
    }
    if (recording == REC_STUDIO) { mic_stop(); bot_dirty = 1; return; }
    if (y < ST_BAR) { bot_dirty = 1; return; }
    if (hit(x, y, 2, ST_BAR + 4, 56, 30)) {
        edit_field(st_text, sizeof st_text, st_pin_x < 0 ? (st_side ? "Toute la carte, côté TI" : "Toute la carte, côté PS1")
                   : st_side ? "Ce qui ne va pas sur la TI" : "Ce qui ne va pas sur la PS1", 1);
        if (st_text[0]) { err = studio_note(st_text, "fix"); st_say(err ? err : "Note écrite, le PC la relève"); }
    } else if (hit(x, y, 61, ST_BAR + 4, 38, 30)) {
        mic_start(REC_STUDIO);
    } else if (hit(x, y, 102, ST_BAR + 4, 50, 30)) st_open_look();
    else if (hit(x, y, 155, ST_BAR + 4, 56, 30)) { st_page = 8; st_dirty_top = 1; }
    else if (hit(x, y, 214, ST_BAR + 4, 56, 30)) { st_page = 1; st_dirty_top = 1; }
    else if (hit(x, y, 273, ST_BAR + 4, 45, 30)) st_quit();
    bot_dirty = 1;
}

/* the buttons while the Studio is open (the calculator is paused) */
/* one knob step for the PC (the Look page, the d-pad on the picture): it answers with the
   four TI views redrawn */
/* the taps of a second go as one request (user 2026-12-09: ten taps, one update): queued
   here, sent once the buttons have been still for a second (st_look_flush) */
/* look.step on the console's copy of the look, the same clamps and rounding */
static int st_look_apply(const char *what)
{
    static const char *styles[3] = { "style=c2", "style=c2-light", "style=flat" };
    double *v = NULL, d = 0, lo = 0, hi = 0;
    int i;
    if (!strcmp(what, "reset")) { if (!st_lp_seed_ok) return 0; st_lp = st_lp_seed; return 1; }
    if (!strncmp(what, "pick=", 5)) {
        int n = atoi(what + 5);
        if (n < 0 || n >= st_nalts || !st_alts[n].ok) return 0;
        st_lp = st_alts[n].lp; return 1;
    }
    if (!strcmp(what, "outline=on")) { st_lp.outline = 1; return 1; }
    if (!strcmp(what, "outline=off")) { st_lp.outline = 0; return 1; }
    if (!strcmp(what, "outline=auto")) { st_lp.outline = -1; return 1; }
    if (!strncmp(what, "seams=", 6)) {
        const char *v = what + 6;
        st_lp.seams = !strcmp(v, "off") ? 0 : !strcmp(v, "water") ? 2 : !strcmp(v, "water-half") ? 3 : 1;
        return 1;
    }
    if (!strncmp(what, "fold=", 5)) { st_lp.fold = atoi(what + 5); return 1; }
    if (!strncmp(what, "master=", 7)) { st_lp.relight_view = atoi(what + 7); return 1; }   /* look relight_view */
    if (!strncmp(what, "under=", 6)) { st_lp.under = atoi(what + 6); return 1; }   /* look under */
    if (!strncmp(what, "edge=", 5)) { st_lp.edge = atoi(what + 5); return 1; }     /* look edge */
    if ((!strncmp(what, "relight@", 8) || !strncmp(what, "master@", 7) || !strncmp(what, "common@", 7))) {
        const char *at = strchr(what, '@');               /* one view's own lighting (look.step) */
        int r = at[1] - '0';
        if (r < 0 || r > 3) return 0;
        if (what[0] == 'c') { st_lp.vset[r] = 0; return 1; }
        if (!st_lp.vset[r]) { st_lp.vset[r] = 1; st_lp.vrelight[r] = st_lp.relight; st_lp.vview[r] = st_lp.relight_view; }
        if (what[0] == 'm') st_lp.vview[r] = atoi(at + 3);
        else {
            double d = at[2] == '+' ? .25 : -.25, v = st_lp.vrelight[r] + d;
            st_lp.vrelight[r] = round((v < 0 ? 0 : v > 1 ? 1 : v) * 100) / 100;
        }
        return 1;
    }
    if (!strncmp(what, "volumes=", 8)) { st_lp.volumes = !strcmp(what + 8, "folds") ? 2 : !strcmp(what + 8, "sil"); return 1; }
    if (!strncmp(what, "features=", 9)) {
        const char *v = what + 9;
        int j;
        st_lp.features = !strcmp(v, "on") ? 1 : 0;
        for (j = 0; j < ST_NTREAT; j++) if (!strcmp(v, st_treat_wire[j])) st_lp.features = j;
        return 1;
    }
    if (!strncmp(what, "el:", 3) && strchr("PFC", what[3]) && what[3]) {   /* one element: el:P3=fill|auto */
        const char *eq = strchr(what, '=');
        int kind = (int)(strchr("PFC", what[3]) - "PFC"), num = atoi(what + 4), t, j;
        if (!eq) return 0;
        for (t = ST_NTREAT - 1; t >= 0 && strcmp(eq + 1, st_treat_wire[t]); t--) ;   /* -1: auto */
        for (j = 0; j < st_lp.nel; j++) if (st_lp.elk[j] == kind && st_lp.eln[j] == num) break;
        if (t < 0) {                                 /* auto: back to the features knob */
            if (j < st_lp.nel) { memmove(&st_lp.elk[j], &st_lp.elk[j + 1], sizeof(int) * (size_t)(st_lp.nel - j - 1));
                                 memmove(&st_lp.eln[j], &st_lp.eln[j + 1], sizeof(int) * (size_t)(st_lp.nel - j - 1));
                                 memmove(&st_lp.elt[j], &st_lp.elt[j + 1], sizeof(int) * (size_t)(st_lp.nel - j - 1));
                                 st_lp.nel--; }
            return 1;
        }
        if (j == st_lp.nel) { if (j >= LK_ELS) return 0; st_lp.nel++; st_lp.elk[j] = kind; st_lp.eln[j] = num; }
        st_lp.elt[j] = t;
        return 1;
    }
    for (i = 0; i < 3; i++) if (!strcmp(what, styles[i])) { st_lp.style = i; return 1; }
    if (!strncmp(what, "brightness", 10)) { v = &st_lp.brightness; d = 1; lo = -4; hi = 4; }
    else if (!strncmp(what, "contrast", 8)) { v = &st_lp.contrast; d = -.1; lo = .2; hi = 1.5; }   /* more = harder greys */
    else if (!strncmp(what, "shadow", 6)) { v = &st_lp.shadow; d = 1; lo = -2; hi = 2; }
    else if (!strncmp(what, "colour", 6)) { v = &st_lp.colour; d = 1; lo = -2; hi = 2; }
    else if (!strncmp(what, "matter", 6)) { v = &st_lp.matter; d = .25; lo = 0; hi = 1; }
    else if (!strncmp(what, "crisp", 5)) { v = &st_lp.crisp; d = .25; lo = 0; hi = 1; }
    else if (!strncmp(what, "light", 5)) { v = &st_lp.light; d = 1; lo = -2; hi = 2; }
    else if (!strncmp(what, "relight", 7)) { v = &st_lp.relight; d = .25; lo = 0; hi = 1; }
    if (!v) return 0;
    if (what[strlen(what) - 1] == '-') d = -d;
    *v += d;
    *v = *v < lo ? lo : *v > hi ? hi : *v;
    *v = round(*v * 100) / 100;
    return 1;
}

static void st_look_step(const char *what, const char *said)
{
    char t[200], s[160];
    int here = st_lp_ok && st_look_apply(what) && st_local_look();
    if (here) st_describe();
    if (here && !st_look_q[0] && strncmp(what, "pick=", 5)) {
        /* drawn here: only the state is sent, once a minute (user 2026-12-10: "envoie une fois
           par minute ... qu'un snapshot de ce qu'il y a actuellement, si ça a changé"); a
           preview tapped becomes the look */
        st_lp_force = st_lp; st_alt_on = st_prop_on = -1;
        if (!st_lp_dirty) st_lp_dirty_at = st_tick;
        st_lp_dirty = 1; st_lp_taps++;
        snprintf(t, sizeof t, "%s (au PC dans la minute)", said);
        st_say(t);
        return;
    }
    st_look_snap();                              /* the state before the step the PC computes */
    st_look_here &= here;
    snprintf(s, sizeof s, "%s%s", said, here ? "" : " : le PC renvoie les vues TI");
    said = s;
    if (!strcmp(what, "reset")) st_look_q[0] = 0, st_look_n = 0;   /* a reset drops the taps before it */
    if (strlen(st_look_q) + strlen(what) + 2 >= sizeof st_look_q) st_look_flush();
    if (st_look_q[0]) strcat(st_look_q, ",");
    strcat(st_look_q, what);
    st_look_n++; st_look_at = st_tick;
    if (st_look_n > 1) { snprintf(t, sizeof t, "%s (%d réglages, envoyés ensemble)", said, st_look_n); st_say(t); }
    else st_say(said);
}

/* the look as it stands, to the PC when it differs from the PC's (look.snapshot): one
   decision for a minute of taps */
static void st_look_snap(void)
{
    char w[512], n[12];
    const LookParams *cur = st_alt_on >= 0 || st_prop_on >= 0 ? &st_lp_force : &st_lp;   /* not a preview */
    if (!st_lp_dirty) return;
    st_lp_dirty = 0;
    if (st_lp_same(cur, &st_lp_sent)) { st_lp_taps = 0; return; }   /* back where the PC is */
    if (lookkit_wire(cur, w, sizeof w)) { st_say("look trop long pour l'envoi"); return; }
    snprintf(n, sizeof n, "%d", st_lp_taps);
    if (st_out("lookset", "value", w, "taps", n, 0, NULL)) { st_say("écriture SD impossible"); return; }
    st_saving++;                                 /* the picture is the console's: the PC only saves it */
    st_lp_sent = st_lp_flight = *cur; st_lp_taps = 0;
    st_lp_flying = 1; st_lp_flying_at = st_tick;
    st_fxp_route_set("?");
}

static void st_look_flush(void)
{
    st_look_snap();
    if (!st_look_q[0]) return;
    if (st_out("look", "what", st_look_q, NULL, NULL, 0, NULL)) st_say("écriture SD impossible");
    else if (st_look_here) st_saving++;
    st_look_q[0] = 0; st_look_n = 0; st_look_here = 1;
}

static void st_quit(void)
{
    char m[120];
    if (st_quit_ask) { st_quit_ask = 0; st_cancel(); studio_close(); return; }
    st_quit_ask = 1;
    snprintf(m, sizeof m, "Quitter le Studio ? A ou B : oui, autre touche : non (réglages en attente annulés, notes gardées)");
    st_say(m);
}

/* the buttons while the Studio is open (the calculator is paused):
   circle pad scroll / pan (a magnetic stop on the middle), C-stick zoom x1..x4, Y zoom in,
   L/R turn, ZL/ZR previous/next map, X swaps the screens, SELECT the whole map, START back
   to the middle, A the Look page, B back / clear / quit, d-pad on the picture: brightness
   (left/right) and contrast (up/down) one step */
static void studio_keys(u32 down, u32 held)
{
    static int repeat;
    u32 pad;
    if (st_drag && !(held & KEY_TOUCH)) st_stroke_end();             /* the stylus lifted */
    if (st_status_left > 0 && --st_status_left == 0) bot_dirty = 1;   /* the strip leaves the picture */
    if (st_look_q[0] && st_tick - st_look_at > 60) st_look_flush();   /* a second without a tap */
    if (st_lp_dirty && st_tick - st_lp_dirty_at > ST_SNAP_FRAMES) st_look_snap();   /* a minute after the first tap */
    if (st_lp_flying && st_tick - st_lp_flying_at > ST_FLIGHT_FRAMES) st_lp_flying = 0;
    if (++st_tick % 30 == 0) {                                       /* the spinner: twice a second */
        int b = st_pending() + (st_want >= 0);
        if (b != st_busy) { st_busy = b; st_busy_age = 0; st_stale = 0; bot_dirty = 1; }
        if (st_saving > b) st_saving = b;
        if (!b && st_confirm[0]) { st_say(st_confirm); st_confirm[0] = 0; st_dirty_top = 1; }
        else if (b && !st_stale && (st_busy_age += 30) > 60 * 45) {  /* 45 s without an answer */
            st_stale = 1; bot_dirty = 1;
            st_say("Le PC ne répond pas : fft-studio serve --3ds tourne-t-il ? (B pour quitter annule les envois)");
        }
    }
    if (st_busy && !st_stale && st_tick % 4 == 0) bot_dirty = 1;
    if (api_studio_rx != st_rx_seen) { st_rx_seen = api_studio_rx; st_rx_until = st_tick + 60; bot_dirty = 1; }   /* ▼ */
    else if (st_tick == st_rx_until) bot_dirty = 1;
    if (st_water && st_kit[st_rot].W) {                               /* the water's next frame */
        int t = st_tick >> 1, wm = st_wmode(), key = wm == 4 ? t >> 1 : wm == 3 || wm == 5 ? 0 : t >> (wm == 2 ? 2 : 3);
        if (key != st_water_key) {                                     /* the screen the TI view is on */
            st_water_key = key;
            if (st_page == 6) { st_dirty_top = 1; bot_dirty = 1; }
            else if (st_swap || st_page == 5 || (st_page == 1 && st_dec_top())) st_dirty_top = 1; else bot_dirty = 1;
        }
    }
    if (st_quit_ask && down) {
        if (down & (KEY_A | KEY_B)) { st_quit(); return; }
        st_quit_ask = 0; st_say("On reste");
        return;
    }
    if (st_page == 8 && (down & (KEY_SELECT | KEY_B | KEY_ZL | KEY_ZR))) st_fx_leave();   /* the choice goes */
    if (down & (KEY_ZL | KEY_ZR)) {                  /* the previous / next map of the catalogue */
        int i;
        for (i = 0; i < st_nmaps && st_maps[i].map != st_map; i++) {}
        if (st_nmaps) st_ask(st_maps[i >= st_nmaps ? 0 : (i + (down & KEY_ZR ? 1 : st_nmaps - 1)) % st_nmaps].map);
    }
    if (st_page == 3) {                              /* SELECT's eight views: their own zoom */
        int z = st_ez;
        if (down & KEY_CSTICK_UP && st_ez < ST_ZMAX) st_ez++;
        if (down & KEY_CSTICK_DOWN && st_ez > 1) st_ez--;
        if (down & KEY_Y) st_ez = st_ez == ST_ZMAX ? 1 : st_ez + 1;
        if (down & KEY_START) { st_ez = 1; st_ecx = st_ecy = .5f; z = 0; }
        if (st_ez != z) { st_dirty_top = 1; bot_dirty = 1; }
    } else {
        if (down & KEY_CSTICK_UP) st_set_zoom(st_zoom + 1);
        if (down & KEY_CSTICK_DOWN) st_set_zoom(st_zoom - 1);
        if (st_page == 5 || st_page == 8) {          /* Look and Effets: X held = the PS1 views, to
                                                        compare; Y held = the four views large (user 2026-12-18) */
            int x = (held & KEY_X) != 0, y = (held & KEY_Y) != 0;
            if (x != st_look_ps1) { st_look_ps1 = x; st_dirty_top = 1; }
            if (y != st_look_grid) { st_look_grid = y; st_dirty_top = 1; }
        } else {
            if (st_look_ps1 || st_look_grid) { st_look_ps1 = st_look_grid = 0; st_dirty_top = 1; }
            if (down & KEY_Y) st_set_zoom(st_zoom == ST_ZMAX ? 1 : st_zoom + 1);
        }
        if (down & KEY_START) { st_set_zoom(1); st_sy = st_sy_mid(); st_say("Vue recentrée"); st_dirty_top = 1; bot_dirty = 1; }
    }
    if ((down & KEY_X) && st_page != 5 && st_page != 8) { st_swap_screens(); st_dirty_top = 1; bot_dirty = 1; }   /* Look: X held, above */
    if (down & KEY_L) st_set_rot(st_rot + 1);              /* L and R swapped, user 2026-12-09 */
    if (down & KEY_R) st_set_rot(st_rot - 1);
    if (down & KEY_SELECT) { st_page = st_page == 3 ? 0 : 3; st_dirty_top = 1; bot_dirty = 1; }
    if ((down & KEY_A) && st_page != 8) {         /* Effets: A does nothing (it opened Look, zoomed) */
        if (st_page == 5) { st_page = 0; st_dirty_top = 1; } else st_open_look();
        bot_dirty = 1;
    }
    if (down & KEY_B) {
        if (st_page == 4 || st_page == 7) st_page = 1;
        else if (st_page == 6) st_page = 5;
        else if (st_page) st_page = 0;
        else if (st_pin_x >= 0) { st_say(st_rn ? "Zone effacée" : "Point retiré"); st_pin_x = st_pin_y = -1; st_rn = 0; }
        else st_quit();
        st_dirty_top = 1; bot_dirty = 1;
    }
    if (st_page == 6) {                              /* the duel: up the top screen's, down the bottom's */
        if (down & KEY_DUP) st_duel_vote("L");
        if (down & KEY_DDOWN) st_duel_vote("R");
        if (down & KEY_DRIGHT) st_duel_vote("=");
        if (down & KEY_DLEFT) st_duel_vote("undo");
    }
    if (st_page == 8) studio_keys_fx(down);          /* Effets: the tiles play, the d-pad turns the pages */
    if (st_page == 0) {                              /* the effects in force play on the TI picture */
        static int last = -1;
        int f = st_fx_live();
        st_fx_main_keys();
        if (f != last) { last = f; st_dirty_top = 1; bot_dirty = 1; }
    }
    if (st_page == 0) {                              /* the d-pad on the picture: the look, one step */
        if (down & KEY_DLEFT) st_look_step("brightness-", "Plus sombre");
        if (down & KEY_DRIGHT) st_look_step("brightness+", "Plus clair");
        if (down & KEY_DUP) st_look_step("contrast+", "Plus de contraste");
        if (down & KEY_DDOWN) st_look_step("contrast-", "Moins de contraste");
    }
    if ((st_page == 2 || st_page == 4) && (down & (KEY_DUP | KEY_DDOWN))) {   /* lists: a page at a time */
        int *top = st_page == 2 ? &st_maps_top : &st_notes_top, step = st_page == 2 ? 2 * ST_MAP_ROWS : ST_NOTE_ROWS;
        int n = st_page == 2 ? st_list_n() : st_npins;
        if (down & KEY_DDOWN && *top + step < n) *top += step;
        if (down & KEY_DUP && *top > 0) *top -= step;
        if (*top < 0) *top = 0;
        bot_dirty = 1;
    }
    /* the circle pad: pan when zoomed, scroll a picture taller than the bottom screen at x1 */
    pad = held & (KEY_CPAD_UP | KEY_CPAD_DOWN | KEY_CPAD_LEFT | KEY_CPAD_RIGHT);
    if (st_page == 3 && pad && st_ez > 1) {          /* the eight views pan together */
        float d = .02f / st_ez;
        st_ecx += pad & KEY_CPAD_RIGHT ? d : pad & KEY_CPAD_LEFT ? -d : 0;
        st_ecy += pad & KEY_CPAD_DOWN ? d : pad & KEY_CPAD_UP ? -d : 0;
        st_ecx = st_ecx < 0 ? 0 : st_ecx > 1 ? 1 : st_ecx;
        st_ecy = st_ecy < 0 ? 0 : st_ecy > 1 ? 1 : st_ecy;
        st_dirty_top = 1; bot_dirty = 1;
    } else if ((st_page == 0 || st_page == 5) && pad) {   /* (and the Look page, user 2026-12-16) */
        if (!repeat || ++repeat > 4) {
            int stop = 0, h = st_bot_h(), w = st_w[st_swap ? 0 : 1][st_rot];
            if (st_zoom > 1) {
                int d = 12 / st_zoom + 1, px = st_cx, py = st_cy;
                st_cx += pad & KEY_CPAD_RIGHT ? d : pad & KEY_CPAD_LEFT ? -d : 0;
                st_cy += pad & KEY_CPAD_DOWN ? d : pad & KEY_CPAD_UP ? -d : 0;
                st_clamp();
                if (st_cx != px) st_cx = st_detent(px, st_cx, w / 2 - st_ox[st_rot], &stop);
                if (st_cy != py) st_cy = st_detent(py, st_cy, h / 2, &stop);
            } else if (st_sy_max() > 0) {
                int py = st_sy;
                st_sy += pad & KEY_CPAD_DOWN ? 6 : pad & KEY_CPAD_UP ? -6 : 0;
                if (st_sy > st_sy_max()) st_sy = st_sy_max();
                if (st_sy < 0) st_sy = 0;
                if (st_sy != py) st_sy = st_detent(py, st_sy, st_sy_mid(), &stop);
            }
            st_dirty_top = 1; bot_dirty = 1;
            repeat = stop ? -24 : repeat > 4 ? 2 : repeat ? repeat : 1;   /* a stop holds ~0.5 s */
        }
    } else repeat = 0;
}

/* a dictation finished: the text becomes the note */
static void studio_dictated(const char *t)
{
    const char *err;
    snprintf(st_text, sizeof st_text, "%s", t);
    err = studio_note(st_text, "fix");
    st_say(err ? err : "Note dictée, le PC la relève");
}

/* the two screens as PNGs on the SD (studio/shot-top.png, shot-bottom.png): QA without a camera */
static int studio_shot(void)
{
    static const char *names[2] = { ROOT "/studio/shot-top.png", ROOT "/studio/shot-bottom.png" };
    int s, x, y;
    for (s = 0; s < 2; s++) {
        int w = s ? BOT_W : TOP_W;
        const u16 *src = s ? bot_img : studio_top;
        u8 *rgb = malloc((size_t)w * SCR_H * 3), *png = NULL;
        size_t n;
        FILE *f;
        if (!rgb) return -1;
        for (y = 0; y < SCR_H; y++)
            for (x = 0; x < w; x++) {
                u16 c = src[x * SCR_H + (SCR_H - 1 - y)];
                u8 *o = rgb + ((size_t)y * w + x) * 3;
                o[0] = (u8)((c >> 11) << 3); o[1] = (u8)(((c >> 5) & 63) << 2); o[2] = (u8)((c & 31) << 3);
            }
        n = png_encode(rgb, w, SCR_H, 3, &png);
        free(rgb);
        if (!n || !(f = fopen(names[s], "wb"))) { free(png); return -1; }
        fwrite(png, 1, n, f); fclose(f); free(png);
    }
    return 0;
}

/* /studio?act=...: every action of the mode, for the PC (Claude's QA) */
/* FNV-1a of a TI view's RGB565 bytes, little-endian (tds.look_check computes the PC's) */
static unsigned st_hash(int r)
{
    unsigned h = 2166136261u;
    int i;
    if (!st_img[1][r]) return 0;
    for (i = 0; i < st_w[1][r] * st_h[1][r]; i++) {
        h = (h ^ (st_img[1][r][i] & 255)) * 16777619u;
        h = (h ^ (st_img[1][r][i] >> 8)) * 16777619u;
    }
    return h;
}

/* a key named by the PC's API (sprkey, efxkey): its bit, 0 for an unknown name */
static u32 st_key_bit(const char *k)
{
    static const struct { const char *k; u32 bit; } KEYS[] = {
        { "A", KEY_A }, { "B", KEY_B }, { "X", KEY_X }, { "Y", KEY_Y }, { "L", KEY_L }, { "R", KEY_R },
        { "LEFT", KEY_DLEFT }, { "RIGHT", KEY_DRIGHT }, { "UP", KEY_DUP }, { "DOWN", KEY_DDOWN }, { "SELECT", KEY_SELECT },
        { "START", KEY_START }, { "ZR", KEY_ZR } };
    unsigned i;
    for (i = 0; i < sizeof KEYS / sizeof *KEYS; i++) if (!strcmp(KEYS[i].k, k)) return KEYS[i].bit;
    return 0;
}

static int scn_api(const char *query, char *out, size_t n);   /* studio_scn.inc: act=scn */
static int efx_api(const char *act, const char *query, char *out, size_t n);   /* studio_efx.inc: act=efx... */
static int studio_api(const char *act, const char *query, char *out, size_t n)
{
    char v[400], v2[32];
    const char *err = NULL;
    unsigned hash[4] = { 0, 0, 0, 0 };
    if (!strcmp(act, "scn")) return scn_api(query, out, n);   /* the Scene Studio, beside this one */
    if (!strncmp(act, "efx", 3)) return efx_api(act, query, out, n);   /* the Effects Studio */
    if (!strcmp(act, "open")) { studio_open(); if (panel != P_STUDIO) err = toast; }
    else if (strcmp(act, "state") && panel != P_STUDIO) err = "the Studio is not open (act=open)";
    else if (!strcmp(act, "close")) studio_close();
    else if (!strcmp(act, "swap")) st_swap_screens();
    else if (!strcmp(act, "rot")) { query_get(query, "to", v, sizeof v); st_set_rot(v[0] ? atoi(v) : st_rot + 1); }
    else if (!strcmp(act, "zoom")) { query_get(query, "z", v, sizeof v); st_set_zoom(v[0] ? atoi(v) : st_zoom == ST_ZMAX ? 1 : st_zoom + 1); }
    else if (!strcmp(act, "pan")) {                 /* x2: the centre; x1: the scroll (dy) */
        query_get(query, "dx", v, sizeof v); if (st_zoom > 1) st_cx += atoi(v);
        query_get(query, "dy", v, sizeof v); if (st_zoom > 1) st_cy += atoi(v); else st_sy += atoi(v);
        if (st_sy > st_sy_max()) st_sy = st_sy_max();
        if (st_sy < 0) st_sy = 0;
        st_clamp(); st_dirty_top = 1;
    } else if (!strcmp(act, "tap")) {
        query_get(query, "x", v, sizeof v); query_get(query, "y", v2, sizeof v2);
        studio_touch(atoi(v), atoi(v2), 1);
    } else if (!strcmp(act, "stroke")) {           /* a stylus stroke, bottom-screen x,y;x,y;...: the lasso */
        const char *p = v; int first = 1;
        query_get(query, "pts", v, sizeof v);
        while (*p) {
            int x = atoi(p), y;
            while (*p && *p != ',') p++;
            if (!*p) break;
            y = atoi(++p);
            st_stroke(x, y, first); first = 0;
            while (*p && *p != ';') p++;
            if (*p) p++;
        }
        if (first) err = "pts=x,y;x,y;...";
        else st_stroke_end();
    } else if (!strcmp(act, "side")) {             /* the side on the bottom screen, which notes are about */
        query_get(query, "side", v, sizeof v);
        if ((strcmp(v, "ps1") != 0) != st_side) st_swap_screens();
    }
    else if (!strcmp(act, "note")) {
        query_get(query, "text", v, sizeof v); query_get(query, "kind", v2, sizeof v2);
        err = studio_note(v, v2[0] ? v2 : "fix");
    } else if (!strcmp(act, "page")) {
        query_get(query, "p", v, sizeof v);
        st_page = atoi(v) >= 0 && atoi(v) <= 8 ? atoi(v) : 0;
        st_dirty_top = 1;
    }
    else if (!strcmp(act, "ask")) { query_get(query, "map", v, sizeof v); st_ask(atoi(v)); }
    else if (!strcmp(act, "decide")) {
        int i;
        query_get(query, "key", v, sizeof v); query_get(query, "state", v2, sizeof v2);
        for (i = 0; i < st_nprops && strcmp(st_props[i].key, v); i++) {}
        if (i == st_nprops) err = "no such proposal";
        else st_decide(i, v2);
    } else if (!strcmp(act, "trial")) {
        if (st_out("trial", NULL, NULL, NULL, NULL, 0, NULL)) err = "SD write failed";
        else st_trial_wait = 1;
    } else if (!strcmp(act, "ship")) {          /* Livrer, without the confirmation (the PC's own call) */
        if (st_out("ship", NULL, NULL, NULL, NULL, 0, NULL)) err = "SD write failed";
        else st_ship_wait = 1;
    } else if (!strcmp(act, "progress")) {
        query_get(query, "state", v, sizeof v);
        if (st_out("progress", "state", v, NULL, NULL, 0, NULL)) err = "SD write failed";
    } else if (!strcmp(act, "lookhash")) {        /* a look computed here, nothing sent: the views' hashes */
        LookParams keep = st_lp;
        int ok = st_lp_ok, r;
        u16 *was[4] = { 0, 0, 0, 0 };
        for (r = 0; r < 4; r++)
            if (st_img[1][r] && (was[r] = malloc((size_t)st_w[1][r] * st_h[1][r] * 2)))
                memcpy(was[r], st_img[1][r], (size_t)st_w[1][r] * st_h[1][r] * 2);
        query_get(query, "lp", v, sizeof v);
        if (!st_parse_look(v, &st_lp)) err = "lp: a look.wire line the kits compute";
        else {
            st_lp_ok = 1;
            if (!st_local_look()) err = "kits missing, or not the pictures' size";
            for (r = 0; r < 4; r++) hash[r] = st_hash(r);
        }
        st_lp = keep; st_lp_ok = ok;
        for (r = 0; r < 4; r++)                       /* the pictures the PC sent, back */
            if (was[r]) { memcpy(st_img[1][r], was[r], (size_t)st_w[1][r] * st_h[1][r] * 2); free(was[r]); }
        st_dirty_top = 1;
    } else if (!strcmp(act, "shot")) {
        if (st_dirty_top) { studio_draw_top(); st_dirty_top = 0; }
        target(bot_img, BOT_W); draw_bottom(); bot_dirty = 0;
        if (studio_shot()) err = "PNG write failed";
    } else if (strcmp(act, "state")) err = "act: state open close swap rot zoom pan tap stroke side note page ask decide progress trial ship lookhash shot";
    bot_dirty = 1;
    {
        char esc[300], name[80], head[260];
        size_t i, j;
        for (i = j = 0; st_status[i] && j + 2 < sizeof esc; i++) { if (st_status[i] == '"' || st_status[i] == '\\') esc[j++] = '\\'; esc[j++] = (unsigned char)st_status[i] < 32 ? ' ' : st_status[i]; }
        esc[j] = 0;
        for (i = j = 0; st_name[i] && j + 2 < sizeof name; i++) { if (st_name[i] == '"' || st_name[i] == '\\') name[j++] = '\\'; name[j++] = st_name[i]; }
        name[j] = 0;
        for (i = j = 0; st_head[i] && j + 2 < sizeof head; i++) { if (st_head[i] == '"' || st_head[i] == '\\') head[j++] = '\\'; head[j++] = st_head[i]; }
        head[j] = 0;
        snprintf(out, n, "{\"ok\": %s%s%s%s, \"open\": %s, \"map\": %d, \"name\": \"%s\", \"light\": \"%s\", \"head\": \"%s\", "
                 "\"rot\": %d, \"top\": \"%s\", \"zoom\": %d, \"scroll\": %d, \"scroll_max\": %d, \"centre\": [%d, %d], \"pin\": [%d, %d], \"region\": %d, \"side\": \"%s\", "
                 "\"page\": %d, \"pins\": %d, \"proposals\": %d, \"maps\": %d, \"scene_maps\": %d, \"scenes_on\": %d, \"want\": %d, \"pending\": %d, \"recording\": %s, \"status\": \"%s\", "
                 "\"loaded\": [[%d, %d, %d, %d], [%d, %d, %d, %d]], \"kits\": %d, \"lookp\": %d, \"tihash\": [%u, %u, %u, %u], \"shift\": [%d, %d, %d, %d], \"fxreach\": [%d, %d, %d, %d]}",
                 err ? "false" : "true", err ? ", \"error\": \"" : "", err ? err : "", err ? "\"" : "",
                 panel == P_STUDIO ? "true" : "false", st_map, name, st_light, head, st_rot, st_swap ? "ti" : "ps1",
                 st_zoom, st_sy, st_sy_max(), st_cx, st_cy, st_pin_x, st_pin_y, st_rn, st_side ? "ti" : "ps1", st_page, st_npins, st_nprops,
                 st_nmaps, st_nscn, st_scn_mode ? st_scn_on : -2, st_want, st_pending(), recording == REC_STUDIO ? "true" : "false", st_status_left > 0 ? esc : "",
                 st_h[0][0], st_h[0][1], st_h[0][2], st_h[0][3], st_h[1][0], st_h[1][1], st_h[1][2], st_h[1][3],
                 !!st_kit[0].W + !!st_kit[1].W + !!st_kit[2].W + !!st_kit[3].W, st_lp_ok,
                 hash[0] ? hash[0] : st_hash(0), hash[1] ? hash[1] : st_hash(1), hash[2] ? hash[2] : st_hash(2),
                 hash[3] ? hash[3] : st_hash(3), st_ox[0], st_ox[1], st_ox[2], st_ox[3],
                 st_fxp_r[0], st_fxp_r[1], st_fxp_r[2], st_fxp_r[3]);
    }
    return err ? 1 : 0;
}
