| unpack68k.s — LZ4 block and ZX0 v2 decoders in 68000 asm, same formats and results as the C
| decoders of experiments/compress/unpack.c (measured there). C prototypes: unpack68k.h; packer on
| the PC: lib/zx0pack.py (ZX0), experiments/compress/tools/pack.py (LZ4).
| Both return the end of the output (in a0 and d0). They save d3-d4/a2-a3.

| Forward copy of \n bytes (n >= 1) from \s to \d; \t is a scratch data register.
| Long moves when the run is >= 8 bytes and s and d have the same parity (a long access at an
| odd address is an address error); safe for overlapping matches when d - s >= 4.
.macro COPY s, d, n, t
	cmp.w	#8,\n
	bcs.s	3f
	move.w	\d,\t
	sub.w	\s,\t
	btst	#0,\t
	bne.s	3f
	move.w	\d,\t
	btst	#0,\t
	beq.s	1f
	move.b	(\s)+,(\d)+
	subq.w	#1,\n
1:	move.w	\n,\t
	lsr.w	#2,\t
	subq.w	#1,\t
2:	move.l	(\s)+,(\d)+
	dbra	\t,2b
	and.w	#3,\n
	beq.s	4f
3:	subq.w	#1,\n
5:	move.b	(\s)+,(\d)+
	dbra	\n,5b
4:
.endm

| Next bit of the ZX0 stream into C and X. %d1.b holds the unread bits followed by a sentinel 1;
| when only the sentinel is left, add.b gives 0 (and X = 1), and addx.b shifts the sentinel into
| the new byte. 14 cycles in the common case, no multi-bit shift.
.macro GETBIT
	add.b	%d1,%d1
	bne.s	9f
	move.b	(%a0)+,%d1
	addx.b	%d1,%d1
9:
.endm

	.text
	.even
	.globl	lz4_asm
| token = literal length (4 bits) | match length - 4 (4 bits), 15 = more length bytes follow
| (255 = keep going); literals; 16-bit little-endian offset; the last sequence has no match.
lz4_asm:
	movem.l	%d3-%d4/%a2-%a3,-(%sp)
	and.l	#0xFFFF,%d0
	lea	(%a0,%d0.l),%a3		| end of the packed data
.Llz_seq:
	moveq	#0,%d1
	move.b	(%a0)+,%d1		| token
	move.w	%d1,%d2
	lsr.w	#4,%d2			| literal length
	beq.s	.Llz_match
	cmp.w	#15,%d2
	bne.s	.Llz_lit
.Llz_litx:
	moveq	#0,%d3
	move.b	(%a0)+,%d3
	add.w	%d3,%d2
	addq.b	#1,%d3			| 255 + 1 = 0: another length byte follows
	beq.s	.Llz_litx
.Llz_lit:
	COPY	%a0, %a1, %d2, %d4
.Llz_match:
	cmp.l	%a3,%a0
	bcc.s	.Llz_done
	moveq	#0,%d2
	move.b	1(%a0),%d2		| offset, little-endian
	lsl.w	#8,%d2
	move.b	(%a0),%d2
	addq.l	#2,%a0
	move.l	%a1,%a2
	sub.l	%d2,%a2			| match source
	moveq	#15,%d3
	and.w	%d1,%d3			| match length - 4
	cmp.w	#15,%d3
	bne.s	.Llz_mlen
.Llz_mx:
	moveq	#0,%d0
	move.b	(%a0)+,%d0
	add.w	%d0,%d3
	addq.b	#1,%d0
	beq.s	.Llz_mx
.Llz_mlen:
	addq.w	#4,%d3
	cmp.w	#4,%d2
	bcs.s	.Llz_short
	COPY	%a2, %a1, %d3, %d4
	bra.w	.Llz_seq
.Llz_short:				| offset 1..3: a short-period repeat, bytes only
	subq.w	#1,%d3
.Llz_sb:
	move.b	(%a2)+,(%a1)+
	dbra	%d3,.Llz_sb
	bra.w	.Llz_seq
.Llz_done:
	move.l	%a1,%a0
	move.l	%a1,%d0
	movem.l	(%sp)+,%d3-%d4/%a2-%a3
	rts

	.even
	.globl	zx0_asm
| Registers: a0 packed data, a1 output, d0 length, d1 bit buffer, d2 last offset (a positive
| distance, < 32768), a2 match source, d3/d4 scratch.
zx0_asm:
	movem.l	%d3-%d4/%a2-%a3,-(%sp)
	moveq	#-128,%d1		| empty bit buffer: only the sentinel
	moveq	#1,%d2
