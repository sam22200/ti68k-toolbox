// A reach ring (or the cursor) composed into the scene, behind what stands in front of it.
// Included by fft.c; test_ring_asm.c checks the 68000 version against the C one under
// ti-cycles (`make ring-asm-test`).
//
// The C version is the reference and the one every other build runs. The chapter build on
// the calculator (ragged depth, FFT_VIEW_SPLIT) runs the same rows in 68000 asm instead:
// GCC kept the marker's constants on the stack and re-read them on every word, so a ring
// cost ~26k cycles and the 35 rings of Ramza's first Move took 918k, eight frames under the
// frame budget (0.6 s before they showed, 2026-12-04). A C rewrite with the words in
// registers was as exact but 314 bytes bigger, and the battle has ~300 bytes of heap to spare.
// The asm: 20.7k a ring in that Move, 723k for the 35 (-21 %); 8,072 cycles a call against
// 11,192 on the test's random markers; 750 bytes against the C's 748. Its three words unrolled
// were faster (18.8k) but 902 bytes: 234 bytes of heap left (the guard wants 256), and since the
// player's Move composes its rings in one frame (fft.c, rings:) they showed no sooner for it.
#if defined(__m68k__) && defined(FFT_VIEW_SPLIT) && !defined(FFT_RING_C)
#define RING_ASM 1
#define RING_C_FN ring_scene_c
#else
#define RING_C_FN ring_into_scene
#endif

#if !defined(RING_ASM) || defined(RING_TEST)
static void __attribute__((noinline)) RING_C_FN(const Marker *mk)
{
    s16 r, k, w0 = mk->x >> 4, sh = mk->x & 15, yy = mk->y;
    u16 dd = (u16)(0x7F7F - (mk->depth | mk->depth << 8));
    u16 hp = (u16)~(hide_pat[yy & 1] * 0x0101), o = (u16)(yy * SC_BYTES + 2 * w0);
    u32 inv = ((AIMING(st.mode) ? 1 : 0) ^ ring_inv) ? 0xFFFFFFFFUL : 0;   // black and white: one plane for both
    // Everything below is fixed for the whole marker and was read again on
    // every row or every word: `scene_l`, `sc_plane`, `st.over` and the three
    // `vplane` multiples the four depth planes are reached through. Which of
    // the three words of a row lands on the scene is fixed too; carried as a
    // mask on the row's own words it leaves that test out of the loop.
    const u16 wmax = (u16)(SC_BYTES / 2);
    const u16 km0 = (u16)w0 < wmax ? 0xFFFFu : 0, km1 = (u16)(w0 + 1) < wmax ? 0xFFFFu : 0,
              km2 = (u16)(w0 + 2) < wmax ? 0xFFFFu : 0;
    const u8 over = (u8)(st.over | ring_whole);
    const u32 vs1 = (u32)DEPTH_STRIDE, vs2 = 2UL * DEPTH_STRIDE, vs3 = 3UL * DEPTH_STRIDE;
    u8 *const sl = scene_l; const u16 splane = (u16)SC_PLANE;
#ifdef FFT_REACH_CONTOUR
    const u8 *edge=mk->edges ? contour_gfx+contour_off[mk->shape] : RT_NULL;
#endif
    for (r = 0; r < mk->rows; r++, yy++, o += SC_BYTES, hp = (u16)~hp) {
        u32 m = mk->m[r], l = (mk->l[r] ^ inv) & m, a;
#ifdef FFT_REACH_CONTOUR
        if(mk->edges){
            u32 selected=0;
            if(mk->edges&1)selected|=RD32(edge,0);
            if(mk->edges&2)selected|=RD32(edge,2);
            if(mk->edges&4)selected|=RD32(edge,4);
            if(mk->edges&8)selected|=RD32(edge,6);
            m&=selected;l&=m;edge+=16;
        }
#endif
        u16 m3[3], l3[3];
        if ((u16)yy >= SC_H || !m) continue;
        a = m >> sh; m3[0] = (u16)(a >> 16) & km0; m3[1] = (u16)a & km1; m3[2] = (u16)(m << (16 - sh)) & km2;
        a = l >> sh; l3[0] = (u16)(a >> 16); l3[1] = (u16)a; l3[2] = (u16)(l << (16 - sh));
        const u8 *dt; u16 x0, dw;
        DEPTH_ROW(yy, dt, x0, dw);
        const u8 *t = dt + (u16)(2 * w0);   // the depth bytes walked, not rebuilt
        u16 bx = (u16)((u16)(2 * w0) - x0); // and the word's place in the depth span
        u8 *q = sl + o;                     // and the scene word it writes
        for (k = 0; k < 3; k++, t += 2, bx += 2, q += 2) {
            u16 mw = m3[k], g1, g2, c;
            if (!mw) continue;
            if (over || bx >= dw) c = 0;    // over the scenery, or nothing in front
            else {
                g1 = (u16)(RD16(t, 0) + dd) & 0x8080; g1 = (u16)((g1 << 1) - (g1 >> 7));
                g2 = (u16)(RD16(t + vs2, 0) + dd) & 0x8080; g2 = (u16)((g2 << 1) - (g2 >> 7));
                c = (u16)(((g1 & RD16(t + vs1, 0)) | (g2 & RD16(t + vs3, 0))) & mw & hp);
            }
            // The scene already holds the view's colours here, so the pixels the
            // scenery hides are simply left alone: no view read, hence no band
            // decode in this pass (campaign/CORE_REACH_ARCHIVE.md).
            { u16 mv = (u16)(mw & ~c), v = (u16)(l3[k] & mv);
              WR16(q, 0, (u16)((RD16(q, 0) & ~mv) | v));
              WR16(q + splane, 0, (u16)((RD16(q + splane, 0) & ~mv) | v)); }
        }
    }
}
#endif

