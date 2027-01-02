/* The Sprite Studio's TI look on the console: a C twin of units.sprite (games/fft/tools/units.py),
   so that a knob shows at once instead of after a round trip to the PC. The PC stays the
   reference: it renders the same trial and its picture replaces this one when it arrives.
   games/fft/studio/test_sprlook.py holds the two equal, pixel for pixel: a rule changed in
   units.sprite is changed here too. Included by studio_spr.inc, and alone by that test. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SL_W 16
#define SL_H 26
#define SL_FOOT 21
#define SL_SHIN 8                                       /* units.SHIN */
#define SL_MAX 128                                      /* a source drawing's side at most */
#define SL_MAXG 32                                      /* black groups in the face at most */

typedef struct {
    double scale, fill;
    int light, contrast, vote /* 0 majority, 1 dark, 2 mean */, line, ffline, skin, eyes, eye_guard;
    int hair, clothes, materials, eye_h, eye_gap, eye_dy, glint, eye_mid, eye_dx, inks, wide;
    int m_eyes, m_style /* 0 the family's own, 1 upright, 2 slanted in black, 3 in grey */, m_ring, m_dx, m_dy, mat1, mat2, mat3;   /* a monster's */
} SprLook;

/* a pose's face, found by the PC (units.pose_face): eyes = column, top row, middle row, centre
   of the pixels, from the feet's anchor. Used by the guarded eyes; without them, searched here. */
enum { SF_OWN, SF_WALK, SF_FACE, SF_FRONT, SF_BACK };
#define SL_EDGE 12                                      /* units.EDGE */
typedef struct { int lift, dx, dy, kind, turn, low, right, n, ne, row, edge[SL_EDGE]; double mid, eye[2][4]; } SprFace;

/* its text, sprite_tds.look_src's: 0 when it is not one */
static int spr_face_read(const char *s, SprFace *f)
{
    double v[8 + 2 + SL_EDGE + 8];
    char *e;
    int n = 0, i, at = 8;
    do { v[n++] = strtod(s, &e); if (e == s) return 0; s = e + 1; } while (*e == ',' && n < (int)(sizeof v / sizeof *v));
    if (n < 8) return 0;
    f->lift = (int)v[0]; f->dx = (int)v[1]; f->dy = (int)v[2]; f->kind = (int)v[3]; f->turn = (int)v[4];
    f->low = (int)v[5]; f->right = (int)v[6]; f->ne = (int)v[7];
    if (f->ne) {
        if (f->ne != SL_EDGE || n < 10 + SL_EDGE) return 0;
        f->mid = v[8]; f->row = (int)v[9];
        for (i = 0; i < SL_EDGE; i++) f->edge[i] = (int)v[10 + i];
        at = 10 + SL_EDGE;
    }
    if ((n - at) % 4 || n - at > 8) return 0;
    f->n = (n - at) / 4;
    for (i = 0; i < n - at; i++) f->eye[i / 4][i % 4] = v[at + i];
    return 1;
}

/* units.front_column: the front eye's column, against the edge of a face turned left */
static int sl_full(const SprFace *f, int y, int x, double scale, double fill)
{
    int i, c, n = 0, got = 0;
    for (i = 0; i < f->ne; i++) if ((int)floor((f->row + i + .5) * scale) == y)
        for (c = -24; c < 8; c++) if ((int)floor((c + .5) * scale) == x) { n++; got += c >= f->edge[i]; }
    return n > 0 && (fill != .5 ? got >= n * fill : got * 2 >= n);
}
static int sl_front(const SprFace *f, double scale, double fill)
{
    int x, y = (int)rint(f->mid * scale - 1);
#define F(yy, xx) sl_full(f, yy, xx, scale, fill)
    for (x = -12; x < 4; x++)
        if (F(y, x - 1) && F(y, x) && F(y + 1, x)) return x;
#undef F
    return 99;
}

typedef struct { int size, ymin, sx; } SlGroup;

static int sl_isskin(int c) { return c >= 13 && c <= 15; }

#define CV(yy, xx) ((yy) >= 0 && (yy) < h && (xx) >= 0 && (xx) < w ? cv[(yy) * w + (xx)] : 0)
/* a source row from the anchor, once the walk's raise is taken up by the legs */
static double sl_up(int y, int oy, double shift)
{
    double f = (double)(oy - y) / SL_SHIN;
    return y - oy + shift * (f < 0 ? 0 : f > 1 ? 1 : f);
}

