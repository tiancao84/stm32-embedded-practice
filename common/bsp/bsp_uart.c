/**
 * @file    bsp_uart.c
 * @brief   板载串口（默认 USART1：PA9/PA10）中断接收与格式化发送驱动实现
 */

#include "bsp_uart.h"
#include "bsp_delay.h"
#include <stdarg.h>
#include <stdio.h>

/* 接收环形缓冲区（单写者 ISR + 单读者主循环） */
static volatile uint8_t  s_rx_buf[UART_RX_BUF_SIZE];
static volatile uint16_t s_rx_head      = 0U;
static volatile uint16_t s_rx_tail      = 0U;
static volatile uint32_t s_last_rx_tick = 0U;

static void s_uart_config_params(uint32_t baudrate)
{
    USART_InitTypeDef usart_init;

    if (baudrate == 0UL)
    {
        baudrate = UART_DEFAULT_BAUDRATE;
    }

    usart_init.USART_BaudRate            = baudrate;
    usart_init.USART_WordLength          = USART_WordLength_8b;
    usart_init.USART_StopBits            = USART_StopBits_1;
    usart_init.USART_Parity              = USART_Parity_No;
    usart_init.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    usart_init.USART_Mode                = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(UART_PORT, &usart_init);
}

void BSP_UART_Init(uint32_t baudrate)
{
    GPIO_InitTypeDef gpio_init;
    NVIC_InitTypeDef nvic_init;

    /* 1. 使能 GPIO 与串口时钟 */
    RCC_APB2PeriphClockCmd(UART_TX_GPIO_CLK | UART_RX_GPIO_CLK, ENABLE);
#if (UART_CLK_APB2 == 1U)
    RCC_APB2PeriphClockCmd(UART_CLK, ENABLE);
#else
    RCC_APB1PeriphClockCmd(UART_CLK, ENABLE);
#endif

    /* 2. 配置 TX 引脚为复用推挽输出，RX 引脚为浮空输入 */
    gpio_init.GPIO_Pin   = UART_TX_GPIO_PIN;
    gpio_init.GPIO_Mode  = GPIO_Mode_AF_PP;
    gpio_init.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(UART_TX_GPIO_PORT, &gpio_init);

    gpio_init.GPIO_Pin   = UART_RX_GPIO_PIN;
    gpio_init.GPIO_Mode  = GPIO_Mode_IN_FLOATING;
    GPIO_Init(UART_RX_GPIO_PORT, &gpio_init);

    /* 3. 配置串口帧格式与波特率 */
    USART_Cmd(UART_PORT, DISABLE);
    s_uart_config_params(baudrate);

    /* 4. 配置接收中断优先级并使能 RXNE 中断 */
    nvic_init.NVIC_IRQChannel                   = UART_IRQn;
    nvic_init.NVIC_IRQChannelPreemptionPriority = UART_PREEMPT_PRIO;
    nvic_init.NVIC_IRQChannelSubPriority        = UART_SUB_PRIO;
    nvic_init.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&nvic_init);

    BSP_UART_ClearRx();
    USART_ITConfig(UART_PORT, USART_IT_RXNE, ENABLE);
    USART_Cmd(UART_PORT, ENABLE);
}

void BSP_UART_SetBaudrate(uint32_t baudrate)
{
    USART_Cmd(UART_PORT, DISABLE);
    s_uart_config_params(baudrate);
    USART_Cmd(UART_PORT, ENABLE);
}

void BSP_UART_SendByte(uint8_t byte)
{
    while (USART_GetFlagStatus(UART_PORT, USART_FLAG_TXE) == RESET)
    {
    }
    USART_SendData(UART_PORT, (uint16_t)byte);
}

void BSP_UART_SendBuf(const uint8_t *buf, uint16_t len)
{
    uint16_t i;

    if (buf == 0)
    {
        return;
    }

    for (i = 0U; i < len; i++)
    {
        BSP_UART_SendByte(buf[i]);
    }
}

void BSP_UART_SendString(const char *str)
{
    if (str == 0)
    {
        return;
    }

    while (*str != '\0')
    {
        BSP_UART_SendByte((uint8_t)(*str));
        str++;
    }
}

void BSP_UART_Printf(const char *fmt, ...)
{
    char    tx_buf[UART_TX_PRINTF_BUF_SIZE];
    va_list args;
    int     len;

    if (fmt == 0)
    {
        return;
    }

    va_start(args, fmt);
    len = vsnprintf(tx_buf, sizeof(tx_buf), fmt, args);
    va_end(args);

    if (len > 0)
    {
        uint16_t send_len = (len >= (int)sizeof(tx_buf))
                            ? (uint16_t)(sizeof(tx_buf) - 1U)
                            : (uint16_t)len;
        BSP_UART_SendBuf((const uint8_t *)tx_buf, send_len);
    }
}

uint16_t BSP_UART_Available(void)
{
    uint16_t head = s_rx_head;
    uint16_t tail = s_rx_tail;

    if (head >= tail)
    {
        return (uint16_t)(head - tail);
    }
    return (uint16_t)(UART_RX_BUF_SIZE - tail + head);
}