.Lzx_literals:
	moveq	#1,%d0			| Elias gamma, interlaced: control bit (1 = stop), data bit
.Lzx_g1:
	GETBIT
	bcs.s	.Lzx_g1e
	GETBIT
	addx.w	%d0,%d0
	bra.s	.Lzx_g1
.Lzx_g1e:
	COPY	%a0, %a1, %d0, %d4
	GETBIT
	bcs.s	.Lzx_new
	moveq	#1,%d0			| repeat the last offset: length gamma
.Lzx_g2:
	GETBIT
	bcs.s	.Lzx_g2e
	GETBIT
	addx.w	%d0,%d0
	bra.s	.Lzx_g2
.Lzx_g2e:
	bsr.w	.Lzx_match
	GETBIT
	bcc.s	.Lzx_literals
.Lzx_new:
	moveq	#1,%d0			| offset MSB part: gamma with inverted data bits, 256 = end
.Lzx_g3:
	GETBIT
	bcs.s	.Lzx_g3e
	add.w	%d0,%d0
	GETBIT
	bcs.s	.Lzx_g3
	addq.w	#1,%d0
	bra.s	.Lzx_g3
.Lzx_g3e:
	cmp.w	#256,%d0
	beq.s	.Lzx_done
	moveq	#0,%d3
	move.b	(%a0)+,%d3
	lsl.w	#7,%d0
	move.w	%d0,%d2
	moveq	#1,%d0
	lsr.w	#1,%d3			| C = low bit = first control bit of the length gamma
	bcs.s	.Lzx_len1
	sub.w	%d3,%d2			| offset = (msb << 7) - (lo >> 1)
.Lzx_g4:
	GETBIT
	addx.w	%d0,%d0
	GETBIT
	bcc.s	.Lzx_g4
	bra.s	.Lzx_len
.Lzx_len1:
	sub.w	%d3,%d2
.Lzx_len:
	addq.w	#1,%d0
	bsr.w	.Lzx_match
	GETBIT
	bcs.s	.Lzx_new
	bra.w	.Lzx_literals
.Lzx_done:
	move.l	%a1,%a0
	move.l	%a1,%d0
	movem.l	(%sp)+,%d3-%d4/%a2-%a3
	rts
| copy d0 bytes from a1 - d2 to a1
.Lzx_match:
	move.l	%a1,%a2
	suba.w	%d2,%a2
	cmp.w	#4,%d2
	bcs.s	.Lzx_short
	COPY	%a2, %a1, %d0, %d4
	rts
.Lzx_short:
	subq.w	#1,%d0
.Lzx_sb:
	move.b	(%a2)+,(%a1)+
	dbra	%d0,.Lzx_sb
	rts

| lz4w68k.s — LZ4W decoder in 68000 asm. Format: Stephane Dallongeville's LZ4W
| (SGDK, MIT), documented in its `bin/lz4w.txt`; packer on the PC: lib/lz4wpack.py.
| This is an independent implementation from that format description, not a port
| of SGDK's own code, and it reads the subset lz4wpack.py writes: matches always
| come from the output, and the stream ends on a zero token.
|
| WHY IT IS FASTER THAN LZ4. Everything is counted in words, so the inner loops
| are `move.w (a?)+,(a1)+` driven by `dbra` -- no byte tail, no odd-offset
| fix-up, no shifting of a length nibble into a byte count. One token word feeds
| three `dbra` counters.
|
| unsigned char *lz4w_asm(const unsigned char *src /* a0 */, unsigned char *dst /* a1 */);
| Returns the end of the output. a2 holds the match source and is CALLEE-SAVED
| under GCC4TI: clobbering it costs a corrupted return address and an address
| error at pc 0, not a wrong result -- the decode itself finishes correctly
| first, so the bug looks like anything but a register convention. d2 is scratch
| here (tigcc -S -mregparm=5 saves d3-d5 and passes argument three in d2) and is
| saved anyway, ~20 cycles against 271,000, so the routine survives other flags.

| Its own section: ld-tigcc strips an unreferenced `.section .text.<name>`
| whole, so the ~150 programs that link this file and never call LZ4W pay
| nothing (verified 2026-12-01: 921 bytes unreferenced, 1925 referenced).
	.section	.text.lz4w_asm
	.even
	.globl	lz4w_asm

lz4w_asm:
    movem.l %d2/%a2,-(%sp)
