/**
 * @file    bsp_delay.h
 * @brief   基于 SysTick 的精确微秒/毫秒延时与系统毫秒时基驱动接口
 */

#ifndef __BSP_DELAY_H
#define __BSP_DELAY_H

#include "board_config.h"

/**
 * @brief  初始化 SysTick 为 1ms 周期中断，同时配置 NVIC 优先级分组
 * @note   建议在 main() 最开始调用一次，其它依赖延时的模块可随后初始化
 */
void BSP_Delay_Init(void);

/**
 * @brief  获取系统上电以来的毫秒计数值（每 1ms 自增，可用于非阻塞定时）
 * @retval 当前毫秒时间戳（uint32_t，约 49.7 天回绕一次）
 */
uint32_t BSP_Delay_GetTick(void);

/**
 * @brief  微秒级阻塞延时（基于 SysTick 硬件计数器差值，不干扰 1ms 中断）
 * @param  us  延时时长（微秒）
 */
void BSP_Delay_us(uint32_t us);

/**
 * @brief  毫秒级阻塞延时（等待 SysTick 毫秒时基，期间不阻塞外设中断和数码管刷新）
 * @param  ms  延时时长（毫秒）
 * @note   请勿在优先级高于或等于 SysTick 的中断服务函数中调用本函数
 */
void BSP_Delay_ms(uint32_t ms);

/**
 * @brief  SysTick 1ms 中断回调入口
 * @note   当 board_config.h 中 BSP_DELAY_DEFINE_SYSTICK_HANDLER == 0 时，
 *         需由外部工程在 SysTick_Handler() 中调用此函数
 */
void BSP_Delay_TickISR(void);

#endif /* __BSP_DELAY_H */
