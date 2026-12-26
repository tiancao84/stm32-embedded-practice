/**
 * @file    bsp_adc.h
 * @brief   板载旋转电位器（VR1）ADC1 采样与量程折算驱动接口
 */

#ifndef __BSP_ADC_H
#define __BSP_ADC_H

#include "board_config.h"

/**
 * @brief  初始化电位器引脚为模拟输入，并初始化 ADC1（12 位右对齐、12MHz 时钟、自动校准）
 */
void BSP_ADC_Init(void);

/**
 * @brief  对指定 ADC 通道执行一次单次软件触发采样
 * @param  channel  标准库通道宏（如 ADC_Channel_9、ADC_Channel_1 等）
 * @retval 12 位原始转换结果（0 ~ 4095）
 */
uint16_t BSP_ADC_ReadChannel(uint8_t channel);

/**
 * @brief  读取默认电位器通道（board_config.h 中 POT_ADC_CHANNEL）的单次原始值
 * @retval 12 位原始转换结果（0 ~ 4095）
 */
uint16_t BSP_ADC_ReadRaw(void);

/**
 * @brief  对默认电位器通道连续采样多次取均值（抑制电位器抖动噪声）
 * @param  samples  采样次数（建议 4 ~ 16；传入 0 时按 1 处理）
 * @retval 均值滤波后的 12 位 AD 值（0 ~ 4095）
 */
uint16_t BSP_ADC_ReadAverage(uint8_t samples);

/**
 * @brief  将 12 位 AD 原始值折算为毫伏电压（0 ~ 3300 mV）
 * @param  raw  AD 原始值（0 ~ 4095）
 * @retval 电压值（单位：mV）
 */
uint16_t BSP_ADC_ToMillivolt(uint16_t raw);

/**
 * @brief  将 12 位 AD 原始值折算为伏特电压（0.0f ~ 3.3f V）
 * @param  raw  AD 原始值（0 ~ 4095）
 * @retval 电压值（单位：V）
 */
float BSP_ADC_ToVoltage(uint16_t raw);

/**
 * @brief  将 12 位 AD 原始值线性映射到指定整数区间 [out_min, out_max]（四舍五入）
 * @param  raw      AD 原始值（0 ~ 4095）
 * @param  out_min  AD=0 对应的目标输出值（例如光伏电压 5V 或占空比 0）
 * @param  out_max  AD=4095 对应的目标输出值（例如光伏电压 15V 或占空比 100；允许小于 out_min）
 * @retval 映射后的整数结果
 */
int32_t BSP_ADC_MapRange(uint16_t raw, int32_t out_min, int32_t out_max);

/**
 * @brief  将 12 位 AD 原始值线性映射到指定浮点区间 [out_min, out_max]
 * @param  raw      AD 原始值（0 ~ 4095）
 * @param  out_min  AD=0 对应的目标输出值
 * @param  out_max  AD=4095 对应的目标输出值
 * @retval 映射后的浮点结果
 */
float BSP_ADC_MapRangeFloat(uint16_t raw, float out_min, float out_max);

#endif /* __BSP_ADC_H */
