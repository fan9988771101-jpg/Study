#include "ui.h"
#include "lcd_st7789.h"
#include <stdio.h>
#include <string.h>

#include "ui_sin_tab.h"

#define PLOT_X0   4
#define PLOT_Y0   30
#define PLOT_W    192
#define PLOT_H    192
#define PLOT_CX   (PLOT_X0 + PLOT_W / 2)
#define PLOT_CY   (PLOT_Y0 + PLOT_H / 2)
#define PLOT_R    86

#define PANEL_X   202
#define PANEL_Y   30
#define PANEL_W   116
#define PANEL_H   192
#define VALUE_X   248

static int16_t sin_q15(uint16_t phase)
{
    return ui_sin_tab[(phase >> 8) & 0xFFu];
}

static void draw_grid(void)
{
    uint8_t i;
    uint16_t x, y;

    LCD_FillRect(PLOT_X0, PLOT_Y0, PLOT_W, PLOT_H, LCD_BLACK);

    for (i = 0; i <= 8; i++)
    {
        x = (uint16_t)(PLOT_X0 + i * 24);
        y = (uint16_t)(PLOT_Y0 + i * 24);
        LCD_DrawLine(x, PLOT_Y0, x, PLOT_Y0 + PLOT_H, (i == 4) ? LCD_GRID_MAJOR : LCD_GRID);
        LCD_DrawLine(PLOT_X0, y, PLOT_X0 + PLOT_W, y, (i == 4) ? LCD_GRID_MAJOR : LCD_GRID);
    }

    LCD_DrawRect(PLOT_X0 - 1, PLOT_Y0 - 1, PLOT_W + 2, PLOT_H + 2, LCD_GREY);
}

static void draw_trace(uint8_t mode)
{
    uint16_t phase = 0;
    int16_t s, sy;
    int16_t x, y, px = 0, py = 0;
    uint16_t i;
    uint8_t first = 1;

    for (i = 0; i < 256; i++)
    {
        s  = sin_q15(phase);
        if (mode == 1)
            sy = sin_q15((uint16_t)(phase + 0x4000u));   /* cos */
        else if (mode == 2)
            sy = sin_q15((uint16_t)(phase * 2u));        /* sin(2t) */
        else
            sy = s;                                      /* diagonal */

        x = (int16_t)(PLOT_CX + ((int32_t)s * PLOT_R >> 15));
        y = (int16_t)(PLOT_CY - ((int32_t)sy * PLOT_R >> 15));

        if (!first)
            LCD_DrawLine(px, py, x, y, LCD_TRACE);
        else
            first = 0;

        px = x;
        py = y;
        phase = (uint16_t)(phase + 256u);
    }
}

static void value_text(uint16_t y, const char *label)
{
    LCD_FillRect(PANEL_X, y, PANEL_W, 18, LCD_PANEL);
    LCD_DrawString(PANEL_X + 2, y + 1, label, LCD_GREY, LCD_PANEL, 1);
}

static void draw_value(uint16_t y, const char *text, uint16_t color)
{
    LCD_FillRect(VALUE_X, y, 68, 18, LCD_PANEL);
    LCD_DrawString(VALUE_X, y + 1, text, color, LCD_PANEL, 1);
}

void UI_Init(void)
{
    LCD_Clear(LCD_PANEL);

    LCD_FillRect(0, 0, LCD_WIDTH, 24, LCD_NAVY);
    LCD_DrawString(6, 4, "F-LISSAJOUS DISPLAY", LCD_WHITE, LCD_NAVY, 1);
    LCD_DrawString(256, 4, "REQ 1-4", LCD_CYAN, LCD_NAVY, 1);

    draw_grid();

    LCD_FillRect(0, 224, LCD_WIDTH, 16, LCD_NAVY);
    LCD_DrawString(4, 224, "K21:DIAG K22:CIRC K23:INF K24:AMP",
                   LCD_CYAN, LCD_NAVY, 1);

    value_text(32,  "MODE");
    value_text(54,  "FREQ");
    value_text(76,  "AMP");
    value_text(98,  "TGT");
    value_text(120, "LOCK");
    value_text(142, "SIG");
    value_text(164, "CAL");
    value_text(186, "ERR");
}

void UI_Update(const UI_State_t *st)
{
    char buf[24];
    const char *mode_str;
    uint16_t color;

    if (!st)
        return;

    /* Static grid is cheap to redraw and removes the previous trace. */
    draw_grid();
    draw_trace(st->mode);

    switch (st->mode)
    {
        case 0:  mode_str = st->bypass ? "DIAG-B" : "DIAG"; break;
        case 1:  mode_str = "CIRC"; break;
        case 2:  mode_str = "INF";  break;
        default: mode_str = "?";    break;
    }

    draw_value(32, mode_str, (st->mode == 0) ? LCD_GREY : LCD_CYAN);

    if (st->freq_hz >= 1000u)
        snprintf(buf, sizeof(buf), "%lu.%luk",
                 (unsigned long)(st->freq_hz / 1000u),
                 (unsigned long)((st->freq_hz % 1000u) / 100u));
    else
        snprintf(buf, sizeof(buf), "%luHz", (unsigned long)st->freq_hz);
    draw_value(54, buf, LCD_WHITE);

    snprintf(buf, sizeof(buf), "%u.%02uV",
             (unsigned)(st->amp_mv / 1000u),
             (unsigned)((st->amp_mv % 1000u) / 10u));
    draw_value(76, buf, LCD_WHITE);

    if (st->target_pp_mv == 0)
        strcpy(buf, "TRACK");
    else
        snprintf(buf, sizeof(buf), "%u.%uV",
                 (unsigned)(st->target_pp_mv / 1000u),
                 (unsigned)((st->target_pp_mv % 1000u) / 100u));
    draw_value(98, buf, LCD_YELLOW);

    draw_value(120, st->locked ? "YES" : "NO",
               st->locked ? LCD_GREEN : LCD_RED);
    draw_value(142, st->signal ? "OK" : "LOST",
               st->signal ? LCD_GREEN : LCD_RED);

    snprintf(buf, sizeof(buf), "D%u", (unsigned)st->phase_delay);
    draw_value(164, buf, LCD_GREY);

    color = (st->errors == 0) ? LCD_GREEN : LCD_ORANGE;
    snprintf(buf, sizeof(buf), "%u", (unsigned)st->errors);
    draw_value(186, buf, color);
}
