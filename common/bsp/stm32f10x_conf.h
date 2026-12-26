/**
 * @file    stm32f10x_conf.h
 * @brief   STM32F10x 标准外设库配置文件（供四个机考题目工程共用）
 */

#ifndef __STM32F10X_CONF_H
#define __STM32F10X_CONF_H

/* 仅包含 common/StdPeriph/src 中已提供的外设驱动头文件 */
#include "stm32f10x_adc.h"
#include "stm32f10x_gpio.h"
#include "stm32f10x_rcc.h"
#include "stm32f10x_tim.h"
#include "stm32f10x_usart.h"
#include "misc.h"

/* 关闭全断言以节省 Flash 并避免依赖 assert_failed 实现 */
#define assert_param(expr) ((void)0)

#endif /* __STM32F10X_CONF_H */
