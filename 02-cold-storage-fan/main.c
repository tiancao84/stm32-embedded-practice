/**
 * @file    main.c
 * @brief   题目2：冷库风机风冷调节单元
 * @details 对应母题全部 5 项小任务 + 说明要求：
 *          1. 按键 1 切换工作模式 0 / 1，数码管第 1 位显示模式编号；
 *          2. 第 2、3 位显示速度设定值，第 4 位显示字符 'C'（如 35C），后 3 位显示占空比；
 *          3. 模式 0：采样电位器的速度设定值，线性映射为 PWM 占空比控制 LED6（风机转速）；
 *          4. 模式 1：通过串口下发速度设定值，线性映射为 PWM 占空比控制风机转速；
 *          5. 占空比限幅调节 + 上下限报警（声光+串口） + 串口实时回显与周期监视。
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

typedef struct
{
    uint8_t  mode;             /* 当前工作模式：0=电位器给定，1=串口给定 */
    uint16_t adc_raw;          /* 滤波后的 12 位 ADC 值（0~4095） */
    int32_t  pot_speed;        /* 电位器折算的速度/库温设定值 */
    int32_t  uart_speed;       /* 串口下发的速度/库温设定值 */
    int32_t  active_speed;     /* 当前生效的速度/库温设定值（显示在 2~3 位） */
    uint8_t  uart_direct_duty; /* APP_UART_SET_IS_DIRECT_DUTY==1 时的串口占空比 */
    uint8_t  active_duty;      /* 当前实际输出的 PWM 占空比（显示在后 3 位） */
    uint8_t  alarm_state;      /* 0=正常，1=过低报警，2=过高报警 */
} App_State_t;

static App_State_t s_app;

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
 * 辅助函数：将速度/库温设定值 [APP_SPEED_SET_MIN, APP_SPEED_SET_MAX]
 *           线性映射为 PWM 占空比 [APP_DUTY_MIN, APP_DUTY_MAX]（四舍五入）
 * 原因：使用 64 位中间量避免大范围量程乘法溢出，同时支持反向映射（若 MAX < MIN）。
 * ---------------------------------------------------------------------------- */
static uint8_t App_MapSpeedToDuty(int32_t speed_val)
{
    int32_t in_span  = APP_SPEED_SET_MAX - APP_SPEED_SET_MIN;
    int32_t out_span = (int32_t)APP_DUTY_MAX - (int32_t)APP_DUTY_MIN;
    int64_t num;
    int32_t duty;

    if (in_span == 0)
    {
        return (uint8_t)APP_DUTY_MIN;
    }

    /* 先将输入值夹紧到量程范围内 */
    if (in_span > 0)
    {
        if (speed_val < APP_SPEED_SET_MIN) { speed_val = APP_SPEED_SET_MIN; }
        if (speed_val > APP_SPEED_SET_MAX) { speed_val = APP_SPEED_SET_MAX; }
    }
    else
    {
        if (speed_val > APP_SPEED_SET_MIN) { speed_val = APP_SPEED_SET_MIN; }
        if (speed_val < APP_SPEED_SET_MAX) { speed_val = APP_SPEED_SET_MAX; }
    }

    num = (int64_t)(speed_val - APP_SPEED_SET_MIN) * (int64_t)out_span;
    if ((num >= 0 && in_span > 0) || (num <= 0 && in_span < 0))
    {
        duty = (int32_t)APP_DUTY_MIN + (int32_t)((num + in_span / 2) / in_span);
    }
    else
    {
        duty = (int32_t)APP_DUTY_MIN + (int32_t)((num - in_span / 2) / in_span);
    }

    return App_ClampDuty(duty);
}

/* ----------------------------------------------------------------------------
 * 辅助函数：读取一帧串口数据（同时兼容带 \r\n 换行符与不带换行符的帧）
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
 * 辅助函数：从串口文本指令中提取整数（支持 "35"、"C=35"、"S=35"、"35C" 等）
 * ---------------------------------------------------------------------------- */
static uint8_t App_ParseIntValue(const char *str, int32_t *out_val)
{
    const char *p = str;
    char       *end_ptr = 0;
    long        val;

    if ((str == 0) || (out_val == 0))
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

    *out_val = (int32_t)val;
    return 1U;
}

/* ----------------------------------------------------------------------------
 * 刷新指示灯与蜂鸣器（不触碰作为 PWM 的 LED6）
 * ---------------------------------------------------------------------------- */
static void App_UpdateIndicators(void)
{
    BSP_LED_Set(APP_LED_MODE0, (s_app.mode == 0U) ? 1U : 0U);
    BSP_LED_Set(APP_LED_MODE1, (s_app.mode == 1U) ? 1U : 0U);
    BSP_LED_Set(APP_LED_ALARM, (s_app.alarm_state != 0U) ? 1U : 0U);

#if (APP_ALARM_USE_BEEP == 1U)
    BSP_BEEP_Set((s_app.alarm_state != 0U) ? 1U : 0U);
#endif
}

