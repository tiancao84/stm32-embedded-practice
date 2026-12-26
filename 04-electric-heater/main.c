/**
 * @file    main.c
 * @brief   题目4：电加热器功率控制单元
 * @details 对应母题全部 5 项小任务 + 说明要求：
 *          1. 按下按键 1 切换工作模式，在数码管第 1 位显示模式编号 "1" 或 "2"；
 *          2. 按下按键 2 选择给定值来源（串口 1 或电位器 2），在数码管第 2 位显示 "1" 或 "2"；
 *          3. 上位机串口发送给定值 K=5~33：超范围则回复告警信息 "505"；在范围内则换算为
 *             占空比，在数码管后 3 位显示占空比并控制 LED6 亮度；
 *          4. ADC 采集旋转电位器电压并折算为功率 P，再转换为占空比，在数码管后 3 位显示；
 *          5. 精确延时控制 LED 闪烁三次，明暗间隔严格为 1 秒钟（支持开机自动执行 + 按键/串口重演）。
 */

#include "config.h"
#include "bsp_delay.h"
#include "bsp_led.h"
#include "bsp_beep.h"
#include "bsp_key.h"
#include "bsp_smg.h"
#include "bsp_adc.h"
#include "bsp_pwm.h"
#include "bsp_uart.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* 给定值来源编号（严格对应母题第 2 条） */
#define SRC_UART        1U
#define SRC_POT         2U

/* 业务运行状态结构体 */
typedef struct
{
    uint8_t  mode;             /* 当前工作模式：1 或 2 */
    uint8_t  source;           /* 当前给定来源：1=串口，2=电位器 */
    uint16_t adc_raw;          /* 滤波后的 12 位 ADC 原始值（0~4095） */
    int32_t  pot_power_p;      /* 电位器折算后的功率给定值 P */
    uint8_t  pot_duty;         /* 由 P 转换得到的占空比（0~100） */
    int32_t  uart_k;           /* 最近一次合法的串口给定值 K（5~33） */
    uint8_t  uart_duty;        /* 由 K 转换得到的占空比（0~100） */
    uint8_t  active_duty;      /* 当前实际输出到 LED6 PWM 的占空比 */
    uint8_t  alarm_flag;       /* 1=最近一次串口指令触发了 505 告警，0=正常 */
} App_State_t;

/* 非阻塞精确 LED 闪烁状态机（基于 SysTick 1ms 时基）
 * 原因：若直接用阻塞循环闪烁 3 次（耗时 6 秒），期间按键切换和串口接收会无响应；
 *       采用基于 BSP_Delay_GetTick() 的非阻塞状态机，既能严格保证 1000ms 明暗间隔，
 *       又能让按键、串口和数码管刷新全程实时响应。 */
typedef struct
{
    uint8_t  active;           /* 1=正在执行闪烁序列，0=空闲 */
    uint8_t  led_on;           /* 当前相位：1=点亮中，0=熄灭中 */
    uint8_t  remaining_cycles; /* 剩余完整“亮+灭”次数 */
    uint32_t phase_start_ms;   /* 当前相位开始的系统毫秒时间戳 */
} App_BlinkCtrl_t;

static App_State_t     s_app;
static App_BlinkCtrl_t s_blink;

/* ----------------------------------------------------------------------------
 * 辅助函数：限幅占空比到 [APP_DUTY_MIN, APP_DUTY_MAX]
 * ---------------------------------------------------------------------------- */
static uint8_t App_ClampDuty(int32_t duty)
{
    if (duty < (int32_t)APP_DUTY_MIN)
    {
        return (uint8_t)APP_DUTY_MIN;
    }
    if (duty > (int32_t)APP_DUTY_MAX)
    {
        return (uint8_t)APP_DUTY_MAX;
    }
    return (uint8_t)duty;
}

