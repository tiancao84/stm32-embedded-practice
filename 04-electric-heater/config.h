/**
 * @file    config.h
 * @brief   题目4：电加热器功率控制单元 —— 集中参数配置文件
 * @note    【考场改题只看本文件！】
 *          本文件顶部集中全部子题可调参数：按键 1/2 编号、串口波特率与 K=5~33 范围、
 *          超范围告警 "505"、电位器功率 P 量程折算、PWM 频率与高低有效电平、占空比范围、
 *          数码管显示格式、LED 精确闪烁 3 次（间隔 1 秒）触发方式与参数。
 *          若需要修改硬件引脚，请修改公共文件：..\common\bsp\board_config.h
 */

#ifndef __APP_CONFIG_H
#define __APP_CONFIG_H

#include "bsp_key.h"

/* ============================================================================
 * 1. 按键编号与初始模式/来源配置（对应母题第 1、2 条）
 *    说明：正点原子 ATK-NANO 开发板丝印为 KEY0 / KEY1 / KEY2 / KEY_UP。
 *    默认：按键 1 -> KEY_1，按键 2 -> KEY_2，手动触发闪烁 -> KEY_UP。
 *    若考场约定最左侧 KEY0 为“按键 1”、KEY1 为“按键 2”，直接改下面两行即可。
 * ============================================================================ */
#define APP_KEY_MODE                KEY_1    /* 按键 1：切换工作模式 1 <-> 2 */
#define APP_KEY_SOURCE              KEY_2    /* 按键 2：切换给定来源 1(串口) <-> 2(电位器) */
#define APP_KEY_BLINK               KEY_UP   /* 附加手动按键：随时再演示一次 LED 闪烁 3 次 */

#define APP_INIT_MODE               1U       /* 上电默认工作模式：1 或 2（母题编号为 1/2） */
#define APP_INIT_SOURCE             2U       /* 上电默认给定来源：1=串口，2=电位器 */

/* 工作模式 1 与模式 2 的功率输出系数（百分比，默认均 100%，若子题规定模式 2 为节能 50% 可改此行） */
#define APP_MODE1_DUTY_SCALE_PCT    100U     /* 模式 1 占空比缩放比例（100=原值输出） */
#define APP_MODE2_DUTY_SCALE_PCT    100U     /* 模式 2 占空比缩放比例（例如改为 50 实现半功率模式） */

/* ============================================================================
 * 2. 串口波特率与给定值 K=5~33 收发格式配置（对应母题第 3 条）
 *    说明：兼容上位机发送 "K=20"、"k=20"、"K:20"、"20"（无论是否勾选“发送新行”）。
 * ============================================================================ */
#define APP_UART_BAUDRATE           115200UL /* 串口波特率（常用：9600 / 38400 / 115200） */
#define APP_UART_FRAME_TIMEOUT_MS   30UL     /* 无换行符时的帧结束空闲超时(ms) */
#define APP_UART_RX_BUF_LEN         48U      /* 单帧串口接收缓冲区长度 */

/* 接收前缀控制：0=宽松模式(支持 K=20 / k=20 / 20)，1=必须带 APP_UART_RX_PREFIX 前缀 */
#define APP_UART_STRICT_PREFIX      0U
#define APP_UART_RX_PREFIX          "K="     /* 严格前缀模式下的指令前缀 */

/* 串口给定值 K 的合法范围（母题规定 K = 5 ~ 33） */
#define APP_UART_K_MIN              5        /* 串口给定值 K 下限 */
#define APP_UART_K_MAX              33       /* 串口给定值 K 上限 */
#define APP_UART_DEFAULT_K          19       /* 未收到串口给定值前的默认 K（约 50% 占空比） */

/* K 转换为占空比的公式选择：
 *   0 = 线性映射 [APP_UART_K_MIN, APP_UART_K_MAX] -> [APP_DUTY_MIN, APP_DUTY_MAX]（默认）
 *   1 = 比例换算 duty = K * APP_K_TO_DUTY_MUL / APP_K_TO_DUTY_DIV（例如 K * 3） */
#define APP_K_TO_DUTY_MODE          0U
#define APP_K_TO_DUTY_MUL           3U
#define APP_K_TO_DUTY_DIV           1U

/* 串口周期监视与即时回显 */
#define APP_UART_REPORT_ENABLE      1U       /* 1=定时上报运行状态，0=关闭 */
#define APP_UART_REPORT_PERIOD_MS   1000UL   /* 定时上报周期(ms) */
#define APP_UART_ECHO_ON_SET        1U       /* 1=收到合法 K 后立即回显确认 */
#define APP_UART_BOOT_BANNER        "T4 Electric Heater Power Control Ready\r\n"
#define APP_UART_REPORT_FMT         "MODE=%u, SRC=%u, K=%d, P=%d, ADC=%u, DUTY=%u%%\r\n"
#define APP_UART_SET_OK_FMT         "OK: K=%d -> DUTY=%u%% (SRC=%u)\r\n"

/* ============================================================================
 * 3. ADC 采集与电位器功率给定值 P 量程折算（对应母题第 4 条）
 *    说明：ADC 采样 0~3.3V (AD 0~4095) 折算为功率值 P，再将 P 线性映射为 PWM 占空比。
 * ============================================================================ */
