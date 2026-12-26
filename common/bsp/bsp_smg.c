/**
 * @file    bsp_smg.c
 * @brief   8 位数码管（74HC595 段选 + 74HC138 位选）动态扫描驱动实现
 */

#include "bsp_smg.h"

/* 小数点 DP 位于共阴段码的 bit0 */
#define SMG_DP_BIT   0x01U

/* 8 位数码管显存（保存共阴段码：bit7..bit0 = A,B,C,D,E,F,G,DP） */
static volatile uint8_t s_smg_buf[SMG_DIGIT_COUNT] = { 0U };

/* 当前动态扫描位置索引（0 ~ 7） */
static volatile uint8_t s_scan_idx = 0U;

/* 十六进制数字 0~F 共阴段码表（正点原子 NANO 标准位序：A=bit7 .. G=bit1, DP=bit0） */
static const uint8_t s_hex_seg[16] = {
    0xFCU, /* 0: A B C D E F   */
    0x60U, /* 1:   B C         */
    0xDAU, /* 2: A B   D E   G */
    0xF2U, /* 3: A B C D     G */
    0x66U, /* 4:   B C     F G */
    0xB6U, /* 5: A   C D   F G */
    0xBEU, /* 6: A   C D E F G */
    0xE0U, /* 7: A B C         */
    0xFEU, /* 8: A B C D E F G */
    0xF6U, /* 9: A B C D   F G */
    0xEEU, /* A: A B C   E F G */
    0x3EU, /* b:     C D E F G */
    0x9CU, /* C: A     D E F   */
    0x7AU, /* d:   B C D E   G */
    0x9EU, /* E: A     D E F G */
    0x8EU  /* F: A       E F G */
};

/* 74HC595 短脉冲延时（约 0.2~0.3us，远低于 74HC595 最高时钟且不占用中断过久） */
static void s_smg_short_delay(void)
{
    volatile uint8_t n = 12U;
    while (n > 0U)
    {
        n--;
    }
}

/* 向 74HC595 串行移入 1 字节并锁存输出 */
static void s_hc595_write_and_latch(uint8_t seg_data)
{
    uint8_t i;
    uint8_t out_byte;

#if (SMG_COMMON_ANODE == 1U)
    out_byte = (uint8_t)(~seg_data);
#else
    out_byte = seg_data;
#endif

    for (i = 0U; i < 8U; i++)
    {
        uint8_t bit_val;
#if (SMG_595_MSB_FIRST == 1U)
        bit_val = (uint8_t)((out_byte >> (7U - i)) & 0x01U);
#else
        bit_val = (uint8_t)((out_byte >> i) & 0x01U);
#endif
        if (bit_val != 0U)
        {
            GPIO_SetBits(SMG_595_DS_PORT, SMG_595_DS_PIN);
        }
        else
        {
            GPIO_ResetBits(SMG_595_DS_PORT, SMG_595_DS_PIN);
        }

        /* SCK 上升沿将 DS 移入 74HC595 移位寄存器 */
        GPIO_ResetBits(SMG_595_SCK_PORT, SMG_595_SCK_PIN);
        s_smg_short_delay();
        GPIO_SetBits(SMG_595_SCK_PORT, SMG_595_SCK_PIN);
        s_smg_short_delay();
    }

    /* LCLK 上升沿将移位寄存器内容锁存到并行输出端 */
    GPIO_ResetBits(SMG_595_LCLK_PORT, SMG_595_LCLK_PIN);
    s_smg_short_delay();
    GPIO_SetBits(SMG_595_LCLK_PORT, SMG_595_LCLK_PIN);
    s_smg_short_delay();
    GPIO_ResetBits(SMG_595_LCLK_PORT, SMG_595_LCLK_PIN);
}

