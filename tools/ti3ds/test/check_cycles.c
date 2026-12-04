/* src/cycles.c against the MC68000 user's manual (8.1-8.4): the instructions TiEmu miscounts. */
#include <stdio.h>
#include "../src/cycles.h"

static int failures;
static void want(const char *what, unsigned op, unsigned next, unsigned d1, unsigned expect)
{
    unsigned d[8] = { 0, d1, 0, 0, 0, 0, 0, 0 };
    unsigned got = ti3ds_cycles(op, next, d);
    if (got != expect) { failures++; printf("FAIL %-34s %u, want %u\n", what, got, expect); }
}

int main(void)
{
    /* MOVEM, memory to registers: 12+4n / 12+8n from (An)+, 16+.. from d16(An), 20+.. abs.L */
    want("movem.l (a0)+,d0-d7/a2-a6 (13)", 0x4CD8, 0x7CFF, 0, 12 + 8 * 13);   /* the grayscale copy */
    want("movem.w (a0),d0-d3", 0x4C90, 0x000F, 0, 12 + 4 * 4);
    want("movem.l 8(a6),d3-d4", 0x4CEE, 0x0018, 0, 16 + 8 * 2);
    want("movem.l abs.l,d0", 0x4CF9, 0x0001, 0, 20 + 8);
    /* registers to memory: 8+4n / 8+8n to -(An), 12+.. to d16(An) */
    want("movem.l d3-d7/a2-a6,-(sp) (10)", 0x48E7, 0x1F3E, 0, 8 + 8 * 10);
    want("movem.w d0-d1,4(a0)", 0x48A8, 0x0003, 0, 12 + 4 * 2);
    want("ext.w d0 (same pattern, mode 0)", 0x4880, 0, 0, 0);
    want("ext.l d0", 0x48C0, 0, 0, 0);
    /* shifts and rotates on a data register: 6+2n byte/word, 8+2n long */
    want("lsl.w #8,d0", 0xE148, 0, 0, 6 + 2 * 8);
    want("lsl.l #1,d0", 0xE388, 0, 0, 8 + 2 * 1);
    want("asr.b #3,d2", 0xE602, 0, 0, 6 + 2 * 3);
    want("lsr.l d1,d0 (d1 = 12)", 0xE2A8, 0, 12, 8 + 2 * 12);
    want("rol.w d1,d0 (d1 = 70: mod 64)", 0xE378, 0, 70, 6 + 2 * 6);
    want("lsl.w (a0) (memory: TiEmu's)", 0xE3D0, 0, 0, 0);
    want("move.l d0,d1 (not ours)", 0x2200, 0, 0, 0);
    printf("cycles failures %d\n", failures);
    return failures != 0;
}
