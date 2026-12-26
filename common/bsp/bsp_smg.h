/**
 * @file    bsp_smg.h
 * @brief   8 位数码管（74HC595 段选 + 74HC138 位选）动态扫描驱动接口
 * @note    1. 数码管位置编号 pos 为 0 ~ 7（默认 0 为最左侧第 1 位，7 为最右侧第 8 位）。
 *          2. 当 board_config.h 中 SMG_USE_TIM_SCAN == 1 时，初始化后会自动启动 TIM2
 *             每 2ms 刷新一位，主循环即使调用 BSP_Delay_ms() 数码管也不会闪烁或卡住。
 */

#ifndef __BSP_SMG_H
#define __BSP_SMG_H

#include "board_config.h"

/**
 * @brief  初始化 74HC595 与 74HC138 引脚（自动释放 JTAG 占用的 PB3/PB4），
 *         清空显存，并根据 SMG_USE_TIM_SCAN 启动定时器自动动态扫描
 */
void BSP_SMG_Init(void);

/**
 * @brief  清空 8 位数码管显示（全灭）
 */
void BSP_SMG_Clear(void);

/**
 * @brief  将 ASCII 字符转换为共阴段码（bit7..bit0 对应 A,B,C,D,E,F,G,DP）
 * @param  ch  支持 '0'~'9', 'A'~'F', 'U'/'u', 'C'/'c', 'P', 'H', 'L', 'n', 'o', 'r', 't', '-', '_', ' '
 * @retval 对应段码字节，不支持的字符返回 0x00（熄灭）
 */
uint8_t BSP_SMG_EncodeChar(char ch);

/**
 * @brief  直接设置指定位置的原始共阴段码（bit7..bit0 = A..G,DP）
 * @param  pos      位置索引（0 ~ 7，0 为最左第 1 位）
 * @param  raw_seg  共阴段码（驱动层会根据 SMG_COMMON_ANODE 自动适配）
 */
void BSP_SMG_SetRaw(uint8_t pos, uint8_t raw_seg);

/**
 * @brief  在指定位置显示单个字符
 * @param  pos      位置索引（0 ~ 7）
 * @param  ch       要显示的字符
 * @param  with_dp  非 0 = 同时点亮该位小数点，0 = 不点亮小数点
 */
void BSP_SMG_SetChar(uint8_t pos, char ch, uint8_t with_dp);

/**
 * @brief  在指定位置显示单个数字（0 ~ 9 或十六进制 0 ~ 15）
 * @param  pos      位置索引（0 ~ 7）
 * @param  num      数字（0 ~ 15，超出则熄灭）
 * @param  with_dp  非 0 = 点亮小数点，0 = 不点亮
 */
void BSP_SMG_SetDigit(uint8_t pos, uint8_t num, uint8_t with_dp);

/**
 * @brief  整屏显示字符串（最多 8 位，支持内嵌小数点 '.' 依附在前一位上）
 * @param  str  以 '\0' 结尾的字符串，例如 "012U 050"、"135C 100"、"012.5 80"
 * @note   不足 8 位时剩余右侧位置自动清屏（熄灭）
 */
void BSP_SMG_ShowString(const char *str);

/**
 * @brief  在指定区间内右对齐显示整数（方便局部刷新电压、温度、占空比等字段）
 * @param  start_pos     起始位置（0 ~ 7）
 * @param  width         占用位数（1 ~ 8）
 * @param  value         要显示的整数（支持负数）
 * @param  leading_zero  非 0 = 前导补 '0'（如 050），0 = 前导补空格（如 " 50"）
 */
void BSP_SMG_ShowNumber(uint8_t start_pos, uint8_t width, int32_t value, uint8_t leading_zero);

/**
 * @brief  执行一次单步动态扫描（点亮下一位数码管）
 * @note   SMG_USE_TIM_SCAN == 1 时由 TIM2 中断自动调用；
 *         SMG_USE_TIM_SCAN == 0 时需在主循环或外部定时中每 1~2ms 调用一次。
 */
void BSP_SMG_ScanStep(void);

#endif /* __BSP_SMG_H */