/* 通过 74HC138 译码选中第 digit 位（0 ~ 7） */
static void s_hc138_select_digit(uint8_t digit)
{
    uint8_t hw_digit;

    digit &= 0x07U;
#if (SMG_DIGIT_REVERSE == 1U)
    hw_digit = (uint8_t)((SMG_DIGIT_COUNT - 1U) - digit);
#else
    hw_digit = digit;
#endif

    if ((hw_digit & 0x01U) != 0U)
    {
        GPIO_SetBits(SMG_138_A0_PORT, SMG_138_A0_PIN);
    }
    else
    {
        GPIO_ResetBits(SMG_138_A0_PORT, SMG_138_A0_PIN);
    }

    if ((hw_digit & 0x02U) != 0U)
    {
        GPIO_SetBits(SMG_138_A1_PORT, SMG_138_A1_PIN);
    }
    else
    {
        GPIO_ResetBits(SMG_138_A1_PORT, SMG_138_A1_PIN);
    }

    if ((hw_digit & 0x04U) != 0U)
    {
        GPIO_SetBits(SMG_138_A2_PORT, SMG_138_A2_PIN);
    }
    else
    {
        GPIO_ResetBits(SMG_138_A2_PORT, SMG_138_A2_PIN);
    }
}

#if (SMG_USE_TIM_SCAN == 1U)
/* 初始化 TIM2 用于数码管动态扫描中断 */
static void s_smg_tim_init(void)
{
    TIM_TimeBaseInitTypeDef tim_init;
    NVIC_InitTypeDef        nvic_init;
    uint32_t                tim_clk_hz;
    uint16_t                psc;
    uint16_t                arr;

    RCC_APB1PeriphClockCmd(SMG_SCAN_TIM_CLK, ENABLE);

    /* 72MHz 主频下 APB1 为 2 分频(36MHz)，定时器时钟自动倍频为 72MHz */
    tim_clk_hz = (SystemCoreClock != 0U) ? SystemCoreClock : BOARD_SYSCLK_HZ;
    psc = (uint16_t)((tim_clk_hz / 10000UL) - 1UL);       /* 分频至 10kHz（0.1ms/拍） */
    arr = (uint16_t)((SMG_SCAN_INTERVAL_MS * 10UL) - 1UL); /* 默认 2ms 触发一次中断 */

    tim_init.TIM_Period        = arr;
    tim_init.TIM_Prescaler     = psc;
    tim_init.TIM_ClockDivision = TIM_CKD_DIV1;
    tim_init.TIM_CounterMode   = TIM_CounterMode_Up;
    TIM_TimeBaseInit(SMG_SCAN_TIM, &tim_init);

    TIM_ClearFlag(SMG_SCAN_TIM, TIM_FLAG_Update);
    TIM_ITConfig(SMG_SCAN_TIM, TIM_IT_Update, ENABLE);

    nvic_init.NVIC_IRQChannel                   = SMG_SCAN_TIM_IRQn;
    nvic_init.NVIC_IRQChannelPreemptionPriority = SMG_SCAN_PREEMPT_PRIO;
    nvic_init.NVIC_IRQChannelSubPriority        = SMG_SCAN_SUB_PRIO;
    nvic_init.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&nvic_init);

    TIM_Cmd(SMG_SCAN_TIM, ENABLE);
}
#endif