.Lblock:
    move.w  (%a0)+,%d0          | token: LLLL MMMM OOOOOOOO
    beq.s   .Ldone              | 0 = end of stream
    move.w  %d0,%d1
    and.w   #255,%d0            | d0 = OOOOOOOO
    lsr.w   #8,%d1
    move.w  %d1,%d2
    and.w   #15,%d1             | d1 = MMMM
    lsr.w   #4,%d2              | d2 = LLLL
    subq.w  #1,%d2              | dbra counts LLLL words
    bmi.s   .Lnolit
.Llit:
    move.w  (%a0)+,(%a1)+
    dbra    %d2,.Llit
.Lnolit:
    tst.w   %d1
    beq.s   .Llong              | MMMM == 0: long match, or none at all
    addq.w  #1,%d0              | offset in words
    add.w   %d0,%d0             | ...in bytes
    move.l  %a1,%a2
    suba.w  %d0,%a2
.Lmatch:                        | MMMM = length - 1, which is the dbra count
    move.w  (%a2)+,(%a1)+
    dbra    %d1,.Lmatch
    bra.s   .Lblock
.Llong:
    tst.w   %d0
    beq.s   .Lblock             | literals only
    addq.w  #1,%d0              | length = OOOOOOOO + 2, dbra wants one less
    move.w  (%a0)+,%d2          | offset - 1, top bit clear
    and.w   #0x7FFF,%d2
    addq.w  #1,%d2
    add.w   %d2,%d2
    move.l  %a1,%a2
    suba.w  %d2,%a2
.Lmatch2:
    move.w  (%a2)+,(%a1)+
    dbra    %d0,.Lmatch2
    bra.s   .Lblock
.Ldone:
    move.l  %a1,%a0             | tigcc returns a POINTER in a0, not in d0
    move.l  %a1,%d0             | (lz4_asm above does the same; d0 alone gives garbage)
    movem.l (%sp)+,%d2/%a2
    rts

| lzsa2_68k.s -- LZSA2 raw-block decoder in 68000 asm.
| Format: Emmanuel Marty's LZSA2 (BlockFormat_LZSA2.md, zlib/CC0), packed by
| his own `lzsa -f 2 -r`. Independent implementation from that description.
|
| unsigned char *lzsa2_asm(const unsigned char *src /* a0 */, unsigned char *dst /* a1 */);
| Returns the end of the output. d3, d4 and a2 are callee-saved under GCC4TI
| and are saved here; d2 is scratch (tigcc -S -mregparm=5 passes argument three
| in it).
|
| WHAT THE STREAM LOOKS LIKE, measured on a 16160-byte FFT colour plane
| (1073 tokens, 15.1 bytes each) -- every branch below is ordered by it:
|   offsets   repeat 29 %, 9-bit 39 %, 13-bit 23 %, 5-bit 5 %, 16-bit 1 %
|   literals  0: 25 %, 1: 22 %, 2: 16 %, extended 37 %   (mean 3.9 bytes)
|   matches   2: 25 %, 3: 21 %, 4: 10 %, ...             (mean 11.1 bytes)
|   offset parity  63 % even
|
| THE WORD COPY. `move.b (a2)+,(a1)+` and `move.w (a2)+,(a1)+` both cost 12
| cycles, so copying a match two bytes at a time halves it -- but only when the
| offset is EVEN, since otherwise source and destination have opposite parity
| and one of the two accesses is misaligned (address error on a 68000). The
| guard that tests for it costs about 55 cycles, which a 2-byte match (25 % of
| them here) can never repay, so it runs only past MINWORD bytes.

    .section    .text.lzsa2_asm
    .even
    .globl  lzsa2_asm

    .set    MINWORD, 8          | shorter matches go byte by byte: the guard costs more          | shorter matches go byte by byte: the guard costs more

| --- read one nibble into d2 (clean word, 0..15); d3 is the buffer, -1 = empty
.macro  NIBBLE
    tst.b   %d3
    bmi.s   8f
    moveq   #0,%d2
    move.b  %d3,%d2
    moveq   #-1,%d3
    bra.s   9f
8:  move.b  (%a0)+,%d3
    moveq   #0,%d2
    move.b  %d3,%d2
    lsr.b   #4,%d2
    and.b   #15,%d3
9:
.endm

lzsa2_asm:
    movem.l %d3-%d4/%a2,-(%sp)
    moveq   #-1,%d3                 | no nibble buffered
    moveq   #0,%d4                  | last match offset
    moveq   #0,%d0                  | token stays a clean word

