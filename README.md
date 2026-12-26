# STM32 嵌入式练习项目

四个共用一套板级驱动的 STM32F1 小项目，开发板为正点原子 ATK-NANO（STM32F103，8 位数码管、DS0–DS7 LED、KEY0/1/2/UP 按键、电位器、蜂鸣器），Keil MDK 工程。

## 四个项目

| 目录 | 场景 | 核心逻辑 |
| --- | --- | --- |
| `01-photovoltaic/` | 光伏电压监测 | 电位器模拟光伏电压，ADC 采样映射 PWM 占空比，数码管显示，阈值报警 |
| `02-cold-storage-fan/` | 冷库风机控制 | 温度模拟量映射风机转速（PWM），按键切模式，串口设定与报警 |
| `03-water-quality/` | 水质监测净水剂投加 | 水质参数模拟采样，投加量 PWM 控制，数码管显示与报警 |
| `04-electric-heater/` | 电加热器功率控制 | 功率设定与 ADC 映射 PWM，按键调节，串口通信 |

每个项目只保留用户代码 `main.c` 与参数配置 `config.h`（阈值、模式、显示等参数集中在 config.h，改参数不用动主逻辑）。

## 共用驱动 `common/bsp/`

自写板级驱动，四题共用一份：

- `bsp_adc` ADC 采样（电位器）
- `bsp_pwm` PWM 输出（TIM3 硬件产生）
- `bsp_key` 按键扫描
- `bsp_smg` 8 位数码管显示
- `bsp_led`、`bsp_beep` LED 与蜂鸣器
- `bsp_uart` 串口收发
- `bsp_delay`、`board_config.h` 延时与引脚配置

中断统一使用 SysTick（时基）、TIM2（周期任务）、USART1（串口接收）。

## 说明

- STM32 标准外设库与 CMSIS 未随仓库发布，编译时需自行在 Keil 工程中添加
- 数码管开机显示的编号为占位数字，可在各题 `config.h` 中修改