/* ----------------------------------------------------------------------------
 * 辅助函数：通用整数区间线性映射 [in_min, in_max] -> [out_min, out_max]（四舍五入）
 * ---------------------------------------------------------------------------- */
static int32_t App_MapLinear(int32_t val, int32_t in_min, int32_t in_max,
                             int32_t out_min, int32_t out_max)
{
    int32_t in_span  = in_max - in_min;
    int32_t out_span = out_max - out_min;
    int64_t num;

    if (in_span == 0)
    {
        return out_min;
    }

    if (in_span > 0)
    {
        if (val < in_min) { val = in_min; }
        if (val > in_max) { val = in_max; }
    }
    else
    {
        if (val > in_min) { val = in_min; }
        if (val < in_max) { val = in_max; }
    }

    num = (int64_t)(val - in_min) * (int64_t)out_span;
    if ((num >= 0 && in_span > 0) || (num <= 0 && in_span < 0))
    {
        return out_min + (int32_t)((num + in_span / 2) / in_span);
    }
    return out_min + (int32_t)((num - in_span / 2) / in_span);
}

/* ----------------------------------------------------------------------------
 * 将串口给定值 K(5~33) 转换为 PWM 占空比
 * ---------------------------------------------------------------------------- */
static uint8_t App_ConvertKToDuty(int32_t k_val)
{
#if (APP_K_TO_DUTY_MODE == 1U)
    int32_t duty = (k_val * (int32_t)APP_K_TO_DUTY_MUL) / (int32_t)APP_K_TO_DUTY_DIV;
    return App_ClampDuty(duty);
#else
    int32_t duty = App_MapLinear(k_val, APP_UART_K_MIN, APP_UART_K_MAX,
                                 (int32_t)APP_DUTY_MIN, (int32_t)APP_DUTY_MAX);
    return App_ClampDuty(duty);
#endif
}

/* ----------------------------------------------------------------------------
 * 将电位器功率给定值 P 转换为 PWM 占空比
 * ---------------------------------------------------------------------------- */
static uint8_t App_ConvertPToDuty(int32_t p_val)
{
    int32_t duty = App_MapLinear(p_val, APP_POT_P_MIN, APP_POT_P_MAX,
                                 (int32_t)APP_DUTY_MIN, (int32_t)APP_DUTY_MAX);
    return App_ClampDuty(duty);
}

/* ----------------------------------------------------------------------------
 * 任务 5：启动精确 LED 闪烁序列（亮 1 秒 -> 灭 1 秒，共 APP_BLINK_TIMES 次）
 * ---------------------------------------------------------------------------- */
static void App_StartLedBlink(uint8_t times)
{
    if (times == 0U)
    {
        return;
    }

    s_blink.active           = 1U;
    s_blink.led_on           = 1U;
    s_blink.remaining_cycles = times;
    s_blink.phase_start_ms   = BSP_Delay_GetTick();
    BSP_LED_On(APP_LED_BLINK);
}

/* ----------------------------------------------------------------------------
 * 任务 5：在主循环中推进 LED 闪烁状态机（基于 1ms SysTick 差值，精确控制 1000ms）
 * ---------------------------------------------------------------------------- */
static void App_TickLedBlink(uint32_t now_ms)
{
    if (s_blink.active == 0U)
    {
        return;
    }

    if ((uint32_t)(now_ms - s_blink.phase_start_ms) < APP_BLINK_INTERVAL_MS)
    {
        return;
    }

    /* 推进相位并对齐时间戳，避免误差累计 */
    s_blink.phase_start_ms += APP_BLINK_INTERVAL_MS;

    if (s_blink.led_on != 0U)
    {
        /* 亮满 1 秒 -> 切换为灭，开始保持 1 秒熄灭 */
        s_blink.led_on = 0U;
        BSP_LED_Off(APP_LED_BLINK);
    }
    else
    {
        /* 完成一次完整的“亮 1s + 灭 1s”周期 */
        if (s_blink.remaining_cycles > 1U)
        {
            s_blink.remaining_cycles--;
            s_blink.led_on = 1U;
            BSP_LED_On(APP_LED_BLINK);
        }
        else
        {
            s_blink.remaining_cycles = 0U;
            s_blink.active           = 0U;
            BSP_LED_Off(APP_LED_BLINK);
        }
    }
}

