#ifndef __FONT8X16_H
#define __FONT8X16_H

#include <stdint.h>

/* ASCII 32..126, each glyph 8 columns x 16 rows, row-major, MSB = left. */
extern const uint8_t g_font8x16[95][16];

#endif
