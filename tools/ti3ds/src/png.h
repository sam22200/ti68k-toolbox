#ifndef TI3DS_PNG_H
#define TI3DS_PNG_H
#include <stddef.h>
#include <stdint.h>
/* pix: w*h*channels bytes (1 = grey, 3 = RGB); returns the PNG size, *out malloc'd */
size_t png_encode(const uint8_t *pix, int w, int h, int channels, uint8_t **out);
#endif
