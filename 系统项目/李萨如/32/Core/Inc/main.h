#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f1xx_hal.h"

/* --------------------------------------------------------------------------
 * Board pin map (Lingzhi STM32+FPGA V2.x, STM32F103VCT6)
 * -------------------------------------------------------------------------- */
#define LCD_RST_Pin        GPIO_PIN_12
#define LCD_RST_GPIO_Port  GPIOD
#define LCD_BL_Pin         GPIO_PIN_13
#define LCD_BL_GPIO_Port   GPIOD

#define FPGA_CS_Pin        GPIO_PIN_12
#define FPGA_CS_GPIO_Port  GPIOB
#define FPGA_DRDY_Pin      GPIO_PIN_11
#define FPGA_DRDY_GPIO_Port GPIOB

#define KEY_ROW0_Pin       GPIO_PIN_0
#define KEY_ROW1_Pin       GPIO_PIN_1
#define KEY_ROW2_Pin       GPIO_PIN_2
#define KEY_ROW3_Pin       GPIO_PIN_3
#define KEY_ROW_GPIO_Port  GPIOE

#define KEY_COL0_Pin       GPIO_PIN_4
#define KEY_COL1_Pin       GPIO_PIN_5
#define KEY_COL2_Pin       GPIO_PIN_6
#define KEY_COL3_Pin       GPIO_PIN_13
#define KEY_COL_GPIO_Port  GPIOE
#define KEY_COL3_GPIO_Port GPIOC

#define LED1_Pin           GPIO_PIN_9
#define LED2_Pin           GPIO_PIN_10
#define LED_GPIO_Port      GPIOB

#define LCD_BL_ON()   HAL_GPIO_WritePin(LCD_BL_GPIO_Port, LCD_BL_Pin, GPIO_PIN_RESET)
#define LCD_BL_OFF()  HAL_GPIO_WritePin(LCD_BL_GPIO_Port, LCD_BL_Pin, GPIO_PIN_SET)

#define FPGA_CS_LOW()  HAL_GPIO_WritePin(FPGA_CS_GPIO_Port, FPGA_CS_Pin, GPIO_PIN_RESET)
#define FPGA_CS_HIGH() HAL_GPIO_WritePin(FPGA_CS_GPIO_Port, FPGA_CS_Pin, GPIO_PIN_SET)

void Error_Handler(void);
void SystemClock_Config(void);
void MX_GPIO_Init(void);
void MX_FSMC_Init(void);
void MX_SPI2_Init(void);
void MX_USART1_UART_Init(void);

extern SPI_HandleTypeDef  hspi2;
extern UART_HandleTypeDef huart1;

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