void BSP_SMG_Init(void)
{
    GPIO_InitTypeDef gpio_init;

    /* 开启 74HC595、74HC138 及 AFIO 时钟 */
    RCC_APB2PeriphClockCmd(SMG_595_DS_CLK | SMG_595_LCLK_CLK | SMG_595_SCK_CLK |
                           SMG_138_A0_CLK | SMG_138_A1_CLK   | SMG_138_A2_CLK  |
                           RCC_APB2Periph_AFIO,
                           ENABLE);

#if (SMG_RELEASE_JTAG == 1U)
    /* 关键：PB3/PB4 上电默认为 JTAG 调试口，必须关闭 JTAG（保留 SWD）才能正常驱动 74HC595 */
    GPIO_PinRemapConfig(GPIO_Remap_SWJ_JTAGDisable, ENABLE);
#endif

    gpio_init.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio_init.GPIO_Speed = GPIO_Speed_50MHz;

    /* 初始化 74HC595 引脚 */
    gpio_init.GPIO_Pin = SMG_595_DS_PIN;
    GPIO_Init(SMG_595_DS_PORT, &gpio_init);

    gpio_init.GPIO_Pin = SMG_595_LCLK_PIN;
    GPIO_Init(SMG_595_LCLK_PORT, &gpio_init);

    gpio_init.GPIO_Pin = SMG_595_SCK_PIN;
    GPIO_Init(SMG_595_SCK_PORT, &gpio_init);

    /* 初始化 74HC138 引脚 */
    gpio_init.GPIO_Pin = SMG_138_A0_PIN;
    GPIO_Init(SMG_138_A0_PORT, &gpio_init);

    gpio_init.GPIO_Pin = SMG_138_A1_PIN;
    GPIO_Init(SMG_138_A1_PORT, &gpio_init);

    gpio_init.GPIO_Pin = SMG_138_A2_PIN;
    GPIO_Init(SMG_138_A2_PORT, &gpio_init);

    BSP_SMG_Clear();
    s_scan_idx = 0U;
    s_hc595_write_and_latch(0x00U);

#if (SMG_USE_TIM_SCAN == 1U)
    s_smg_tim_init();
#endif
}

void BSP_SMG_Clear(void)
{
    uint8_t i;
    for (i = 0U; i < SMG_DIGIT_COUNT; i++)
    {
        s_smg_buf[i] = 0x00U;
    }
}

uint8_t BSP_SMG_EncodeChar(char ch)
{
    if ((ch >= '0') && (ch <= '9'))
    {
        return s_hex_seg[(uint8_t)(ch - '0')];
    }

    switch (ch)
    {
        case 'A':
        case 'a': return 0xEEU; /* A */
        case 'B':
        case 'b': return 0x3EU; /* b */
        case 'C': return 0x9CU; /* C（题目二 35C 使用） */
        case 'c': return 0x1AU; /* c */
        case 'D':
        case 'd': return 0x7AU; /* d */
        case 'E':
        case 'e': return 0x9EU; /* E */
        case 'F':
        case 'f': return 0x8EU; /* F */
        case 'H': return 0x6EU; /* H */
        case 'h': return 0x2EU; /* h */
        case 'L':
        case 'l': return 0x1CU; /* L */
        case 'N':
        case 'n': return 0x2AU; /* n */
        case 'O': return 0xFCU; /* O */
        case 'o': return 0x3AU; /* o */
        case 'P':
        case 'p': return 0xCEU; /* P */
        case 'R':
        case 'r': return 0x0AU; /* r */
        case 'T':
        case 't': return 0x1EU; /* t */
        case 'U': return 0x7CU; /* U（题目一 12U 使用） */
        case 'u': return 0x38U; /* u */
        case '-': return 0x02U; /* 负号/中横线 */
        case '_': return 0x10U; /* 下划线 */
        case '.': return 0x01U; /* 单独小数点 */
        case ' ':
        default:  return 0x00U; /* 空白熄灭 */
    }
}

void BSP_SMG_SetRaw(uint8_t pos, uint8_t raw_seg)
{
    if (pos >= SMG_DIGIT_COUNT)
    {
        return;
    }
    s_smg_buf[pos] = raw_seg;
}

void BSP_SMG_SetChar(uint8_t pos, char ch, uint8_t with_dp)
{
    uint8_t seg;

    if (pos >= SMG_DIGIT_COUNT)
    {
        return;
    }

    seg = BSP_SMG_EncodeChar(ch);
    if (with_dp != 0U)
    {
        seg |= SMG_DP_BIT;
    }
    s_smg_buf[pos] = seg;
}

