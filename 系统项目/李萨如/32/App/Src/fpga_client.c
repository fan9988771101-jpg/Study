#include "fpga_client.h"
#include <string.h>

#define FPGA_FRAME_LEN  18u
#define FPGA_REQ_LEN    9u
#define FPGA_RSP_OFF    9u

static uint8_t  s_seq;
static uint16_t s_err_count;
static uint16_t s_ok_count;

/* Debug buffer, visible in Keil Watch or via pyOCD. */
volatile uint8_t g_dbg_tx[18];
volatile uint8_t g_dbg_rx[18];
volatile uint8_t g_dbg_hal;
volatile uint8_t g_dbg_crc_ok;
volatile uint32_t g_dbg_period;
volatile uint32_t g_dbg_cycles;
volatile uint32_t g_dbg_fpga_mode;

static void fpga_delay(void)
{
    volatile uint32_t i;
    for (i = 0; i < 40; i++)
        __NOP();
}

static uint8_t crc8(const uint8_t *data, uint16_t len)
{
    uint8_t crc = 0;
    uint16_t i;
    uint8_t b;

    for (i = 0; i < len; i++)
    {
        crc ^= data[i];
        for (b = 0; b < 8; b++)
            crc = (crc & 0x80u) ? (uint8_t)((crc << 1) ^ 0x07u)
                                : (uint8_t)(crc << 1);
    }
    return crc;
}

static uint8_t FPGA_Transaction(uint8_t cmd, uint8_t addr, uint32_t wdata,
                                uint8_t *status, uint32_t *rdata)
{
    uint8_t tx[FPGA_FRAME_LEN];
    uint8_t rx[FPGA_FRAME_LEN];
    uint8_t i;

    memset(tx, 0, sizeof(tx));
    memset(rx, 0, sizeof(rx));

    tx[0] = 0xA5;
    tx[1] = s_seq++;
    tx[2] = cmd;
    tx[3] = addr;
    tx[4] = (uint8_t)(wdata >> 24);
    tx[5] = (uint8_t)(wdata >> 16);
    tx[6] = (uint8_t)(wdata >> 8);
    tx[7] = (uint8_t)(wdata);
    tx[8] = crc8(tx, 8);

    FPGA_CS_LOW();
    fpga_delay();
    {
        HAL_StatusTypeDef st = HAL_SPI_TransmitReceive(&hspi2, tx, rx,
                                                       FPGA_FRAME_LEN, 20);
        g_dbg_hal = (st == HAL_OK) ? 0u : 1u;
        if (st != HAL_OK)
        {
            FPGA_CS_HIGH();
            s_err_count++;
            return 0;
        }
    }
    fpga_delay();
    FPGA_CS_HIGH();

    for (i = 0; i < FPGA_FRAME_LEN; i++)
    {
        g_dbg_tx[i] = tx[i];
        g_dbg_rx[i] = rx[i];
    }
    g_dbg_crc_ok = (uint8_t)((rx[FPGA_RSP_OFF + 0] == 0x5A) &&
                             (rx[FPGA_RSP_OFF + 1] == tx[1]) &&
                             (crc8(&rx[FPGA_RSP_OFF], 8) == rx[FPGA_RSP_OFF + 8]));

    if ((rx[FPGA_RSP_OFF + 0] != 0x5A) ||
        (rx[FPGA_RSP_OFF + 1] != tx[1]) ||
        (crc8(&rx[FPGA_RSP_OFF], 8) != rx[FPGA_RSP_OFF + 8]))
    {
        s_err_count++;
        return 0;
    }

    if (status)
        *status = rx[FPGA_RSP_OFF + 2];
    if (rdata)
        *rdata = ((uint32_t)rx[FPGA_RSP_OFF + 4] << 24) |
                 ((uint32_t)rx[FPGA_RSP_OFF + 5] << 16) |
                 ((uint32_t)rx[FPGA_RSP_OFF + 6] << 8)  |
                 ((uint32_t)rx[FPGA_RSP_OFF + 7]);

    if (rx[FPGA_RSP_OFF + 2] & (FPGA_STATUS_CRCERR | FPGA_STATUS_SOFERR))
    {
        s_err_count++;
        return 0;
    }

    s_ok_count++;
    return 1;
}