/* ----------------------------------------------------------------------------
 * 辅助函数：读取一帧串口数据（同时兼容带 \r\n 换行与无换行发送）
 * ---------------------------------------------------------------------------- */
static uint16_t App_UartTryReadFrame(char *out_buf, uint16_t buf_size)
{
    uint16_t len;
    uint32_t now;

    if ((out_buf == 0) || (buf_size < 2U))
    {
        return 0U;
    }

    len = BSP_UART_ReadLine(out_buf, buf_size);
    if (len > 0U)
    {
        return len;
    }

    if (BSP_UART_Available() > 0U)
    {
        now = BSP_Delay_GetTick();
        if ((uint32_t)(now - BSP_UART_GetLastRxTick()) >= APP_UART_FRAME_TIMEOUT_MS)
        {
            len = BSP_UART_ReadAll((uint8_t *)out_buf, (uint16_t)(buf_size - 1U));
            out_buf[len] = '\0';

            while ((len > 0U) &&
                   ((out_buf[len - 1U] == '\r') ||
                    (out_buf[len - 1U] == '\n') ||
                    (out_buf[len - 1U] == ' ')  ||
                    (out_buf[len - 1U] == '\t')))
            {
                len--;
                out_buf[len] = '\0';
            }
            return len;
        }
    }

    return 0U;
}

/* ----------------------------------------------------------------------------
 * 辅助函数：解析串口给定值 K（兼容 "K=20"、"k=20"、"K:20"、"20"）
 * ---------------------------------------------------------------------------- */
static uint8_t App_ParseKValue(const char *str, int32_t *out_k)
{
    const char *p = str;
    char       *end_ptr = 0;
    long        val;

    if ((str == 0) || (out_k == 0))
    {
        return 0U;
    }

    while ((*p == ' ') || (*p == '\t'))
    {
        p++;
    }

#if (APP_UART_STRICT_PREFIX == 1U)
    {
        size_t pre_len = strlen(APP_UART_RX_PREFIX);
        if (strncmp(p, APP_UART_RX_PREFIX, pre_len) != 0)
        {
            return 0U;
        }
        p += pre_len;
    }
#else
    /* 宽松模式：允许 K=20 / k=20 / K20 / 20，跳过前导字母与分隔符 */
    while ((*p != '\0') &&
           !isdigit((unsigned char)*p) &&
           (*p != '-') &&
           (*p != '+'))
    {
        p++;
    }
#endif

    if (*p == '\0')
    {
        return 0U;
    }

    val = strtol(p, &end_ptr, 10);
    if (end_ptr == p)
    {
        return 0U;
    }

    *out_k = (int32_t)val;
    return 1U;
}

/* ----------------------------------------------------------------------------
 * 根据当前给定来源与工作模式计算最终占空比，并输出至 LED6 PWM
 * ---------------------------------------------------------------------------- */
static void App_ApplyPwmOutput(void)
{
    uint8_t base_duty = (s_app.source == SRC_UART) ? s_app.uart_duty : s_app.pot_duty;
    uint32_t scale    = (s_app.mode == 1U) ? (uint32_t)APP_MODE1_DUTY_SCALE_PCT
                                           : (uint32_t)APP_MODE2_DUTY_SCALE_PCT;
    int32_t  scaled   = (int32_t)(((uint32_t)base_duty * scale + 50UL) / 100UL);

    s_app.active_duty = App_ClampDuty(scaled);
    BSP_PWM_SetDuty(s_app.active_duty);
}

