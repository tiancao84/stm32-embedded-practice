/**
 * @file    config.h
 * @brief   题目1：光伏电压控制单元 —— 集中参数配置文件
 * @note    【考场改题只看本文件！】
 *          本文件顶部已把机考子题可能修改的所有参数（按键、串口、ADC 折算、
 *          PWM 频率与极性、占空比范围、数码管格式、报警阈值与报文）全部集中，
 *          现场改子题只需修改本文件宏定义并重新编译下载，无需翻阅 main.c。
 *          若需要修改硬件引脚（如电位器引脚、按键引脚），请改公共头文件：
 *          ..\common\bsp\board_config.h
 */

#ifndef __APP_CONFIG_H
#define __APP_CONFIG_H

#include "bsp_key.h"

/* ============================================================================
 * 1. 按键编号配置
 *    说明：正点原子 ATK-NANO 开发板丝印为 KEY0 / KEY1 / KEY2 / KEY_UP。
 *    母题要求“按键 1 用于切换工作模式”，默认绑定丝印 KEY_1（PC9）。
 *    若考场老师把最左侧 KEY0 称为“按键 1”，只需把下行改为 KEY_0。
 * ============================================================================ */
#define APP_KEY_MODE                KEY_1   /* 模式切换键：KEY_1 / KEY_0 / KEY_2 / KEY_UP */
#define APP_INIT_MODE               0U      /* 上电默认工作模式：0=电位器自动，1=串口设定 */

/* ============================================================================
 * 2. 串口波特率与收发数据格式配置
 *    说明：子题常改波特率（9600 / 38400 / 115200）或收发格式。
 *    接收解析同时兼容带换行(\r\n)和不带换行的串口助手发送，也兼容：
 *      - 纯数字：      "50"
 *      - 带前缀格式：  "D=50"、"d=50"、"DUTY=50"、"50%"
 * ============================================================================ */
#define APP_UART_BAUDRATE           115200UL /* 串口波特率（常用：9600 / 115200） */
#define APP_UART_FRAME_TIMEOUT_MS   30UL     /* 无换行符时判定一帧结束的空闲超时(ms) */
#define APP_UART_RX_BUF_LEN         48U      /* 单帧指令接收缓冲区长度 */

/* 接收前缀控制：0=兼容纯数字和任意字母前缀(如 50 / D=50 / DUTY:50)，1=必须匹配指定前缀 */
#define APP_UART_STRICT_PREFIX      0U
#define APP_UART_RX_PREFIX          "D="     /* 严格模式下的指令前缀（仅 STRICT_PREFIX==1 生效） */

/* 上位机周期监视上报配置 */
#define APP_UART_REPORT_ENABLE      1U       /* 1=定时向串口上报运行数据，0=关闭定时上报 */
#define APP_UART_REPORT_PERIOD_MS   1000UL   /* 定时上报周期(ms) */
#define APP_UART_ECHO_ON_SET        1U       /* 1=串口下发占空比后立即回显确认，0=关闭 */
#define APP_UART_BOOT_BANNER        "T1 PV Voltage Control Ready\r\n"

/* 串口上报格式字符串（参数依次为：模式、光伏电压整数、AD原始值、占空比、报警标志） */
#define APP_UART_REPORT_FMT         "MODE=%u, PV=%dV, ADC=%u, DUTY=%u%%, ALM=%u\r\n"
#define APP_UART_SET_OK_FMT         "OK: MODE=%u, DUTY=%u%%\r\n"

/* ============================================================================
 * 3. ADC 采样与光伏电压量程折算上下限
 *    说明：母题说明举例“5~15V 光伏电压对应 0~3.3V 对应 AD 值 0~4095”。
 *    若子题改为 0~24V 或 10~30V，直接修改 MIN 和 MAX 即可。
 * ============================================================================ */
#define APP_ADC_AVG_SAMPLES         8U       /* 每次采样均值滤波次数（抑制电位器抖动） */
#define APP_ADC_SAMPLE_PERIOD_MS    50UL     /* ADC 采样与刷新周期(ms) */
#define APP_PV_VOLT_MIN             5        /* AD=0 (0.0V) 对应的光伏电压下限（整数，单位 V） */
#define APP_PV_VOLT_MAX             15       /* AD=4095 (3.3V) 对应的光伏电压上限（整数，单位 V） */

