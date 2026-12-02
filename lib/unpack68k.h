// Shared 68000 asm decompressors (lib/unpack68k.s): link the .s with the program,
//   ti-cc -o name main.c ../../lib/unpack68k.s
// Both return the end of the output. The output buffer must hold the whole raw data (the packer
// prints its length); ZX0 streams come from lib/zx0pack.py.
// Measured on 20 KB of game graphics: ZX0 42-73 cycles per output byte, LZ4 19-26.
// A 16160-byte FFT colour plane decodes slower than that: ZX0 61.2, LZ4 28.6 (ti-cycles,
// 2026-12-01). Treat those ranges as floors and measure your own stream; the raw copy the
// decode would replace costs 6.0. LZ4W, which counts everything in words, decodes the same
// plane at 16.8 -- 1.7x faster than LZ4 and under three times a raw copy; packer:
// lib/lz4wpack.py. Emmanuel Marty's two formats (packed by his own `lzsa -f 1 -r` and
// `-f 2 -r`) fill the gap between them, measured on that plane / on a 7439-byte FFT effect
// image: LZSA2 38.8 / 54.6 at 40.7 % / 48.2 %, LZSA1 28.3 / 40.8 at 43.3 % / 55.2 %.
// All five are on the speed-versus-size frontier except LZ4, which LZSA1 beats on both.
// Pick by measuring YOUR stream: the five ratios spread much more on sprite data than on
// a flat picture. Details: ti68k-performance.md.
#ifndef UNPACK68K_H
#define UNPACK68K_H
unsigned char *zx0_asm(const unsigned char *s asm("%a0"), unsigned char *d asm("%a1")) __attribute__((__regparm__(2)));
unsigned char *lz4_asm(const unsigned char *s asm("%a0"), unsigned short slen asm("%d0"),
                       unsigned char *d asm("%a1")) __attribute__((__regparm__(3)));
unsigned char *lz4w_asm(const unsigned char *s asm("%a0"), unsigned char *d asm("%a1")) __attribute__((__regparm__(2)));
unsigned char *lzsa2_asm(const unsigned char *s asm("%a0"), unsigned char *d asm("%a1")) __attribute__((__regparm__(2)));
unsigned char *lzsa1_asm(const unsigned char *s asm("%a0"), unsigned char *d asm("%a1")) __attribute__((__regparm__(2)));
#endif
