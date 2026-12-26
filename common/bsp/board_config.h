/**
 * @file    board_config.h
 * @brief   开发板硬件引脚与外设资源集中配置文件（正点原子 ATK-NANO STM32F1 V1.3）
 * @note    1. 本文件集中管理全部 GPIO 引脚、外设编号、定时器通道、有效电平和极性。
 *          2. 若考试更换开发板或核对实物原理图后发现引脚不一致，只需修改本文件即可，
 *             无需改动各 bsp_*.c 驱动源码。
 *          3. 各引脚确认依据及待核对项详见根目录《引脚待核对.md》。
 */

#ifndef __BOARD_CONFIG_H
#define __BOARD_CONFIG_H

#include "stm32f10x.h"

/* ============================================================================
 * 1. 主控芯片与系统基础配置
 *    说明：正点原子 ATK-NANO STM32F1 V1.3 标配主控为 STM32F103RBT6（LQFP64，
 *    128KB Flash / 20KB SRAM，对应标准库宏 STM32F10X_MD，72MHz 主频）。
 * ============================================================================ */
#define BOARD_NAME                        "ATK-NANO STM32F1 V1.3"
#define BOARD_MCU_NAME                    "STM32F103RBT6"
#define BOARD_SYSCLK_HZ                   72000000UL
#define BOARD_NVIC_PRIORITY_GROUP         NVIC_PriorityGroup_2

/* 1 = 由 bsp_delay.c 提供 SysTick_Handler 中断服务函数；0 = 由外部工程自行调用 BSP_Delay_TickISR() */
#define BSP_DELAY_DEFINE_SYSTICK_HANDLER  1
#define BOARD_SYSTICK_PREEMPT_PRIO        0
#define BOARD_SYSTICK_SUB_PRIO            0

/* ============================================================================
 * 2. LED（DS0 ~ DS7，共 8 颗）引脚配置
 *    依据：开发板正面左侧丝印 DS0~DS7（限流电阻 R13~R20），正点原子 NANO
 *    官方资料为 PC0~PC7 低电平点亮；且母题点名 LED6 输出 PWM，与 PC6 支持
 *    TIM3_CH1 完全重映射交叉印证。
 * ============================================================================ */
#define LED_COUNT                         8U
#define LED_ACTIVE_LEVEL                  0U    /* 0 = 低电平点亮，1 = 高电平点亮 */
#define LED_PWM_INDEX                     6U    /* DS6(LED6) 与 PWM 模块共用 PC6 引脚 */

#define LED0_GPIO_CLK                     RCC_APB2Periph_GPIOC
#define LED0_GPIO_PORT                    GPIOC
#define LED0_GPIO_PIN                     GPIO_Pin_0

#define LED1_GPIO_CLK                     RCC_APB2Periph_GPIOC
#define LED1_GPIO_PORT                    GPIOC
#define LED1_GPIO_PIN                     GPIO_Pin_1

#define LED2_GPIO_CLK                     RCC_APB2Periph_GPIOC
#define LED2_GPIO_PORT                    GPIOC
#define LED2_GPIO_PIN                     GPIO_Pin_2

#define LED3_GPIO_CLK                     RCC_APB2Periph_GPIOC
#define LED3_GPIO_PORT                    GPIOC
#define LED3_GPIO_PIN                     GPIO_Pin_3

#define LED4_GPIO_CLK                     RCC_APB2Periph_GPIOC
#define LED4_GPIO_PORT                    GPIOC
#define LED4_GPIO_PIN                     GPIO_Pin_4

#define LED5_GPIO_CLK                     RCC_APB2Periph_GPIOC
#define LED5_GPIO_PORT                    GPIOC
#define LED5_GPIO_PIN                     GPIO_Pin_5

#define LED6_GPIO_CLK                     RCC_APB2Periph_GPIOC
#define LED6_GPIO_PORT                    GPIOC
#define LED6_GPIO_PIN                     GPIO_Pin_6

