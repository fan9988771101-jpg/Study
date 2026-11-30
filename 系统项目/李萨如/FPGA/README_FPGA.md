# 李萨如 FPGA 工程（EP2C5T144C8）

## 工程文件

- Quartus 工程：`lissajous_native.qpf`
- 引脚/器件配置：`lissajous_native.qsf`
- 时序约束：`lissajous.sdc`
- RTL：`rtl/*.v`
- 正弦/倒数查找表：`sine_lut.hex`、`recip_lut.hex`
- 最终 bitstream：`bitstream/lissajous_native.sof`
- 引脚报告：`bitstream/lissajous_native.pin`

## 编译

1. 用 Quartus 13.0 SP1 打开 `lissajous_native.qpf`；
2. Processing → Start Compilation；
3. 生成 `output_files_native/lissajous_native.sof`。

最终已验证的 `.sof` 已放在 `bitstream/lissajous_native.sof`，校验和 `0x0027279D`。

## 烧录

- 用 USB-Blaster，Quartus Programmer；
- Mode 选 `JTAG`；
- 添加 `lissajous_native.sof`；
- 勾选 `Program/Configure`，Start。

注意：`.sof` 是易失配置，掉电/FPGA 复位后会丢失。板载 EPCS1 只有 1 Mbit，当前 151 KB 镜像加 SFL 引导超过容量，不能直接固化；每次上电需重新烧 `.sof`。长期方案是换 EPCS4 或压缩镜像。

## 关键引脚（与 STM32 五线）

| STM32 | FPGA 网络 | FPGA 引脚 | 用途 |
|---|---|---|---|
| PB12 | FPGA_D1 | 8 | SPI_CS |
| PB13 | FPGA_D2 | 7 | SPI_SCK |
| PB14 | FPGA_D3 | 4 | SPI_MISO |
| PB15 | FPGA_D4 | 3 | SPI_MOSI |
| PB11 | FPGA_D0 | 9 | DRDY |

注意：STM32 侧 D0~D4 与 FPGA 引脚号不是同一顺序，接线以本表为准。

## 当前模式

- K21：DIAG / 数字 0°
- K22：CIRC（90° 圆）
- K23：INF（2f “∞”）
- K24：AMP（1/2/3/4 Vpp 目标）