/* ============================================================================
 * 4. PWM 频率、高低电平有效极性与占空比范围
 *    说明：ATK-NANO 的 LED6(PC6) 为低电平点亮。
 *      - APP_PWM_ACTIVE_LOW = 1U：低电平有效 -> 占空比越大 LED6 越亮（常规）
 *      - APP_PWM_ACTIVE_LOW = 0U：高电平有效 -> 占空比越大低电平越短（反相）
 *    子题若要求修改 PWM 有效电平或频率、占空比限幅，直接改这里。
 * ============================================================================ */
#define APP_PWM_FREQ_HZ             1000UL   /* PWM 输出频率（Hz，例如 500 / 1000 / 2000） */
#define APP_PWM_ACTIVE_LOW          1U       /* 1=低电平有效(TIM_OCPolarity_Low)，0=高电平有效 */
#define APP_DUTY_MIN                0U       /* 允许的最小占空比（0~100） */
#define APP_DUTY_MAX                100U     /* 允许的最大占空比（0~100） */
#define APP_UART_DEFAULT_DUTY       50U      /* 模式1初始默认占空比（未收到串口指令前） */

/* ============================================================================
 * 5. 数码管显示格式与字符配置（8 位数码管，索引 0~7 从左到右）
 *    母题规则：
 *      第 1 位(pos=0)    : 工作模式编号（0 或 1）
 *      第 2、3 位(pos=1,2): 光伏电压整数（如 12）
 *      第 4 位(pos=3)    : 单位字符 'U'（构成如 12U）
 *      第 5 位(pos=4)    : 分隔字符（默认空格 ' '，也可改为 '-'）
 *      第 6~8 位(pos=5~7): 占空比数值（0~100）
 * ============================================================================ */
#define APP_SMG_MODE_POS            0U       /* 模式显示位索引 */
#define APP_SMG_VOLT_POS            1U       /* 光伏电压起始位索引 */
#define APP_SMG_VOLT_WIDTH          2U       /* 光伏电压显示位数（2 位） */
#define APP_SMG_VOLT_LEAD_ZERO      1U       /* 电压不足 2 位是否补前导 0：1="05", 0=" 5" */
#define APP_SMG_UNIT_POS            3U       /* 单位字符位索引 */
#define APP_SMG_UNIT_CHAR           'U'      /* 第 4 位显示字符（母题为 'U'） */
#define APP_SMG_SEP_POS             4U       /* 第 5 位分隔位索引 */
#define APP_SMG_SEP_CHAR            ' '      /* 分隔字符：' ' 空一格 或 '-' 短横线 */
#define APP_SMG_DUTY_POS            5U       /* 占空比起始位索引（最后 3 位） */
#define APP_SMG_DUTY_WIDTH          3U       /* 占空比显示位数（3 位） */
#define APP_SMG_DUTY_LEAD_ZERO      0U       /* 占空比前导 0：0=" 50", 1="050" */

/* ============================================================================
 * 6. 报警阈值、报警方式与报警内容配置
 *    说明：支持光伏电压超限报警（过压/欠压）以及串口下发占空比超范围报警。
 *    不需要电压报警时，把 APP_PV_ALARM_ENABLE 设为 0U 即可关闭。
 * ============================================================================ */
#define APP_PV_ALARM_ENABLE         1U       /* 1=启用光伏电压超限报警，0=关闭 */
#define APP_PV_ALARM_LOW_V          6        /* 光伏电压欠压报警阈值（低于此值报警） */
#define APP_PV_ALARM_HIGH_V         14       /* 光伏电压过压报警阈值（高于此值报警） */
#define APP_ALARM_USE_BEEP          1U       /* 1=报警时蜂鸣器发声，0=静音仅灯+串口提示 */
#define APP_ALARM_UART_PERIOD_MS    2000UL   /* 持续超限时串口重复报警间隔(ms) */
#define APP_ALARM_PV_LOW_TEXT       "ALARM: PV Voltage Low!\r\n"
#define APP_ALARM_PV_HIGH_TEXT      "ALARM: PV Voltage High!\r\n"
#define APP_ALARM_DUTY_ERR_TEXT     "ALARM: Duty Out Of Range (0-100)!\r\n"

/* ============================================================================
 * 7. 状态指示 LED 编号（避开用于 PWM 调光的 LED6）
 * ============================================================================ */
#define APP_LED_MODE0               0U       /* 模式 0 指示灯（DS0） */
#define APP_LED_MODE1               1U       /* 模式 1 指示灯（DS1） */
#define APP_LED_ALARM               7U       /* 报警指示灯（DS7） */

#endif /* __APP_CONFIG_H */
