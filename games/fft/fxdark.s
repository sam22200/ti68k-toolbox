| fxdark.s -- the focus dim over the 160 visible pixels (5 long words) of a four-grey row.
|
|   rt.h: grey = light + 2*dark.  THE SKY STAYS WHITE (fx_focus.inc), so the rule is
|   blanc -> blanc and the other three step down, which is
|
|       d' = d | l        l' = d
|
| and that needs no temporary and no not.l: the new LIGHT plane is the old DARK plane.
| Load both, OR light into the dark register, and write each register file to the OTHER
| plane's address -- the swap is free, it is only which movem goes where.
|
| void fx_dark_asm(u8 *light %a0, u8 *dark %a1, short rows %d0, long stride %d1)
	.text
	.even
	.globl fx_dark_asm
fx_dark_asm:
	movem.l	%d3-%d7/%a2,-(%sp)
	movea.l	%d1,%a2             | row stride (RT_PBYTES)
	move.w	%d0,%d7
	subq.w	#1,%d7
0:
	movem.l	(%a0),%d0-%d2       | light words 0..2
	movem.l	(%a1),%d3-%d5       | dark  words 0..2
	or.l	%d3,%d0             | d' = d | l, in the light registers
	or.l	%d4,%d1
	or.l	%d5,%d2
	movem.l	%d0-%d2,(%a1)       | ...so they go to the DARK plane
	movem.l	%d3-%d5,(%a0)       | l' = d: the old dark words to the LIGHT plane
	movem.l	12(%a0),%d0-%d1     | light words 3..4
	movem.l	12(%a1),%d3-%d4     | dark  words 3..4
	or.l	%d3,%d0
	or.l	%d4,%d1
	movem.l	%d0-%d1,12(%a1)
	movem.l	%d3-%d4,12(%a0)
	adda.l	%a2,%a0
	adda.l	%a2,%a1
	dbra	%d7,0b
	movem.l	(%sp)+,%d3-%d7/%a2
	rts
