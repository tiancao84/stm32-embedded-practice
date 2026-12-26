/**
 * @file    bsp_key.h
 * @brief   板载独立按键（KEY0 / KEY1 / KEY2 / KEY_UP）驱动接口
 */

#ifndef __BSP_KEY_H
#define __BSP_KEY_H

#include "board_config.h"

/**
 * @brief  按键编号枚举
 */
typedef enum
{
    KEY_NONE = 0,   /* 无按键按下 */
    KEY_0    = 1,   /* 板载丝印 KEY0（PC8，低电平有效） */
    KEY_1    = 2,   /* 板载丝印 KEY1（PC9，低电平有效） */
    KEY_2    = 3,   /* 板载丝印 KEY2（PD2，低电平有效） */
    KEY_UP   = 4    /* 板载丝印 KEY_UP（PA0，高电平有效） */
} BSP_Key_t;

/**
 * @brief  初始化 4 个独立按键引脚（KEY0/1/2 上拉输入，KEY_UP 下拉输入）
 */
void BSP_KEY_Init(void);

/**
 * @brief  直接读取指定按键当前的瞬时物理状态（无消抖）
 * @param  key  按键枚举（KEY_0 / KEY_1 / KEY_2 / KEY_UP）
 * @retval 1 = 当前处于按下电平，0 = 未按下
 */
uint8_t BSP_KEY_IsPressed(BSP_Key_t key);

/**
 * @brief  经典阻塞消抖按键扫描（适合简单主循环）
 * @param  continuous_mode  0 = 不支持连按（松手后才允许下一次触发）；1 = 支持连按
 * @retval 触发的按键枚举，无按键返回 KEY_NONE
 */
BSP_Key_t BSP_KEY_Scan(uint8_t continuous_mode);

/**
 * @brief  非阻塞状态机按键扫描（依赖 BSP_Delay_GetTick()，不阻塞串口与主循环）
 * @retval 消抖确认按下瞬间返回对应按键枚举（单次触发），其余时刻返回 KEY_NONE
 */
BSP_Key_t BSP_KEY_ScanNonBlocking(void);

#endif /* __BSP_KEY_H */
