// A decoded FFT effect, played from the bytes `tools/effect_export.py` baked.
//
// WHY BAKED. The decoder's picture is the thresholded sum of the effect's quads
// -- 68 of them overlapping on Stasis Sword's peak frame -- and stamping each
// quad separately gives a different, much lighter picture. So what reaches the
// calculator is the COMPOSITE, one bitmap a displayed frame, cropped to its own
// bounding box.
//
// WHY READ IN PLACE. Stasis Sword is 16,481 bytes unpacked (6,197 as ZX0), and a
// live Gariland battle has 426 bytes of heap free -- measured in TiEmu. So the
// bank stays unpacked in the archive and is blitted straight out of Flash: the
// trade is 10 KB of archive against 16 KB of RAM that does not exist.
//
// WHY THE X IS SNAPPED TO A BYTE. A box up to 48 px wide shifted to an arbitrary
// column needs a barrel shift per byte per plane; snapped, the blit is a masked
// byte copy. The error is at most 7 pixels on an effect 43 px wide, and the box
// is already byte-aligned on the export side.
//
//   FFX1 | frames | 0 | table[frames] | pixels
//   table entry: dx, dy (s16, from the victim's feet), w, h (u8), offset (u16)
//   pixels: light rows, then dark rows, then mask (a set bit is transparent)

#define FXB_MAGIC 0x46465831UL          /* "FFX1" */

static const u8 *fxb_bank;              /* in the archive; no handle to keep */
static u16 fxb_frames;

static void fx_baked_open(const char *name)
{
    u16 n = 0;
    const u8 *p = resource_file(name, &n);
    fxb_bank = RT_NULL; fxb_frames = 0;
    if (!p || n < 8) return;
    if (p[0] != 'F' || p[1] != 'F' || p[2] != 'X' || p[3] != '1') return;
    fxb_frames = (u16)((u16)p[4] << 8 | p[5]);
    if (!fxb_frames || (u32)8 + 8UL * fxb_frames > n) return;
    fxb_bank = p;
}

// One frame over whatever is on screen, its feet at (fx, fy). Returns 0 when the
// bank has nothing for this frame, so the caller can fall back.
static u8 fx_baked_draw(u16 frame, s16 fx, s16 fy)
{
    const u8 *t, *src;
    s16 x, y, r;
    u16 w, h, stride, off, plane;
    if (!fxb_bank || frame >= fxb_frames) return 0;
    t = fxb_bank + 8 + 8 * frame;
    w = t[4]; h = t[5];
    if (!w || !h) return 1;                       /* une image vide, mais jouee */
    x = (s16)(((s16)((u16)t[0] << 8 | t[1])) + fx);
    y = (s16)(((s16)((u16)t[2] << 8 | t[3])) + fy);
    off = (u16)((u16)t[6] << 8 | t[7]);
    stride = (u16)((w + 7) >> 3);
    plane = (u16)(stride * h);
    src = fxb_bank + 8 + 8 * fxb_frames + off;
    x &= ~7;                                      /* l'octet : voir l'en-tete */
    for (r = 0; r < (s16)h; r++) {
        s16 py = (s16)(y + r);
        u16 c;
        u8 *dl, *dd;
        const u8 *sl, *sd, *sm;
        if (py < 0 || py >= RT_DRAW_ROWS) continue;
        dl = (u8 *)rt_light + (u16)py * RT_PBYTES + (x >> 3);
        dd = (u8 *)rt_dark + (u16)py * RT_PBYTES + (x >> 3);
        sl = src + (u16)r * stride;
        sd = sl + plane;
        sm = sd + plane;
        for (c = 0; c < stride; c++) {
            s16 px = (s16)(x + 8 * (s16)c);
            u8 m;
            if (px < 0 || px >= RT_W) continue;
            m = sm[c];
            dl[c] = (u8)((dl[c] & m) | (sl[c] & (u8)~m));
            dd[c] = (u8)((dd[c] & m) | (sd[c] & (u8)~m));
        }
    }
    return 1;
}