/* ----------------------------------------------------------------------------
 * 刷新 8 位数码管显示
 * 布局：[0]模式 + [1..2]速度设定值 + [3]'C' + [4]分隔符 + [5..7]占空比
 * 示例：模式0、设定值35C、占空比58% -> "035C  58"
 * ---------------------------------------------------------------------------- */
static void App_UpdateDisplay(void)
{
    BSP_SMG_SetDigit(APP_SMG_MODE_POS, s_app.mode, 0U);
    BSP_SMG_ShowNumber(APP_SMG_VAL_POS, APP_SMG_VAL_WIDTH,
                       s_app.active_speed, APP_SMG_VAL_LEAD_ZERO);
    BSP_SMG_SetChar(APP_SMG_UNIT_POS, APP_SMG_UNIT_CHAR, 0U);
    BSP_SMG_SetChar(APP_SMG_SEP_POS, APP_SMG_SEP_CHAR, 0U);
    BSP_SMG_ShowNumber(APP_SMG_DUTY_POS, APP_SMG_DUTY_WIDTH,
                       (int32_t)s_app.active_duty, APP_SMG_DUTY_LEAD_ZERO);
}

/* ----------------------------------------------------------------------------
 * 根据当前工作模式计算生效设定值与 PWM 占空比，并输出到 LED6
 * ---------------------------------------------------------------------------- */
static void App_ApplyControl(void)
{
    if (s_app.mode == 0U)
    {
        /* 模式 0：使用电位器采样的速度设定值并映射得到占空比 */
        s_app.active_speed = s_app.pot_speed;
        s_app.active_duty  = App_MapSpeedToDuty(s_app.active_speed);
    }
    else
    {
        /* 模式 1：使用串口下发的速度设定值（或直接占空比）控制风机转速 */
        s_app.active_speed = s_app.uart_speed;
#if (APP_UART_SET_IS_DIRECT_DUTY == 1U)
        s_app.active_duty  = App_ClampDuty((int32_t)s_app.uart_direct_duty);
#else
        s_app.active_duty  = App_MapSpeedToDuty(s_app.active_speed);
#endif
    }

    BSP_PWM_SetDuty(s_app.active_duty);
}

/* ----------------------------------------------------------------------------
 * 检查报警状态并在需要时通过串口发送报警信息
 * ---------------------------------------------------------------------------- */
static void App_CheckAlarm(uint32_t now_ms, uint32_t *last_alarm_tx_ms)
{
#if (APP_ALARM_ENABLE == 1U)
    uint8_t prev_alarm = s_app.alarm_state;

    if (s_app.active_speed < APP_ALARM_LOW_VAL)
    {
        s_app.alarm_state = 1U;
    }
    else if (s_app.active_speed > APP_ALARM_HIGH_VAL)
    {
        s_app.alarm_state = 2U;
    }
    else
    {
        s_app.alarm_state = 0U;
    }

    if (s_app.alarm_state != 0U)
    {
        if ((prev_alarm != s_app.alarm_state) ||
            ((uint32_t)(now_ms - *last_alarm_tx_ms) >= APP_ALARM_UART_PERIOD_MS))
        {
            *last_alarm_tx_ms = now_ms;
            if (s_app.alarm_state == 1U)
            {
                BSP_UART_SendString(APP_ALARM_LOW_TEXT);
            }
            else
            {
                BSP_UART_SendString(APP_ALARM_HIGH_TEXT);
            }
        }
    }
#else
    (void)now_ms;
    (void)last_alarm_tx_ms;
    s_app.alarm_state = 0U;
#endif
}

/* ----------------------------------------------------------------------------
 * 处理串口下发的速度设定值指令
 * ---------------------------------------------------------------------------- */
static void App_HandleUartCommand(const char *cmd, uint32_t now_ms, uint32_t *last_alarm_tx_ms)
{
    int32_t val = 0;

    if (App_ParseIntValue(cmd, &val) == 0U)
    {
        BSP_UART_Printf("ERR: Invalid cmd [%s]\r\n", cmd);
        return;
    }

#if (APP_UART_SET_IS_DIRECT_DUTY == 1U)
    if ((val < (int32_t)APP_DUTY_MIN) || (val > (int32_t)APP_DUTY_MAX))
    {
        BSP_UART_SendString(APP_ALARM_CMD_ERR_TEXT);
        return;
    }
    s_app.uart_direct_duty = (uint8_t)val;
#else
    {
        int32_t lo = (APP_SPEED_SET_MIN <= APP_SPEED_SET_MAX) ? APP_SPEED_SET_MIN : APP_SPEED_SET_MAX;
        int32_t hi = (APP_SPEED_SET_MIN <= APP_SPEED_SET_MAX) ? APP_SPEED_SET_MAX : APP_SPEED_SET_MIN;
        if ((val < lo) || (val > hi))
        {
            BSP_UART_SendString(APP_ALARM_CMD_ERR_TEXT);
            return;
        }
        s_app.uart_speed = val;
    }
#endif

    if (s_app.mode == 1U)
    {
        App_ApplyControl();
        App_CheckAlarm(now_ms, last_alarm_tx_ms);
        App_UpdateIndicators();
        App_UpdateDisplay();
#if (APP_UART_ECHO_ON_SET == 1U)
        BSP_UART_Printf(APP_UART_SET_OK_FMT,
                        (unsigned int)s_app.mode,
                        (int)s_app.active_speed,
                        (unsigned int)s_app.active_duty);
#endif
    }
    else
    {
#if (APP_UART_SET_IS_DIRECT_DUTY == 1U)
        BSP_UART_Printf("INFO: Saved UART DUTY=%u%% (Press KEY to enter MODE 1)\r\n",
                        (unsigned int)s_app.uart_direct_duty);
#else
        BSP_UART_Printf("INFO: Saved UART SET=%dC (Press KEY to enter MODE 1)\r\n",
                        (int)s_app.uart_speed);
#endif
    }
}