/* the drawing cut into TI cells (units.sprite's cells): mask, greys, and the cells of skin */
static int sl_cells(const unsigned char *cv, const unsigned char *skin, int w, int h, int ox, int oy,
                    const int *grey, const int *ramp, int lift, double shift, double side, int top, int dx, int dy,
                    const SprLook *k, unsigned char m[SL_H + 2][SL_W + 2], signed char g[SL_H][SL_W],
                    unsigned char still[SL_H][SL_W])
{
    int n[SL_H][SL_W], opq[SL_H][SL_W], skins[SL_H][SL_W], bd[SL_H][SL_W], hist[SL_H][SL_W][4];
    int tty[SL_MAX], ttx[SL_MAX], chin, x, y, i;
    /* every source pixel into its TI cell */
    for (y = 0; y < h; y++)
        tty[y] = (int)floor((sl_up(y, oy, shift) + .5) * k->scale) + SL_FOOT - lift + dy;
    for (x = 0; x < w; x++) ttx[x] = (int)floor((x - ox + side + .5) * k->scale) + SL_W / 2 + dx;
    memset(opq, 0, sizeof opq); memset(skins, 0, sizeof skins); memset(bd, 0, sizeof bd);
    memset(hist, 0, sizeof hist); memset(n, 0, sizeof n);
    /* n counts the source pixels of a cell, those outside the drawing too */
    for (y = -40; y < h + 40; y++) {
        int ty = y >= 0 && y < h ? tty[y] : (int)floor((sl_up(y, oy, shift) + .5) * k->scale) + SL_FOOT - lift + dy;
        if (ty < 1 || ty >= SL_H || y - oy < -96 || y - oy >= 32) continue;
        for (x = -40; x < w + 40; x++) {
            int tx = x >= 0 && x < w ? ttx[x] : (int)floor((x - ox + side + .5) * k->scale) + SL_W / 2 + dx;
            if (tx >= 1 && tx < SL_W - 1 && x - ox >= -64 && x - ox < 64) n[ty][tx]++;
        }
    }
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
        int v = cv[y * w + x], ty = tty[y], tx = ttx[x];
        if (!v) continue;
        if (ty >= SL_H - 1) return 0;
        if (ty < 1 || tx < 1 || tx >= SL_W - 1) continue;
        opq[ty][tx]++; skins[ty][tx] += skin[y * w + x];
        if (!k->ffline || v != 1) hist[ty][tx][grey[v]]++;
        if (k->materials && ramp[v] >= 0) {
            static const signed char D[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
            for (i = 0; i < 4; i++) {
                int q = CV(y + D[i][0], x + D[i][1]);
                if (ramp[q] >= 0 && ramp[q] != ramp[v]) { bd[ty][tx]++; break; }
            }
        }
    }
    chin = (int)floor((top - oy + 14 + shift + .5) * k->scale) + SL_FOOT + dy;
    memset(m, 0, (SL_H + 2) * (SL_W + 2));
    for (y = 0; y < SL_H; y++) for (x = 0; x < SL_W; x++) {
        int *t = hist[y][x], s, v, isskin;
        m[y + 1][x + 1] = n[y][x] > 0 && (k->fill != .5 ? opq[y][x] >= n[y][x] * k->fill : opq[y][x] * 2 >= n[y][x]);
        if (k->vote == 1 && !(k->inks && y < chin)) { t[2] *= 2; t[3] *= 3; }   /* (an inked face stays white) */
        s = t[0] + t[1] + t[2] + t[3];
        if (!s) v = 3;
        else if (k->vote == 2) v = (int)rint((double)(t[1] + 2 * t[2] + 3 * t[3]) / s);
        else for (v = 0, i = 1; i < 4; i++) if (t[i] > t[v]) v = i;
        isskin = skins[y][x] * 2 >= (s > 1 ? s : 1);
        if (still) still[y][x] = skins[y][x] * 2 >= (opq[y][x] > 1 ? opq[y][x] : 1);
        if (isskin) v = v > k->skin ? v - k->skin : 0;
        else if (k->materials && bd[y][x] * 3 >= (n[y][x] > 1 ? n[y][x] : 1)) v = v + k->materials > 3 ? 3 : v + k->materials;
        if ((k->hair || k->clothes) && !lift) {
            if (y < chin && !isskin) v = v > k->hair ? v - k->hair : 0;
            if (y >= chin) v = v + k->clothes > 3 ? 3 : v + k->clothes;
        }
        g[y][x] = (signed char)v;
    }
    return 1;
}

