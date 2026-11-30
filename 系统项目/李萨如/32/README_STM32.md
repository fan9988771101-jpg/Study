# F_Lissajous_MX — STM32CubeMX / MDK-ARM 工程

## 工程来源

- MCU：STM32F103VCT6（LQFP100）
- CubeMX：6.18.0
- Toolchain：MDK-ARM V5（Keil uVision）
- 固件包：STM32Cube FW_F1 V1.8.7
- 配置文件：`F_Lissajous_MX.ioc`
- Keil 工程：`MDK-ARM/F_Lissajous_MX.uvprojx`

## 代码结构

- `Core/Inc/main.h`：板级引脚定义
- `Core/Src/main.c`：HAL 初始化、FSMC/SPI2/USART1、App_Init/App_Loop
- `Core/Src/stm32f1xx_hal_msp.c`：SPI/UART 的 GPIO 与时钟
- `App/Src/app.c`：模式、目标幅度、按键、CLI、状态机
- `App/Src/fpga_client.c`：与 FPGA 的 18 字节 SPI 帧
- `App/Src/lcd_st7789.c`：ST7789V / 凌智 2.8 寸液晶模块驱动
- `App/Src/ui.c`：320×240 界面
- `App/Src/keys.c`：4×4 按键，第二行 K21~K24
- `App/Src/font8x16.c`：字库

## 编译

1. 用 Keil uVision 打开 `MDK-ARM/F_Lissajous_MX.uvprojx`；
2. 选择 Target `F_Lissajous_MX`；
3. Build（F7）。

若提示找不到器件包，请安装 `Keil.STM32F1xx_DFP`。

## 烧录

- 调试器：ST-Link（SWD：PA13/PA14）
- Flash 算法：`STM32F10x_512.FLM`
- 起始地址：`0x08000000`
- 长度：`0x00040000`
- 也可以直接烧 `MDK-ARM/F_Lissajous_MX.hex`。

## 注意

- BOOT0 必须处于运行模式（拔掉跳线或接 GND）。
- 开发板用 5 V 适配器给模拟/FPGA 部分供电；只接 ST-Link 时 LCD/FPGA 可能没电。
- FPGA 的 `.sof` 掉电丢失，每次上电需要重新下载；详见 FPGA 文件夹说明。
- 当前 `HAS_BYPASS_RELAY=0`，K21 为数字 0° 通道，不是真旁路。
