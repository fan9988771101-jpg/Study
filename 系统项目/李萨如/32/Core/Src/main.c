#include "main.h"
#include "stm32f1xx_ll_fsmc.h"
#include "stm32f1xx_hal_gpio_ex.h"
/* USER CODE BEGIN Includes */
#include "app.h"
/* USER CODE END Includes */

SPI_HandleTypeDef  hspi2;
UART_HandleTypeDef huart1;

volatile uint8_t g_fpga_drdy = 0;

/* USER CODE BEGIN 0 */
static void MX_NVIC_Init(void);
/* USER CODE END 0 */

int main(void)
{
    HAL_Init();
    SystemClock_Config();

    MX_GPIO_Init();
    MX_FSMC_Init();
    MX_SPI2_Init();
    MX_USART1_UART_Init();
    MX_NVIC_Init();

    /* USER CODE BEGIN 2 */
    App_Init();
    /* USER CODE END 2 */

    while (1)
    {
        /* USER CODE BEGIN WHILE */
        App_Loop();
        /* USER CODE END WHILE */
    }
}

void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState       = RCC_HSE_ON;
    RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
    RCC_OscInitStruct.HSIState       = RCC_HSI_ON;
    RCC_OscInitStruct.PLL.PLLState   = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource  = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLMUL     = RCC_PLL_MUL9;
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
        Error_Handler();

    RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                                       RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
        Error_Handler();
}

void MX_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();
    __HAL_RCC_AFIO_CLK_ENABLE();

    /* LCD reset high; backlight ON immediately (active low), like the
       known-good CubeMX project.  Doing this before LCD_Init means a display
       init problem cannot leave the backlight dark. */
    HAL_GPIO_WritePin(LCD_RST_GPIO_Port, LCD_RST_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(LCD_BL_GPIO_Port,  LCD_BL_Pin,  GPIO_PIN_RESET);
    GPIO_InitStruct.Pin   = LCD_RST_Pin | LCD_BL_Pin;
    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

    /* FPGA chip select, idle high. */
    HAL_GPIO_WritePin(FPGA_CS_GPIO_Port, FPGA_CS_Pin, GPIO_PIN_SET);
    GPIO_InitStruct.Pin  = FPGA_CS_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed= GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(FPGA_CS_GPIO_Port, &GPIO_InitStruct);

    /* FPGA data-ready input (PB11), rising edge. */
    GPIO_InitStruct.Pin  = FPGA_DRDY_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
    GPIO_InitStruct.Pull = GPIO_PULLDOWN;
    HAL_GPIO_Init(FPGA_DRDY_GPIO_Port, &GPIO_InitStruct);

    /* Key matrix rows: outputs, idle high. */
    HAL_GPIO_WritePin(KEY_ROW_GPIO_Port,
                      KEY_ROW0_Pin | KEY_ROW1_Pin | KEY_ROW2_Pin | KEY_ROW3_Pin,
                      GPIO_PIN_SET);
    GPIO_InitStruct.Pin  = KEY_ROW0_Pin | KEY_ROW1_Pin | KEY_ROW2_Pin | KEY_ROW3_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed= GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(KEY_ROW_GPIO_Port, &GPIO_InitStruct);

    /* Key matrix columns: inputs with pull-ups. */
    GPIO_InitStruct.Pin  = KEY_COL0_Pin | KEY_COL1_Pin | KEY_COL2_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(KEY_COL_GPIO_Port, &GPIO_InitStruct);

    GPIO_InitStruct.Pin  = KEY_COL3_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(KEY_COL3_GPIO_Port, &GPIO_InitStruct);

    /* Board LEDs, active low. */
    HAL_GPIO_WritePin(LED_GPIO_Port, LED1_Pin | LED2_Pin, GPIO_PIN_SET);
    GPIO_InitStruct.Pin  = LED1_Pin | LED2_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed= GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LED_GPIO_Port, &GPIO_InitStruct);
}

/*
 * FSMC Bank1 / NE1, 16-bit 8080-style parallel bus for the ST7789V module.
 * A16 is used as the register/data select:
 *   LCD_REG address 0x6001FFFE -> A16 = 0
 *   LCD_RAM address 0x60020000 -> A16 = 1
 */