#define APP_ADC_AVG_SAMPLES         8U       /* ADC 均值滤波次数 */
#define APP_ADC_SAMPLE_PERIOD_MS    50UL     /* ADC 采样与数码管刷新周期(ms) */
#define APP_POT_P_MIN               0        /* 电位器功率给定值 P 下限（AD=0 对应值） */
#define APP_POT_P_MAX               100      /* 电位器功率给定值 P 上限（AD=4095 对应值） */

/* ============================================================================
 * 4. PWM 频率、高低电平有效极性与占空比范围（LED6 亮度模拟电阻丝发热功率）
 * ============================================================================ */
#define APP_PWM_FREQ_HZ             1000UL   /* PWM 频率（Hz） */
#define APP_PWM_ACTIVE_LOW          1U       /* 1=低电平有效（占空比越大 LED6 越亮），0=高电平有效 */
#define APP_DUTY_MIN                0U       /* 允许的最小占空比（0~100） */
#define APP_DUTY_MAX                100U     /* 允许的最大占空比（0~100） */

/* ============================================================================
 * 5. 数码管显示格式与字符配置（8 位数码管，位置索引 0~7）
 *    母题规则：
 *      第 1 位(pos=0)    : 工作模式编号（'1' 或 '2'）
 *      第 2 位(pos=1)    : 给定值来源编号（'1'=串口 或 '2'=电位器）
 *      第 3~5 位(pos=2~4): 中间区域（默认显示 " - "，可改为显示当前 K/P 数值）
 *      第 6~8 位(pos=5~7): PWM 占空比（0~100）
 * ============================================================================ */
#define APP_SMG_MODE_POS            0U       /* 第 1 位：工作模式编号（1 或 2） */
#define APP_SMG_SRC_POS             1U       /* 第 2 位：给定来源编号（1=串口，2=电位器） */
/* 中间第 3~5 位显示模式：
 *   0 = 显示分隔符（如 "12 -  50"），确保第 1、2 位与后 3 位一目了然（推荐默认）
 *   1 = 在第 3、4 位显示当前 K 或 P 的 2 位整数，第 5 位留空（如 "1120 054"） */
#define APP_SMG_SHOW_MID_VALUE      0U
#define APP_SMG_MID_SEP_CHAR        '-'      /* SHOW_MID_VALUE==0 时第 4 位分隔符（'-' 或 ' '） */
#define APP_SMG_DUTY_POS            5U       /* 占空比起始位（后 3 位：pos=5,6,7） */
#define APP_SMG_DUTY_WIDTH          3U       /* 占空比显示位数 */
#define APP_SMG_DUTY_LEAD_ZERO      0U       /* 占空比前导 0：0=" 54", 1="054" */

/* ============================================================================
 * 6. 告警配置（对应母题第 3 条：K 不在 5~33 范围内发送告警信息 "505"）
 * ============================================================================ */
#define APP_ALARM_UART_TEXT         "505\r\n" /* 超范围告警报文（若要求不带换行改为 "505"） */
#define APP_ALARM_USE_BEEP          1U        /* 1=超范围时蜂鸣器短鸣提示，0=静音 */
#define APP_ALARM_BEEP_MS           200UL     /* 超范围蜂鸣器短鸣时长(ms) */

/* ============================================================================
 * 7. LED 精确闪烁配置（对应母题第 5 条：闪烁 LED 三次，明暗间隔为 1 秒钟）
 *    说明：采用 SysTick 1ms 精确时基非阻塞状态机实现，明 1000ms + 暗 1000ms 为 1 次，
 *          共闪 3 次，期间按键、串口、数码管刷新全部正常工作不卡顿。
 * ============================================================================ */
#define APP_LED_BLINK               0U       /* 执行闪烁任务的 LED 编号（默认 DS0，避开 PWM 的 LED6） */
#define APP_BLINK_TIMES             3U       /* 闪烁次数（母题要求 3 次） */
#define APP_BLINK_INTERVAL_MS       1000UL   /* 明/暗间隔时间（母题要求 1 秒 = 1000ms） */
#define APP_BLINK_ON_BOOT           1U       /* 1=上电/复位自动闪烁 3 次（方便开机直接验收） */
#define APP_BLINK_ON_ALARM          0U       /* 1=串口收到超范围告警时顺带闪烁 3 次，0=不联动 */
#define APP_BLINK_ON_MODE_SWITCH    0U       /* 1=切换工作模式时闪烁 3 次，0=不联动 */
#define APP_UART_BLINK_CMD_CHAR     'B'      /* 串口发送 'B' 或 "BLINK" 可随时触发闪烁 3 次 */

/* ============================================================================
 * 8. 其余状态指示 LED 编号（避开 DS0 闪烁灯 与 DS6 PWM 灯）
 * ============================================================================ */
#define APP_LED_MODE                1U       /* 模式指示灯（DS1：灭=模式1，亮=模式2） */
#define APP_LED_SRC                 2U       /* 来源指示灯（DS2：灭=来源1串口，亮=来源2电位器） */
#define APP_LED_ALARM               7U       /* 告警指示灯（DS7：收到超范围 K 时点亮） */

#endif /* __APP_CONFIG_H */
