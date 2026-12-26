/**
 * @file    config.h
 * @brief   题目2：冷库风机风冷调节单元 —— 集中参数配置文件
 * @note    【考场改题只看本文件！】
 *          本文件顶部已集中全部机考子题可调参数：按键编号、串口波特率与收发格式、
 *          ADC 速度/库温折算上下限、PWM 频率与高低有效电平、占空比范围、数码管格式与字符、
 *          报警阈值与报警内容。改子题参数无需翻阅 main.c。
 *          若需要修改硬件引脚，请修改公共文件：..\common\bsp\board_config.h
 */

#ifndef __APP_CONFIG_H
#define __APP_CONFIG_H

#include "bsp_key.h"

/* ============================================================================
 * 1. 按键编号配置
 *    说明：母题要求“按键 1 用于切换工作模式，分为 0 和 1，在数码管第 1 位显示”。
 *    默认绑定开发板丝印 KEY_1（PC9）；若现场约定最左侧 KEY0 为“按键 1”，改为 KEY_0。
 * ============================================================================ */
#define APP_KEY_MODE                KEY_1   /* 模式切换键：KEY_1 / KEY_0 / KEY_2 / KEY_UP */
#define APP_INIT_MODE               0U      /* 上电默认模式：0=电位器设定，1=串口下发设定 */

/* ============================================================================
 * 2. 串口波特率与收发数据格式配置
 *    说明：模式 1 支持通过串口下发速度/库温设定值，兼容带/不带换行符发送，也兼容：
 *      - 纯数字：     "35"
 *      - 带前缀格式： "C=35"、"S=35"、"V=35"、"T=35"
 * ============================================================================ */
#define APP_UART_BAUDRATE           115200UL /* 串口波特率（常用：9600 / 38400 / 115200） */
#define APP_UART_FRAME_TIMEOUT_MS   30UL     /* 无换行符时的帧结束空闲超时(ms) */
#define APP_UART_RX_BUF_LEN         48U      /* 单帧指令接收缓冲区大小 */

/* 接收前缀控制：0=宽松模式(纯数字或任意字母前缀均可)，1=必须以 APP_UART_RX_PREFIX 开头 */
#define APP_UART_STRICT_PREFIX      0U
#define APP_UART_RX_PREFIX          "C="     /* 严格前缀模式下的指令前缀 */

/* 模式 1 串口下发含义切换：
 *   0 = 下发“速度/库温设定值”，程序自动将其线性映射为 PWM 占空比（完全符合母题第 4 条）
 *   1 = 若某子题改成“串口直接下发占空比(0~100)”，只需改为 1U */
#define APP_UART_SET_IS_DIRECT_DUTY 0U

/* 串口周期监视与即时回显 */
#define APP_UART_REPORT_ENABLE      1U       /* 1=开启定时上报，0=关闭定时上报 */
#define APP_UART_REPORT_PERIOD_MS   1000UL   /* 定时上报周期(ms) */
#define APP_UART_ECHO_ON_SET        1U       /* 1=收到有效设定值后立即回显确认 */
#define APP_UART_BOOT_BANNER        "T2 Cold Storage Fan Control Ready\r\n"
#define APP_UART_REPORT_FMT         "MODE=%u, SET=%dC, ADC=%u, DUTY=%u%%, ALM=%u\r\n"
#define APP_UART_SET_OK_FMT         "OK: MODE=%u, SET=%dC, DUTY=%u%%\r\n"

/* ============================================================================
 * 3. ADC 采样与速度/库温设定值量程折算上下限
 *    说明：电位器 0~3.3V (AD 0~4095) 线性折算为 [APP_SPEED_SET_MIN, APP_SPEED_SET_MAX]。
 *    默认 0~60（单位字符 'C'，可直观调出母题示例 35C）；若子题改成 10~50 或 0~99 直接改此两行。
 * ============================================================================ */
#define APP_ADC_AVG_SAMPLES         8U       /* ADC 均值滤波采样次数 */
#define APP_ADC_SAMPLE_PERIOD_MS    50UL     /* ADC 采样与显示更新周期(ms) */
#define APP_SPEED_SET_MIN           0        /* 速度/库温设定值下限（AD=0 对应值） */
#define APP_SPEED_SET_MAX           60       /* 速度/库温设定值上限（AD=4095 对应值） */
#define APP_UART_DEFAULT_SPEED      35       /* 模式 1 初始默认设定值（未收到串口指令前为 35C） */

