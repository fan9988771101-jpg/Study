#include "app.h"
#include "main.h"
#include "lcd_st7789.h"
#include "keys.h"
#include "fpga_client.h"
#include "ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

/* Stock Lingzhi board has no analog bypass relay on FPGA pin 67.
   Keep this 0 for the initial test (K21 = digital 0-degree path).
   Set to 1 after the relay board is wired to FPGA pin 67. */
#define HAS_BYPASS_RELAY   0

extern volatile uint8_t g_fpga_drdy;

static FPGA_Telemetry_t s_tel;
static uint8_t  s_mode;
static uint8_t  s_bypass;
static uint16_t s_target_pp;
static uint16_t s_amp_trim;
static uint16_t s_gain_trim;
static uint8_t  s_phase_delay;
static int32_t  s_phase_trim;
static uint16_t s_comm_err;

static uint32_t s_last_key;
static uint32_t s_last_tel;
static uint32_t s_last_ui;
static uint32_t s_last_led;

static char     s_cli_buf[64];
static uint8_t  s_cli_len;

static void cli_puts(const char *s)
{
    HAL_UART_Transmit(&huart1, (uint8_t *)s, (uint16_t)strlen(s), 100);
}

static void cli_printf(const char *fmt, ...)
{
    char buf[120];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    cli_puts(buf);
}

static void app_apply_mode(void)
{
    (void)FPGA_SetMode((FPGA_Mode_t)s_mode);
    (void)FPGA_SetBypass(s_bypass ? 1u : 0u);
}

static void app_read_telemetry(void)
{
    if (!FPGA_ReadTelemetry(&s_tel))
    {
        s_tel.online = 0;
        if (s_comm_err != 0xFFFFu)
            s_comm_err++;
    }
}

static void app_ui_refresh(void)
{
    UI_State_t st;
    /* Do not show a noise frequency when the ADC has no valid signal. */
    st.freq_hz      = (s_tel.online && s_tel.signal) ? s_tel.freq_hz : 0;
    st.amp_mv       = (s_tel.online && s_tel.signal) ? s_tel.amp_mv : 0;
    st.target_pp_mv = s_target_pp;
    st.mode         = s_mode;
    st.locked       = s_tel.locked;
    st.signal       = s_tel.signal;
    st.bypass       = (s_mode == 0) && s_bypass;
    st.online       = s_tel.online;
    st.phase_delay  = s_phase_delay;
    st.errors       = s_comm_err;
    UI_Update(&st);
}

static void app_set_mode(uint8_t mode, uint8_t bypass)
{
    s_mode   = mode;
    s_bypass = bypass ? 1u : 0u;
    app_apply_mode();
    cli_printf("MODE=%u BYPASS=%u\r\n", s_mode, s_bypass);
}

static void app_cycle_amp(void)
{
    switch (s_target_pp)
    {
        case 0:    s_target_pp = 1000; break;
        case 1000: s_target_pp = 2000; break;
        case 2000: s_target_pp = 3000; break;
        case 3000: s_target_pp = 4000; break;
        default:   s_target_pp = 0;    break;
    }
    (void)FPGA_SetTargetPP(s_target_pp);
    cli_printf("TARGET=%umVpp\r\n", s_target_pp);
}

static void app_print_status(void)
{
    cli_printf("------------------------------\r\n");
    cli_printf("online=%u mode=%u bypass=%u locked=%u signal=%u\r\n",
               s_tel.online, s_mode, s_bypass, s_tel.locked, s_tel.signal);
    cli_printf("freq=%lu Hz  amp=%u mVpp  target=%u mVpp\r\n",
               (unsigned long)s_tel.freq_hz, s_tel.amp_mv, s_target_pp);
    cli_printf("phase_inc=%08lX phase_trim=%ld delay=%u\r\n",
               (unsigned long)s_tel.phase_inc, (long)s_phase_trim, s_phase_delay);
    cli_printf("gain_trim=%u amp_trim=%u err=%u\r\n",
               s_gain_trim, s_amp_trim, s_comm_err);
    cli_printf("------------------------------\r\n");
}

static void app_cli_help(void)
{
    cli_puts("M0 diag  M1 circle  M2 infinity\r\n");
    cli_puts("A0 track A2/A4/A6/A8 fixed div\r\n");
    cli_puts("T<mv> target pp   B0/B1 bypass relay\r\n");
    cli_puts("P<deg> phase trim D<clk> pipeline delay\r\n");
    cli_puts("G<0..8191> gain trim  I<0..8191> amp trim\r\n");
    cli_puts("R status  ? help\r\n");
}

