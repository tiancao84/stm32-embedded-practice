/**
 * @file    bsp_key.c
 * @brief   板载独立按键（KEY0 / KEY1 / KEY2 / KEY_UP）驱动实现
 */

#include "bsp_key.h"
#include "bsp_delay.h"

/* 内部辅助：按优先级顺序读取当前按下的原始按键（无消抖） */
static BSP_Key_t s_key_read_raw(void)
{
    if (BSP_KEY_IsPressed(KEY_0) != 0U)
    {
        return KEY_0;
    }
    if (BSP_KEY_IsPressed(KEY_1) != 0U)
    {
        return KEY_1;
    }
    if (BSP_KEY_IsPressed(KEY_2) != 0U)
    {
        return KEY_2;
    }
    if (BSP_KEY_IsPressed(KEY_UP) != 0U)
    {
        return KEY_UP;
    }
    return KEY_NONE;
}

void BSP_KEY_Init(void)
{
    GPIO_InitTypeDef gpio_init;

    RCC_APB2PeriphClockCmd(KEY0_GPIO_CLK | KEY1_GPIO_CLK | KEY2_GPIO_CLK | KEY_UP_GPIO_CLK, ENABLE);

    /* KEY0（PC8，上拉输入） */
    gpio_init.GPIO_Pin  = KEY0_GPIO_PIN;
    gpio_init.GPIO_Mode = KEY0_GPIO_MODE;
    GPIO_Init(KEY0_GPIO_PORT, &gpio_init);

    /* KEY1（PC9，上拉输入） */
    gpio_init.GPIO_Pin  = KEY1_GPIO_PIN;
    gpio_init.GPIO_Mode = KEY1_GPIO_MODE;
    GPIO_Init(KEY1_GPIO_PORT, &gpio_init);

    /* KEY2（PD2，上拉输入） */
    gpio_init.GPIO_Pin  = KEY2_GPIO_PIN;
    gpio_init.GPIO_Mode = KEY2_GPIO_MODE;
    GPIO_Init(KEY2_GPIO_PORT, &gpio_init);

    /* KEY_UP（PA0，下拉输入） */
    gpio_init.GPIO_Pin  = KEY_UP_GPIO_PIN;
    gpio_init.GPIO_Mode = KEY_UP_GPIO_MODE;
    GPIO_Init(KEY_UP_GPIO_PORT, &gpio_init);
}

uint8_t BSP_KEY_IsPressed(BSP_Key_t key)
{
    uint8_t bit_val;

    switch (key)
    {
        case KEY_0:
            bit_val = GPIO_ReadInputDataBit(KEY0_GPIO_PORT, KEY0_GPIO_PIN);
            return (bit_val == KEY0_ACTIVE_LEVEL) ? 1U : 0U;

        case KEY_1:
            bit_val = GPIO_ReadInputDataBit(KEY1_GPIO_PORT, KEY1_GPIO_PIN);
            return (bit_val == KEY1_ACTIVE_LEVEL) ? 1U : 0U;

        case KEY_2:
            bit_val = GPIO_ReadInputDataBit(KEY2_GPIO_PORT, KEY2_GPIO_PIN);
            return (bit_val == KEY2_ACTIVE_LEVEL) ? 1U : 0U;

        case KEY_UP:
            bit_val = GPIO_ReadInputDataBit(KEY_UP_GPIO_PORT, KEY_UP_GPIO_PIN);
            return (bit_val == KEY_UP_ACTIVE_LEVEL) ? 1U : 0U;

        default:
            return 0U;
    }
}

BSP_Key_t BSP_KEY_Scan(uint8_t continuous_mode)
{
    static uint8_t s_key_up_flag = 1U;
    BSP_Key_t key;

    if (continuous_mode != 0U)
    {
        s_key_up_flag = 1U;
    }

    key = s_key_read_raw();
    if ((s_key_up_flag != 0U) && (key != KEY_NONE))
    {
        BSP_Delay_ms(KEY_DEBOUNCE_MS);
        s_key_up_flag = 0U;
        key = s_key_read_raw();
        if (key != KEY_NONE)
        {
            return key;
        }
    }
    else if (key == KEY_NONE)
    {
        s_key_up_flag = 1U;
    }

    return KEY_NONE;
}

BSP_Key_t BSP_KEY_ScanNonBlocking(void)
{
    static uint8_t   s_state = 0U;      /* 0=空闲, 1=消抖等待, 2=等待松手 */
    static BSP_Key_t s_candidate = KEY_NONE;
    static uint32_t  s_press_tick = 0U;

    BSP_Key_t raw = s_key_read_raw();
    uint32_t  now = BSP_Delay_GetTick();

    switch (s_state)
    {
        case 0U: /* 空闲态：检测到任意按键按下则进入消抖计时 */
            if (raw != KEY_NONE)
            {
                s_candidate  = raw;
                s_press_tick = now;
                s_state      = 1U;
            }
            break;

        case 1U: /* 消抖态：超过消抖时间且仍保持按下则确认触发 */
            if (raw == KEY_NONE)
            {
                s_state = 0U;
            }
            else if ((uint32_t)(now - s_press_tick) >= KEY_DEBOUNCE_MS)
            {
                s_state = 2U;
                return (raw == s_candidate) ? raw : s_candidate;
            }
            break;

        case 2U: /* 已触发态：等待全部按键释放后回到空闲态 */
            if (raw == KEY_NONE)
            {
                s_state = 0U;
            }
            break;

        default:
            s_state = 0U;
            break;
    }

    return KEY_NONE;
}
