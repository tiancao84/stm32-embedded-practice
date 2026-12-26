/**
 * @file    bsp_delay.c
 * @brief   基于 SysTick 的精确微秒/毫秒延时与系统毫秒时基驱动实现
 */

#include "bsp_delay.h"

/* 系统 1ms 递增时基计数器 */
static volatile uint32_t s_systick_ms = 0U;

void BSP_Delay_Init(void)
{
    uint32_t sysclk;

    /* 统一配置全局 NVIC 优先级分组，确保后续各模块中断优先级生效 */
    NVIC_PriorityGroupConfig(BOARD_NVIC_PRIORITY_GROUP);

    sysclk = SystemCoreClock;
    if (sysclk == 0U)
    {
        sysclk = BOARD_SYSCLK_HZ;
    }

    s_systick_ms = 0U;

    /* 配置 SysTick 为 1ms 中断周期 */
    if (SysTick_Config(sysclk / 1000U) == 0U)
    {
        /* 提高 SysTick 中断优先级，保证在主循环及其他外设中断期间计时精确 */
        NVIC_SetPriority(SysTick_IRQn,
                         NVIC_EncodePriority(NVIC_GetPriorityGrouping(),
                                             BOARD_SYSTICK_PREEMPT_PRIO,
                                             BOARD_SYSTICK_SUB_PRIO));
    }
}

uint32_t BSP_Delay_GetTick(void)
{
    return s_systick_ms;
}

void BSP_Delay_us(uint32_t us)
{
    uint32_t ticks_per_us;
    uint32_t reload;
    uint32_t told;
    uint32_t tnow;
    uint32_t tcnt;
    uint32_t target_ticks;

    if (us == 0U)
    {
        return;
    }

    /* 若 SysTick 尚未启动，退化为近似软件空循环，避免死等 */
    if ((SysTick->CTRL & SysTick_CTRL_ENABLE_Msk) == 0U)
    {
        volatile uint32_t loop = us * (BOARD_SYSCLK_HZ / 1000000UL / 6UL);
        while (loop > 0U)
        {
            loop--;
        }
        return;
    }

    ticks_per_us = (SystemCoreClock != 0U) ? (SystemCoreClock / 1000000U)
                                           : (BOARD_SYSCLK_HZ / 1000000UL);
    reload = SysTick->LOAD + 1U;

    /* 分段延时，防止 us 很大时 us * ticks_per_us 发生 uint32_t 乘法溢出 */
    while (us > 0U)
    {
        uint32_t chunk_us = (us > 10000U) ? 10000U : us;
        target_ticks = chunk_us * ticks_per_us;
        told = SysTick->VAL;
        tcnt = 0U;

        while (tcnt < target_ticks)
        {
            tnow = SysTick->VAL;
            if (tnow != told)
            {
                /* SysTick 为向下计数：正常未溢出时 tnow < told，溢出重装时 tnow > told */
                if (tnow < told)
                {
                    tcnt += (told - tnow);
                }
                else
                {
                    tcnt += (reload - tnow + told);
                }
                told = tnow;
            }
        }
        us -= chunk_us;
    }
}

void BSP_Delay_ms(uint32_t ms)
{
    uint32_t start_tick;

    if (ms == 0U)
    {
        return;
    }

    /* 若尚未初始化 SysTick，则使用微秒延时兜底 */
    if ((SysTick->CTRL & SysTick_CTRL_ENABLE_Msk) == 0U)
    {
        while (ms > 0U)
        {
            BSP_Delay_us(1000U);
            ms--;
        }
        return;
    }

    start_tick = s_systick_ms;
    while ((uint32_t)(s_systick_ms - start_tick) < ms)
    {
        /* 空等待，期间 TIM2 数码管刷新与 USART1 接收中断照常运行 */
    }
}

void BSP_Delay_TickISR(void)
{
    s_systick_ms++;
}

#if (BSP_DELAY_DEFINE_SYSTICK_HANDLER == 1)
/**
 * @brief  Cortex-M3 系统滴答定时器中断服务函数
 */
void SysTick_Handler(void)
{
    BSP_Delay_TickISR();
}
#endif
