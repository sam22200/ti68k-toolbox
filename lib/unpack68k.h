// Shared 68000 asm decompressors (lib/unpack68k.s): link the .s with the program,
//   ti-cc -o name main.c ../../lib/unpack68k.s
// Both return the end of the output. The output buffer must hold the whole raw data (the packer
// prints its length); ZX0 streams come from lib/zx0pack.py.
// Measured (ti-cycles, cycles per output byte, on a 16160-byte FFT colour plane / a 7439-byte FFT
// effect image): ZX0 61.2 at the best ratio; Emmanuel Marty's formats (packed by his own
// `lzsa -f 1 -r` and `-f 2 -r`) LZSA2 38.8 / 54.6 at 40.7 % / 48.2 %, LZSA1 28.3 / 40.8 at
// 43.3 % / 55.2 %; a raw copy 6.0. LZ4 and LZ4W were removed 2026-12-14: unused, and LZSA1
// beats LZ4 on both speed and size. Pick by measuring YOUR stream. Details: ti68k-performance.md.
#ifndef UNPACK68K_H
#define UNPACK68K_H
unsigned char *zx0_asm(const unsigned char *s asm("%a0"), unsigned char *d asm("%a1")) __attribute__((__regparm__(2)));
unsigned char *lzsa2_asm(const unsigned char *s asm("%a0"), unsigned char *d asm("%a1")) __attribute__((__regparm__(2)));
unsigned char *lzsa1_asm(const unsigned char *s asm("%a0"), unsigned char *d asm("%a1")) __attribute__((__regparm__(2)));
#endif