/* units.widened: the body under the chin k source columns wider, in place on a drawing padded for it */
#define SL_PAD 4
static void sl_widen(unsigned char *cv, int w, int h, int ox, int top, int k, double scale)
{
    static unsigned char o[SL_MAX * SL_MAX];
    int x, y, left, right;
    for (; k; k--) {
        int a = (k + 1) / 2, b = k / 2;
        memcpy(o, cv, (size_t)w * h);
        for (y = top + 14; y < h; y++) for (x = 0; x < w; x++) {
            int q = x < ox - a ? x + a : x < ox + b ? ox : x - b;
            o[y * w + x] = q >= 0 && q < w ? cv[y * w + q] : 0;
        }
        for (x = left = right = 0; x < w; x++) {
            int t = (int)floor((x - ox + .5) * scale) + SL_W / 2;
            for (y = 0; y < h && !o[y * w + x]; y++) ;
            if (y < h) { left += t < 1; right += t >= SL_W - 1; }
        }
        if (left < 2 && right < 2) {                    /* (one source column alone fills no cell) */ memcpy(cv, o, (size_t)w * h); return; }
    }
}

/* cv: w x h palette indices (0 transparent), the feet anchor at (ox, oy) of it; pal: BGR555.
   out: greys 0-3, -1 transparent. 0 when the pose does not fit (units.sprite's assertion). */
