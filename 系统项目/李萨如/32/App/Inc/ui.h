#ifndef __UI_H
#define __UI_H

#include <stdint.h>

typedef struct
{
    uint32_t freq_hz;
    uint16_t amp_mv;
    uint16_t target_pp_mv;
    uint8_t  mode;
    uint8_t  locked;
    uint8_t  signal;
    uint8_t  bypass;
    uint8_t  online;
    uint8_t  phase_delay;
    uint16_t errors;
} UI_State_t;

void UI_Init(void);
void UI_Update(const UI_State_t *s);

#endif
