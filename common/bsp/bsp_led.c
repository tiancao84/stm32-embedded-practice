/**
 * @file    bsp_led.c
 * @brief   板载 8 路 LED（DS0 ~ DS7）驱动实现
 */

#include "bsp_led.h"
#include "bsp_delay.h"

/* 单个 LED 硬件描述结构体，所有信息均来自 board_config.h */
typedef struct
{
    uint32_t      rcc_clk;
    GPIO_TypeDef *port;
    uint16_t      pin;
} BSP_LED_Hw_t;

static const BSP_LED_Hw_t s_led_hw[LED_COUNT] = {
    { LED0_GPIO_CLK, LED0_GPIO_PORT, LED0_GPIO_PIN },
    { LED1_GPIO_CLK, LED1_GPIO_PORT, LED1_GPIO_PIN },
    { LED2_GPIO_CLK, LED2_GPIO_PORT, LED2_GPIO_PIN },
    { LED3_GPIO_CLK, LED3_GPIO_PORT, LED3_GPIO_PIN },
    { LED4_GPIO_CLK, LED4_GPIO_PORT, LED4_GPIO_PIN },
    { LED5_GPIO_CLK, LED5_GPIO_PORT, LED5_GPIO_PIN },
    { LED6_GPIO_CLK, LED6_GPIO_PORT, LED6_GPIO_PIN },
    { LED7_GPIO_CLK, LED7_GPIO_PORT, LED7_GPIO_PIN }
};

void BSP_LED_InitSingle(uint8_t led_idx)
{
    GPIO_InitTypeDef gpio_init;

    if (led_idx >= LED_COUNT)
    {
        return;
    }

    RCC_APB2PeriphClockCmd(s_led_hw[led_idx].rcc_clk, ENABLE);

    /* 先写熄灭电平再配置为输出，防止上电瞬间闪烁 */
    BSP_LED_Off(led_idx);

    gpio_init.GPIO_Pin   = s_led_hw[led_idx].pin;
    gpio_init.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio_init.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(s_led_hw[led_idx].port, &gpio_init);
}

void BSP_LED_Init(void)
{
    uint8_t i;

    for (i = 0U; i < LED_COUNT; i++)
    {
        BSP_LED_InitSingle(i);
    }
}

void BSP_LED_On(uint8_t led_idx)
{
    if (led_idx >= LED_COUNT)
    {
        return;
    }

#if (LED_ACTIVE_LEVEL == 0U)
    GPIO_ResetBits(s_led_hw[led_idx].port, s_led_hw[led_idx].pin);
#else
    GPIO_SetBits(s_led_hw[led_idx].port, s_led_hw[led_idx].pin);
#endif
}

void BSP_LED_Off(uint8_t led_idx)
{
    if (led_idx >= LED_COUNT)
    {
        return;
    }

#if (LED_ACTIVE_LEVEL == 0U)
    GPIO_SetBits(s_led_hw[led_idx].port, s_led_hw[led_idx].pin);
#else
    GPIO_ResetBits(s_led_hw[led_idx].port, s_led_hw[led_idx].pin);
#endif
}

void BSP_LED_Toggle(uint8_t led_idx)
{
    if (led_idx >= LED_COUNT)
    {
        return;
    }

    if (GPIO_ReadOutputDataBit(s_led_hw[led_idx].port, s_led_hw[led_idx].pin) == Bit_SET)
    {
        GPIO_ResetBits(s_led_hw[led_idx].port, s_led_hw[led_idx].pin);
    }
    else
    {
        GPIO_SetBits(s_led_hw[led_idx].port, s_led_hw[led_idx].pin);
    }
}

void BSP_LED_Set(uint8_t led_idx, uint8_t on)
{
    if (on != 0U)
    {
        BSP_LED_On(led_idx);
    }
    else
    {
        BSP_LED_Off(led_idx);
    }
}

void BSP_LED_SetMask(uint8_t mask)
{
    uint8_t i;

    for (i = 0U; i < LED_COUNT; i++)
    {
        BSP_LED_Set(i, (uint8_t)((mask >> i) & 0x01U));
    }
}

void BSP_LED_AllOn(void)
{
    BSP_LED_SetMask(0xFFU);
}

void BSP_LED_AllOff(void)
{
    BSP_LED_SetMask(0x00U);
}

void BSP_LED_Blink(uint8_t led_idx, uint8_t times, uint32_t interval_ms)
{
    uint8_t i;

    if (led_idx >= LED_COUNT)
    {
        return;
    }

    for (i = 0U; i < times; i++)
    {
        BSP_LED_On(led_idx);
        BSP_Delay_ms(interval_ms);
        BSP_LED_Off(led_idx);
        BSP_Delay_ms(interval_ms);
    }
}
