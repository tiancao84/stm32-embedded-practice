/**
 * @file    bsp_pwm.c
 * @brief   LED6 PWM 亮度调节驱动实现（支持全通道通过 board_config.h 切换）
 */

#include "bsp_pwm.h"

/* 保存当前定时器的重装值 ARR 与占空比（千分比 0~1000） */
static uint16_t s_pwm_arr           = 999U;
static uint16_t s_pwm_duty_permille = 0U;

/* 根据 board_config.h 中 PWM_LED6_CHANNEL 写入对应的 CCR 寄存器 */
static void s_pwm_write_compare(uint16_t ccr)
{
#if (PWM_LED6_CHANNEL == 1U)
    TIM_SetCompare1(PWM_LED6_TIM, ccr);
#elif (PWM_LED6_CHANNEL == 2U)
    TIM_SetCompare2(PWM_LED6_TIM, ccr);
#elif (PWM_LED6_CHANNEL == 3U)
    TIM_SetCompare3(PWM_LED6_TIM, ccr);
#elif (PWM_LED6_CHANNEL == 4U)
    TIM_SetCompare4(PWM_LED6_TIM, ccr);
#else
    #error "PWM_LED6_CHANNEL must be 1, 2, 3, or 4 in board_config.h"
#endif
}

/* 根据当前 ARR 和占空比千分比更新 CCR（1000 对应 ARR+1，保证 100% 满占空比无毛刺） */
static void s_pwm_apply_duty(void)
{
    uint32_t ccr;

    if (s_pwm_duty_permille == 0U)
    {
        ccr = 0UL;
    }
    else if (s_pwm_duty_permille >= 1000U)
    {
        ccr = (uint32_t)s_pwm_arr + 1UL;
    }
    else
    {
        ccr = (((uint32_t)s_pwm_arr + 1UL) * s_pwm_duty_permille + 500UL) / 1000UL;
    }

    if (ccr > 65535UL)
    {
        ccr = 65535UL;
    }
    s_pwm_write_compare((uint16_t)ccr);
}

/* 按目标频率计算最佳 PSC 与 ARR（优先保持 ARR 约 999，兼顾频率精度与 0.1% 占空比分辨率） */
static void s_pwm_calc_psc_arr(uint32_t freq_hz, uint16_t *out_psc, uint16_t *out_arr)
{
    uint32_t tim_clk_hz;
    uint32_t total_ticks;
    uint32_t psc_div;
    uint32_t arr_val;

    tim_clk_hz = (SystemCoreClock != 0U) ? SystemCoreClock : BOARD_SYSCLK_HZ;
    if (freq_hz == 0UL)
    {
        freq_hz = PWM_LED6_DEFAULT_FREQ_HZ;
    }

    total_ticks = tim_clk_hz / freq_hz;
    if (total_ticks < 2UL)
    {
        total_ticks = 2UL;
    }

    if (total_ticks < 1000UL)
    {
        /* 超高频场景：不分频，直接用 ARR 控频 */
        psc_div = 1UL;
        arr_val = total_ticks - 1UL;
    }
    else
    {
        psc_div = total_ticks / 1000UL;
        if (psc_div > 65536UL)
        {
            psc_div = 65536UL;
        }
        arr_val = (total_ticks / psc_div);
        if (arr_val > 0UL)
        {
            arr_val -= 1UL;
        }
        if (arr_val > 65535UL)
        {
            arr_val = 65535UL;
        }
        if (arr_val == 0UL)
        {
            arr_val = 1UL;
        }
    }

    *out_psc = (uint16_t)(psc_div - 1UL);
    *out_arr = (uint16_t)arr_val;
}

