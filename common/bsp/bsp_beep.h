/**
 * @file    bsp_beep.h
 * @brief   板载有源蜂鸣器驱动接口
 */

#ifndef __BSP_BEEP_H
#define __BSP_BEEP_H

#include "board_config.h"

/**
 * @brief  初始化蜂鸣器引脚为推挽输出，默认关闭（静音）
 */
void BSP_BEEP_Init(void);

/**
 * @brief  打开蜂鸣器（发声）
 */
void BSP_BEEP_On(void);

/**
 * @brief  关闭蜂鸣器（静音）
 */
void BSP_BEEP_Off(void);

/**
 * @brief  按布尔值控制蜂鸣器开关
 * @param  on  非 0 = 发声，0 = 静音
 */
void BSP_BEEP_Set(uint8_t on);

/**
 * @brief  翻转蜂鸣器状态
 */
void BSP_BEEP_Toggle(void);

/**
 * @brief  蜂鸣器短鸣指定毫秒后自动关闭
 * @param  duration_ms  鸣叫时长（毫秒）
 */
void BSP_BEEP_BeepMs(uint32_t duration_ms);

#endif /* __BSP_BEEP_H */
