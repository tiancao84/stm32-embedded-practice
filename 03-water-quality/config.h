/**
 * @file    config.h
 * @brief   题目3：自来水水质监测与净水剂投放控制单元 —— 集中参数配置文件
 * @note    【考场改题只看本文件！】
 *          本文件顶部集中全部可调参数：开机初始硬件状态（数码管/串口/跑马灯/呼吸灯）、
 *          按键编号、串口波特率与收发格式、ADC 水质折算上下限、PWM 频率与极性、
 *          超限报警阈值与报文、模式 1 串口控制 LED/数码管的字符命令映射。
 *          若需要修改硬件引脚，请修改公共文件：..\common\bsp\board_config.h
 */

#ifndef __APP_CONFIG_H
#define __APP_CONFIG_H

#include "bsp_key.h"

/* ============================================================================
 * 1. 开机初始硬件状态配置（对应母题第 1 条）
 *    说明：母题说明包含“数码管、串口显示特定内容或灯的设置，如跑马灯或呼吸灯”。
 *    可根据子题要求自由组合开关和内容。
 * ============================================================================ */
#define APP_BOOT_SMG_TEXT           "20240000" /* 开机数码管初始显示内容（最多 8 位，占位数字，可改成自己的编号） */
#define APP_BOOT_UART_TEXT          "T3 Water Quality Monitor Init OK\r\n"
#define APP_BOOT_LED_EFFECT         3U         /* 0=无灯效, 1=跑马灯, 2=LED6呼吸灯, 3=跑马灯+呼吸灯 */
#define APP_BOOT_MARQUEE_ROUNDS     1U         /* 开机跑马灯循环圈数 */
#define APP_BOOT_MARQUEE_STEP_MS    100UL      /* 跑马灯每颗灯停留时间(ms) */
#define APP_BOOT_BREATH_STEP_MS     8UL        /* 呼吸灯每步占空比变化间隔(ms) */
#define APP_BOOT_SMG_HOLD_MS        300UL      /* 无灯效时开机数码管内容最短保持时间(ms) */

/* ============================================================================
 * 2. 按键编号与模式配置（对应母题第 2 条）
 * ============================================================================ */
#define APP_KEY_MODE                KEY_1      /* 模式切换键：KEY_1 / KEY_0 / KEY_2 / KEY_UP */
#define APP_INIT_MODE               0U         /* 开机初始化完成后的默认模式：0=自动采集，1=串口远程控制 */

/* ============================================================================
 * 3. 串口波特率与数据上报配置
 * ============================================================================ */
#define APP_UART_BAUDRATE           115200UL   /* 串口波特率（常用：9600 / 38400 / 115200） */
#define APP_UART_FRAME_TIMEOUT_MS   30UL       /* 无换行符时的帧结束空闲超时(ms) */
#define APP_UART_RX_BUF_LEN         48U        /* 单帧串口接收缓冲区长度 */

/* 模式 0 串口定时显示采集数据（对应母题第 3 条） */
#define APP_UART_REPORT_ENABLE      1U         /* 1=模式0定时串口输出数据，0=关闭 */
#define APP_UART_REPORT_PERIOD_MS   1000UL     /* 定时输出周期(ms) */
/* 参数依次为：模式、水质折算值、电压mV、AD原始值、占空比%、报警状态 */
#define APP_UART_REPORT_FMT         "MODE=%u, WQ=%d, V=%umV, ADC=%u, DUTY=%u%%, ALM=%u\r\n"

/* ============================================================================
 * 4. ADC 采样与电位器水质折算上下限（对应母题第 3 条）
 *    说明：电位器 0~3.3V (AD 0~4095) 线性折算为 [APP_WQ_VAL_MIN, APP_WQ_VAL_MAX]。
 *    若子题要显示 0.0~3.3V（放大 10 倍即 0~33），可把 MIN=0, MAX=33 且打开
 *    APP_SMG_VAL_DECIMAL = 1U。
 * ============================================================================ */
#define APP_ADC_AVG_SAMPLES         8U         /* 均值滤波采样次数 */
#define APP_ADC_SAMPLE_PERIOD_MS    50UL       /* 采样与显示更新周期(ms) */
#define APP_WQ_VAL_MIN              0          /* AD=0 对应的水质折算下限 */
#define APP_WQ_VAL_MAX              100        /* AD=4095 对应的水质折算上限 */

/* ============================================================================
 * 5. PWM 频率、高低有效电平与占空比范围（LED6 模拟直流电磁阀占空比）
 * ============================================================================ */
#define APP_PWM_FREQ_HZ             1000UL     /* PWM 频率（Hz） */
#define APP_PWM_ACTIVE_LOW          1U         /* 1=低电平有效（适配低电平点亮 LED6），0=高电平有效 */
#define APP_DUTY_MIN                0U         /* 最小占空比（0~100） */
#define APP_DUTY_MAX                100U       /* 最大占空比（0~100） */