/* ============================================================================
 * 4. PWM 频率、高低有效电平与占空比映射范围（控制 LED6 亮度模拟风机转速）
 *    说明：ATK-NANO 的 LED6(PC6) 低电平点亮，默认 APP_PWM_ACTIVE_LOW = 1U 时，
 *          占空比越大 LED6 越亮（风机转速越高）。
 * ============================================================================ */
#define APP_PWM_FREQ_HZ             1000UL   /* PWM 频率（Hz） */
#define APP_PWM_ACTIVE_LOW          1U       /* 1=低电平有效，0=高电平有效 */
#define APP_DUTY_MIN                0U       /* 映射输出最小占空比（0~100） */
#define APP_DUTY_MAX                100U     /* 映射输出最大占空比（0~100） */

/* ============================================================================
 * 5. 数码管显示格式与字符配置（8 位数码管，位置索引 0~7）
 *    母题规则：
 *      第 1 位(pos=0)    : 工作模式编号（0 或 1）
 *      第 2、3 位(pos=1,2): 速度/库温设定值（2 位整数，如 35）
 *      第 4 位(pos=3)    : 字符 'C'（构成如 35C）
 *      第 5 位(pos=4)    : 分隔符（默认空格 ' '，也可改为 '-'）
 *      第 6~8 位(pos=5~7): PWM 占空比（0~100）
 * ============================================================================ */
#define APP_SMG_MODE_POS            0U       /* 模式显示位 */
#define APP_SMG_VAL_POS             1U       /* 速度设定值起始位 */
#define APP_SMG_VAL_WIDTH           2U       /* 速度设定值位数（2 位） */
#define APP_SMG_VAL_LEAD_ZERO       1U       /* 不足 2 位是否补 0：1="05", 0=" 5" */
#define APP_SMG_UNIT_POS            3U       /* 单位字符位 */
#define APP_SMG_UNIT_CHAR           'C'      /* 第 4 位显示字符（母题为 'C'） */
#define APP_SMG_SEP_POS             4U       /* 第 5 位分隔位 */
#define APP_SMG_SEP_CHAR            ' '      /* 分隔字符：' ' 或 '-' */
#define APP_SMG_DUTY_POS            5U       /* 占空比起始位（后 3 位） */
#define APP_SMG_DUTY_WIDTH          3U       /* 占空比显示位数 */
#define APP_SMG_DUTY_LEAD_ZERO      0U       /* 占空比前导 0：0=" 58", 1="058" */

/* ============================================================================
 * 6. 报警阈值、报警方式与报警内容配置
 *    说明：当当前有效速度/库温设定值低于 APP_ALARM_LOW_VAL 或高于 APP_ALARM_HIGH_VAL 时触发报警。
 *    若只需要高温单边报警，把 APP_ALARM_LOW_VAL 设得比 APP_SPEED_SET_MIN 更小（如 -999）即可。
 * ============================================================================ */
#define APP_ALARM_ENABLE            1U       /* 1=启用超限报警，0=关闭 */
#define APP_ALARM_LOW_VAL           5        /* 下限报警阈值（低于此值触发低温/低速报警） */
#define APP_ALARM_HIGH_VAL          50       /* 上限报警阈值（高于此值触发高温/超速报警） */
#define APP_ALARM_USE_BEEP          1U       /* 1=报警时蜂鸣器鸣响，0=静音仅灯+串口 */
#define APP_ALARM_UART_PERIOD_MS    2000UL   /* 持续超限时串口重报周期(ms) */
#define APP_ALARM_LOW_TEXT          "ALARM: Fan Temp/Speed Too Low!\r\n"
#define APP_ALARM_HIGH_TEXT         "ALARM: Fan Temp/Speed Too High!\r\n"
#define APP_ALARM_CMD_ERR_TEXT      "ALARM: UART Setpoint Out Of Range!\r\n"

/* ============================================================================
 * 7. 状态指示 LED 编号（避开用于 PWM 的 LED6）
 * ============================================================================ */
#define APP_LED_MODE0               0U       /* 模式 0 指示灯（DS0） */
#define APP_LED_MODE1               1U       /* 模式 1 指示灯（DS1） */
#define APP_LED_ALARM               7U       /* 报警指示灯（DS7） */

#endif /* __APP_CONFIG_H */