#define LED7_GPIO_CLK                     RCC_APB2Periph_GPIOC
#define LED7_GPIO_PORT                    GPIOC
#define LED7_GPIO_PIN                     GPIO_Pin_7

/* ============================================================================
 * 3. 蜂鸣器（BEEP）引脚配置  [已实机验证：PB8，PNP 低电平发声]
 *    依据：正点原子 F103 系列公开资料为 PB8 经三极管 Q2 驱动有源蜂鸣器，
 *          实机测试上电不报警时 1U 常响，确认三极管为 PNP 型低电平导通。
 * ============================================================================ */
#define BEEP_GPIO_CLK                     RCC_APB2Periph_GPIOB
#define BEEP_GPIO_PORT                    GPIOB
#define BEEP_GPIO_PIN                     GPIO_Pin_8
#define BEEP_ACTIVE_LEVEL                 0U    /* 已实机验证：PNP 低电平发声(0 = 响, 1 = 停) */

/* ============================================================================
 * 4. 独立按键（KEY0 / KEY1 / KEY2 / KEY_UP）引脚配置  [待核对实物及题号对应]
 *    依据：开发板正面底部丝印 KEY_UP / KEY0 / KEY1 / KEY2，正点原子 NANO
 *    官方资料为 KEY0=PC8、KEY1=PC9、KEY2=PD2（低电平有效，上拉输入），
 *    KEY_UP=PA0（高电平有效，下拉输入）。
 * ============================================================================ */
#define KEY_DEBOUNCE_MS                   15U   /* 按键消抖时间（毫秒） */

#define KEY0_GPIO_CLK                     RCC_APB2Periph_GPIOC
#define KEY0_GPIO_PORT                    GPIOC
#define KEY0_GPIO_PIN                     GPIO_Pin_8
#define KEY0_GPIO_MODE                    GPIO_Mode_IPU
#define KEY0_ACTIVE_LEVEL                 0U    /* 低电平按下 */

#define KEY1_GPIO_CLK                     RCC_APB2Periph_GPIOC
#define KEY1_GPIO_PORT                    GPIOC
#define KEY1_GPIO_PIN                     GPIO_Pin_9
#define KEY1_GPIO_MODE                    GPIO_Mode_IPU
#define KEY1_ACTIVE_LEVEL                 0U    /* 低电平按下 */

#define KEY2_GPIO_CLK                     RCC_APB2Periph_GPIOD
#define KEY2_GPIO_PORT                    GPIOD
#define KEY2_GPIO_PIN                     GPIO_Pin_2
#define KEY2_GPIO_MODE                    GPIO_Mode_IPU
#define KEY2_ACTIVE_LEVEL                 0U    /* 低电平按下 */

#define KEY_UP_GPIO_CLK                   RCC_APB2Periph_GPIOA
#define KEY_UP_GPIO_PORT                  GPIOA
#define KEY_UP_GPIO_PIN                   GPIO_Pin_0
#define KEY_UP_GPIO_MODE                  GPIO_Mode_IPD
#define KEY_UP_ACTIVE_LEVEL               1U    /* 高电平按下 */

/* ============================================================================
 * 5. 8 位数码管（74HC595 段选 + 74HC138 位选）配置  [待实机核对段码极性与位序]
 *    依据：开发板顶部可见 LEDSEG1+LEDSEG2 共 8 位数码管及 U6/U7 两颗 16 脚
 *    驱动芯片与 R21~R29 限流电阻；正点原子 NANO 官方资料为：
 *      74HC595：DS=PB3、LCLK=PB4、SCK=PB5（必须关闭 JTAG 释放 PB3/PB4）
 *      74HC138：A0=PC10、A1=PC11、A2=PC12
 * ============================================================================ */
#define SMG_DIGIT_COUNT                   8U
#define SMG_RELEASE_JTAG                  1U    /* 1 = 关闭 JTAG 仅保留 SWD，释放 PB3/PB4 */

