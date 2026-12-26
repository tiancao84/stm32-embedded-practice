/**
 * @file    bsp_pwm.h
 * @brief   LED6 PWM 亮度调节驱动接口（默认 TIM3_CH1 完全重映射到 PC6）
 */

#ifndef __BSP_PWM_H
#define __BSP_PWM_H

#include "board_config.h"

/**
 * @brief  初始化 LED6 PWM 输出（默认初始占空比为 0%）
 * @param  freq_hz     PWM 频率（Hz）；传入 0 时采用 board_config.h 中的 PWM_LED6_DEFAULT_FREQ_HZ
 * @param  active_low  有效电平极性：1 = 低电平有效（适配低电平点亮 LED6，占空比越大越亮）；
 *                     0 = 高电平有效（若子题要求反相输出可直接设为 0）
 * @note   若同时调用 BSP_LED_Init()，请先调 BSP_LED_Init()，再调 BSP_PWM_Init()，
 *         确保 PC6 最终工作在复用推挽输出模式（AF_PP）。
 */
void BSP_PWM_Init(uint32_t freq_hz, uint8_t active_low);

/**
 * @brief  设置 PWM 占空比（整数百分比 0 ~ 100）
 * @param  duty_percent  占空比（0 ~ 100，超过 100 自动限幅为 100）
 */
void BSP_PWM_SetDuty(uint8_t duty_percent);

/**
 * @brief  设置高精度 PWM 占空比（千分比 0 ~ 1000，分辨率 0.1%，适合平滑呼吸灯）
 * @param  duty_permille  占空比（0 ~ 1000，超过 1000 自动限幅为 1000）
 */
void BSP_PWM_SetDutyPermille(uint16_t duty_permille);

/**
 * @brief  获取当前已设置的整数占空比（0 ~ 100）
 * @retval 当前占空比百分比
 */
uint8_t BSP_PWM_GetDuty(void);

/**
 * @brief  动态修改 PWM 输出频率（自动按当前占空比重新计算比较寄存器 CCR）
 * @param  freq_hz  新的 PWM 频率（Hz，建议范围 20Hz ~ 50kHz）
 */
void BSP_PWM_SetFreq(uint32_t freq_hz);

/**
 * @brief  动态切换 PWM 有效电平极性（满足机考子题切换高/低有效电平要求）
 * @param  active_low  1 = 低电平有效（TIM_OCPolarity_Low），0 = 高电平有效（TIM_OCPolarity_High）
 */
void BSP_PWM_SetPolarity(uint8_t active_low);

/**
 * @brief  开启或关闭 PWM 通道输出
 * @param  enable  非 0 = 使能输出，0 = 关闭输出
 */
void BSP_PWM_Enable(uint8_t enable);

#endif /* __BSP_PWM_H */