| ============================= TOKEN =============================
.Ltoken:
    move.b  (%a0)+,%d0              | XYZ LL MMM

| ----------------------------- literals --------------------------
    move.w  %d0,%d1
    and.w   #0x18,%d1               | LL * 8
    beq.s   .Loffset                | 25 %: none
    cmp.w   #0x18,%d1
    beq.s   .Llitext                | 37 %: 3 or more
    lsr.w   #3,%d1                  | 1 or 2
    subq.w  #1,%d1
.Llitloop:
    move.b  (%a0)+,(%a1)+
    dbra    %d1,.Llitloop
    bra.s   .Loffset

.Llitext:
    NIBBLE
    moveq   #3,%d1
    add.w   %d2,%d1                 | 3 + nibble
    cmp.w   #15,%d2
    bne.s   .Llitgo
    moveq   #0,%d1
    move.b  (%a0)+,%d1              | extra byte
    cmp.w   #238,%d1
    bhs.s   .Llit16
    addq.w  #8,%d1
    add.w   #10,%d1                 | + 18
    bra.s   .Llitgo
.Llit16:
    moveq   #0,%d1                  | 16-bit little-endian length
    move.b  (%a0)+,%d1
    moveq   #0,%d2
    move.b  (%a0)+,%d2
    lsl.w   #8,%d2
    or.w    %d2,%d1
.Llitgo:
    move.w  %d1,%d2
    lsr.w   #2,%d1
    and.w   #3,%d2
    beq.s   .Ll4
    subq.w  #1,%d2
.Llrem:
    move.b  (%a0)+,(%a1)+
    dbra    %d2,.Llrem
.Ll4:
    subq.w  #1,%d1
    bmi.s   .Loffset
.Llitloop2:
    move.b  (%a0)+,(%a1)+
    move.b  (%a0)+,(%a1)+
    move.b  (%a0)+,(%a1)+
    move.b  (%a0)+,(%a1)+
    dbra    %d1,.Llitloop2

| ----------------------------- match offset ----------------------
.Loffset:
    cmp.b   #0xE0,%d0
    bhs     .Lmatchlen              | 29 %: 111, reuse d4
    btst    #7,%d0
    bne.s   .Lohi
    btst    #6,%d0
    bne.s   .Lo9                    | 39 %: 01Z
| 00Z: nibble = offset bits 1-4, inverted Z = bit 0, bits 5-15 set
    NIBBLE
    add.w   %d2,%d2
    btst    #5,%d0
    bne.s   .Lo5z
    addq.w  #1,%d2
.Lo5z:
    or.w    #0xFFE0,%d2
    bra.s   .Lodone

.Lo9:                               | 01Z: byte = bits 0-7, inverted Z = bit 8
    moveq   #0,%d2
    move.b  (%a0)+,%d2
    btst    #5,%d0
    bne.s   .Lo9z
    or.w    #0xFF00,%d2
    bra.s   .Lodone
.Lo9z:
    or.w    #0xFE00,%d2
    bra.s   .Lodone

.Lohi:
    btst    #6,%d0
    bne.s   .Lo16
| 10Z: nibble = bits 9-12, inverted Z = bit 8, byte = bits 0-7, then -512
    NIBBLE
    add.w   %d2,%d2
    btst    #5,%d0
    bne.s   .Lo13z
    addq.w  #1,%d2
.Lo13z:
    or.w    #0xE0,%d2
    lsl.w   #8,%d2
    move.b  (%a0)+,%d2
    sub.w   #0x200,%d2
    bra.s   .Lodone

.Lo16:                              | 110: big-endian word, read as two bytes
    moveq   #0,%d2                  | (a0 may be odd: move.w would fault)
    move.b  (%a0)+,%d2
    lsl.w   #8,%d2
    move.b  (%a0)+,%d2

.Lodone:
    move.w  %d2,%d4
    ext.l   %d4                     | the offset is negative

| ----------------------------- match length ----------------------
.Lmatchlen:
    lea     (%a1,%d4.l),%a2
    move.w  %d0,%d1
    and.w   #7,%d1
    cmp.w   #7,%d1
    beq.s   .Lmext
    addq.w  #2,%d1
    bra.s   .Lzmatch

.Lmext:
    NIBBLE
    cmp.w   #15,%d2
    beq.s   .Lmbyte2
    moveq   #9,%d1                  | 7 + nibble + minmatch 2
    add.w   %d2,%d1
    bra.s   .Lzmatch