/* 74HC595 段选控制引脚 */
#define SMG_595_DS_CLK                    RCC_APB2Periph_GPIOB
#define SMG_595_DS_PORT                   GPIOB
#define SMG_595_DS_PIN                    GPIO_Pin_3

#define SMG_595_LCLK_CLK                  RCC_APB2Periph_GPIOB
#define SMG_595_LCLK_PORT                 GPIOB
#define SMG_595_LCLK_PIN                  GPIO_Pin_4

#define SMG_595_SCK_CLK                   RCC_APB2Periph_GPIOB
#define SMG_595_SCK_PORT                  GPIOB
#define SMG_595_SCK_PIN                   GPIO_Pin_5

/* 74HC138 位选控制引脚 */
#define SMG_138_A0_CLK                    RCC_APB2Periph_GPIOC
#define SMG_138_A0_PORT                   GPIOC
#define SMG_138_A0_PIN                    GPIO_Pin_10

#define SMG_138_A1_CLK                    RCC_APB2Periph_GPIOC
#define SMG_138_A1_PORT                   GPIOC
#define SMG_138_A1_PIN                    GPIO_Pin_11

#define SMG_138_A2_CLK                    RCC_APB2Periph_GPIOC
#define SMG_138_A2_PORT                   GPIOC
#define SMG_138_A2_PIN                    GPIO_Pin_12

/* 数码管硬件适配开关（若实机显示反色/乱码/左右颠倒，仅改以下三行） */
#define SMG_COMMON_ANODE                  0U    /* 0 = 共阴极（默认），1 = 共阳极（段码自动按位取反） */
#define SMG_595_MSB_FIRST                 0U    /* 0 = 低位先行移入（NANO 默认），1 = 高位先行移入 */
#define SMG_DIGIT_REVERSE                 0U    /* 0 = 位0在最左侧（默认），1 = 位0在最右侧 */

/* 数码管动态扫描定时器配置（使用 TIM2，与 PWM 的 TIM3 互不冲突） */
#define SMG_USE_TIM_SCAN                  1U    /* 1 = TIM2 中断自动刷新，0 = 主循环手动调用 BSP_SMG_ScanStep() */
#define SMG_SCAN_TIM                      TIM2
#define SMG_SCAN_TIM_CLK                  RCC_APB1Periph_TIM2
#define SMG_SCAN_TIM_IRQn                 TIM2_IRQn
#define SMG_SCAN_TIM_IRQHandler           TIM2_IRQHandler
#define SMG_SCAN_INTERVAL_MS              2U    /* 单次扫描间隔 2ms，8 位整屏刷新率 62.5Hz */
#define SMG_SCAN_PREEMPT_PRIO             2U
#define SMG_SCAN_SUB_PRIO                 0U

/* ============================================================================
 * 6. 旋转电位器（VR1 -> ADC）引脚与通道配置  [重点待核对项！]
 *    依据：开发板正面 VR1 旋钮 + 右下角跳线（背面丝印 GND/VR/ADC/TPAD，已用
 *    跳线帽短接 VR 与 ADC）；NANO 官方资料中 ADC 与 TPAD 复用 PB1 (ADC1_IN9)。
 *    注意：若万用表或原理图实测为 PA1，请同步修改以下 PORT / PIN / CHANNEL
 *          （改为 GPIOA / GPIO_Pin_1 / ADC_Channel_1）。
 * ============================================================================ */
#define POT_ADC                           ADC1
#define POT_ADC_CLK                       RCC_APB2Periph_ADC1
#define POT_ADC_CLK_DIV                   RCC_PCLK2_Div6  /* 72MHz / 6 = 12MHz <= 14MHz */

