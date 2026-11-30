#ifndef __FPGA_CLIENT_H
#define __FPGA_CLIENT_H

#include <stdint.h>
#include "main.h"

/* Register map, must match fpga/rtl/regs.v */
#define FPGA_REG_ID          0x00u
#define FPGA_REG_STATUS      0x01u
#define FPGA_REG_MODE        0x02u
#define FPGA_REG_TARGET_PP   0x03u
#define FPGA_REG_PHASE_INC   0x04u
#define FPGA_REG_AMP_MV      0x06u
#define FPGA_REG_PHASE_TRIM  0x07u
#define FPGA_REG_GAIN_TRIM   0x08u
#define FPGA_REG_PHASE_DELAY 0x09u
#define FPGA_REG_LOCK_ERR    0x0Au
#define FPGA_REG_BYPASS      0x0Bu
#define FPGA_REG_AMP_TRIM    0x0Cu
#define FPGA_REG_SCRATCH     0x0Du
#define FPGA_REG_VERSION     0x0Eu

#define FPGA_ID_VALUE        0x4C495353u   /* "LISS" */

#define FPGA_STATUS_LOCKED   0x01u
#define FPGA_STATUS_SIGNAL   0x02u
#define FPGA_STATUS_FREQOK   0x04u
#define FPGA_STATUS_DCOK     0x08u
#define FPGA_STATUS_BYPASS   0x10u
#define FPGA_STATUS_AMPOK    0x20u
#define FPGA_STATUS_SOFERR   0x40u
#define FPGA_STATUS_CRCERR   0x80u

typedef enum
{
    FPGA_MODE_DIAGONAL = 0,
    FPGA_MODE_CIRCLE   = 1,
    FPGA_MODE_INFINITY = 2
} FPGA_Mode_t;

typedef struct
{
    uint8_t  status;
    uint32_t phase_inc;
    uint32_t freq_hz;
    uint16_t amp_mv;
    uint8_t  mode;
    uint8_t  locked;
    uint8_t  signal;
    uint8_t  bypass;
    uint8_t  online;
} FPGA_Telemetry_t;

void FPGA_Init(void);
uint8_t FPGA_ReadID(uint32_t *id);
uint8_t FPGA_ReadReg(uint8_t addr, uint32_t *value);
uint8_t FPGA_WriteReg(uint8_t addr, uint32_t value);
uint8_t FPGA_ReadStatus(uint8_t *status);
uint8_t FPGA_ReadTelemetry(FPGA_Telemetry_t *t);
uint8_t FPGA_SetMode(FPGA_Mode_t mode);
uint8_t FPGA_SetTargetPP(uint16_t mv);
uint8_t FPGA_SetPhaseTrim(int32_t trim);
uint8_t FPGA_SetGainTrim(uint16_t trim);
uint8_t FPGA_SetAmpTrim(uint16_t trim);
uint8_t FPGA_SetPhaseDelay(uint8_t clocks);
uint8_t FPGA_SetBypass(uint8_t enable);

#endif