.Lmbyte2:
    moveq   #0,%d1
    move.b  (%a0)+,%d1
    cmp.w   #232,%d1
    beq.s   .Lzdone                  | end of data
    bhi.s   .Lm16
    addq.w  #8,%d1
    add.w   #16,%d1                 | + 24
    bra.s   .Lzmatch
.Lm16:
    moveq   #0,%d1
    move.b  (%a0)+,%d1
    moveq   #0,%d2
    move.b  (%a0)+,%d2
    lsl.w   #8,%d2
    or.w    %d2,%d1

| ----------------------------- the copy --------------------------
.Lzmatch:
    cmp.w   #MINWORD,%d1
    blo.s   .Lmbytes
    btst    #0,%d4                  | odd offset: the two parities never agree
    bne.s   .Lmbytes
    move.l  %a1,%d2
    btst    #0,%d2
    beq.s   .Lmaligned
    move.b  (%a2)+,(%a1)+           | one byte to put the destination on a word
    subq.w  #1,%d1
.Lmaligned:
    move.w  %d1,%d2                 | keep the odd bit for the tail
    lsr.w   #1,%d1
    subq.w  #1,%d1
    bmi.s   .Lmtail
.Lmwords:
    move.w  (%a2)+,(%a1)+
    dbra    %d1,.Lmwords
.Lmtail:
    btst    #0,%d2
    beq     .Ltoken
    move.b  (%a2)+,(%a1)+
    bra     .Ltoken

.Lmbytes:                       | d1 >= 1: remainder first, then fours
    move.w  %d1,%d2
    lsr.w   #2,%d1
    and.w   #3,%d2
    beq.s   .Lmb4
    subq.w  #1,%d2
.Lmbrem:
    move.b  (%a2)+,(%a1)+
    dbra    %d2,.Lmbrem
.Lmb4:
    subq.w  #1,%d1
    bmi     .Ltoken
.Lmbloop:
    move.b  (%a2)+,(%a1)+
    move.b  (%a2)+,(%a1)+
    move.b  (%a2)+,(%a1)+
    move.b  (%a2)+,(%a1)+
    dbra    %d1,.Lmbloop
    bra     .Ltoken

.Lzdone:
    move.l  %a1,%a0             | tigcc returns a POINTER in a0
    move.l  %a1,%d0
    movem.l (%sp)+,%d3-%d4/%a2
    rts

| LZSA1 raw-block decoder in 68000 asm. Format: Emmanuel Marty's LZSA1
| (BlockFormat_LZSA1.md, zlib/CC0), packed by his own `lzsa -f 1 -r`.
| Independent implementation from that description.
|
| unsigned char *lzsa1_asm(const unsigned char *src /* a0 */, unsigned char *dst /* a1 */);
| Returns the end of the output, in a0 AND d0 (tigcc reads a pointer from a0).
| d3 and a2 are callee-saved under GCC4TI; d2 is scratch.
|
| WHY IT SHOULD BEAT LZSA2 HERE: no nibble stream at all, one whole byte of
| token, and on the same 16160-byte FFT colour plane it needs 720 tokens where
| LZSA2 needs 1073 -- 22.4 output bytes a token against 15.1. Measured shape:
|   offsets   57 % one byte (high byte implied 0xFF), 43 % two, little-endian
|   literals  0: 26 %, 1: 11 %, 2: 9 %, ... extended 1 %   (mean 5.7 bytes)
|   matches   3: 19 %, 4: 16 %, 5: 9 %, ...                (mean 10.9 bytes)
|   offset parity  56 % even

    .section    .text.lzsa1_asm
    .even
    .globl  lzsa1_asm

    .set    MINWORD1, 12         | below this a match copies byte by byte: the
                                | parity guard costs more than it saves

lzsa1_asm:
    movem.l %d3/%a2,-(%sp)
    moveq   #0,%d0                  | the token stays a clean word

| ============================= TOKEN =============================
.L1token:
    move.b  (%a0)+,%d0              | O LLL MMMM

| ----------------------------- literals --------------------------
    move.w  %d0,%d1
    and.w   #0x70,%d1
    beq     .L1offset               | 26 %: none
    cmp.w   #0x70,%d1
    beq.s   .L1litext               | 7 or more
    lsr.w   #4,%d1                  | 1..6
    bra.s   .L1litcopy

.L1litext:
    moveq   #0,%d1
    move.b  (%a0)+,%d1
    cmp.w   #249,%d1
    blo.s   .L1lit7                 | 0-248: + 7
    bne.s   .L1lit256               | 250: 256 + next byte
    moveq   #0,%d1                  | 249: little-endian word
    move.b  (%a0)+,%d1
    moveq   #0,%d2
    move.b  (%a0)+,%d2
    lsl.w   #8,%d2
    or.w    %d2,%d1
    bra.s   .L1litcopy