static int spr_look_render(const unsigned char *src, int w, int h, int ox, int oy, const unsigned short *pal,
                           const SprFace *f, const SprLook *k, signed char out[SL_H][SL_W])
{
    static unsigned char cv[SL_MAX * SL_MAX], eye[SL_MAX * SL_MAX], skin[SL_MAX * SL_MAX];
    static short stack[SL_MAX * 8];
    signed char g[SL_H][SL_W], g2[SL_H][SL_W];
    unsigned char m[SL_H + 2][SL_W + 2], m2[SL_H + 2][SL_W + 2];
    unsigned char edge[SL_H][SL_W], still[SL_H][SL_W], eyepx[SL_H][SL_W];
    double lum[16], cut[3], c = 14.5, kk = 1 - .15 * k->contrast;
    int grey[16], ramp[16], top = -1, x, y, i, j, r, npos = 0, pos[2][2];
    int lift = f->lift, dx = f->dx, dy = f->dy, guard = k->eye_guard && !lift, turn = guard ? f->turn : 0;
    static SlGroup gr[SL_MAXG];
    int ng = 0; double e[2][4], shift = 0, side = 0;
    static const int T[3] = {7, 16, 22};

    if (w <= 0 || h <= 0 || w > SL_MAX || h > SL_MAX) return 0;
    for (i = 0; i < 3; i++) cut[i] = c + (T[i] - c) * kk - k->light;
    for (i = 0; i < 16; i++) {
        lum[i] = (pal[i] & 31) * .299 + (pal[i] >> 5 & 31) * .587 + (pal[i] >> 10 & 31) * .114;
        grey[i] = lum[i] <= cut[0] ? 3 : lum[i] <= cut[1] ? 2 : lum[i] <= cut[2] ? 1 : 0;
    }
    if (k->inks > 0 && k->inks < 3) {                   /* units.INKS */
        static const char INKS[2][17] = {"---2100333321100", "---2100333211100"};
        for (i = 0; i < 16; i++) if (INKS[k->inks - 1][i] != '-') grey[i] = INKS[k->inks - 1][i] - '0';
    }
    if (k->ffline) grey[1] = 3;
    ramp[0] = ramp[1] = ramp[2] = -1;                   /* units.ramps */
    for (i = 3, j = 0; i < 16; i++) { if (i > 3 && (lum[i] < lum[i - 1] || i == 13)) j++; ramp[i] = j; }
    i = k->wide && !lift && w + 2 * SL_PAD <= SL_MAX ? SL_PAD : 0;     /* room on both sides to widen it */
    memset(cv, 0, (size_t)(w + 2 * i) * h);
    for (y = 0; y < h; y++) memcpy(cv + y * (w + 2 * i) + i, src + y * w, (size_t)w);
    w += 2 * i; ox += i;
    for (y = 0; y < h && top < 0; y++) {
        for (x = j = 0; x < w; x++) j += cv[y * w + x] > 0;
        if (j > 2) top = y;
    }
    if (top < 0) return 0;
    if (i) sl_widen(cv, w, h, ox, top, k->wide, k->scale);
    if (k->glint && !lift)
        for (y = top + 5; y < top + 14 && y < h; y++) for (x = 0; x < w; x++) if (cv[y * w + x] == 2) cv[y * w + x] = 14;
    for (y = 0; y < h; y++) for (x = 0; x < w; x++)
        skin[y * w + x] = y >= top + 5 && y < top + 14 && sl_isskin(cv[y * w + x]);
    /* the eyes, when they are not guarded: FFT's line colour inside the skin, rows 7-10 under the hair's top */
    memset(eye, 0, (size_t)w * h);
#define SK(yy, xx) ((yy) >= 0 && (yy) < h && (xx) >= 0 && (xx) < w && (skin[(yy) * w + (xx)] || cv[(yy) * w + (xx)] == 2))
    for (y = top + 7; y < top + 11 && y < h; y++) for (x = 0; x < w; x++)
        eye[y * w + x] = CV(y, x) == 1 && CV(y - 1, x) && CV(y + 1, x) && CV(y, x - 1) && CV(y, x + 1)
                         && (SK(y - 1, x) || SK(y + 1, x) || SK(y, x - 1) || SK(y, x + 1));
    for (y = top + 7; y < top + 11 && y < h; y++) for (x = 0; x < w; x++) {
        int sp = 0;
        SlGroup *q = &gr[ng];
        if (!eye[y * w + x] || ng == SL_MAXG) continue;
        memset(q, 0, sizeof *q); q->ymin = h;
        eye[y * w + x] = 0; stack[sp++] = (short)(y * w + x);
        while (sp) {                                    /* 8-connected; at most 4 rows of w */
            int p = stack[--sp], py = p / w, px = p % w, a, b;
            q->size++; q->sx += px;
            if (py < q->ymin) q->ymin = py;
            for (a = -1; a <= 1; a++) for (b = -1; b <= 1; b++) {
                int qy = py + a, qx = px + b;
                if (qy < 0 || qy >= h || qx < 0 || qx >= w || !eye[qy * w + qx]) continue;
                eye[qy * w + qx] = 0; stack[sp++] = (short)(qy * w + qx);
            }
        }
        ng++;
    }
    if (guard) {
        npos = f->n;
        memcpy(e, f->eye, sizeof e);
        /* the walk's cut of the face, whole TI rows and columns away (units.sprite) */
        shift = (int)(abs(f->low) == 1 ? ceil(f->low * k->scale) : rint(f->low * k->scale)) / k->scale - f->low;
        side = (int)rint(f->right * k->scale) / k->scale - f->right;
    } else {                                            /* the two largest, equal ones as met */
        for (npos = 0; npos < 2 && npos < ng; npos++) {
            SlGroup *q = gr;
            for (i = 1; i < ng; i++) if (gr[i].size > q->size) q = &gr[i];
            e[npos][0] = (double)q->sx / q->size - ox; e[npos][1] = q->ymin - oy;
            q->size = 0;
        }
    }
    if (!sl_cells(cv, skin, w, h, ox, oy, grey, ramp, lift, shift, side, top, dx, dy, k, m, g, still)) return 0;
    if (guard && f->low && f->kind != SF_FACE) {                                   /* the hair keeps the frame's own shades */
        int t = -1, best = 0, bn = 1 << 20, last = 0;
        static const signed char K[5] = {0, 1, -1, 2, -2};
        if (!sl_cells(cv, skin, w, h, ox, oy, grey, ramp, lift, 0, side, top, dx, dy, k, m2, g2, NULL)) return 0;
        for (y = 0; y < SL_H && t < 0; y++) for (x = 0; x < SL_W; x++) if (m[y + 1][x + 1]) t = y;
        if (t < 0) return 0;
        for (i = 0; i < 5; i++) {
            int bad = 0;
            for (y = t > 0 ? t - 1 : 0; y < t + 9 && y < SL_H; y++) for (x = 0; x < SL_W; x++) {
                r = (y - K[i] + SL_H) % SL_H;
                bad += (m[y + 1][x + 1] ? g[y][x] : -1) != (m2[r + 1][x + 1] ? g2[r][x] : -1);
            }
            if (bad < bn) { bn = bad; best = K[i]; }
        }
        for (i = 0; i < npos; i++) {
            int ey = (int)rint((e[i][3] + shift + .5) * k->scale) + SL_FOOT + dy;
            int ex = (int)floor((e[i][0] + .5) * k->scale) + SL_W / 2 + dx;
            for (y = ey - 2; y < ey + 3; y++) for (x = ex - 1; x < ex + 2; x++)
                if (y >= 0 && y < SL_H && x >= 0 && x < SL_W) still[y][x] = 1;
            if (ey + 1 > last) last = ey + 1;
        }
        for (y = 0; y <= last && y < SL_H; y++) for (x = 0; x < SL_W; x++) {
            r = (y - best + SL_H) % SL_H;
            if (!still[y][x] && m[y + 1][x + 1] && m2[r + 1][x + 1]) g[y][x] = g2[r][x];
        }
    }
#define M(yy, xx) m[(yy) + 1][(xx) + 1]
    for (y = 0; y < SL_H; y++) for (x = 0; x < SL_W; x++) {
        edge[y][x] = M(y, x) && !(M(y - 1, x) && M(y + 1, x) && M(y, x - 1) && M(y, x + 1));
        out[y][x] = !M(y, x) ? -1 : k->line && edge[y][x] ? 3 : g[y][x];
    }
    if (!k->eyes || lift) npos = 0;
    for (i = 0; i < npos; i++) {
        pos[i][0] = (int)floor((e[i][1] + .5) * k->scale) + SL_FOOT + dy + k->eye_dy;
        pos[i][1] = (int)floor((e[i][0] + side + .5) * k->scale) + SL_W / 2 + dx;
    }
    if (npos == 2 && pos[1][1] < pos[0][1])
        for (i = 0; i < 2; i++) { j = pos[0][i]; pos[0][i] = pos[1][i]; pos[1][i] = j; }
    if (npos == 2 && pos[1][1] - pos[0][1] < k->eye_gap) pos[1][1] = pos[0][1] + k->eye_gap;
    if (turn && npos == 2 && (i = sl_front(f, k->scale, k->fill)) != 99) {  /* looking ahead */
        i += (int)rint(f->right * k->scale) + SL_W / 2;
        if (turn > 0) i = SL_W - 1 - i - k->eye_gap;
        pos[0][1] = i + dx; pos[1][1] = i + k->eye_gap + dx;
    }
    if (guard && f->kind == SF_FRONT && npos == 2) {    /* facing us: in the head's middle */
        int a = -1, b = -1;
        y = pos[0][0] < 0 ? 0 : pos[0][0] >= SL_H ? SL_H - 1 : pos[0][0];
        for (x = 0; x < SL_W; x++) if (M(y, x)) { if (a < 0) a = x; b = x; }
        if (a >= 0) { j = (pos[0][1] + pos[1][1] - a - b) / 2; pos[0][1] -= j; pos[1][1] -= j; }
    }
    for (i = 0; i < npos; i++) pos[i][1] -= turn * k->eye_dx;
    if (guard && npos) {                                /* both on one row, centred on the drawing's */
        double mid = npos == 2 ? (e[0][2] + e[1][2]) / 2 : e[0][2];
        y = (int)rint((mid + shift) * k->scale - k->eye_h / 2.) + SL_FOOT + dy + k->eye_dy;
        for (i = 0; i < npos; i++) pos[i][0] = y;
    }
    memset(eyepx, 0, sizeof eyepx);
    for (i = 0; i < npos; i++) for (r = 0; r < k->eye_h; r++) {
        y = pos[i][0] + r; x = pos[i][1];
        if (y >= 0 && y < SL_H && x > 0 && x < SL_W - 1 && M(y, x)
            && ((M(y, x - 1) && M(y, x + 1)) || (r && eyepx[y - 1][x]))) { out[y][x] = 3; eyepx[y][x] = 1; }
    }
    if (k->eye_guard)                                   /* no black stuck to an eye: one grey lighter */
        for (i = 0; i < npos; i++) for (r = 0; r < k->eye_h; r++) {
            static const signed char D[4][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
            y = pos[i][0] + r; x = pos[i][1];
            if (y < 0 || y >= SL_H || x < 0 || x >= SL_W || !eyepx[y][x]) continue;
            for (j = 0; j < 4; j++) {
                int a = y + D[j][0], b = x + D[j][1];
                if (a < SL_H && M(a, b) && !eyepx[a][b] && out[a][b] >= (j < 2 ? 3 : 2)) out[a][b]--;
            }
        }
    if (k->eye_guard && npos == 2 && pos[1][1] - pos[0][1] == 2)    /* between them, a grey at most */
        for (i = 0; i < 2; i++) for (r = 0; r < k->eye_h; r++) {
            y = pos[i][0] + r; x = pos[i][1];
            if (y >= 0 && y < SL_H && x >= 0 && x < SL_W && eyepx[y][x] && out[y][pos[0][1] + 1] > k->eye_mid) out[y][pos[0][1] + 1] = (signed char)k->eye_mid;
        }
    for (y = 0; y < SL_H; y++) for (x = 0; x < SL_W; x++)       /* the white outline */
        if (!M(y, x) && (M(y - 1, x) || M(y + 1, x) || M(y, x - 1) || M(y, x + 1))) out[y][x] = 0;
    return 1;
#undef CV
#undef SK
#undef M
}

/* A monster's wide body (monster_formation_review.thumbnail, spritestudio.ti_frame's ring): the
   family's own scale in thousandths, 64 x 64, feet at (32, 44); 0 when it leaves its frame. */
#define SB_W 64
#define SB_FX 32
#define SB_FY 44
#define SB_POSES 8
#define SB_EYES 4
/* its family (sprite_tds.fam_head, fam_pose): the ring around an eye, its materials' palette entries, and a
   pose's grid slide and eyes, found by the PC (monster_eyes.py) */
typedef struct { int px, py, n, eye[SB_EYES][4]; } SprHead;            /* 2x, 2y, columns pushed in, view */
/* a view's own drawing: a common one's number, else rows of greys ('.' nothing) from its first eye */
#define SB_VIEWS 2
#define SB_ROWS 8
typedef struct { int style, n; struct { int x, y; char g[8]; } row[SB_ROWS]; } SprOwn;
typedef struct { int ox, oy, milli, bx, by, ring, mat[3], n, nown; SprOwn own[SB_VIEWS]; SprHead head[SB_POSES]; } SprFam;

/* a pose's 'px,py' then 'x2,y2,push,view' an eye; 0 when it is not one */
static int spr_head_read(const char *s, SprHead *h)
{
    int w[2 + 4 * SB_EYES], n = 0, i;
    char *e;
    do { w[n++] = (int)strtol(s, &e, 10); if (e == s) return 0; s = e + 1; } while (*e == ',' && n < 2 + 4 * SB_EYES);
    if (n < 2 || (n - 2) % 4) return 0;
    h->px = w[0]; h->py = w[1]; h->n = (n - 2) / 4;
    for (i = 0; i < n - 2; i++) h->eye[i / 4][i % 4] = w[2 + i];
    for (i = 0; i < h->n; i++) if (h->eye[i][3] < 0 || h->eye[i][3] >= SB_VIEWS) return 0;
    return 1;
}

/* the family's line, its views' drawings ('|' each), its poses after it (';' each) or none: 0 when it is not one (a human's face has another count) */
static int spr_fam_read(const char *s, SprFam *f)
{
    int v[9 + 1], n = 0, i;
    char *e;
    memset(f, 0, sizeof *f);
    do { v[n++] = (int)strtol(s, &e, 10); if (e == s) return 0; s = e + 1; } while (*e == ',' && n < 10);
    if (n != 9) return 0;
    f->ox = v[0]; f->oy = v[1]; f->milli = v[2]; f->bx = v[3]; f->by = v[4]; f->ring = v[5];
    for (i = 0; i < 3; i++) f->mat[i] = v[6 + i];
    for (s = e; *s == '|' && f->nown < SB_VIEWS; ) {
        SprOwn *o = &f->own[f->nown++];
        s++;
        if (s[strcspn(s, ",|;\n")] != ',') { o->style = (int)strtol(s, &e, 10); s = e; continue; }   /* a number, or nothing */
        for (; o->n < SB_ROWS; s++) {
            if (sscanf(s, "%d,%d,%7[0-3.]", &o->row[o->n].x, &o->row[o->n].y, o->row[o->n].g) != 3) return 0;
            o->n++;
            s += strcspn(s, "/|;\n");
            if (*s != '/') break;
        }
    }
    for (; *s == ';' && f->n < SB_POSES; s += strcspn(s, ";"))
        if (!spr_head_read(++s, &f->head[f->n++])) return 0;
    return 1;
}

static int sb_div(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }     /* the floor */

/* monster_eyes.draw: the common drawings' rings first, then the cells, never on the outline */
static void sb_eyes(const SprFam *f, const SprHead *hd, const SprLook *k, unsigned char inner[SB_W][SB_W], signed char out[SB_W][SB_W])
{
    static const char S[3][2][3] = {{"30", "30"}, {".3", "30"}, {".2", "30"}};      /* monster_eyes.STYLES */
    static const signed char D[5][2] = {{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    int ring = k->m_ring < 0 ? f->ring : k->m_ring, pass, i, r, c, d;
    for (pass = 0; pass < 2; pass++) for (i = 0; i < hd->n; i++) {
        const int *e = hd->eye[i];
        const SprOwn *o = &f->own[e[3]];
        int style = k->m_style ? k->m_style : o->style;
        int x = sb_div(e[0] * f->milli + 2 * hd->px, 2000) + SB_FX + k->m_dx;
        int y = sb_div(e[1] * f->milli - 1000 + 2 * hd->py, 2000) + SB_FY + k->m_dy;
        if (style < 0 || style > 3 || (!style && (!pass || (i && hd->eye[i - 1][3] == e[3])))) continue;
        for (r = 0; r < (style ? 2 : o->n); r++) {
            const char *g = style ? S[style - 1][r] : o->row[r].g;
            int x0 = x + (style ? e[2] : o->row[r].x), y0 = y + (style ? r : o->row[r].y);
            for (c = 0; g[c]; c++) {
                if (g[c] == '.') continue;
                for (d = 0; d < (pass ? 1 : 5); d++) {
                    int p = y0 + D[d][0], q = x0 + c + D[d][1];
                    if (p < 0 || p >= SB_W || q < 0 || q >= SB_W || !inner[p][q]) continue;
                    if (pass) out[p][q] = (signed char)(g[c] - '0');
                    else if (out[p][q] > ring) out[p][q] = (signed char)ring;
                }
            }
        }
    }
}

static int spr_body_render(const unsigned char *cv, int w, int h, int ox, int oy, const unsigned short *pal,
                           const SprFam *f, const SprHead *hd, const SprLook *k, signed char out[SB_W][SB_W])
{
    static const int T[3] = {7, 16, 22};
    static short n[SB_W][SB_W], body[SB_W][SB_W], hist[SB_W][SB_W][4];
    static unsigned char m[SB_W + 2][SB_W + 2], inner[SB_W][SB_W];
    int grey[16], tx[128], ty[128], x, y, i;
    int foot = oy > 96 ? 120 : 96;                      /* a giant (spritestudio.fmb_foot) */
    int milli = f->milli, px = k->m_eyes ? hd->px : 0, py = k->m_eyes ? hd->py : 0;
    const int mat[3] = {k->mat1, k->mat2, k->mat3};
    double kk = 1 - .15 * k->contrast, cut[3];
    for (i = 0; i < 3; i++) cut[i] = 14.5 + (T[i] - 14.5) * kk - k->light;
    for (i = 0; i < 16; i++) {
        double lum = (pal[i] & 31) * .299 + (pal[i] >> 5 & 31) * .587 + (pal[i] >> 10 & 31) * .114;
        grey[i] = lum <= cut[0] ? 3 : lum <= cut[1] ? 2 : lum <= cut[2] ? 1 : 0;
    }
    if (k->ffline) grey[1] = 3;
    for (i = 0; i < 48; i++) if (f->mat[i / 16] >> i % 16 & 1) {
        x = grey[i % 16] + mat[i / 16];
        grey[i % 16] = x < 0 ? 0 : x > 3 ? 3 : x;
    }
    for (i = 0; i < 128; i++) {                         /* the source window: 128 x 128, the anchor at (64, foot) */
        tx[i] = sb_div((2 * i - 127) * milli + 2 * px, 2000) + SB_FX;
        ty[i] = sb_div((2 * i - 2 * foot + 1) * milli + 2 * py, 2000) + SB_FY;
    }
    memset(n, 0, sizeof n); memset(body, 0, sizeof body); memset(hist, 0, sizeof hist); memset(m, 0, sizeof m);
    for (y = 0; y < 128; y++) for (x = 0; x < 128; x++) {
        int sy = y - foot + oy, sx = x - 64 + ox, v;
        if (ty[y] < 0 || ty[y] >= SB_W || tx[x] < 0 || tx[x] >= SB_W) continue;
        n[ty[y]][tx[x]]++;
        if (sy < 0 || sy >= h || sx < 0 || sx >= w || !(v = cv[sy * w + sx])) continue;
        body[ty[y]][tx[x]]++;
        if (!k->ffline || v != 1) hist[ty[y]][tx[x]][grey[v]]++;
    }
    for (y = 0; y < SB_W; y++) for (x = 0; x < SB_W; x++) {
        short *t = hist[y][x];
        int s, v = 0;
        out[y][x] = -1;
        if (!n[y][x] || body[y][x] < n[y][x] * k->fill) continue;
        if (!x || !y || x == SB_W - 1 || y == SB_W - 1) return 0;
        m[y + 1][x + 1] = 1;
        if (k->vote == 1) { t[2] *= 2; t[3] *= 3; }
        s = t[0] + t[1] + t[2] + t[3];
        if (!s) v = 3;
        else if (k->vote == 2) v = (int)rint((double)(t[1] + 2 * t[2] + 3 * t[3]) / s);
        else for (i = 1; i < 4; i++) if (t[i] > t[v]) v = i;
        out[y][x] = (signed char)v;
    }
    for (y = 0; y < SB_W; y++) for (x = 0; x < SB_W; x++) {
        int all = m[y][x + 1] && m[y + 2][x + 1] && m[y + 1][x] && m[y + 1][x + 2];
        int any = m[y][x + 1] || m[y + 2][x + 1] || m[y + 1][x] || m[y + 1][x + 2];
        inner[y][x] = m[y + 1][x + 1] && all;
        if (m[y + 1][x + 1]) { if (k->line && !all) out[y][x] = 3; }
        else if (any) out[y][x] = 0;
    }
    if (k->m_eyes) sb_eyes(f, hd, k, inner, out);
    return 1;
}

/* The TI portrait (common_portraits.convert): src 17 x 27 palette indices (0 transparent),
   out 32 x 29 greys, -1 transparent. */
static void spr_portrait_render(const unsigned char *src, const unsigned short *pal, int plight, int pcontrast,
                                int pskin, signed char out[29][32])
{
    int x, y, i, g[16], b = 7 - plight + pcontrast, d = 16 - plight, l = 22 - plight - pcontrast;
    unsigned char m[31][34];
    for (i = 0; i < 16; i++) {
        double lum = (pal[i] & 31) * .299 + (pal[i] >> 5 & 31) * .587 + (pal[i] >> 10 & 31) * .114;
        g[i] = lum <= b ? 3 : lum <= d ? 2 : lum <= l ? 1 : 0;
        if (pskin && i >= 13 && g[i]) g[i]--;
    }
    memset(m, 0, sizeof m); memset(out, -1, 29 * 32);
    for (y = 0; y < 27; y++) for (x = 0; x < 17; x++)
        if ((i = src[y * 17 + x] & 15)) { out[y + 1][x + 1] = (signed char)g[i]; m[y + 2][x + 2] = 1; }
    for (y = 0; y < 29; y++) for (x = 0; x < 32; x++)
        if (!m[y + 1][x + 1] && (m[y][x + 1] || m[y + 2][x + 1] || m[y + 1][x] || m[y + 1][x + 2])) out[y][x] = 0;
}