static void app_cli_exec(char *line)
{
    long v;

    if (line[0] == '\0')
        return;

    switch (line[0])
    {
        case 'M':
        case 'm':
            v = strtol(&line[1], NULL, 10);
            if ((v >= 0) && (v <= 2))
                app_set_mode((uint8_t)v, (v == 0 && HAS_BYPASS_RELAY) ? 1u : 0u);
            break;

        case 'A':
        case 'a':
            v = strtol(&line[1], NULL, 10);
            if (v == 0)       s_target_pp = 0;
            else if (v == 2)  s_target_pp = 1000;
            else if (v == 4)  s_target_pp = 2000;
            else if (v == 6)  s_target_pp = 3000;
            else if (v == 8)  s_target_pp = 4000;
            (void)FPGA_SetTargetPP(s_target_pp);
            cli_printf("TARGET=%umVpp\r\n", s_target_pp);
            break;

        case 'T':
        case 't':
            v = strtol(&line[1], NULL, 10);
            if ((v >= 0) && (v <= 5000))
            {
                s_target_pp = (uint16_t)v;
                (void)FPGA_SetTargetPP(s_target_pp);
                cli_printf("TARGET=%umVpp\r\n", s_target_pp);
            }
            break;

        case 'B':
        case 'b':
            v = strtol(&line[1], NULL, 10);
            s_bypass = (v != 0) ? 1u : 0u;
            (void)FPGA_SetBypass(s_bypass);
            cli_printf("BYPASS=%u\r\n", s_bypass);
            break;

        case 'P':
        case 'p':
            v = strtol(&line[1], NULL, 10);
            if ((v >= -360) && (v <= 360))
            {
                s_phase_trim = (int32_t)((int64_t)v * 11930465LL);
                (void)FPGA_SetPhaseTrim(s_phase_trim);
                cli_printf("PHASE_TRIM=%ld (%ld deg)\r\n", (long)s_phase_trim, v);
            }
            break;

        case 'D':
        case 'd':
            v = strtol(&line[1], NULL, 10);
            if ((v >= 0) && (v <= 63))
            {
                s_phase_delay = (uint8_t)v;
                (void)FPGA_SetPhaseDelay(s_phase_delay);
                cli_printf("PHASE_DELAY=%u\r\n", s_phase_delay);
            }
            break;

        case 'G':
        case 'g':
            v = strtol(&line[1], NULL, 10);
            if ((v >= 0) && (v <= 8191))
            {
                s_gain_trim = (uint16_t)v;
                (void)FPGA_SetGainTrim(s_gain_trim);
                cli_printf("GAIN_TRIM=%u\r\n", s_gain_trim);
            }
            break;

        case 'I':
        case 'i':
            v = strtol(&line[1], NULL, 10);
            if ((v >= 0) && (v <= 8191))
            {
                s_amp_trim = (uint16_t)v;
                (void)FPGA_SetAmpTrim(s_amp_trim);
                cli_printf("AMP_TRIM=%u\r\n", s_amp_trim);
            }
            break;

        case 'R':
        case 'r':
            app_print_status();
            break;

        case '?':
            app_cli_help();
            break;

        default:
            cli_puts("?\r\n");
            break;
    }
}

static void app_cli_poll(void)
{
    uint8_t ch;

    while (HAL_UART_Receive(&huart1, &ch, 1, 0) == HAL_OK)
    {
        if ((ch == '\r') || (ch == '\n'))
        {
            s_cli_buf[s_cli_len] = '\0';
            app_cli_exec(s_cli_buf);
            s_cli_len = 0;
            cli_puts("> ");
        }
        else if ((ch == 8) || (ch == 127))
        {
            if (s_cli_len > 0)
                s_cli_len--;
        }
        else if (s_cli_len < (sizeof(s_cli_buf) - 1))
        {
            s_cli_buf[s_cli_len++] = (char)ch;
        }
    }
}

void App_Init(void)
{
    uint32_t id = 0;

    LCD_Init();
    LCD_BL_ON();
    Keys_Init();

    FPGA_Init();
    if (!FPGA_ReadID(&id) || (id != FPGA_ID_VALUE))
        s_comm_err++;

    s_mode        = FPGA_MODE_CIRCLE;
    s_bypass      = 0;
    s_target_pp   = 0;
    s_amp_trim    = 4096;
    s_gain_trim   = 4096;
    s_phase_delay = 20;
    s_phase_trim  = 0;
    s_comm_err    = 0;

    (void)FPGA_SetMode((FPGA_Mode_t)s_mode);
    (void)FPGA_SetTargetPP(s_target_pp);
    (void)FPGA_SetAmpTrim(s_amp_trim);
    (void)FPGA_SetGainTrim(s_gain_trim);
    (void)FPGA_SetPhaseDelay(s_phase_delay);
    (void)FPGA_SetPhaseTrim(s_phase_trim);
    (void)FPGA_SetBypass(0);

    UI_Init();
    app_read_telemetry();
    app_ui_refresh();

    s_last_key = HAL_GetTick();
    s_last_tel = HAL_GetTick();
    s_last_ui  = HAL_GetTick();
    s_last_led = HAL_GetTick();

    cli_puts("\r\nF-LISSAJOUS FPGA/STM32 controller\r\n");
    cli_puts("REQ 1-4 build, type ? for help\r\n> ");
}

void App_Loop(void)
{
    uint32_t now = HAL_GetTick();
    KeyEvent_t ev;

    if ((now - s_last_key) >= 5u)
    {
        s_last_key = now;
        Keys_Scan();
    }

    while ((ev = Keys_GetEvent()) != KEY_NONE)
    {
        switch (ev)
        {
            case KEY_DIAG:
                app_set_mode(0, HAS_BYPASS_RELAY ? 1u : 0u);
                break;
            case KEY_CIRCLE:
                app_set_mode(1, 0);
                break;
            case KEY_INFINITY:
                app_set_mode(2, 0);
                break;
            case KEY_AMP:
                app_cycle_amp();
                break;
            default:
                break;
        }
    }

    if (g_fpga_drdy || ((now - s_last_tel) >= 100u))
    {
        g_fpga_drdy = 0;
        s_last_tel = now;
        app_read_telemetry();
    }

    if ((now - s_last_ui) >= 100u)
    {
        s_last_ui = now;
        app_ui_refresh();
    }

    /* Heartbeat: LED2 toggles every 500 ms when the user program is running. */
    if ((now - s_last_led) >= 500u)
    {
        s_last_led = now;
        HAL_GPIO_TogglePin(LED_GPIO_Port, LED2_Pin);
    }

    app_cli_poll();
}
