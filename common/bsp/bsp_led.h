/**
 * @file    bsp_led.h
 * @brief   板载 8 路 LED（DS0 ~ DS7）驱动接口
 */

#ifndef __BSP_LED_H
#define __BSP_LED_H

#include "board_config.h"

/**
 * @brief  初始化全部 8 个 LED（DS0~DS7）为推挽输出，默认全部熄灭
 * @note   若同时使用 PWM 控制 LED6 亮度，请先调用 BSP_LED_Init()，再调用 BSP_PWM_Init()，
 *         由 PWM 接管 LED6(PC6) 引脚为复用推挽输出。
 */
void BSP_LED_Init(void);

/**
 * @brief  将单个 LED 引脚重新配置为普通推挽输出（例如从 PWM 切换回普通开关控制时）
 * @param  led_idx  LED 编号（0 ~ 7，对应 DS0 ~ DS7）
 */
void BSP_LED_InitSingle(uint8_t led_idx);

/**
 * @brief  点亮指定 LED
 * @param  led_idx  LED 编号（0 ~ 7）
 */
void BSP_LED_On(uint8_t led_idx);

/**
 * @brief  熄灭指定 LED
 * @param  led_idx  LED 编号（0 ~ 7）
 */
void BSP_LED_Off(uint8_t led_idx);

/**
 * @brief  翻转指定 LED 状态
 * @param  led_idx  LED 编号（0 ~ 7）
 */
void BSP_LED_Toggle(uint8_t led_idx);

/**
 * @brief  按布尔值设置指定 LED 状态
 * @param  led_idx  LED 编号（0 ~ 7）
 * @param  on       非 0 = 点亮，0 = 熄灭
 */
void BSP_LED_Set(uint8_t led_idx, uint8_t on);

/**
 * @brief  通过 8 位掩码一次性设置 DS0 ~ DS7 亮灭
 * @param  mask  bit0 对应 DS0 ... bit7 对应 DS7（1 = 亮，0 = 灭）
 */
void BSP_LED_SetMask(uint8_t mask);

/**
 * @brief  点亮全部 LED
 */
void BSP_LED_AllOn(void);

/**
 * @brief  熄灭全部 LED
 */
void BSP_LED_AllOff(void);

/**
 * @brief  让指定 LED 按固定间隔闪烁指定次数（例如题目四：闪烁 3 次，明暗间隔 1000ms）
 * @param  led_idx      LED 编号（0 ~ 7）
 * @param  times        闪烁次数
 * @param  interval_ms  亮/灭各保持的时间（毫秒）
 */
void BSP_LED_Blink(uint8_t led_idx, uint8_t times, uint32_t interval_ms);

#endif /* __BSP_LED_H */