/* ============================================================================
 * 6. 数码管显示格式与字符配置（8 位数码管，位置索引 0~7）
 *    模式 0 默认布局：
 *      [0]   : 工作模式编号（0）
 *      [1..3]: 水质折算值（3 位，支持可选 1 位小数）
 *      [4]   : 分隔符（默认 '-'）
 *      [5..7]: PWM 占空比（0~100）
 * ============================================================================ */
#define APP_SMG_MODE_POS            0U         /* 第 1 位显示模式 0/1 */
#define APP_SMG_VAL_POS             1U         /* 水质数值起始位 */
#define APP_SMG_VAL_WIDTH           3U         /* 水质数值显示位数（3 位） */
#define APP_SMG_VAL_LEAD_ZERO       0U         /* 前导 0：0=空格对齐，1=补 0 */
#define APP_SMG_VAL_DECIMAL         0U         /* 1=在倒数第 2 位点亮小数点(如 33 显示 3.3)，0=整数 */
#define APP_SMG_SEP_POS             4U         /* 第 5 位分隔位 */
#define APP_SMG_SEP_CHAR            '-'        /* 分隔字符：'-' 或 ' ' */
#define APP_SMG_DUTY_POS            5U         /* 占空比起始位（后 3 位） */
#define APP_SMG_DUTY_WIDTH          3U         /* 占空比显示位数 */
#define APP_SMG_DUTY_LEAD_ZERO      0U         /* 占空比前导 0 开关 */

/* ============================================================================
 * 7. 电位器超范围报警配置（对应母题第 4 条）
 *    说明：当水质折算值 < APP_ALARM_LOW_VAL 或 > APP_ALARM_HIGH_VAL 时报警。
 *    若子题改为按 12 位原始 AD 值判断，将 APP_ALARM_CHECK_RAW 改为 1U 并修改上下限即可。
 * ============================================================================ */
#define APP_ALARM_ENABLE            1U         /* 1=启用超范围报警，0=关闭 */
#define APP_ALARM_CHECK_RAW         0U         /* 0=按折算水质值判断，1=按原始 AD(0~4095) 判断 */
#define APP_ALARM_LOW_VAL           10         /* 报警下限阈值 */
#define APP_ALARM_HIGH_VAL          85         /* 报警上限阈值 */
#define APP_ALARM_USE_BEEP          1U         /* 1=超限时蜂鸣器发声，0=静音 */
#define APP_ALARM_UART_PERIOD_MS    2000UL     /* 持续超限时串口重复报警周期(ms) */
#define APP_ALARM_LOW_TEXT          "ALARM: Water Sensor Value Below Min!\r\n"
#define APP_ALARM_HIGH_TEXT         "ALARM: Water Sensor Value Above Max!\r\n"

/* ============================================================================
 * 8. 模式 1 串口控制 LED / 数码管指令映射（对应母题第 5 条）
 *    说明：支持单个数字/字母指令，以及 "D:1234567" 指定数码管文本显示。
 *    所有命令字符集中在此处，子题换字母/数字只需改这里！
 * ============================================================================ */
#define APP_M1_DEFAULT_SMG_TEXT     "-------"  /* 刚切入模式 1 时后 7 位默认显示内容 */
#define APP_M1_SMG_KEEP_MODE_BIT    1U         /* 1=数码管第 1 位固定保留模式 '1'，0=允许整屏 8 位覆盖 */
#define APP_M1_AUTO_SHOW_TEXT       1U         /* 1=收到未知多字符文本时直接显示在数码管上 */

/* 单数字 '0'~'7' 的默认动作：0=翻转对应 LED，1=点亮对应 LED，2=熄灭对应 LED */
#define APP_M1_DIGIT_ACTION         0U

/* 单个字母命令字（解析时自动不区分大小写） */
#define APP_CMD_LED_ALL_ON          'A'        /* 全部普通 LED 点亮 */
#define APP_CMD_LED_ALL_OFF         'O'        /* 全部普通 LED 熄灭（含 LED6 置 0%） */
#define APP_CMD_BEEP_BEEP           'B'        /* 蜂鸣器短鸣 200ms */
#define APP_CMD_MARQUEE             'R'        /* 执行一次跑马灯 */
#define APP_CMD_PWM_HIGH            'H'        /* LED6 PWM 切至高档 */
#define APP_CMD_PWM_LOW             'L'        /* LED6 PWM 切至低档 */
#define APP_CMD_PWM_STOP            'S'        /* LED6 PWM 停止(0%) */
#define APP_CMD_SMG_PREFIX          'D'        /* 数码管自定义显示前缀，如 "D:123456" 或 "D=2024" */

#define APP_M1_PWM_HIGH_DUTY        100U       /* 'H' 命令对应的占空比 */
#define APP_M1_PWM_LOW_DUTY         25U        /* 'L' 命令对应的占空比 */

/* ============================================================================
 * 9. 状态指示 LED 编号（避开用于 PWM 的 LED6）
 * ============================================================================ */
#define APP_LED_MODE0               0U         /* 模式 0 指示灯（DS0） */
#define APP_LED_MODE1               1U         /* 模式 1 指示灯（DS1） */
#define APP_LED_ALARM               7U         /* 报警指示灯（DS7） */

#endif /* __APP_CONFIG_H */