void BSP_SMG_SetDigit(uint8_t pos, uint8_t num, uint8_t with_dp)
{
    uint8_t seg;

    if (pos >= SMG_DIGIT_COUNT)
    {
        return;
    }

    seg = (num < 16U) ? s_hex_seg[num] : 0x00U;
    if (with_dp != 0U)
    {
        seg |= SMG_DP_BIT;
    }
    s_smg_buf[pos] = seg;
}

void BSP_SMG_ShowString(const char *str)
{
    uint8_t pos = 0U;
    uint8_t tmp[SMG_DIGIT_COUNT];
    uint8_t i;

    for (i = 0U; i < SMG_DIGIT_COUNT; i++)
    {
        tmp[i] = 0x00U;
    }

    if (str != 0)
    {
        while ((*str != '\0') && (pos < SMG_DIGIT_COUNT))
        {
            if ((*str == '.') && (pos > 0U) && ((tmp[pos - 1U] & SMG_DP_BIT) == 0U))
            {
                /* 小数点自动叠加到前一位字符上，不额外占位数 */
                tmp[pos - 1U] |= SMG_DP_BIT;
            }
            else
            {
                tmp[pos] = BSP_SMG_EncodeChar(*str);
                pos++;
            }
            str++;
        }
    }

    /* 统一写入显存 */
    for (i = 0U; i < SMG_DIGIT_COUNT; i++)
    {
        s_smg_buf[i] = tmp[i];
    }
}

void BSP_SMG_ShowNumber(uint8_t start_pos, uint8_t width, int32_t value, uint8_t leading_zero)
{
    uint8_t  neg = 0U;
    uint32_t abs_val;
    uint8_t  i;
    uint8_t  end_pos;

    if ((start_pos >= SMG_DIGIT_COUNT) || (width == 0U))
    {
        return;
    }
    if ((start_pos + width) > SMG_DIGIT_COUNT)
    {
        width = (uint8_t)(SMG_DIGIT_COUNT - start_pos);
    }

    if (value < 0)
    {
        neg = 1U;
        abs_val = (uint32_t)(-value);
    }
    else
    {
        abs_val = (uint32_t)value;
    }

    end_pos = (uint8_t)(start_pos + width - 1U);

    /* 从右向左逐位填充 */
    for (i = 0U; i < width; i++)
    {
        uint8_t cur_pos = (uint8_t)(end_pos - i);

        if ((i == 0U) || (abs_val > 0U))
        {
            s_smg_buf[cur_pos] = s_hex_seg[abs_val % 10U];
            abs_val /= 10U;
        }
        else if (neg != 0U)
        {
            s_smg_buf[cur_pos] = BSP_SMG_EncodeChar('-');
            neg = 0U;
        }
        else if (leading_zero != 0U)
        {
            s_smg_buf[cur_pos] = s_hex_seg[0];
        }
        else
        {
            s_smg_buf[cur_pos] = 0x00U;
        }
    }
}

void BSP_SMG_ScanStep(void)
{
    uint8_t cur_idx = s_scan_idx;

    /* 消影三步法：1) 先关闭全部段码 -> 2) 切换 74HC138 位选 -> 3) 输出新位段码 */
    s_hc595_write_and_latch(0x00U);
    s_hc138_select_digit(cur_idx);
    s_hc595_write_and_latch(s_smg_buf[cur_idx]);

    cur_idx++;
    if (cur_idx >= SMG_DIGIT_COUNT)
    {
        cur_idx = 0U;
    }
    s_scan_idx = cur_idx;
}

#if (SMG_USE_TIM_SCAN == 1U)
/**
 * @brief  数码管扫描定时器中断服务函数（默认 TIM2_IRQHandler）
 */
void SMG_SCAN_TIM_IRQHandler(void)
{
    if (TIM_GetITStatus(SMG_SCAN_TIM, TIM_IT_Update) != RESET)
    {
        TIM_ClearITPendingBit(SMG_SCAN_TIM, TIM_IT_Update);
        BSP_SMG_ScanStep();
    }
}
#endif