void MX_FSMC_Init(void)
{
    FSMC_NORSRAM_InitTypeDef   Init;
    FSMC_NORSRAM_TimingTypeDef Timing;
    GPIO_InitTypeDef           GPIO_InitStruct = {0};

    __HAL_RCC_FSMC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();

    GPIO_InitStruct.Mode  = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;

    GPIO_InitStruct.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_4 | GPIO_PIN_5 |
                          GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 |
                          GPIO_PIN_11 | GPIO_PIN_14 | GPIO_PIN_15;
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 |
                          GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 |
                          GPIO_PIN_15;
    HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

    Init.NSBank             = FSMC_NORSRAM_BANK1;
    Init.DataAddressMux     = FSMC_DATA_ADDRESS_MUX_DISABLE;
    Init.MemoryType         = FSMC_MEMORY_TYPE_SRAM;
    Init.MemoryDataWidth    = FSMC_NORSRAM_MEM_BUS_WIDTH_16;
    Init.BurstAccessMode    = FSMC_BURST_ACCESS_MODE_DISABLE;
    Init.WaitSignalPolarity = FSMC_WAIT_SIGNAL_POLARITY_LOW;
    Init.WrapMode           = FSMC_WRAP_MODE_DISABLE;
    Init.WaitSignalActive   = FSMC_WAIT_TIMING_BEFORE_WS;
    Init.WriteOperation     = FSMC_WRITE_OPERATION_ENABLE;
    Init.WaitSignal         = FSMC_WAIT_SIGNAL_DISABLE;
    Init.ExtendedMode       = FSMC_EXTENDED_MODE_DISABLE;
    Init.AsynchronousWait   = FSMC_ASYNCHRONOUS_WAIT_DISABLE;
    Init.WriteBurst         = FSMC_WRITE_BURST_DISABLE;
    Init.PageSize           = FSMC_PAGE_SIZE_NONE;

    if (FSMC_NORSRAM_Init(FSMC_NORSRAM_DEVICE, &Init) != HAL_OK)
        Error_Handler();

    Timing.AddressSetupTime      = 4;
    Timing.AddressHoldTime       = 15;
    Timing.DataSetupTime         = 6;
    Timing.BusTurnAroundDuration = 15;
    Timing.CLKDivision           = 16;
    Timing.DataLatency           = 17;
    Timing.AccessMode            = FSMC_ACCESS_MODE_A;

    if (FSMC_NORSRAM_Timing_Init(FSMC_NORSRAM_DEVICE, &Timing,
                                 FSMC_NORSRAM_BANK1) != HAL_OK)
        Error_Handler();

    FSMC_NORSRAM_WriteOperation_Enable(FSMC_NORSRAM_DEVICE, FSMC_NORSRAM_BANK1);

    /* FSMC_NORSRAM_Init() disables the bank.  HAL_SRAM_Init() would enable it
       again; the LL-only path must do this explicitly, otherwise every write
       to 0x60000000 is ignored and the panel stays white. */
    __FSMC_NORSRAM_ENABLE(FSMC_NORSRAM_DEVICE, FSMC_NORSRAM_BANK1);

    /* NADV is not used for the LCD 8080 interface. */
    __HAL_AFIO_FSMCNADV_DISCONNECTED();
}

void MX_SPI2_Init(void)
{
    hspi2.Instance               = SPI2;
    hspi2.Init.Mode              = SPI_MODE_MASTER;
    hspi2.Init.Direction         = SPI_DIRECTION_2LINES;
    hspi2.Init.DataSize          = SPI_DATASIZE_8BIT;
    hspi2.Init.CLKPolarity       = SPI_POLARITY_LOW;
    hspi2.Init.CLKPhase          = SPI_PHASE_1EDGE;
    hspi2.Init.NSS               = SPI_NSS_SOFT;
    hspi2.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;  // 36 MHz / 8 = 4.5 MHz
    hspi2.Init.FirstBit          = SPI_FIRSTBIT_MSB;
    hspi2.Init.TIMode            = SPI_TIMODE_DISABLE;
    hspi2.Init.CRCCalculation    = SPI_CRCCALCULATION_DISABLE;
    hspi2.Init.CRCPolynomial     = 7;
    if (HAL_SPI_Init(&hspi2) != HAL_OK)
        Error_Handler();
}

void MX_USART1_UART_Init(void)
{
    huart1.Instance          = USART1;
    huart1.Init.BaudRate     = 115200;
    huart1.Init.WordLength   = UART_WORDLENGTH_8B;
    huart1.Init.StopBits     = UART_STOPBITS_1;
    huart1.Init.Parity       = UART_PARITY_NONE;
    huart1.Init.Mode         = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&huart1) != HAL_OK)
        Error_Handler();
}

static void MX_NVIC_Init(void)
{
    HAL_NVIC_SetPriority(EXTI15_10_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);
}

void Error_Handler(void)
{
    /* USER CODE BEGIN Error_Handler_Debug */
    __disable_irq();
    while (1)
    {
        HAL_GPIO_TogglePin(LED_GPIO_Port, LED1_Pin);
        for (volatile uint32_t i = 0; i < 1000000u; i++)
            __NOP();
    }
    /* USER CODE END Error_Handler_Debug */
}