int main(void)
{
    uint32_t  last_adc_ms    = 0UL;
    uint32_t  last_report_ms = 0UL;
    uint32_t  last_alarm_ms  = 0UL;
    char      rx_frame[APP_UART_RX_BUF_LEN];
    BSP_Key_t key;

    /* 1. 初始化系统 1ms 时基与 NVIC 优先级分组 */
    BSP_Delay_Init();

    /* 2. 先初始化 LED，再初始化 PWM（确保 PC6 最终为复用推挽输出） */
    BSP_LED_Init();
    BSP_BEEP_Init();
    BSP_KEY_Init();
    BSP_SMG_Init();
    BSP_ADC_Init();
    BSP_PWM_Init(APP_PWM_FREQ_HZ, APP_PWM_ACTIVE_LOW);
    BSP_UART_Init(APP_UART_BAUDRATE);

    /* 3. 初始化默认参数 */
    s_app.mode             = APP_INIT_MODE;
    s_app.uart_speed       = APP_UART_DEFAULT_SPEED;
    s_app.uart_direct_duty = App_MapSpeedToDuty(APP_UART_DEFAULT_SPEED);
    s_app.alarm_state      = 0U;

    BSP_UART_SendString(APP_UART_BOOT_BANNER);

    /* 首轮采样刷新 */
    s_app.adc_raw   = BSP_ADC_ReadAverage(APP_ADC_AVG_SAMPLES);
    s_app.pot_speed = BSP_ADC_MapRange(s_app.adc_raw, APP_SPEED_SET_MIN, APP_SPEED_SET_MAX);
    App_ApplyControl();
    App_CheckAlarm(BSP_Delay_GetTick(), &last_alarm_ms);
    App_UpdateIndicators();
    App_UpdateDisplay();

    /* 4. 非阻塞主循环 */
    while (1)
    {
        uint32_t now = BSP_Delay_GetTick();

        /* 任务 1：按键 1 切换工作模式 0 <-> 1 */
        key = BSP_KEY_ScanNonBlocking();
        if (key == APP_KEY_MODE)
        {
            s_app.mode = (s_app.mode == 0U) ? 1U : 0U;
            App_ApplyControl();
            App_CheckAlarm(now, &last_alarm_ms);
            App_UpdateIndicators();
            App_UpdateDisplay();
            BSP_UART_Printf("MODE SWITCH -> %u (SET=%dC, DUTY=%u%%)\r\n",
                            (unsigned int)s_app.mode,
                            (int)s_app.active_speed,
                            (unsigned int)s_app.active_duty);
        }

        /* 任务 4：串口下发速度设定值 */
        if (App_UartTryReadFrame(rx_frame, (uint16_t)sizeof(rx_frame)) > 0U)
        {
            App_HandleUartCommand(rx_frame, now, &last_alarm_ms);
        }

        /* 任务 2 & 3：周期采集电位器、映射风机 PWM 占空比并更新显示与报警 */
        if ((uint32_t)(now - last_adc_ms) >= APP_ADC_SAMPLE_PERIOD_MS)
        {
            last_adc_ms = now;
            s_app.adc_raw   = BSP_ADC_ReadAverage(APP_ADC_AVG_SAMPLES);
            s_app.pot_speed = BSP_ADC_MapRange(s_app.adc_raw, APP_SPEED_SET_MIN, APP_SPEED_SET_MAX);
            App_ApplyControl();
            App_CheckAlarm(now, &last_alarm_ms);
            App_UpdateIndicators();
            App_UpdateDisplay();
        }

        /* 上位机定时监视上报 */
#if (APP_UART_REPORT_ENABLE == 1U)
        if ((uint32_t)(now - last_report_ms) >= APP_UART_REPORT_PERIOD_MS)
        {
            last_report_ms = now;
            BSP_UART_Printf(APP_UART_REPORT_FMT,
                            (unsigned int)s_app.mode,
                            (int)s_app.active_speed,
                            (unsigned int)s_app.adc_raw,
                            (unsigned int)s_app.active_duty,
                            (unsigned int)s_app.alarm_state);
        }
#endif
    }
}