#ifdef RING_ASM
// What the rows need besides the marker, at these offsets (checked below). The C side fills
// what comes from the game's globals (C); the asm takes the rest from the marker (asm).
typedef struct {
    const PlaneWord *m, *l;     //  0,  4: the marker's rows (asm)
    const u8 *edge;             //  8: the contour's masks, 16 bytes a row (C)
    const u8 *drow;             // 12: the row's DepthRow (asm)
    u8 *sl;                     // 16: scene_l (C)
    const u8 *vbuf;             // 20: the DepthRows, then the depth planes (C)
    const u8 *tb;               // 24: vbuf + 2 w0 (asm)
    u32 inv;                    // 28: all ones when aiming (C)
    u32 vs1;                    // 32: the depth planes' stride (C)
    u32 splane;                 // 36: SC_PLANE (C)
    u32 mm;                     // 40: m without the words past the scene's right edge (asm)
    u16 rows;                   // 44: the rows on the scene, counted down (asm)
    u16 yy, sch, scb, o, hp;    // 46 (unused), 48, 50 (C), 52 (asm), 54 (C, toggled each row)
    u16 sh, sr, w2, spare[2];   // 56, 58, 60 (asm), 62
    u8 ovm, edges;              // 66: 0 over the scenery, else 0xFF (C); 67 (asm)
} RingJob;
typedef char ring_job_layout[(sizeof(RingJob) == 68 && __builtin_offsetof(RingJob, rows) == 44
                              && __builtin_offsetof(RingJob, ovm) == 66) ? 1 : -1];
typedef char ring_marker_layout[(__builtin_offsetof(Marker, m) == 8 && __builtin_offsetof(Marker, x) == 12
                                 && __builtin_offsetof(Marker, rows) == 16 && __builtin_offsetof(Marker, depth) == 18
#ifdef FFT_REACH_CONTOUR
                                 && __builtin_offsetof(Marker, edges) == 19
#endif
                                 ) ? 1 : -1];