/* ----------------------------------------------------------------------------
 * 刷新状态指示灯（不触碰 DS0 闪烁灯和 DS6 PWM 灯）
 * ---------------------------------------------------------------------------- */
static void App_UpdateIndicators(void)
{
    BSP_LED_Set(APP_LED_MODE,  (s_app.mode == 2U) ? 1U : 0U);
    BSP_LED_Set(APP_LED_SRC,   (s_app.source == SRC_POT) ? 1U : 0U);
    BSP_LED_Set(APP_LED_ALARM, (s_app.alarm_flag != 0U) ? 1U : 0U);
}

/* ----------------------------------------------------------------------------
 * 刷新 8 位数码管显示
 * 布局：[0]模式(1/2) + [1]来源(1/2) + [2..4]分隔或中间数值 + [5..7]占空比(0~100)
 * 默认示例：模式1、来源2(电位器)、占空比50% -> "12 -  50"
 * ---------------------------------------------------------------------------- */
static void App_UpdateDisplay(void)
{
    BSP_SMG_SetDigit(APP_SMG_MODE_POS, s_app.mode, 0U);
    BSP_SMG_SetDigit(APP_SMG_SRC_POS, s_app.source, 0U);

#if (APP_SMG_SHOW_MID_VALUE == 1U)
    {
        int32_t mid_val = (s_app.source == SRC_UART) ? s_app.uart_k : s_app.pot_power_p;
        if ((mid_val >= 100) || (mid_val <= -10))
        {
            /* 3 位数值（如 P=100）占用第 3~5 位，避免按 2 位截断成 00 */
            BSP_SMG_ShowNumber(2U, 3U, mid_val, 0U);
        }
        else
        {
            BSP_SMG_ShowNumber(2U, 2U, mid_val, 1U);
            BSP_SMG_SetChar(4U, ' ', 0U);
        }
    }
#else
    BSP_SMG_SetChar(2U, ' ', 0U);
    BSP_SMG_SetChar(3U, APP_SMG_MID_SEP_CHAR, 0U);
    BSP_SMG_SetChar(4U, ' ', 0U);
#endif

    BSP_SMG_ShowNumber(APP_SMG_DUTY_POS, APP_SMG_DUTY_WIDTH,
                       (int32_t)s_app.active_duty, APP_SMG_DUTY_LEAD_ZERO);
}

/* ----------------------------------------------------------------------------
 * 任务 3：处理上位机串口指令
 *   - 支持发送 'B' 或 "BLINK" 随时手动触发“LED 闪烁三次，明暗间隔 1 秒”
 *   - 给定值 K=5~33：超范围回传告警信息 "505"；合法则换算为占空比并刷新显示与 PWM
 * ---------------------------------------------------------------------------- */
