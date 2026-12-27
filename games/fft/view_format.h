#ifndef FFT_VIEW_FORMAT_H
#define FFT_VIEW_FORMAT_H
#include "core_limits.h"
// R4 stores320-pixel scenes with40-byte rows; R5 stores352px/44-byte rows.
// Both retain the same eight-byte header: two raw color planes,
// an optional one-plane width mask, then a ZX0 ragged-depth stream.
// Return the row count. Byte reads also accept unaligned/truncated test inputs.
static u16 core_view_raw_rows(const u8 *p,u16 size,u16 max_rows)
{
    u16 colors,mask,depth,rows,stride;
    if(!p||size<9||p[0]!='R'||(p[1]!='4'&&p[1]!='5'))return 0;
    colors=(u16)((u16)p[2]<<8|p[3]);mask=(u16)((u16)p[4]<<8|p[5]);
    stride=p[1]=='5'?88U:80U;
    depth=(u16)((u16)p[6]<<8|p[7]);rows=colors/stride;
    if(!rows||rows>max_rows||colors>FFT_CORE_SCENE_MAX||colors%stride||(mask&&mask!=(colors>>1))||
       depth<4U*rows||depth>FFT_CORE_DEPTH_MAX||(depth&3)||
       (u32)8+colors+mask>=size)return 0;
    return rows;
}
// R6/R7 and RC/RD band the colour planes (tools/band_views.py). The tag carries BOTH the
// codec and the row width, because a build decodes one codec and reads one
// stride: R6/R7 = ZX0 narrow/wide, RC/RD = LZSA1 by columns narrow/wide, depth included
// (R8-RB, LZSA1 by rows, are refused: band_views.py converts them). Word 1 stays the
// RAW colour length, so the row count is read the same way, and word 4 gives the
// packed section so the mask and depth are still found by walking the header.
// `codec` is '6' for ZX0, 'C' for LZSA1; the wide tag is that plus one. RC/RD come in bands
// of 32 rows only (word 5): the engine's one buffer holds that and its index counts on it.
// Word 2, a raw view's width mask, is here the offset of VIEW_HEAD rows of 40 bytes, light then
// dark, raw: the scenery just above the window, picture only (no depth, no reach). 0: none.
static u16 core_view_banded_rows(const u8 *p,u16 size,u16 max_rows,u8 codec)
{
    u16 colors,mask,depth,rows,stride,packed;
    if(!p||size<13||p[0]!='R'||(p[1]!=codec&&p[1]!=(u8)(codec+1)))return 0;
    colors=(u16)((u16)p[2]<<8|p[3]);mask=(u16)((u16)p[4]<<8|p[5]);
    stride=p[1]==(u8)(codec+1)?88U:80U;
    depth=(u16)((u16)p[6]<<8|p[7]);rows=colors/stride;
    packed=(u16)((u16)p[8]<<8|p[9]);
    if(!rows||rows>max_rows||colors>FFT_CORE_SCENE_MAX||colors%stride||
       (mask&&((mask&1)||stride!=80||(u32)mask+80U*VIEW_HEAD>size))||
       depth<4U*rows||depth>FFT_CORE_DEPTH_MAX||(depth&3)||!packed||
       (u32)10+packed>=size||(codec=='C'&&(p[10]||p[11]!=32)))return 0;
    return rows;
}
// What THIS build can actually read: a view packed for the other codec, or a raw
// one under a banded engine, is rejected rather than decoded as noise.
static u16 core_view_rows(const u8 *p,u16 size,u16 max_rows)
{
#if defined(FFT_BANDED_VIEWS) && defined(FFT_BAND_LZSA1)
    return core_view_banded_rows(p,size,max_rows,'C');
#elif defined(FFT_BANDED_VIEWS)
    return core_view_banded_rows(p,size,max_rows,'6');
#else
    return core_view_raw_rows(p,size,max_rows);
#endif
}
#endif