// The rows of one marker, exactly as the C version: per word, the scenery's two depth pairs
// decide which ring pixels it hides (dashed by hp), the rest take the ring's colour in both
// planes. The rows above and below the scene are settled once, before the loop; a row's
// pointers come and go with one movem; the four depth planes are pointers (a0, a3-a5) and
// the row's six words wait on the stack: the 68000 has no register left for them. Word loop registers:
// a1/a2 the scene word in both planes, d2/d4 its mask and colour, d3 dd, d5 bx, d6 dw.
static void __attribute__((noinline)) ring_into_scene(const Marker *mk)
{
    RingJob j;
#ifdef FFT_REACH_CONTOUR
    j.edge = mk->edges ? contour_gfx + contour_off[mk->shape] : RT_NULL;
#else
    j.edge = RT_NULL;
#endif
    j.sl = scene_l; j.vbuf = vbuf;
    j.inv = ((AIMING(st.mode) ? 1 : 0) ^ ring_inv) ? 0xFFFFFFFFUL : 0;
    j.vs1 = (u32)DEPTH_STRIDE; j.splane = (u16)SC_PLANE;
    j.sch = (u16)SC_H; j.scb = (u16)SC_BYTES;
    j.hp = (u16)~(hide_pat[mk->y & 1] * 0x0101);
    j.ovm = (st.over | ring_whole) ? 0 : 0xFF;
    {   // (bound only here: GCC uses a0/a1 for the C above and would not reload them)
    register const Marker *k asm("%a0") = mk;
    register RingJob *jp asm("%a1") = &j;
    asm volatile(
	"	move.l	%%a6,-(%%sp)\n"		/* GCC does not save a6 for us */
	"	move.l	%%a1,%%a6\n"
	"	move.w	16(%%a0),%%d0\n"		/* rows */
	"	jble	0f\n"
	"	move.l	8(%%a0),(%%a6)\n"		/* m */
	"	move.l	(%%a0),4(%%a6)\n"		/* l */
	"	move.b	19(%%a0),67(%%a6)\n"		/* edges (read only with a contour) */
	"	move.w	14(%%a0),%%d1\n"		/* yy */
	"	move.w	12(%%a0),%%d2\n"		/* x */
	"	moveq	#15,%%d4\n"
	"	and.w	%%d2,%%d4\n"		/* sh */
	"	move.w	%%d4,56(%%a6)\n"
	"	moveq	#16,%%d5\n"
	"	sub.w	%%d4,%%d5\n"
	"	move.w	%%d5,58(%%a6)\n"		/* 16 - sh */
	"	asr.w	#4,%%d2\n"		/* w0 */
	"	move.w	%%d2,%%d5\n"
	"	add.w	%%d5,%%d5\n"
	"	move.w	%%d5,60(%%a6)\n"		/* 2 w0 */
	"	moveq	#0,%%d6\n"
	"	move.w	%%d5,%%d6\n"
	"	add.l	20(%%a6),%%d6\n"
	"	move.l	%%d6,24(%%a6)\n"		/* vbuf + 2 w0 */
	"	move.w	50(%%a6),%%d6\n"
	"	muls.w	%%d1,%%d6\n"
	"	add.w	%%d5,%%d6\n"
	"	move.w	%%d6,52(%%a6)\n"		/* o = yy SC_BYTES + 2 w0 */
	"	move.w	50(%%a6),%%d6\n"		/* the words past the right edge, as a mask on m */
	"	lsr.w	#1,%%d6\n"
	"	moveq	#-1,%%d3\n"
	"	move.w	%%d2,%%d7\n"
	"	addq.w	#2,%%d7\n"
	"	cmp.w	%%d6,%%d7\n"
	"	jbcs	1f\n"
	"	moveq	#-1,%%d5\n"		/* word 2: m bits 0 .. sh */
	"	lsl.l	%%d4,%%d5\n"
	"	and.l	%%d5,%%d3\n"
	"1:	move.w	%%d2,%%d7\n"
	"	addq.w	#1,%%d7\n"
	"	cmp.w	%%d6,%%d7\n"
	"	jbcs	1f\n"
	"	moveq	#0,%%d5\n"		/* word 1: sh .. sh + 16 */
	"	not.w	%%d5\n"
	"	lsl.l	%%d4,%%d5\n"
	"	not.l	%%d5\n"
	"	and.l	%%d5,%%d3\n"
	"1:	cmp.w	%%d6,%%d2\n"
	"	jbcs	1f\n"
	"	moveq	#-1,%%d5\n"		/* word 0: sh + 16 .. 32 */
	"	moveq	#16,%%d7\n"
	"	add.w	%%d4,%%d7\n"
	"	lsl.l	%%d7,%%d5\n"
	"	not.l	%%d5\n"
	"	and.l	%%d5,%%d3\n"
	"1:	move.l	%%d3,40(%%a6)\n"
	"	moveq	#0,%%d5\n"		/* dd */
	"	move.b	18(%%a0),%%d5\n"
	"	move.w	%%d5,%%d7\n"
	"	lsl.w	#8,%%d7\n"
	"	or.w	%%d7,%%d5\n"
	"	move.w	#0x7F7F,%%d3\n"
	"	sub.w	%%d5,%%d3\n"
	"3:	tst.w	%%d1\n"		/* rows above the scene: passed as the C does */
	"	jbpl	4f\n"
	"	addq.l	#4,(%%a6)\n"
	"	addq.l	#4,4(%%a6)\n"
	"	tst.l	8(%%a6)\n"
	"	jbeq	5f\n"
	"	moveq	#16,%%d5\n"
	"	add.l	%%d5,8(%%a6)\n"
	"5:	not.w	54(%%a6)\n"
	"	move.w	50(%%a6),%%d5\n"
	"	add.w	%%d5,52(%%a6)\n"
	"	addq.w	#1,%%d1\n"
	"	subq.w	#1,%%d0\n"
	"	jbne	3b\n"
	"	jbra	0f\n"
	"4:	move.w	48(%%a6),%%d5\n"		/* the rows on it: at most SC_H - yy */
	"	sub.w	%%d1,%%d5\n"
	"	jble	0f\n"
	"	cmp.w	%%d5,%%d0\n"
	"	jble	5f\n"
	"	move.w	%%d5,%%d0\n"
	"5:	move.w	%%d0,44(%%a6)\n"
	"	moveq	#0,%%d5\n"
	"	move.w	%%d1,%%d5\n"
	"	lsl.l	#2,%%d5\n"
	"	add.l	20(%%a6),%%d5\n"
	"	move.l	%%d5,12(%%a6)\n"		/* its first DepthRow */
	"2:	movem.l	(%%a6),%%a0/%%a1/%%a3/%%a4\n"		/* a row: m, l, edge, DepthRow */
	"	move.l	(%%a0)+,%%d0\n"
	"	move.l	(%%a1)+,%%d7\n"
	"	move.l	28(%%a6),%%d1\n"		/* l inverted when aiming, within m */
	"	eor.l	%%d1,%%d7\n"
	"	and.l	%%d0,%%d7\n"
	"	move.l	%%a3,%%d1\n"		/* the contour */
	"	jbeq	3f\n"
	"	move.b	67(%%a6),%%d4\n"
	"	moveq	#0,%%d1\n"
	"	moveq	#3,%%d2\n"
	"6:	lsr.b	#1,%%d4\n"
	"	jbcc	7f\n"
	"	or.l	(%%a3),%%d1\n"
	"7:	addq.l	#4,%%a3\n"
	"	dbra	%%d2,6b\n"
	"	and.l	%%d1,%%d0\n"
	"	and.l	%%d0,%%d7\n"
	"3:	moveq	#0,%%d2\n"
	"	move.w	(%%a4)+,%%d2\n"		/* off */
	"	moveq	#0,%%d4\n"
	"	move.b	(%%a4)+,%%d4\n"		/* x0 */
	"	moveq	#0,%%d6\n"
	"	move.b	(%%a4)+,%%d6\n"		/* dw */
	"	movem.l	%%a0/%%a1/%%a3/%%a4,(%%a6)\n"
	"	and.l	40(%%a6),%%d0\n"
	"	jbeq	1f\n"
	"	and.b	66(%%a6),%%d6\n"		/* over the scenery: nothing in front */
	"	move.w	60(%%a6),%%d5\n"
	"	sub.w	%%d4,%%d5\n"		/* bx = 2 w0 - x0 */
	"	move.l	24(%%a6),%%a0\n"
	"	add.l	%%d2,%%a0\n"		/* t = vbuf + off + 2 w0 */
	"	move.l	32(%%a6),%%d1\n"		/* its mask, second pair, its mask */
	"	lea	0(%%a0,%%d1.l),%%a3\n"
	"	lea	0(%%a3,%%d1.l),%%a4\n"
	"	lea	0(%%a4,%%d1.l),%%a5\n"
	"	moveq	#0,%%d2\n"
	"	move.w	52(%%a6),%%d2\n"
	"	move.l	16(%%a6),%%a1\n"
	"	add.l	%%d2,%%a1\n"		/* q = scene_l + o */
	"	move.l	%%a1,%%a2\n"
	"	add.l	36(%%a6),%%a2\n"		/* and its dark plane */
	"	move.w	56(%%a6),%%d1\n"		/* the row three words */
	"	move.l	%%d0,%%d2\n"
	"	lsr.l	%%d1,%%d2\n"		/* m0 m1 */
	"	move.l	%%d7,%%d4\n"
	"	lsr.l	%%d1,%%d4\n"		/* l0 l1 */
	"	move.w	58(%%a6),%%d1\n"
	"	lsl.l	%%d1,%%d0\n"		/* m2 */
	"	lsl.l	%%d1,%%d7\n"		/* l2 */
	"	move.w	%%d7,-(%%sp)\n"		/* the six words on the stack, popped in order */
	"	move.w	%%d0,-(%%sp)\n"
	"	move.w	%%d4,-(%%sp)\n"
	"	move.w	%%d2,-(%%sp)\n"
	"	swap	%%d4\n"
	"	move.w	%%d4,-(%%sp)\n"
	"	swap	%%d2\n"
	"	move.w	%%d2,-(%%sp)\n"
	"	ori.l	#0x20000,%%d6\n"		/* three words: the count in the high word of dw */
	"6:	move.w	(%%sp)+,%%d2\n"
	"	move.w	(%%sp)+,%%d4\n"
	"	tst.w	%%d2\n"
	"	jbne	7f\n"
	"	addq.l	#2,%%a0\n"
	"	addq.l	#2,%%a3\n"
	"	addq.l	#2,%%a4\n"
	"	addq.l	#2,%%a5\n"
	"	addq.l	#2,%%a1\n"
	"	addq.l	#2,%%a2\n"
	"	jbra	9f\n"		/* an empty word: only the pointers move */
	"7:	move.w	%%d2,%%d1\n"		/* nothing in front: mv = mw */
	"	cmp.w	%%d6,%%d5\n"
	"	jbcs	5f\n"		/* bx < dw (unsigned: a word left of the span is outside too) */
	"	addq.l	#2,%%a0\n"
	"	addq.l	#2,%%a3\n"
	"	addq.l	#2,%%a4\n"
	"	addq.l	#2,%%a5\n"
	"	jbra	8f\n"
	"5:	move.w	(%%a0)+,%%d0\n"		/* the first depth pair */
	"	add.w	%%d3,%%d0\n"
	"	and.w	#0x8080,%%d0\n"
	"	move.w	%%d0,%%d7\n"		/* each set top bit -> its whole byte */
	"	lsr.w	#7,%%d7\n"
	"	add.w	%%d0,%%d0\n"
	"	sub.w	%%d7,%%d0\n"
	"	and.w	(%%a3)+,%%d0\n"
	"	move.w	(%%a4)+,%%d1\n"		/* the second */
	"	add.w	%%d3,%%d1\n"
	"	and.w	#0x8080,%%d1\n"
	"	move.w	%%d1,%%d7\n"
	"	lsr.w	#7,%%d7\n"
	"	add.w	%%d1,%%d1\n"
	"	sub.w	%%d7,%%d1\n"
	"	and.w	(%%a5)+,%%d1\n"
	"	or.w	%%d0,%%d1\n"
	"	and.w	54(%%a6),%%d1\n"		/* dashed: c / mw */
	"	not.w	%%d1\n"
	"	and.w	%%d2,%%d1\n"		/* mv = mw & ~c */
	"8:	move.w	%%d4,%%d0\n"		/* v = lw & mv */
	"	and.w	%%d1,%%d0\n"
	"	not.w	%%d1\n"
	"	move.w	(%%a1),%%d7\n"
	"	and.w	%%d1,%%d7\n"
	"	or.w	%%d0,%%d7\n"
	"	move.w	%%d7,(%%a1)+\n"
	"	move.w	(%%a2),%%d7\n"
	"	and.w	%%d1,%%d7\n"
	"	or.w	%%d0,%%d7\n"
	"	move.w	%%d7,(%%a2)+\n"
	"9:	addq.w	#2,%%d5\n"
	"	sub.l	#0x10000,%%d6\n"
	"	jbcc	6b\n"
	"1:	not.w	54(%%a6)\n"		/* the next row */
	"	move.w	50(%%a6),%%d1\n"
	"	add.w	%%d1,52(%%a6)\n"
	"	subq.w	#1,44(%%a6)\n"
	"	jbne	2b\n"
	"0:	move.l	(%%sp)+,%%a6\n"
        : "+a"(k), "+a"(jp) :
        : "d0", "d1", "d2", "d3", "d4", "d5", "d6", "d7", "a2", "a3", "a4", "a5", "memory", "cc");
    }
}
#endif

