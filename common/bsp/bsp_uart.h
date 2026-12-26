/**
 * @file    bsp_uart.h
 * @brief   板载串口（默认 USART1：PA9/PA10）中断接收与格式化发送驱动接口
 */

#ifndef __BSP_UART_H
#define __BSP_UART_H

#include "board_config.h"

/**
 * @brief  初始化串口（8N1，开启接收中断 RXNE，清空接收环形缓冲区）
 * @param  baudrate  波特率（如 9600、115200）；传入 0 时使用 UART_DEFAULT_BAUDRATE
 */
void BSP_UART_Init(uint32_t baudrate);

/**
 * @brief  运行时重新设置串口波特率
 * @param  baudrate  新的波特率（如 9600、38400、115200）
 */
void BSP_UART_SetBaudrate(uint32_t baudrate);

/**
 * @brief  阻塞发送单个字节
 * @param  byte  待发送字节
 */
void BSP_UART_SendByte(uint8_t byte);

/**
 * @brief  阻塞发送指定长度的字节数组
 * @param  buf  数据缓冲区首地址
 * @param  len  字节长度
 */
void BSP_UART_SendBuf(const uint8_t *buf, uint16_t len);

/**
 * @brief  阻塞发送以 '\0' 结尾的字符串
 * @param  str  字符串首地址
 */
void BSP_UART_SendString(const char *str);

/**
 * @brief  格式化串口打印（用法同 printf，不依赖 MicroLIB 或半主机模式）
 * @param  fmt  格式控制字符串及可变参数
 */
void BSP_UART_Printf(const char *fmt, ...);

/**
 * @brief  查询接收环形缓冲区中当前未读字节数
 * @retval 未读字节数
 */
uint16_t BSP_UART_Available(void);

/**
 * @brief  从接收缓冲区弹出 1 个字节
 * @param  out_byte  输出字节指针
 * @retval 1 = 成功读到 1 字节，0 = 缓冲区为空
 */
uint8_t BSP_UART_ReadByte(uint8_t *out_byte);

/**
 * @brief  从接收缓冲区读取一整行（以 '\r' 或 '\n' 结尾，自动去除末尾回车换行符）
 * @param  out_buf  接收字符串缓冲区
 * @param  max_len  缓冲区总容量（至少为 2，末尾自动补 '\0'）
 * @retval 读到的有效字符长度；若尚未收到完整一行则返回 0（不消费缓冲区）
 */
uint16_t BSP_UART_ReadLine(char *out_buf, uint16_t max_len);

/**
 * @brief  一次性取走当前缓冲区中全部未读字节（适合配合空闲超时接收无换行符的帧）
 * @param  out_buf  输出缓冲区
 * @param  max_len  最大读取字节数
 * @retval 实际读到的字节数
 */
uint16_t BSP_UART_ReadAll(uint8_t *out_buf, uint16_t max_len);

/**
 * @brief  获取最近一次收到串口字节时的系统毫秒时间戳（来自 BSP_Delay_GetTick()）
 * @note   当上位机串口助手未勾选“发送新行”时，可结合 Available() > 0 且距上次接收
 *         超过 20ms 来判定一帧接收完成，再调 BSP_UART_ReadAll() 解析。
 * @retval 最近收字节时的毫秒时间戳
 */
uint32_t BSP_UART_GetLastRxTick(void);

/**
 * @brief  清空接收环形缓冲区
 */
void BSP_UART_ClearRx(void);

#endif /* __BSP_UART_H */