.L1lit256:
    moveq   #0,%d1
    move.b  (%a0)+,%d1
    add.w   #256,%d1
    bra.s   .L1litcopy
.L1lit7:
    addq.w  #7,%d1

.L1litcopy:                         | d1 >= 1; always unrolled by four, which
    move.w  %d1,%d2                 | measured better than switching on length
    lsr.w   #2,%d1
    and.w   #3,%d2
    beq.s   .L1l4
    subq.w  #1,%d2
.L1lrem:
    move.b  (%a0)+,(%a1)+
    dbra    %d2,.L1lrem
.L1l4:
    subq.w  #1,%d1
    bmi.s   .L1offset
.L1lloop:
    move.b  (%a0)+,(%a1)+
    move.b  (%a0)+,(%a1)+
    move.b  (%a0)+,(%a1)+
    move.b  (%a0)+,(%a1)+
    dbra    %d1,.L1lloop

| ----------------------------- match offset ----------------------
.L1offset:
    moveq   #0,%d2
    move.b  (%a0)+,%d2              | low byte
    btst    #7,%d0
    bne.s   .L1off2
    or.w    #0xFF00,%d2             | 57 %: high byte implied
    bra.s   .L1offdone
.L1off2:
    moveq   #0,%d1
    move.b  (%a0)+,%d1              | high byte
    lsl.w   #8,%d1
    or.w    %d1,%d2
.L1offdone:
    move.w  %d2,%d3
    ext.l   %d3                     | the offset is negative
    lea     (%a1,%d3.l),%a2

| ----------------------------- match length ----------------------
    move.w  %d0,%d1
    and.w   #15,%d1
    cmp.w   #15,%d1
    beq.s   .L1mext
    addq.w  #3,%d1                  | minmatch
    bra.s   .L1copy

.L1mext:
    moveq   #0,%d1
    move.b  (%a0)+,%d1
    cmp.w   #238,%d1
    blo.s   .L1m18                  | 0-237: + 3 + 15
    bne.s   .L1m256                 | 239: 256 + next byte
    moveq   #0,%d1                  | 238: little-endian word, zero = end of data
    move.b  (%a0)+,%d1
    moveq   #0,%d2
    move.b  (%a0)+,%d2
    lsl.w   #8,%d2
    or.w    %d2,%d1
    beq     .L1done
    bra.s   .L1copy
.L1m256:
    moveq   #0,%d1
    move.b  (%a0)+,%d1
    add.w   #256,%d1
    bra.s   .L1copy
.L1m18:
    addq.w  #8,%d1
    add.w   #10,%d1

| ----------------------------- the copy --------------------------
.L1copy:
    cmp.w   #MINWORD1,%d1
    blo.s   .L1bytes
    btst    #0,%d3                  | odd offset: the parities never agree
    bne.s   .L1bytes
    move.l  %a1,%d2
    btst    #0,%d2
    beq.s   .L1aligned
    move.b  (%a2)+,(%a1)+           | one byte to put the destination on a word
    subq.w  #1,%d1
.L1aligned:
    move.w  %d1,%d2
    lsr.w   #1,%d1
    subq.w  #1,%d1
    bmi.s   .L1tail
.L1words:
    move.w  (%a2)+,(%a1)+
    dbra    %d1,.L1words
.L1tail:
    btst    #0,%d2
    beq     .L1token
    move.b  (%a2)+,(%a1)+
    bra     .L1token

.L1bytes:                           | d1 >= 3
    move.w  %d1,%d2
    lsr.w   #2,%d1
    and.w   #3,%d2
    beq.s   .L1b4
    subq.w  #1,%d2
.L1brem:
    move.b  (%a2)+,(%a1)+
    dbra    %d2,.L1brem
.L1b4:
    subq.w  #1,%d1
    bmi     .L1token
.L1bloop:
    move.b  (%a2)+,(%a1)+
    move.b  (%a2)+,(%a1)+
    move.b  (%a2)+,(%a1)+
    move.b  (%a2)+,(%a1)+
    dbra    %d1,.L1bloop
    bra     .L1token

.L1done:
    move.l  %a1,%a0                 | tigcc returns a POINTER in a0
    move.l  %a1,%d0
    movem.l (%sp)+,%d3/%a2
    rts