#ifdef FFT_REACH_CONTOUR
// Whether the scenery hides most of a marker's pixels (a Move dot more than half hidden is
// drawn inverted: fft.c ring_inv): the rows' own depth rule, counted instead of drawn. The C
// version is the reference and what every other build runs; the calculator's chapter build
// runs the 68000 one below (the C, inlined in ensure_scene with its bits16 calls, cost ~1.3x
// the dots' own drawing in an AI battle under ti3ds-pc's profiler, 2026-12-14).
static const u8 nib_bits[16] = { 0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4 };
static u8 bits16(u16 v) { return (u8)(nib_bits[v & 15] + nib_bits[v >> 4 & 15] + nib_bits[v >> 8 & 15] + nib_bits[v >> 12]); }
#ifdef RING_ASM
#define RING_HID_C ring_most_hidden_c
#else
#define RING_HID_C ring_most_hidden
#endif
#if !defined(RING_ASM) || defined(RING_TEST)
static u8 RING_HID_C(const Marker *mk)
{
    s16 r, k, w0 = mk->x >> 4, sh = mk->x & 15, yy = mk->y;
    u16 dd = (u16)(0x7F7F - (mk->depth | mk->depth << 8)), hid = 0, tot = 0;
    const u16 wmax = (u16)(SC_BYTES / 2);
    for (r = 0; r < mk->rows; r++, yy++) {
        u32 m = mk->m[r], a;
        u16 m3[3];
        const u8 *dt, *t; u16 x0, dw, bx;
        if ((u16)yy >= (u16)SC_H || !m) continue;
        a = m >> sh; m3[0] = (u16)(a >> 16); m3[1] = (u16)a; m3[2] = (u16)(m << (16 - sh));
        DEPTH_ROW(yy, dt, x0, dw);
        t = dt + (u16)(2 * w0); bx = (u16)((u16)(2 * w0) - x0);
        for (k = 0; k < 3; k++, t += 2, bx += 2) {
            u16 mw = (u16)(w0 + k) < wmax ? m3[k] : 0, g1, g2;
            if (!mw) continue;
            tot += bits16(mw);
            if (bx >= dw) continue;
            g1 = (u16)(RD16(t, 0) + dd) & 0x8080; g1 = (u16)((g1 << 1) - (g1 >> 7));
            g2 = (u16)(RD16(t + 2UL * DEPTH_STRIDE, 0) + dd) & 0x8080; g2 = (u16)((g2 << 1) - (g2 >> 7));
            hid += bits16((u16)(((g1 & RD16(t + (u32)DEPTH_STRIDE, 0)) | (g2 & RD16(t + 3UL * DEPTH_STRIDE, 0))) & mw));
        }
    }
    return (u8)(2 * hid > tot);
}
#endif

