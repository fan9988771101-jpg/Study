#ifndef __LCD_ST7789_H
#define __LCD_ST7789_H

#include <stdint.h>

#define LCD_WIDTH   320
#define LCD_HEIGHT  240

/* RGB565 colours */
#define LCD_BLACK       0x0000
#define LCD_WHITE       0xFFFF
#define LCD_RED         0xF800
#define LCD_GREEN       0x07E0
#define LCD_BLUE        0x001F
#define LCD_CYAN        0x07FF
#define LCD_MAGENTA     0xF81F
#define LCD_YELLOW      0xFFE0
#define LCD_ORANGE      0xFD20
#define LCD_GREY        0x8410
#define LCD_DARKGREY    0x4208
#define LCD_NAVY        0x000F
#define LCD_DARKGREEN   0x03E0
#define LCD_DARKBLUE    0x0010
#define LCD_PANEL       0x0861
#define LCD_TRACE       0xFFE0
#define LCD_GRID        0x0320
#define LCD_GRID_MAJOR  0x05E0
#define LCD_TEXT        0xEF7D

void LCD_Init(void);
void LCD_Clear(uint16_t color);
void LCD_SetWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
void LCD_FillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);
void LCD_DrawPixel(uint16_t x, uint16_t y, uint16_t color);
void LCD_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color);
void LCD_DrawRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);
void LCD_DrawChar(uint16_t x, uint16_t y, char ch, uint16_t fg, uint16_t bg, uint8_t scale);
void LCD_DrawString(uint16_t x, uint16_t y, const char *str,
                    uint16_t fg, uint16_t bg, uint8_t scale);
void LCD_Printf(uint16_t x, uint16_t y, uint16_t fg, uint16_t bg,
                uint8_t scale, const char *fmt, ...);

#endif
