// The scenario's rain (2026-12-06, the user's pick of the E2 proposals: black, straight down,
// 24 drops one pixel wide and two tall). Included by fft.c, drawn over the battlefield and its
// units, under the menus, when the scenario's weather is rain: ATTACK.OUT byte 3 (2 rain,
// 3 storm, 4 strong storm), which tools/chapter_desc.py keeps in SOURCE_MAP's high byte.
//
// A drop is a function of its index and the frame counter, nothing is kept: drop i stands in
// column 3 + 67 i (mod 160: 24 distinct columns, 4 to 11 pixels apart, neighbours far apart in
// the order; 53 put three drops a pixel apart, 3 x 53 = 159, and read as four bands of water:
// 3DS report KCK_02), falls 5 + (i & 3) rows
// a frame from row 37 i, and spends 14 rows of its 128-row cycle above the screen. The C is the
// reference (PC, checks); the calculator runs the same drops in 68000 asm, ~6k cycles a frame
// (`make rain-test` compares the two under ti-cycles).
#define RAIN_DROPS 24
#define RAIN_ON() ((u8)(CD(SOURCE_MAP) >> 8) >= 2)

#if defined(__m68k__) && !defined(RAIN_C)
#define RAIN_ASM 1
#define RAIN_C_FN rain_draw_c
#else
#define RAIN_C_FN rain_draw
#endif

#if !defined(RAIN_ASM) || defined(RAIN_TEST)
static void __attribute__((noinline)) RAIN_C_FN(u16 t)
{
    u8 *l = (u8 *)rt_light, *d = (u8 *)rt_dark;
    u16 i, x = 3, y0 = 0;
    for (i = 0; i < RAIN_DROPS; i++) {
        u16 y = (u16)((((u16)(y0 + t * (5 + (i & 3)))) & 127) - 14);
        if (y <= 98) {                          // rows 0..98: both pixels on the screen
            u16 o = (u16)(y * RT_PBYTES + (x >> 3));
            u8 b = (u8)(0x80 >> (x & 7));
            l[o] |= b; l[o + RT_PBYTES] |= b; d[o] |= b; d[o + RT_PBYTES] |= b;
        }
        x += 67; if (x >= 160) x -= 160;
        y0 += 37;
    }
}
#endif

#ifdef RAIN_ASM
// d0 the frame, a0/a1 the planes; d1 the row, d2 the byte, d3 the column, d4 the start row,
// d5 the index, d6 the bit, d7 the count. bset on memory takes its bit number mod 8, so the
// column's low three bits inverted pick pixel x (MSB first) with no table.
static void __attribute__((noinline)) rain_draw(u16 t)
{
    register u8 *l asm("%a0") = (u8 *)rt_light;
    register u8 *d asm("%a1") = (u8 *)rt_dark;
    register u16 f asm("%d0") = t;
    asm volatile(
	"	moveq	#23,%%d7\n"
	"	moveq	#3,%%d3\n"
	"	moveq	#0,%%d4\n"
	"	moveq	#0,%%d5\n"
	"0:	moveq	#3,%%d1\n"
	"	and.w	%%d5,%%d1\n"
	"	addq.w	#5,%%d1\n"
	"	mulu.w	%%d0,%%d1\n"		/* the frame times the drop's speed */
	"	add.w	%%d4,%%d1\n"
	"	and.w	#127,%%d1\n"
	"	sub.w	#14,%%d1\n"
	"	cmp.w	#98,%%d1\n"
	"	jhi	1f\n"			/* above (negative) or below the screen */
	"	move.w	%%d1,%%d2\n"		/* row * 30 = (row * 16 - row) * 2 */
	"	lsl.w	#4,%%d2\n"
	"	sub.w	%%d1,%%d2\n"
	"	add.w	%%d2,%%d2\n"
	"	move.w	%%d3,%%d6\n"
	"	lsr.w	#3,%%d6\n"
	"	add.w	%%d6,%%d2\n"
	"	move.b	%%d3,%%d6\n"
	"	not.b	%%d6\n"
	"	bset	%%d6,0(%%a0,%%d2.w)\n"
	"	bset	%%d6,30(%%a0,%%d2.w)\n"
	"	bset	%%d6,0(%%a1,%%d2.w)\n"
	"	bset	%%d6,30(%%a1,%%d2.w)\n"
	"1:	addq.w	#1,%%d5\n"
	"	add.w	#67,%%d3\n"
	"	cmp.w	#160,%%d3\n"
	"	jcs	2f\n"
	"	sub.w	#160,%%d3\n"
	"2:	add.w	#37,%%d4\n"
	"	dbra	%%d7,0b\n"
	: : "a"(l), "a"(d), "d"(f)
	: "d1", "d2", "d3", "d4", "d5", "d6", "d7", "cc", "memory");
}
#endif
