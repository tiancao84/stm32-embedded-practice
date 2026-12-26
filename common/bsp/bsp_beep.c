/**
 * @file    bsp_beep.c
 * @brief   板载有源蜂鸣器驱动实现
 */

#include "bsp_beep.h"
#include "bsp_delay.h"

void BSP_BEEP_Init(void)
{
    GPIO_InitTypeDef gpio_init;

    RCC_APB2PeriphClockCmd(BEEP_GPIO_CLK, ENABLE);

    /* 先写入关闭电平，防止初始化瞬间误鸣 */
    BSP_BEEP_Off();

    gpio_init.GPIO_Pin   = BEEP_GPIO_PIN;
    gpio_init.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio_init.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BEEP_GPIO_PORT, &gpio_init);
}

void BSP_BEEP_On(void)
{
#if (BEEP_ACTIVE_LEVEL == 1U)
    GPIO_SetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN);
#else
    GPIO_ResetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN);
#endif
}

void BSP_BEEP_Off(void)
{
#if (BEEP_ACTIVE_LEVEL == 1U)
    GPIO_ResetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN);
#else
    GPIO_SetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN);
#endif
}

void BSP_BEEP_Set(uint8_t on)
{
    if (on != 0U)
    {
        BSP_BEEP_On();
    }
    else
    {
        BSP_BEEP_Off();
    }
}

void BSP_BEEP_Toggle(void)
{
    if (GPIO_ReadOutputDataBit(BEEP_GPIO_PORT, BEEP_GPIO_PIN) == Bit_SET)
    {
        GPIO_ResetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN);
    }
    else
    {
        GPIO_SetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN);
    }
}

void BSP_BEEP_BeepMs(uint32_t duration_ms)
{
    BSP_BEEP_On();
    BSP_Delay_ms(duration_ms);
    BSP_BEEP_Off();
}