#define POT_ADC_GPIO_CLK                  RCC_APB2Periph_GPIOB
#define POT_ADC_GPIO_PORT                 GPIOB
#define POT_ADC_GPIO_PIN                  GPIO_Pin_1
#define POT_ADC_CHANNEL                   ADC_Channel_9

#define POT_ADC_SAMPLE_TIME               ADC_SampleTime_239Cycles5
#define POT_ADC_MAX_RAW                   4095U
#define POT_ADC_VREF_MV                   3300U

/* ============================================================================
 * 7. LED6 PWM 亮度输出配置
 *    依据：LED6 = PC6；STM32F103 中 TIM3_CH1 经完全重映射 GPIO_FullRemap_TIM3
 *    输出到 PC6。PC7(DS7)、PC8(KEY0)、PC9(KEY1) 未配置为 AF_PP 且未使能对应
 *    通道，因此完全重映射不会影响 DS7/KEY0/KEY1 正常作为普通 GPIO 使用。
 * ============================================================================ */
#define PWM_LED6_TIM                      TIM3
#define PWM_LED6_TIM_CLK                  RCC_APB1Periph_TIM3
#define PWM_LED6_TIM_APB2                 0U    /* 0 = APB1 定时器(TIM2~4)，1 = APB2 定时器(TIM1) */
#define PWM_LED6_CHANNEL                  1U    /* 1=CH1, 2=CH2, 3=CH3, 4=CH4 */

#define PWM_LED6_GPIO_CLK                 RCC_APB2Periph_GPIOC
#define PWM_LED6_GPIO_PORT                GPIOC
#define PWM_LED6_GPIO_PIN                 GPIO_Pin_6
#define PWM_LED6_USE_REMAP                1U                  /* 1 = 启用定时器引脚重映射，0 = 不重映射 */
#define PWM_LED6_REMAP                    GPIO_FullRemap_TIM3 /* 重映射宏（仅 PWM_LED6_USE_REMAP == 1 时生效） */

#define PWM_LED6_DEFAULT_FREQ_HZ          1000UL              /* 默认 PWM 频率 1kHz */
#define PWM_LED6_ACTIVE_LOW               1U                  /* 1=低电平有效（适配低电平点亮LED6），0=高电平有效 */
#define PWM_LED6_OC_MODE                  TIM_OCMode_PWM1     /* TIM_OCMode_PWM1 或 TIM_OCMode_PWM2 */

/* ============================================================================
 * 8. 串口（USART1）引脚与通信参数配置
 *    依据：开发板正反面 P5 排针清晰丝印 PA9-RXD、PA10-TXD，且黄色跳线帽已短接。
 * ============================================================================ */
#define UART_PORT                         USART1
#define UART_CLK                          RCC_APB2Periph_USART1
#define UART_CLK_APB2                     1U    /* 1 = APB2(USART1)，0 = APB1(USART2/3) */

#define UART_TX_GPIO_CLK                  RCC_APB2Periph_GPIOA
#define UART_TX_GPIO_PORT                 GPIOA
#define UART_TX_GPIO_PIN                  GPIO_Pin_9

#define UART_RX_GPIO_CLK                  RCC_APB2Periph_GPIOA
#define UART_RX_GPIO_PORT                 GPIOA
#define UART_RX_GPIO_PIN                  GPIO_Pin_10

#define UART_IRQn                         USART1_IRQn
#define UART_IRQHandler                   USART1_IRQHandler
#define UART_PREEMPT_PRIO                 1U
#define UART_SUB_PRIO                     0U

#define UART_DEFAULT_BAUDRATE             115200UL
#define UART_RX_BUF_SIZE                  128U  /* 接收环形缓冲区大小（字节） */
#define UART_TX_PRINTF_BUF_SIZE           128U  /* BSP_UART_Printf 格式化缓冲区大小（字节） */
#define UART_REDIRECT_PRINTF              0U    /* 1 = 重定向标准 fputc 到串口（需配合 MicroLIB） */

#endif /* __BOARD_CONFIG_H */