static void App_HandleUartCommand(const char *cmd)
{
    int32_t parsed_k = 0;

    while ((*cmd == ' ') || (*cmd == '\t'))
    {
        cmd++;
    }
    if (*cmd == '\0')
    {
        return;
    }

    /* 识别手动闪烁测试指令 'B' 或 "BLINK"（不区分大小写） */
    if (((cmd[1] == '\0') && (toupper((unsigned char)cmd[0]) == APP_UART_BLINK_CMD_CHAR)) ||
        ((toupper((unsigned char)cmd[0]) == 'B') &&
         (toupper((unsigned char)cmd[1]) == 'L') &&
         (toupper((unsigned char)cmd[2]) == 'I')))
    {
        App_StartLedBlink(APP_BLINK_TIMES);
        BSP_UART_Printf("OK: LED%u Blink %u times (interval %lums)\r\n",
                        (unsigned int)APP_LED_BLINK,
                        (unsigned int)APP_BLINK_TIMES,
                        (unsigned long)APP_BLINK_INTERVAL_MS);
        return;
    }

    /* 解析串口给定值 K */
    if (App_ParseKValue(cmd, &parsed_k) == 0U)
    {
        /* 无法解析为数字也按非法输入返回告警 "505" */
        s_app.alarm_flag = 1U;
        App_UpdateIndicators();
        BSP_UART_SendString(APP_ALARM_UART_TEXT);
        return;
    }

    /* 任务 3 核心校验：当 K 不在 [5, 33] 范围内时，向上位机发送告警信息 "505" */
    if ((parsed_k < APP_UART_K_MIN) || (parsed_k > APP_UART_K_MAX))
    {
        s_app.alarm_flag = 1U;
        App_UpdateIndicators();
        BSP_UART_SendString(APP_ALARM_UART_TEXT);

#if (APP_ALARM_USE_BEEP == 1U)
        BSP_BEEP_BeepMs(APP_ALARM_BEEP_MS);
#endif
#if (APP_BLINK_ON_ALARM == 1U)
        App_StartLedBlink(APP_BLINK_TIMES);
#endif
        return;
    }

    /* K 在有效范围内：清除告警，计算串口通道对应的占空比 */
    s_app.alarm_flag = 0U;
    s_app.uart_k     = parsed_k;
    s_app.uart_duty  = App_ConvertKToDuty(parsed_k);

    App_ApplyPwmOutput();
    App_UpdateIndicators();
    App_UpdateDisplay();

#if (APP_UART_ECHO_ON_SET == 1U)
    BSP_UART_Printf(APP_UART_SET_OK_FMT,
                    (int)s_app.uart_k,
                    (unsigned int)s_app.uart_duty,
                    (unsigned int)s_app.source);
#endif
}