void BSP_PWM_Init(uint32_t freq_hz, uint8_t active_low)
{
    GPIO_InitTypeDef        gpio_init;
    TIM_TimeBaseInitTypeDef tb_init;
    TIM_OCInitTypeDef       oc_init;
    uint16_t                psc;
    uint16_t                arr;

    /* 1. 使能定时器、GPIO 及 AFIO 时钟 */
#if (PWM_LED6_TIM_APB2 == 1U)
    RCC_APB2PeriphClockCmd(PWM_LED6_TIM_CLK, ENABLE);
#else
    RCC_APB1PeriphClockCmd(PWM_LED6_TIM_CLK, ENABLE);
#endif
    RCC_APB2PeriphClockCmd(PWM_LED6_GPIO_CLK | RCC_APB2Periph_AFIO, ENABLE);

    /* 2. 配置定时器重映射（ATK-NANO 上 TIM3_CH1 需完全重映射到 PC6/LED6） */
#if (PWM_LED6_USE_REMAP == 1U)
    GPIO_PinRemapConfig(PWM_LED6_REMAP, ENABLE);
#endif

    /* 3. 配置 PWM 引脚为复用推挽输出（不影响同组 PC7/PC8/PC9 作为普通 GPIO 使用） */
    gpio_init.GPIO_Pin   = PWM_LED6_GPIO_PIN;
    gpio_init.GPIO_Mode  = GPIO_Mode_AF_PP;
    gpio_init.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(PWM_LED6_GPIO_PORT, &gpio_init);

    /* 4. 配置定时器时基 */
    s_pwm_calc_psc_arr(freq_hz, &psc, &arr);
    s_pwm_arr = arr;

    tb_init.TIM_Period            = arr;
    tb_init.TIM_Prescaler         = psc;
    tb_init.TIM_ClockDivision     = TIM_CKD_DIV1;
    tb_init.TIM_CounterMode       = TIM_CounterMode_Up;
    tb_init.TIM_RepetitionCounter = 0U;
    TIM_TimeBaseInit(PWM_LED6_TIM, &tb_init);

    /* 5. 配置 PWM 输出比较通道 */
    TIM_OCStructInit(&oc_init);
    oc_init.TIM_OCMode      = PWM_LED6_OC_MODE;
    oc_init.TIM_OutputState = TIM_OutputState_Enable;
    oc_init.TIM_Pulse       = 0U;
    oc_init.TIM_OCPolarity  = (active_low != 0U) ? TIM_OCPolarity_Low : TIM_OCPolarity_High;

#if (PWM_LED6_CHANNEL == 1U)
    TIM_OC1Init(PWM_LED6_TIM, &oc_init);
    TIM_OC1PreloadConfig(PWM_LED6_TIM, TIM_OCPreload_Enable);
#elif (PWM_LED6_CHANNEL == 2U)
    TIM_OC2Init(PWM_LED6_TIM, &oc_init);
    TIM_OC2PreloadConfig(PWM_LED6_TIM, TIM_OCPreload_Enable);
#elif (PWM_LED6_CHANNEL == 3U)
    TIM_OC3Init(PWM_LED6_TIM, &oc_init);
    TIM_OC3PreloadConfig(PWM_LED6_TIM, TIM_OCPreload_Enable);
#elif (PWM_LED6_CHANNEL == 4U)
    TIM_OC4Init(PWM_LED6_TIM, &oc_init);
    TIM_OC4PreloadConfig(PWM_LED6_TIM, TIM_OCPreload_Enable);
#endif

    TIM_ARRPreloadConfig(PWM_LED6_TIM, ENABLE);

#if (PWM_LED6_TIM_APB2 == 1U)
    /* 高级定时器（如 TIM1）需打开主输出使能 MOE */
    TIM_CtrlPWMOutputs(PWM_LED6_TIM, ENABLE);
#endif

    s_pwm_duty_permille = 0U;
    s_pwm_apply_duty();
    TIM_Cmd(PWM_LED6_TIM, ENABLE);
}

void BSP_PWM_SetDuty(uint8_t duty_percent)
{
    if (duty_percent > 100U)
    {
        duty_percent = 100U;
    }
    BSP_PWM_SetDutyPermille((uint16_t)duty_percent * 10U);
}

void BSP_PWM_SetDutyPermille(uint16_t duty_permille)
{
    if (duty_permille > 1000U)
    {
        duty_permille = 1000U;
    }
    s_pwm_duty_permille = duty_permille;
    s_pwm_apply_duty();
}

uint8_t BSP_PWM_GetDuty(void)
{
    return (uint8_t)((s_pwm_duty_permille + 5U) / 10U);
}

void BSP_PWM_SetFreq(uint32_t freq_hz)
{
    uint16_t psc;
    uint16_t arr;

    s_pwm_calc_psc_arr(freq_hz, &psc, &arr);
    s_pwm_arr = arr;

    TIM_PrescalerConfig(PWM_LED6_TIM, psc, TIM_PSCReloadMode_Immediate);
    TIM_SetAutoreload(PWM_LED6_TIM, arr);
    s_pwm_apply_duty();
}

void BSP_PWM_SetPolarity(uint8_t active_low)
{
    uint16_t polarity = (active_low != 0U) ? TIM_OCPolarity_Low : TIM_OCPolarity_High;

#if (PWM_LED6_CHANNEL == 1U)
    TIM_OC1PolarityConfig(PWM_LED6_TIM, polarity);
#elif (PWM_LED6_CHANNEL == 2U)
    TIM_OC2PolarityConfig(PWM_LED6_TIM, polarity);
#elif (PWM_LED6_CHANNEL == 3U)
    TIM_OC3PolarityConfig(PWM_LED6_TIM, polarity);
#elif (PWM_LED6_CHANNEL == 4U)
    TIM_OC4PolarityConfig(PWM_LED6_TIM, polarity);
#endif
}

void BSP_PWM_Enable(uint8_t enable)
{
    uint16_t ccx_state = (enable != 0U) ? TIM_CCx_Enable : TIM_CCx_Disable;

#if (PWM_LED6_CHANNEL == 1U)
    TIM_CCxCmd(PWM_LED6_TIM, TIM_Channel_1, ccx_state);
#elif (PWM_LED6_CHANNEL == 2U)
    TIM_CCxCmd(PWM_LED6_TIM, TIM_Channel_2, ccx_state);
#elif (PWM_LED6_CHANNEL == 3U)
    TIM_CCxCmd(PWM_LED6_TIM, TIM_Channel_3, ccx_state);
#elif (PWM_LED6_CHANNEL == 4U)
    TIM_CCxCmd(PWM_LED6_TIM, TIM_Channel_4, ccx_state);
#endif
}
