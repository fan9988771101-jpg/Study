#ifndef __KEYS_H
#define __KEYS_H

#include <stdint.h>

typedef enum
{
    KEY_NONE = 0,
    KEY_DIAG,
    KEY_CIRCLE,
    KEY_INFINITY,
    KEY_AMP
} KeyEvent_t;

void Keys_Init(void);
void Keys_Scan(void);
KeyEvent_t Keys_GetEvent(void);

#endif