int main(void)
{
    uint32_t  last_adc_ms    = 0UL;
    uint32_t  last_report_ms = 0UL;
    char      rx_frame[APP_UART_RX_BUF_LEN];
    BSP_Key_t key;

    /* 1. 初始化系统 1ms 精确时基与 NVIC 分组（任务 5 精确 1 秒延时也依赖此 SysTick） */
    BSP_Delay_Init();

    /* 2. 先初始化 LED，再初始化 LED6 的 PWM，确保 PC6 最终为复用推挽输出 */
    BSP_LED_Init();
    BSP_BEEP_Init();
    BSP_KEY_Init();
    BSP_SMG_Init();
    BSP_ADC_Init();
    BSP_PWM_Init(APP_PWM_FREQ_HZ, APP_PWM_ACTIVE_LOW);
    BSP_UART_Init(APP_UART_BAUDRATE);

    /* 3. 初始化状态参数 */
    s_app.mode       = (APP_INIT_MODE == 2U) ? 2U : 1U;
    s_app.source     = (APP_INIT_SOURCE == SRC_UART) ? SRC_UART : SRC_POT;
    s_app.uart_k     = APP_UART_DEFAULT_K;
    s_app.uart_duty  = App_ConvertKToDuty(s_app.uart_k);
    s_app.alarm_flag = 0U;

    s_blink.active           = 0U;
    s_blink.led_on           = 0U;
    s_blink.remaining_cycles = 0U;
    s_blink.phase_start_ms   = 0UL;

    BSP_UART_SendString(APP_UART_BOOT_BANNER);

    /* 首轮 ADC 采样与显示初始化 */
    s_app.adc_raw     = BSP_ADC_ReadAverage(APP_ADC_AVG_SAMPLES);
    s_app.pot_power_p = BSP_ADC_MapRange(s_app.adc_raw, APP_POT_P_MIN, APP_POT_P_MAX);
    s_app.pot_duty    = App_ConvertPToDuty(s_app.pot_power_p);
    App_ApplyPwmOutput();
    App_UpdateIndicators();
    App_UpdateDisplay();

    /* 任务 5：开机自动启动 LED 闪烁 3 次（明暗间隔 1 秒），不阻塞主循环 */
#if (APP_BLINK_ON_BOOT == 1U)
    App_StartLedBlink(APP_BLINK_TIMES);
#endif

    /* 4. 非阻塞主循环 */
    while (1)
    {
        uint32_t now = BSP_Delay_GetTick();

        /* 任务 5：推进 1 秒精确间隔 LED 闪烁状态机 */
        App_TickLedBlink(now);

        /* 任务 1 & 2：扫描按键 1（模式 1/2）、按键 2（来源 1/2）、附加闪烁键 */
        key = BSP_KEY_ScanNonBlocking();
        if (key == APP_KEY_MODE)
        {
            /* 按键 1：切换工作模式 1 <-> 2，数码管第 1 位同步显示 */
            s_app.mode = (s_app.mode == 1U) ? 2U : 1U;
            App_ApplyPwmOutput();
            App_UpdateIndicators();
            App_UpdateDisplay();
            BSP_UART_Printf("MODE SWITCH -> %u (SRC=%u, DUTY=%u%%)\r\n",
                            (unsigned int)s_app.mode,
                            (unsigned int)s_app.source,
                            (unsigned int)s_app.active_duty);
#if (APP_BLINK_ON_MODE_SWITCH == 1U)
            App_StartLedBlink(APP_BLINK_TIMES);
#endif
        }
        else if (key == APP_KEY_SOURCE)
        {
            /* 按键 2：切换给定来源 1(串口) <-> 2(电位器)，数码管第 2 位同步显示 */
            s_app.source = (s_app.source == SRC_UART) ? SRC_POT : SRC_UART;
            App_ApplyPwmOutput();
            App_UpdateIndicators();
            App_UpdateDisplay();
            BSP_UART_Printf("SOURCE SWITCH -> %u (%s, DUTY=%u%%)\r\n",
                            (unsigned int)s_app.source,
                            (s_app.source == SRC_UART) ? "UART" : "POT",
                            (unsigned int)s_app.active_duty);
        }
        else if (key == APP_KEY_BLINK)
        {
            /* 随时按下 KEY_UP 重演任务 5：LED 闪烁 3 次，明暗间隔 1 秒 */
            App_StartLedBlink(APP_BLINK_TIMES);
            BSP_UART_Printf("MANUAL BLINK: LED%u x %u (1000ms)\r\n",
                            (unsigned int)APP_LED_BLINK,
                            (unsigned int)APP_BLINK_TIMES);
        }

        /* 任务 3：接收串口给定值 K=5~33 并处理超范围告警 "505" */
        if (App_UartTryReadFrame(rx_frame, (uint16_t)sizeof(rx_frame)) > 0U)
        {
            App_HandleUartCommand(rx_frame);
        }

        /* 任务 4：周期采样旋转电位器电压 -> 折算功率 P -> 映射占空比并更新显示与 PWM */
        if ((uint32_t)(now - last_adc_ms) >= APP_ADC_SAMPLE_PERIOD_MS)
        {
            last_adc_ms = now;
            s_app.adc_raw     = BSP_ADC_ReadAverage(APP_ADC_AVG_SAMPLES);
            s_app.pot_power_p = BSP_ADC_MapRange(s_app.adc_raw, APP_POT_P_MIN, APP_POT_P_MAX);
            s_app.pot_duty    = App_ConvertPToDuty(s_app.pot_power_p);
            App_ApplyPwmOutput();
            App_UpdateDisplay();
        }

        /* 上位机定时监视上报 */
#if (APP_UART_REPORT_ENABLE == 1U)
        if ((uint32_t)(now - last_report_ms) >= APP_UART_REPORT_PERIOD_MS)
        {
            last_report_ms = now;
            BSP_UART_Printf(APP_UART_REPORT_FMT,
                            (unsigned int)s_app.mode,
                            (unsigned int)s_app.source,
                            (int)s_app.uart_k,
                            (int)s_app.pot_power_p,
                            (unsigned int)s_app.adc_raw,
                            (unsigned int)s_app.active_duty);
        }
#endif
    }
}
