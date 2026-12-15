// THE RAM RULE'S MODEL FOR THE PC CHECKS (check_fxpick.c, check_fxworst.c): surface_pick.inc's
// SurfPickRam read from the text fxpick.ram_text writes.
#include <stdio.h>

// the RAM rule's model, as fxpick.ram_text writes it (none: no rule)
static u8 ram_needs[256], ram_part[256], ram_spr[256];
static u16 ram_psize[256];
static SurfPickRam ram_m;
static unsigned ram_num(FILE *f) { unsigned x = 0; return fscanf(f, "%u", &x) == 1 ? x : 0; }
static const SurfPickRam *ram_read(const char *path)
{
    FILE *f;
    unsigned v[13], i, n;
    if (!path || !path[0] || !(f = fopen(path, "r"))) return 0;
    for (i = 0; i < 13; i++) if (fscanf(f, "%u", &v[i]) != 1) return 0;
    for (i = 0; i < SURF_COUNT; i++) ram_needs[i] = (u8)ram_num(f);
    for (i = 0; i < SURF_COUNT; i++) ram_part[i] = (u8)ram_num(f);
    for (i = 0; i < SURF_COUNT; i++) ram_spr[i] = (u8)ram_num(f);
    n = ram_num(f);
    for (i = 0; i < n && i < 256; i++) ram_psize[i] = (u16)ram_num(f);
    fclose(f);
    ram_m.avail = (u16)v[0]; ram_m.nw = (u16)v[1]; ram_m.surf = (u16)v[2]; ram_m.tile = (u16)v[3];
    ram_m.plane = (u16)v[4]; ram_m.ztab = (u16)v[5]; ram_m.zpts = (u16)v[6]; ram_m.lend = (u8)v[7];
    ram_m.p_spr = (u8)v[8]; ram_m.p_edge = (u8)v[9]; ram_m.p_near = (u8)v[10]; ram_m.p_zpts = (u8)v[11];
    ram_m.p_zone = (u8)v[12]; ram_m.needs = ram_needs; ram_m.part = ram_part; ram_m.spr = ram_spr;
    ram_m.psize = ram_psize;
    return &ram_m;
}
