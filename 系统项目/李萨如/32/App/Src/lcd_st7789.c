#include "lcd_st7789.h"
#include "main.h"
#include "font8x16.h"
#include <stdarg.h>
#include <stdio.h>

/*
 * The LCD module is a 16-bit 8080 parallel ST7789V module.  It is wired to
 * FSMC Bank1 / NE1:
 *
 *   D0..D15 -> FSMC_D0..D15
 *   RS      -> FSMC_A16 (PD11)
 *   CS      -> FSMC_NE1 (PD7)
 *   WR      -> FSMC_NWE (PD5)
 *   RD      -> FSMC_NOE (PD4)
 *
 * The base address is one 16-bit word below A16, so LCD_REG is A16=0 and
 * LCD_RAM is A16=1.
 */
typedef struct
{
    volatile uint16_t REG;
    volatile uint16_t RAM;
} LCD_TypeDef;

#define LCD_BASE   ((uint32_t)0x6001FFFEUL)
#define LCD        ((LCD_TypeDef *)LCD_BASE)

static void LCD_WriteCmd(uint8_t cmd)
{
    LCD->REG = cmd;
}

static void LCD_WriteData(uint16_t data)
{
    LCD->RAM = data;
}

static void LCD_CmdData(uint8_t cmd, const uint8_t *data, uint16_t len)
{
    uint16_t i;
    LCD_WriteCmd(cmd);
    for (i = 0; i < len; i++)
        LCD_WriteData(data[i]);
}

void LCD_Init(void)
{
    static const uint8_t porch[]    = {0x0C, 0x0C, 0x00, 0x33, 0x33};
    static const uint8_t pwr1[]     = {0xA4, 0xA1};
    static const uint8_t gamma_pos[]= {0xD0, 0x01, 0x08, 0x0F, 0x11, 0x2A,
                                       0x36, 0x55, 0x44, 0x3A, 0x0B, 0x06,
                                       0x11, 0x20};
    static const uint8_t gamma_neg[]= {0xD0, 0x02, 0x07, 0x0A, 0x0B, 0x18,
                                       0x34, 0x43, 0x4A, 0x2B, 0x1B, 0x1C,
                                       0x22, 0x1F};

    /* Hardware reset, then the same register order as the known-good
       D:\FPGA_32_\TEXT_32 project. */
    HAL_GPIO_WritePin(LCD_RST_GPIO_Port, LCD_RST_Pin, GPIO_PIN_RESET);
    HAL_Delay(20);
    HAL_GPIO_WritePin(LCD_RST_GPIO_Port, LCD_RST_Pin, GPIO_PIN_SET);
    HAL_Delay(120);

    LCD_WriteCmd(0x11);                 /* SLPOUT */
    HAL_Delay(120);

    LCD_WriteCmd(0x36); LCD_WriteData(0x00);
    LCD_WriteCmd(0x3A); LCD_WriteData(0x05);   /* 16-bit RGB565 */

    LCD_CmdData(0xB2, porch, sizeof(porch));
    LCD_WriteCmd(0xB7); LCD_WriteData(0x35);
    LCD_WriteCmd(0xBB); LCD_WriteData(0x28);
    LCD_WriteCmd(0xC0); LCD_WriteData(0x2C);
    LCD_WriteCmd(0xC2); LCD_WriteData(0x01);
    LCD_WriteCmd(0xC3); LCD_WriteData(0x0B);
    LCD_WriteCmd(0xC4); LCD_WriteData(0x20);
    LCD_WriteCmd(0xC6); LCD_WriteData(0x0F);
    LCD_CmdData(0xD0, pwr1, sizeof(pwr1));
    LCD_CmdData(0xE0, gamma_pos, sizeof(gamma_pos));
    LCD_CmdData(0xE1, gamma_neg, sizeof(gamma_neg));

    LCD_WriteCmd(0x29);                 /* display on */
    LCD_WriteCmd(0x2C);                 /* GRAM write */
    LCD_WriteCmd(0x36); LCD_WriteData(0x60);   /* MX+MV = landscape 320x240 */
    HAL_Delay(20);

    LCD_Clear(LCD_BLACK);
}