void FPGA_Init(void)
{
    uint32_t id = 0;
    s_seq = 0;
    s_err_count = 0;
    s_ok_count = 0;
    (void)FPGA_ReadID(&id);
}

uint8_t FPGA_ReadID(uint32_t *id)
{
    return FPGA_Transaction(0x02, FPGA_REG_ID, 0, NULL, id);
}

uint8_t FPGA_ReadReg(uint8_t addr, uint32_t *value)
{
    return FPGA_Transaction(0x02, addr, 0, NULL, value);
}

uint8_t FPGA_WriteReg(uint8_t addr, uint32_t value)
{
    uint32_t echo;
    return FPGA_Transaction(0x01, addr, value, NULL, &echo);
}

uint8_t FPGA_ReadStatus(uint8_t *status)
{
    uint32_t v;
    if (!FPGA_Transaction(0x02, FPGA_REG_STATUS, 0, status, &v))
        return 0;
    return 1;
}

uint8_t FPGA_ReadTelemetry(FPGA_Telemetry_t *t)
{
    uint32_t v;
    uint8_t  st;

    if (!t)
        return 0;

    if (!FPGA_Transaction(0x02, FPGA_REG_STATUS, 0, &st, &v))
    {
        t->online = 0;
        return 0;
    }

    t->status = st;
    t->mode   = 0;   // mode is owned by the STM32 application, not the status byte
    t->locked = (st & FPGA_STATUS_LOCKED) ? 1 : 0;
    t->signal = (st & FPGA_STATUS_SIGNAL) ? 1 : 0;
    t->bypass = (st & FPGA_STATUS_BYPASS) ? 1 : 0;

    if (!FPGA_ReadReg(FPGA_REG_PHASE_INC, &v))
    {
        t->online = 0;
        return 0;
    }
    t->phase_inc = v;
    t->freq_hz = (uint32_t)(((uint64_t)v * 50000000ULL) >> 32);

    if (!FPGA_ReadReg(FPGA_REG_AMP_MV, &v))
    {
        t->online = 0;
        return 0;
    }
    t->amp_mv = (uint16_t)v;
    t->online = 1;

    /* Debug-only: frequency-measurement internals. */
    if (FPGA_ReadReg(0x02, &v))
        g_dbg_fpga_mode = v;
    if (FPGA_ReadReg(0x0F, &v))
        g_dbg_period = v;
    if (FPGA_ReadReg(0x10, &v))
        g_dbg_cycles = v;

    return 1;
}

uint8_t FPGA_SetMode(FPGA_Mode_t mode)
{
    return FPGA_WriteReg(FPGA_REG_MODE, (uint32_t)mode);
}

uint8_t FPGA_SetTargetPP(uint16_t mv)
{
    return FPGA_WriteReg(FPGA_REG_TARGET_PP, mv);
}

uint8_t FPGA_SetPhaseTrim(int32_t trim)
{
    return FPGA_WriteReg(FPGA_REG_PHASE_TRIM, (uint32_t)trim);
}

uint8_t FPGA_SetGainTrim(uint16_t trim)
{
    return FPGA_WriteReg(FPGA_REG_GAIN_TRIM, trim);
}

uint8_t FPGA_SetAmpTrim(uint16_t trim)
{
    return FPGA_WriteReg(FPGA_REG_AMP_TRIM, trim);
}

uint8_t FPGA_SetPhaseDelay(uint8_t clocks)
{
    return FPGA_WriteReg(FPGA_REG_PHASE_DELAY, clocks);
}

uint8_t FPGA_SetBypass(uint8_t enable)
{
    return FPGA_WriteReg(FPGA_REG_BYPASS, enable ? 1u : 0u);
}
