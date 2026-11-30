#include "keys.h"
#include "main.h"

#define KEY_ROWS  4u
#define KEY_COLS  4u
#define DEBOUNCE  2u

static uint8_t  s_stable[KEY_ROWS][KEY_COLS];
static uint8_t  s_count[KEY_ROWS][KEY_COLS];
static uint8_t  s_queue[8];
static uint8_t  s_qhead;
static uint8_t  s_qtail;

static const GPIO_TypeDef *col_port[KEY_COLS] = {GPIOE, GPIOE, GPIOE, GPIOC};
static const uint16_t      col_pin[KEY_COLS]  = {GPIO_PIN_4, GPIO_PIN_5,
                                                 GPIO_PIN_6, GPIO_PIN_13};

static const uint8_t key_event[KEY_ROWS][KEY_COLS] =
{
    /* Row 0 (K11..K14): unused */
    {KEY_NONE, KEY_NONE,   KEY_NONE,     KEY_NONE},
    /* Row 1 (K21..K24): the four control keys used by this project */
    {KEY_DIAG, KEY_CIRCLE, KEY_INFINITY, KEY_AMP},
    {KEY_NONE, KEY_NONE,   KEY_NONE,     KEY_NONE},
    {KEY_NONE, KEY_NONE,   KEY_NONE,     KEY_NONE}
};

static void queue_push(uint8_t ev)
{
    uint8_t next = (uint8_t)((s_qhead + 1u) & 7u);
    if ((ev == 0) || (next == s_qtail))
        return;
    s_queue[s_qhead] = ev;
    s_qhead = next;
}

void Keys_Init(void)
{
    uint8_t r, c;
    for (r = 0; r < KEY_ROWS; r++)
        for (c = 0; c < KEY_COLS; c++)
        {
            s_stable[r][c] = 0;
            s_count[r][c]  = 0;
        }
    s_qhead = s_qtail = 0;
    HAL_GPIO_WritePin(GPIOE, GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3,
                      GPIO_PIN_SET);
}

void Keys_Scan(void)
{
    uint8_t r, c;
    uint8_t pressed;

    for (r = 0; r < KEY_ROWS; r++)
    {
        /* Drive one row low, all others high. */
        HAL_GPIO_WritePin(GPIOE, GPIO_PIN_0, (r == 0) ? GPIO_PIN_RESET : GPIO_PIN_SET);
        HAL_GPIO_WritePin(GPIOE, GPIO_PIN_1, (r == 1) ? GPIO_PIN_RESET : GPIO_PIN_SET);
        HAL_GPIO_WritePin(GPIOE, GPIO_PIN_2, (r == 2) ? GPIO_PIN_RESET : GPIO_PIN_SET);
        HAL_GPIO_WritePin(GPIOE, GPIO_PIN_3, (r == 3) ? GPIO_PIN_RESET : GPIO_PIN_SET);

        /* Let the matrix settle. */
        for (volatile uint32_t i = 0; i < 120; i++)
            __NOP();

        for (c = 0; c < KEY_COLS; c++)
        {
            pressed = (HAL_GPIO_ReadPin((GPIO_TypeDef *)col_port[c], col_pin[c]) == GPIO_PIN_RESET) ? 1u : 0u;

            if (pressed == s_stable[r][c])
            {
                if (s_count[r][c] < DEBOUNCE)
                    s_count[r][c]++;
                if ((s_count[r][c] == DEBOUNCE) && pressed)
                {
                    queue_push(key_event[r][c]);
                    s_count[r][c] = DEBOUNCE + 1u;   // report once per press
                }
            }
            else
            {
                s_count[r][c] = 0;
                s_stable[r][c] = pressed;
            }
        }
    }

    HAL_GPIO_WritePin(GPIOE, GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3,
                      GPIO_PIN_SET);
}

KeyEvent_t Keys_GetEvent(void)
{
    uint8_t ev;
    if (s_qhead == s_qtail)
        return KEY_NONE;
    ev = s_queue[s_qtail];
    s_qtail = (uint8_t)((s_qtail + 1u) & 7u);
    return (KeyEvent_t)ev;
}