void LCD_SetWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    LCD_WriteCmd(0x2A);
    LCD_WriteData(x0 >> 8); LCD_WriteData(x0 & 0xFF);
    LCD_WriteData(x1 >> 8); LCD_WriteData(x1 & 0xFF);

    LCD_WriteCmd(0x2B);
    LCD_WriteData(y0 >> 8); LCD_WriteData(y0 & 0xFF);
    LCD_WriteData(y1 >> 8); LCD_WriteData(y1 & 0xFF);

    LCD_WriteCmd(0x2C);
}

void LCD_Clear(uint16_t color)
{
    LCD_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, color);
}

void LCD_FillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    uint32_t n;

    if ((x >= LCD_WIDTH) || (y >= LCD_HEIGHT) || (w == 0) || (h == 0))
        return;
    if ((x + w) > LCD_WIDTH)  w = LCD_WIDTH - x;
    if ((y + h) > LCD_HEIGHT) h = LCD_HEIGHT - y;

    LCD_SetWindow(x, y, x + w - 1, y + h - 1);
    n = (uint32_t)w * h;
    while (n--)
        LCD_WriteData(color);
}

void LCD_DrawPixel(uint16_t x, uint16_t y, uint16_t color)
{
    if ((x >= LCD_WIDTH) || (y >= LCD_HEIGHT))
        return;
    LCD_SetWindow(x, y, x, y);
    LCD_WriteData(color);
}

void LCD_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color)
{
    int16_t dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int16_t dy = (y1 > y0) ? (y1 - y0) : (y0 - y1);
    int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t sy = (y0 < y1) ? 1 : -1;
    int16_t err = dx - dy;

    while (1)
    {
        LCD_DrawPixel((uint16_t)x0, (uint16_t)y0, color);
        if ((x0 == x1) && (y0 == y1))
            break;
        if ((err << 1) > -dy)
        {
            err -= dy;
            x0 += sx;
        }
        if ((err << 1) < dx)
        {
            err += dx;
            y0 += sy;
        }
    }
}

void LCD_DrawRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    LCD_DrawLine(x, y, x + w - 1, y, color);
    LCD_DrawLine(x, y + h - 1, x + w - 1, y + h - 1, color);
    LCD_DrawLine(x, y, x, y + h - 1, color);
    LCD_DrawLine(x + w - 1, y, x + w - 1, y + h - 1, color);
}

void LCD_DrawChar(uint16_t x, uint16_t y, char ch, uint16_t fg, uint16_t bg, uint8_t scale)
{
    uint8_t idx, row, col, sx, sy;
    uint16_t color;

    if (scale == 0) scale = 1;
    if ((ch < 32) || (ch > 126)) ch = '?';
    idx = (uint8_t)(ch - 32);

    if ((x + 8 * scale > LCD_WIDTH) || (y + 16 * scale > LCD_HEIGHT))
        return;

    LCD_SetWindow(x, y, x + 8 * scale - 1, y + 16 * scale - 1);

    for (row = 0; row < 16; row++)
    {
        uint8_t bits = g_font8x16[idx][row];
        for (col = 0; col < 8; col++)
        {
            color = (bits & (0x80 >> col)) ? fg : bg;
            for (sy = 0; sy < scale; sy++)
                for (sx = 0; sx < scale; sx++)
                    LCD_WriteData(color);
        }
    }
}

void LCD_DrawString(uint16_t x, uint16_t y, const char *str,
                    uint16_t fg, uint16_t bg, uint8_t scale)
{
    if (scale == 0) scale = 1;
    while (*str)
    {
        LCD_DrawChar(x, y, *str, fg, bg, scale);
        x += 8 * scale;
        str++;
    }
}

void LCD_Printf(uint16_t x, uint16_t y, uint16_t fg, uint16_t bg,
                uint8_t scale, const char *fmt, ...)
{
    char buf[48];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    LCD_DrawString(x, y, buf, fg, bg, scale);
}