#ifdef RING_ASM
// The 68000 version counts only the hidden pixels, a bit at a time (Kernighan: nothing to do
// for a dot nothing stands in front of). Its total is known from the shape: the rows' pixels
// within the scene, the words of a row being a partition of its bits, counted once per shape
// and kept while the marker is whole on the scene (the battle's dot rows are constant; the
// test, which rewrites its rows in place, forgets it with ring_tot_m = 0).
static const PlaneWord *ring_tot_m;
static s16 ring_tot_rows;
static u16 ring_tot;
typedef struct {
    const u8 *drow, *tb;        //  0: the first row's DepthRow, 4: vbuf + 2 w0
    u32 vs1, mm;                //  8: the depth planes' stride, 12: m without the words off the scene
    u16 dd, w2, dw, sh;         // 16, 18: 2 w0, 20: the row's span (asm), 22
    u16 word2, g1, hid;         // 24, 26 (asm), 28: the pixels hidden (asm)
} RingHid;
typedef char ring_hid_layout[(sizeof(RingHid) == 30 && __builtin_offsetof(RingHid, hid) == 28) ? 1 : -1];
static u8 __attribute__((noinline)) ring_most_hidden(const Marker *mk)
{
    RingHid j;
    s16 yy = mk->y, rows = mk->rows, w0 = mk->x >> 4, sh = mk->x & 15, r;
    const PlaneWord *m = mk->m;
    const u16 wmax = (u16)(SC_BYTES / 2);
    u16 tot;
    if (yy < 0) { m -= yy; rows += yy; yy = 0; }
    if (rows > (s16)SC_H - yy) rows = (s16)SC_H - yy;
    if (rows <= 0) return 0;
    j.mm = 0xFFFFFFFFUL;                // the same masks as ring_into_scene's
    if ((u16)(w0 + 2) >= wmax) j.mm &= 0xFFFFFFFFUL << sh;
    if ((u16)(w0 + 1) >= wmax) j.mm &= ~(0xFFFFUL << sh);
    if ((u16)w0 >= wmax) j.mm &= ~(0xFFFFFFFFUL << (16 + sh));
    if (m == ring_tot_m && rows == ring_tot_rows && j.mm == 0xFFFFFFFFUL) tot = ring_tot;
    else {
        for (tot = 0, r = 0; r < rows; r++) tot += bits16((u16)((m[r] & j.mm) >> 16)) + bits16((u16)(m[r] & j.mm));
        if (m == mk->m && rows == mk->rows && j.mm == 0xFFFFFFFFUL) { ring_tot_m = m; ring_tot_rows = rows; ring_tot = tot; }
    }
    j.drow = vbuf + 4 * (u16)yy;
    j.tb = vbuf + 2 * w0;
    j.vs1 = (u32)DEPTH_STRIDE;
    j.dd = (u16)(0x7F7F - (mk->depth | mk->depth << 8));
    j.w2 = (u16)(2 * w0); j.sh = (u16)sh;
    {
    register const PlaneWord *k asm("%a0") = m;
    register RingHid *jp asm("%a1") = &j;
    register s16 n asm("%d0") = rows;
    asm volatile(
	"	move.l	%%a6,-(%%sp)\n"		/* GCC does not save a6 for us */
	"	move.l	(%%a1),%%a2\n"		/* the first row's DepthRow */
	"	move.l	4(%%a1),%%a3\n"		/* vbuf + 2 w0 */
	"	move.l	8(%%a1),%%a5\n"		/* the depth planes' stride */
	"	move.w	16(%%a1),%%d3\n"		/* dd */
	"	moveq	#0,%%d4\n"		/* the pixels hidden */
	"	subq.w	#1,%%d0\n"
	"1:	move.l	(%%a0)+,%%d5\n"		/* a row */
	"	and.l	12(%%a1),%%d5\n"		/* without the words off the scene */
	"	jbeq	9f\n"
	"	moveq	#0,%%d7\n"
	"	move.w	(%%a2),%%d7\n"		/* off */
	"	lea	0(%%a3,%%d7.l),%%a4\n"		/* t = vbuf + off + 2 w0 */
	"	moveq	#0,%%d7\n"
	"	move.b	3(%%a2),%%d7\n"
	"	move.w	%%d7,20(%%a1)\n"		/* dw */
	"	move.b	2(%%a2),%%d7\n"		/* x0 */
	"	move.w	18(%%a1),%%d1\n"
	"	sub.w	%%d7,%%d1\n"		/* bx = 2 w0 - x0 */
	"	move.w	22(%%a1),%%d7\n"		/* sh */
	"	moveq	#16,%%d6\n"
	"	sub.w	%%d7,%%d6\n"
	"	move.l	%%d5,%%d2\n"
	"	lsl.l	%%d6,%%d2\n"
	"	move.w	%%d2,24(%%a1)\n"		/* word 2 = m << (16 - sh) */
	"	lsr.l	%%d7,%%d5\n"		/* words 0 and 1 */
	"	swap	%%d5\n"
	"	move.w	%%d5,%%d6\n"
	"	jbsr	5f\n"
	"	swap	%%d5\n"
	"	move.w	%%d5,%%d6\n"
	"	jbsr	5f\n"
	"	move.w	24(%%a1),%%d6\n"
	"	jbsr	5f\n"
	"9:	addq.l	#4,%%a2\n"		/* the next row's DepthRow */
	"	dbra	%%d0,1b\n"
	"	move.w	%%d4,28(%%a1)\n"
	"	jbra	0f\n"
	"5:	tst.w	%%d6\n"		/* a word d6: the pixels the scenery hides */
	"	jbeq	8f\n"
	"	cmp.w	20(%%a1),%%d1\n"		/* bx < dw (unsigned): something may stand in front */
	"	jbcc	8f\n"
	"	move.w	(%%a4),%%d7\n"		/* the first depth pair: each set top bit -> its byte */
	"	add.w	%%d3,%%d7\n"
	"	and.w	#0x8080,%%d7\n"
	"	move.w	%%d7,%%d2\n"
	"	lsr.w	#7,%%d2\n"
	"	add.w	%%d7,%%d7\n"
	"	sub.w	%%d2,%%d7\n"
	"	and.w	0(%%a4,%%a5.l),%%d7\n"		/* its mask */
	"	move.w	%%d7,26(%%a1)\n"
	"	lea	0(%%a4,%%a5.l),%%a6\n"
	"	adda.l	%%a5,%%a6\n"		/* the second pair */
	"	move.w	(%%a6),%%d2\n"
	"	add.w	%%d3,%%d2\n"
	"	and.w	#0x8080,%%d2\n"
	"	move.w	%%d2,%%d7\n"
	"	lsr.w	#7,%%d7\n"
	"	add.w	%%d2,%%d2\n"
	"	sub.w	%%d7,%%d2\n"
	"	and.w	0(%%a6,%%a5.l),%%d2\n"		/* its mask */
	"	or.w	26(%%a1),%%d2\n"
	"	and.w	%%d6,%%d2\n"		/* the marker's pixels hidden */
	"	jbeq	8f\n"
	"6:	addq.w	#1,%%d4\n"		/* one a bit */
	"	move.w	%%d2,%%d7\n"
	"	subq.w	#1,%%d7\n"
	"	and.w	%%d7,%%d2\n"
	"	jbne	6b\n"
	"8:	addq.l	#2,%%a4\n"		/* the next word */
	"	addq.w	#2,%%d1\n"
	"	rts\n"
	"0:	move.l	(%%sp)+,%%a6\n"
        : "+a"(k), "+a"(jp), "+d"(n) :
        : "d1", "d2", "d3", "d4", "d5", "d6", "d7", "a2", "a3", "a4", "a5", "memory", "cc");
    }
    return (u8)(2 * j.hid > tot);
}
#endif
#endif