uint8_t BSP_UART_ReadByte(uint8_t *out_byte)
{
    uint16_t tail;

    if ((out_byte == 0) || (s_rx_head == s_rx_tail))
    {
        return 0U;
    }

    tail = s_rx_tail;
    *out_byte = s_rx_buf[tail];
    tail++;
    if (tail >= UART_RX_BUF_SIZE)
    {
        tail = 0U;
    }
    s_rx_tail = tail;
    return 1U;
}

uint16_t BSP_UART_ReadLine(char *out_buf, uint16_t max_len)
{
    uint16_t head;
    uint16_t tail;
    uint16_t scan;
    uint8_t  found_eol = 0U;
    uint16_t out_len   = 0U;

    if ((out_buf == 0) || (max_len < 2U))
    {
        return 0U;
    }

    /* 先丢弃行首残留的单独 '\r' 或 '\n'（例如上一行 "\r\n" 残留的 '\n'） */
    while (s_rx_tail != s_rx_head)
    {
        uint8_t ch = s_rx_buf[s_rx_tail];
        if ((ch == '\r') || (ch == '\n'))
        {
            uint16_t next_tail = (uint16_t)(s_rx_tail + 1U);
            if (next_tail >= UART_RX_BUF_SIZE)
            {
                next_tail = 0U;
            }
            s_rx_tail = next_tail;
        }
        else
        {
            break;
        }
    }

    /* 检查缓冲区中是否存在完整的行结束符 '\r' 或 '\n' */
    head = s_rx_head;
    tail = s_rx_tail;
    scan = tail;
    while (scan != head)
    {
        uint8_t ch = s_rx_buf[scan];
        if ((ch == '\r') || (ch == '\n'))
        {
            found_eol = 1U;
            break;
        }
        scan++;
        if (scan >= UART_RX_BUF_SIZE)
        {
            scan = 0U;
        }
    }

    if (found_eol == 0U)
    {
        return 0U;
    }

    /* 拷贝本行内容直到换行符 */
    while (s_rx_tail != head)
    {
        uint8_t ch = s_rx_buf[s_rx_tail];
        uint16_t next_tail = (uint16_t)(s_rx_tail + 1U);
        if (next_tail >= UART_RX_BUF_SIZE)
        {
            next_tail = 0U;
        }
        s_rx_tail = next_tail;

        if ((ch == '\r') || (ch == '\n'))
        {
            /* 若紧跟另一个 '\r'/'\n'（典型 "\r\n"），顺带消费掉 */
            if (s_rx_tail != s_rx_head)
            {
                uint8_t next_ch = s_rx_buf[s_rx_tail];
                if (((ch == '\r') && (next_ch == '\n')) ||
                    ((ch == '\n') && (next_ch == '\r')))
                {
                    uint16_t nt2 = (uint16_t)(s_rx_tail + 1U);
                    if (nt2 >= UART_RX_BUF_SIZE)
                    {
                        nt2 = 0U;
                    }
                    s_rx_tail = nt2;
                }
            }
            break;
        }

        if (out_len < (max_len - 1U))
        {
            out_buf[out_len] = (char)ch;
            out_len++;
        }
    }

    out_buf[out_len] = '\0';
    return out_len;
}

uint16_t BSP_UART_ReadAll(uint8_t *out_buf, uint16_t max_len)
{
    uint16_t count = 0U;
    uint8_t  byte;

    if ((out_buf == 0) || (max_len == 0U))
    {
        return 0U;
    }

    while ((count < max_len) && (BSP_UART_ReadByte(&byte) != 0U))
    {
        out_buf[count] = byte;
        count++;
    }
    return count;
}

uint32_t BSP_UART_GetLastRxTick(void)
{
    return s_last_rx_tick;
}

void BSP_UART_ClearRx(void)
{
    s_rx_tail = s_rx_head;
}

/**
 * @brief  串口接收中断服务函数（默认 USART1_IRQHandler）
 */
void UART_IRQHandler(void)
{
    /* 若发生溢出错误（ORE），先读 SR 和 DR 清除标志，防止串口卡死 */
    if (USART_GetFlagStatus(UART_PORT, USART_FLAG_ORE) != RESET)
    {
        (void)USART_ReceiveData(UART_PORT);
    }

    if (USART_GetITStatus(UART_PORT, USART_IT_RXNE) != RESET)
    {
        uint8_t  data      = (uint8_t)(USART_ReceiveData(UART_PORT) & 0xFFU);
        uint16_t next_head = (uint16_t)(s_rx_head + 1U);

        if (next_head >= UART_RX_BUF_SIZE)
        {
            next_head = 0U;
        }

        /* 缓冲区未满时写入；满则丢弃最新字节保护未读数据 */
        if (next_head != s_rx_tail)
        {
            s_rx_buf[s_rx_head] = data;
            s_rx_head           = next_head;
        }

        s_last_rx_tick = BSP_Delay_GetTick();
    }
}

#if defined(__CC_ARM) && !defined(__MICROLIB)
/* 关闭 Keil ARMCC 半主机模式，防止未勾选 Use MicroLIB 时调用 vsnprintf 导致上板卡死 */
#pragma import(__use_no_semihosting)

struct __FILE
{
    int handle;
};

FILE __stdout;

void _sys_exit(int x)
{
    (void)x;
}
#endif

#if (UART_REDIRECT_PRINTF == 1U)
int fputc(int ch, FILE *f)
{
    (void)f;
    BSP_UART_SendByte((uint8_t)ch);
    return ch;
}
#endif
