/* ti3ds: what the CPU did with its time, and the MC68000 datasheet where TiEmu's counts lie.
 *
 * TiEmu's UAE core charges MOVEM 8-14 cycles whatever the register count and a register
 * shift 4 cycles whatever the bit count, so ExtGraph, sprite and asm code runs up to 7x
 * faster than on the calculator (CLAUDE.md, performance KB section 1). With `ti3ds_datasheet` on,
 * patches/0005 takes those two families from here instead -- the same timings ti-cycles
 * (Musashi) uses and test/cyctest.c verifies -- and the emulated calculator runs at the
 * speed of the real one. Off by default: a run then stays equal to TiEmu's and the 3DS's,
 * which is what replays and shared states rely on.
 *
 * `ti3ds_stopped_cycles` counts the cycles the CPU spent stopped (AMS's and the games'
 * `idle`/STOP until the next interrupt): busy = emulated - stopped is the real load. */
#include "cycles.h"

int ti3ds_datasheet;
unsigned long long ti3ds_stopped_cycles;
void (*ti3ds_profile_hook)(unsigned pc, unsigned cycles);  /* set while profiling (profile.c) */

static unsigned ones16(unsigned v)
{
    unsigned n = 0;
    for (v &= 0xFFFF; v; v &= v - 1) n++;
    return n;
}

/* The datasheet count of `opcode` (its extension word `next`, D0-D7 in `d`, read before it
   runs), or 0 to keep TiEmu's own. */
unsigned ti3ds_cycles(unsigned opcode, unsigned next, const unsigned int *d)
{
    /* MOVEM: 0100 1D00 1S mmm rrr (D = memory to registers, S = long) */
    if ((opcode & 0xFB80) == 0x4880) {
        unsigned mode = (opcode >> 3) & 7, reg = opcode & 7, base = 0;
        unsigned per = (opcode & 0x40) ? 8 : 4;
        if (mode < 2) return 0;                         /* EXT.W / EXT.L share the pattern */
        if (opcode & 0x400) {                           /* memory -> registers */
            switch (mode) {
            case 2: case 3: base = 12; break;           /* (An), (An)+ */
            case 5: base = 16; break;                   /* d16(An) */
            case 6: base = 18; break;                   /* d8(An,Xn) */
            case 7: base = reg == 0 ? 16 : reg == 1 ? 20 : reg == 2 ? 16 : reg == 3 ? 18 : 0; break;
            default: return 0;
            }
        } else {                                        /* registers -> memory */
            switch (mode) {
            case 2: case 4: base = 8; break;            /* (An), -(An) */
            case 5: base = 12; break;
            case 6: base = 14; break;
            case 7: base = reg == 0 ? 12 : reg == 1 ? 16 : 0; break;
            default: return 0;
            }
        }
        return base ? base + per * ones16(next) : 0;
    }
    /* ASd/LSd/ROXd/ROd on a data register: 1110 ccc d ss i tt rrr, ss != 11 */
    if ((opcode & 0xF000) == 0xE000 && (opcode & 0xC0) != 0xC0) {
        unsigned c = (opcode >> 9) & 7;
        unsigned n = (opcode & 0x20) ? (d[c] & 63) : (c ? c : 8);
        return ((opcode & 0xC0) == 0x80 ? 8 : 6) + 2 * n;
    }
    return 0;
}
