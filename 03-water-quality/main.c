/**
 * @file    main.c
 * @brief   题目3：自来水水质监测与净水剂投放控制单元
 * @details 对应母题全部 5 项小任务 + 说明要求：
 *          1. 开机初始硬件状态设置：数码管初始内容 + 串口开机报文 + 跑马灯/呼吸灯；
 *          2. 按键 1 切换工作模式 0 / 1，工作模式在数码管第 1 位显示；
 *          3. 模式 0：采样电位器折算水质设定值，映射为 PWM 占空比控制 LED6（模拟直流电磁阀），
 *             并用串口定时显示采集数据；
 *          4. 对电位器采样/折算值设定上下限范围，超出范围触发声光与串口报警；
 *          5. 模式 1：通过串口发送单个数字/字母或文本，控制 LED 或数码管显示内容并回显。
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
#include <stdio.h>
#include <string.h>

typedef struct
{
    uint8_t  mode;             /* 当前模式：0=自动监测与投加，1=串口远程控制 */
    uint16_t adc_raw;          /* 滤波后的 12 位 AD 值（0~4095） */
    uint16_t voltage_mv;       /* 电位器输入电压（0~3300mV） */
    int32_t  wq_value;         /* 折算后的水质数值 */
    uint8_t  active_duty;      /* 当前 LED6 PWM 占空比（0~100） */
    uint8_t  alarm_state;      /* 0=正常，1=低于下限，2=高于上限 */
    uint8_t  m1_led_mask;      /* 模式 1 下 DS0~DS7 开关状态缓存（bit6 记录 PWM 开关） */
    char     m1_smg_text[16];  /* 模式 1 下数码管当前显示字符串缓存 */
} App_State_t;

static App_State_t s_app;

/* ----------------------------------------------------------------------------
 * 辅助函数：限幅占空比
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
 * 辅助函数：读取一帧串口数据（兼容带换行与无换行两种上位机设置）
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
 * 辅助函数：执行一次普通 LED 跑马灯（自动跳过被 PWM 占用的 LED6）
 * 原因：LED6(PC6) 处于 TIM3_CH1 复用推挽模式，对普通 LED 执行跑马灯时跳过
 * LED_PWM_INDEX 可避免和 PWM 引脚配置发生冲突。
 * ---------------------------------------------------------------------------- */
static void App_RunMarquee(uint8_t rounds, uint32_t step_ms)
{
    uint8_t r;
    uint8_t i;

    /* 跑马灯开始前先熄灭全部普通 LED，避免模式 1 已有常亮灯干扰跑马效果 */
    for (i = 0U; i < LED_COUNT; i++)
    {
        if (i != LED_PWM_INDEX)
        {
            BSP_LED_Off(i);
        }
    }

    for (r = 0U; r < rounds; r++)
    {
        for (i = 0U; i < LED_COUNT; i++)
        {
            if (i == LED_PWM_INDEX)
            {
                continue;
            }
            BSP_LED_On(i);
            BSP_Delay_ms(step_ms);
            BSP_LED_Off(i);
        }
    }
}

/* ----------------------------------------------------------------------------
 * 辅助函数：执行一次 LED6 平滑呼吸灯（从 0% 渐亮到 100%，再渐暗到 0%）
 * ---------------------------------------------------------------------------- */
static void App_RunBreathLed6(uint32_t step_ms)
{
    int16_t d;

    for (d = 0; d <= 100; d += 2)
    {
        BSP_PWM_SetDuty((uint8_t)d);
        BSP_Delay_ms(step_ms);
    }
    for (d = 100; d >= 0; d -= 2)
    {
        BSP_PWM_SetDuty((uint8_t)d);
        BSP_Delay_ms(step_ms);
    }
}

/* ----------------------------------------------------------------------------
 * 任务 1：开机初始硬件状态设置（数码管初始内容 + 串口欢迎报文 + 跑马灯/呼吸灯）
 * ---------------------------------------------------------------------------- */
static void App_RunBootSequence(void)
{
    BSP_SMG_ShowString(APP_BOOT_SMG_TEXT);
    BSP_UART_SendString(APP_BOOT_UART_TEXT);

#if (APP_BOOT_LED_EFFECT == 1U)
    App_RunMarquee(APP_BOOT_MARQUEE_ROUNDS, APP_BOOT_MARQUEE_STEP_MS);
#elif (APP_BOOT_LED_EFFECT == 2U)
    App_RunBreathLed6(APP_BOOT_BREATH_STEP_MS);
#elif (APP_BOOT_LED_EFFECT == 3U)
    App_RunMarquee(APP_BOOT_MARQUEE_ROUNDS, APP_BOOT_MARQUEE_STEP_MS);
    App_RunBreathLed6(APP_BOOT_BREATH_STEP_MS);
#else
    BSP_Delay_ms(APP_BOOT_SMG_HOLD_MS);
#endif
}

/* ----------------------------------------------------------------------------
 * 刷新模式 0 的数码管显示与指示灯
 * ---------------------------------------------------------------------------- */
static void App_UpdateMode0Display(void)
{
    BSP_SMG_SetDigit(APP_SMG_MODE_POS, 0U, 0U);
    BSP_SMG_ShowNumber(APP_SMG_VAL_POS, APP_SMG_VAL_WIDTH,
                       s_app.wq_value, APP_SMG_VAL_LEAD_ZERO);

#if (APP_SMG_VAL_DECIMAL == 1U)
    /* 若启用 1 位小数显示，则在数值区倒数第 2 位点亮小数点（如 33 -> 3.3） */
    if (APP_SMG_VAL_WIDTH >= 2U)
    {
        uint8_t dp_pos = (uint8_t)(APP_SMG_VAL_POS + APP_SMG_VAL_WIDTH - 2U);
        int32_t abs_v  = (s_app.wq_value >= 0) ? s_app.wq_value : -s_app.wq_value;
        uint8_t tens   = (uint8_t)((abs_v / 10) % 10);
        BSP_SMG_SetDigit(dp_pos, tens, 1U);
        /* 负小数如 -0.5（原值 -5）时补回左侧负号，防止被十位 '0.' 覆盖 */
        if ((s_app.wq_value < 0) && (abs_v < 10) && (APP_SMG_VAL_WIDTH >= 3U))
        {
            BSP_SMG_SetChar((uint8_t)(dp_pos - 1U), '-', 0U);
        }
    }
#endif

    BSP_SMG_SetChar(APP_SMG_SEP_POS, APP_SMG_SEP_CHAR, 0U);
    BSP_SMG_ShowNumber(APP_SMG_DUTY_POS, APP_SMG_DUTY_WIDTH,
                       (int32_t)s_app.active_duty, APP_SMG_DUTY_LEAD_ZERO);
}

/* ----------------------------------------------------------------------------
 * 刷新模式 1 的数码管显示（默认保留第 1 位为模式编号 '1'，后 7 位显示远程内容）
 * ---------------------------------------------------------------------------- */
static void App_UpdateMode1Display(void)
{
    char full_str[20];

#if (APP_M1_SMG_KEEP_MODE_BIT == 1U)
    full_str[0] = '1';
    strncpy(&full_str[1], s_app.m1_smg_text, sizeof(full_str) - 2U);
    full_str[sizeof(full_str) - 1U] = '\0';
    BSP_SMG_ShowString(full_str);
#else
    BSP_SMG_ShowString(s_app.m1_smg_text);
#endif
}

/* ----------------------------------------------------------------------------
 * 同步模式 0 指示灯与蜂鸣器
 * ---------------------------------------------------------------------------- */
static void App_UpdateMode0Indicators(void)
{
    BSP_LED_Set(APP_LED_MODE0, 1U);
    BSP_LED_Set(APP_LED_MODE1, 0U);
    BSP_LED_Set(APP_LED_ALARM, (s_app.alarm_state != 0U) ? 1U : 0U);

#if (APP_ALARM_USE_BEEP == 1U)
    BSP_BEEP_Set((s_app.alarm_state != 0U) ? 1U : 0U);
#endif
}

/* ----------------------------------------------------------------------------
 * 将模式 1 缓存的 LED 掩码应用到普通 LED（跳过 PWM 占用的 LED6）
 * ---------------------------------------------------------------------------- */
static void App_ApplyMode1LedMask(void)
{
    uint8_t i;

    for (i = 0U; i < LED_COUNT; i++)
    {
        if (i == LED_PWM_INDEX)
        {
            continue;
        }
        BSP_LED_Set(i, (uint8_t)((s_app.m1_led_mask >> i) & 0x01U));
    }
}

/* ----------------------------------------------------------------------------
 * 任务 3 & 4：模式 0 采集电位器、控制电磁阀 PWM 并检查超范围报警
 * ---------------------------------------------------------------------------- */
static void App_ProcessMode0(uint32_t now_ms, uint32_t *last_alarm_tx_ms)
{
    int32_t check_val;
    uint8_t prev_alarm = s_app.alarm_state;

    s_app.adc_raw    = BSP_ADC_ReadAverage(APP_ADC_AVG_SAMPLES);
    s_app.voltage_mv = BSP_ADC_ToMillivolt(s_app.adc_raw);
    s_app.wq_value   = BSP_ADC_MapRange(s_app.adc_raw, APP_WQ_VAL_MIN, APP_WQ_VAL_MAX);

    /* 将电位器采样值映射为直流电磁阀 PWM 占空比（LED6 亮度模拟） */
    s_app.active_duty = App_ClampDuty(
        BSP_ADC_MapRange(s_app.adc_raw, (int32_t)APP_DUTY_MIN, (int32_t)APP_DUTY_MAX));
    BSP_PWM_SetDuty(s_app.active_duty);

#if (APP_ALARM_ENABLE == 1U)
#if (APP_ALARM_CHECK_RAW == 1U)
    check_val = (int32_t)s_app.adc_raw;
#else
    check_val = s_app.wq_value;
#endif
    if (check_val < APP_ALARM_LOW_VAL)
    {
        s_app.alarm_state = 1U;
    }
    else if (check_val > APP_ALARM_HIGH_VAL)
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
    (void)check_val;
    (void)prev_alarm;
    (void)now_ms;
    (void)last_alarm_tx_ms;
    s_app.alarm_state = 0U;
#endif

    App_UpdateMode0Indicators();
    App_UpdateMode0Display();
}

/* ----------------------------------------------------------------------------
 * 任务 5：模式 1 处理串口控制 LED 或数码管显示内容的命令
 * 支持：
 *   1) 单数字 '0'~'7' ：控制对应 LED（DS0~DS7，LED6 用 PWM 100%/0% 模拟）
 *   2) 单字母 'A'/'O'/'B'/'R'/'H'/'L'/'S' ：控制全亮/全灭/蜂鸣/跑马灯/电磁阀档位
 *   3) "D:xxxxx" 或 "D=xxxxx" ：控制数码管显示指定内容
 *   4) 其他多字符文本（若 APP_M1_AUTO_SHOW_TEXT==1）：直接显示到数码管
 * ---------------------------------------------------------------------------- */
static void App_HandleMode1Command(const char *cmd)
{
    size_t len;
    char   ch;

    /* 跳过前导空格 */
    while ((*cmd == ' ') || (*cmd == '\t'))
    {
        cmd++;
    }

    len = strlen(cmd);
    if (len == 0U)
    {
        return;
    }

    /* 1. 数码管指定内容显示："D:123456" / "D=123456" / "d:1234" */
    if ((len >= 2U) &&
        (toupper((unsigned char)cmd[0]) == APP_CMD_SMG_PREFIX) &&
        ((cmd[1] == ':') || (cmd[1] == '=')))
    {
        strncpy(s_app.m1_smg_text, &cmd[2], sizeof(s_app.m1_smg_text) - 1U);
        s_app.m1_smg_text[sizeof(s_app.m1_smg_text) - 1U] = '\0';
        App_UpdateMode1Display();
        BSP_UART_Printf("OK: SMG Show [%s]\r\n", s_app.m1_smg_text);
        return;
    }

    /* 2. 单个数字或字母指令 */
    if (len == 1U)
    {
        ch = (char)toupper((unsigned char)cmd[0]);

        /* 数字 '0' ~ '7' 控制单个 LED */
        if ((ch >= '0') && (ch <= '7'))
        {
            uint8_t idx = (uint8_t)(ch - '0');

            if (idx == LED_PWM_INDEX)
            {
                /* LED6 为 PWM 通道，用 100% 和 0% 实现亮灭控制 */
#if (APP_M1_DIGIT_ACTION == 1U)
                s_app.active_duty = APP_M1_PWM_HIGH_DUTY;
#elif (APP_M1_DIGIT_ACTION == 2U)
                s_app.active_duty = 0U;
#else
                s_app.active_duty = (s_app.active_duty == 0U) ? APP_M1_PWM_HIGH_DUTY : 0U;
#endif
                BSP_PWM_SetDuty(s_app.active_duty);
                BSP_UART_Printf("OK: LED6(PWM) -> %u%%\r\n", (unsigned int)s_app.active_duty);
            }
            else
            {
#if (APP_M1_DIGIT_ACTION == 1U)
                s_app.m1_led_mask |= (uint8_t)(1U << idx);
#elif (APP_M1_DIGIT_ACTION == 2U)
                s_app.m1_led_mask &= (uint8_t)(~(1U << idx));
#else
                s_app.m1_led_mask ^= (uint8_t)(1U << idx);
#endif
                App_ApplyMode1LedMask();
                BSP_UART_Printf("OK: LED%u -> %s\r\n",
                                (unsigned int)idx,
                                ((s_app.m1_led_mask >> idx) & 0x01U) ? "ON" : "OFF");
            }

            /* 同时在数码管后 7 位回显当前指令字符，直观展示硬件响应 */
            s_app.m1_smg_text[0] = 'L';
            s_app.m1_smg_text[1] = 'E';
            s_app.m1_smg_text[2] = 'd';
            s_app.m1_smg_text[3] = '-';
            s_app.m1_smg_text[4] = ch;
            s_app.m1_smg_text[5] = '\0';
            App_UpdateMode1Display();
            return;
        }

        if (ch == APP_CMD_LED_ALL_ON)
        {
            s_app.m1_led_mask = 0xFFU;
            App_ApplyMode1LedMask();
            s_app.active_duty = APP_M1_PWM_HIGH_DUTY;
            BSP_PWM_SetDuty(s_app.active_duty);
            strcpy(s_app.m1_smg_text, " ALL-ON");
            App_UpdateMode1Display();
            BSP_UART_SendString("OK: All LEDs ON\r\n");
            return;
        }

        if (ch == APP_CMD_LED_ALL_OFF)
        {
            s_app.m1_led_mask = 0x00U;
            App_ApplyMode1LedMask();
            s_app.active_duty = 0U;
            BSP_PWM_SetDuty(0U);
            strcpy(s_app.m1_smg_text, "ALL-OFF");
            App_UpdateMode1Display();
            BSP_UART_SendString("OK: All LEDs OFF\r\n");
            return;
        }

        if (ch == APP_CMD_BEEP_BEEP)
        {
            BSP_BEEP_BeepMs(200UL);
            strcpy(s_app.m1_smg_text, "  bEEP ");
            App_UpdateMode1Display();
            BSP_UART_SendString("OK: BEEP 200ms\r\n");
            return;
        }

        if (ch == APP_CMD_MARQUEE)
        {
            strcpy(s_app.m1_smg_text, "  run  ");
            App_UpdateMode1Display();
            App_RunMarquee(1U, APP_BOOT_MARQUEE_STEP_MS);
            App_ApplyMode1LedMask();
            BSP_UART_SendString("OK: Marquee Done\r\n");
            return;
        }

        if (ch == APP_CMD_PWM_HIGH)
        {
            s_app.active_duty = App_ClampDuty((int32_t)APP_M1_PWM_HIGH_DUTY);
            BSP_PWM_SetDuty(s_app.active_duty);
            snprintf(s_app.m1_smg_text, sizeof(s_app.m1_smg_text),
                     " P-%03u ", (unsigned int)s_app.active_duty);
            App_UpdateMode1Display();
            BSP_UART_Printf("OK: Valve PWM HIGH (%u%%)\r\n", (unsigned int)s_app.active_duty);
            return;
        }

        if (ch == APP_CMD_PWM_LOW)
        {
            s_app.active_duty = App_ClampDuty((int32_t)APP_M1_PWM_LOW_DUTY);
            BSP_PWM_SetDuty(s_app.active_duty);
            snprintf(s_app.m1_smg_text, sizeof(s_app.m1_smg_text),
                     " P-%03u ", (unsigned int)s_app.active_duty);
            App_UpdateMode1Display();
            BSP_UART_Printf("OK: Valve PWM LOW (%u%%)\r\n", (unsigned int)s_app.active_duty);
            return;
        }

        if (ch == APP_CMD_PWM_STOP)
        {
            s_app.active_duty = 0U;
            BSP_PWM_SetDuty(0U);
            strcpy(s_app.m1_smg_text, " P-000 ");
            App_UpdateMode1Display();
            BSP_UART_SendString("OK: Valve PWM STOP (0%)\r\n");
            return;
        }
    }

    /* 3. 未匹配的单字符/多字符文本：若启用自动上屏，则直接送到数码管显示 */
#if (APP_M1_AUTO_SHOW_TEXT == 1U)
    strncpy(s_app.m1_smg_text, cmd, sizeof(s_app.m1_smg_text) - 1U);
    s_app.m1_smg_text[sizeof(s_app.m1_smg_text) - 1U] = '\0';
    App_UpdateMode1Display();
    BSP_UART_Printf("OK: SMG Text -> [%s]\r\n", s_app.m1_smg_text);
#else
    BSP_UART_Printf("ERR: Unknown cmd [%s]\r\n", cmd);
#endif
}

int main(void)
{
    uint32_t  last_adc_ms    = 0UL;
    uint32_t  last_report_ms = 0UL;
    uint32_t  last_alarm_ms  = 0UL;
    char      rx_frame[APP_UART_RX_BUF_LEN];
    BSP_Key_t key;

    /* 1. 初始化系统时基与各外设（先 LED 后 PWM，保证 PC6 为复用推挽输出） */
    BSP_Delay_Init();
    BSP_LED_Init();
    BSP_BEEP_Init();
    BSP_KEY_Init();
    BSP_SMG_Init();
    BSP_ADC_Init();
    BSP_PWM_Init(APP_PWM_FREQ_HZ, APP_PWM_ACTIVE_LOW);
    BSP_UART_Init(APP_UART_BAUDRATE);

    /* 2. 任务 1：执行开机初始硬件状态设置（数码管 + 串口 + 跑马灯/呼吸灯） */
    App_RunBootSequence();

    /* 3. 初始化运行状态 */
    s_app.mode        = APP_INIT_MODE;
    s_app.alarm_state = 0U;
    s_app.m1_led_mask = (uint8_t)(1U << APP_LED_MODE1);
    strncpy(s_app.m1_smg_text, APP_M1_DEFAULT_SMG_TEXT, sizeof(s_app.m1_smg_text) - 1U);
    s_app.m1_smg_text[sizeof(s_app.m1_smg_text) - 1U] = '\0';

    if (s_app.mode == 0U)
    {
        App_ProcessMode0(BSP_Delay_GetTick(), &last_alarm_ms);
    }
    else
    {
        App_ApplyMode1LedMask();
        App_UpdateMode1Display();
    }

    /* 4. 非阻塞主循环 */
    while (1)
    {
        uint32_t now = BSP_Delay_GetTick();

        /* 任务 2：按键 1 切换工作模式 0 <-> 1，第 1 位数码管同步更新 */
        key = BSP_KEY_ScanNonBlocking();
        if (key == APP_KEY_MODE)
        {
            s_app.mode = (s_app.mode == 0U) ? 1U : 0U;

            if (s_app.mode == 0U)
            {
                /* 切回模式 0：关闭模式 1 手动 LED，恢复自动水质监测与电磁阀控制 */
                BSP_LED_AllOff();
                App_ProcessMode0(now, &last_alarm_ms);
                BSP_UART_SendString("MODE SWITCH -> 0 (Auto Water Quality Monitor)\r\n");
            }
            else
            {
                /* 切入模式 1：静音报警蜂鸣器，恢复模式 1 串口控制状态 */
                BSP_BEEP_Off();
                s_app.alarm_state = 0U;
                App_ApplyMode1LedMask();
                App_UpdateMode1Display();
                BSP_UART_SendString("MODE SWITCH -> 1 (UART Control: 0-7/A/O/B/R/H/L/S/D:text)\r\n");
            }
        }

        /* 串口接收处理 */
        if (App_UartTryReadFrame(rx_frame, (uint16_t)sizeof(rx_frame)) > 0U)
        {
            if (s_app.mode == 1U)
            {
                /* 任务 5：模式 1 执行串口远程硬件控制 */
                App_HandleMode1Command(rx_frame);
            }
            else
            {
                BSP_UART_Printf("INFO: Current MODE=0 (Press KEY to enter MODE 1), rx=[%s]\r\n",
                                rx_frame);
            }
        }

        /* 模式 0 周期采样、电磁阀 PWM 控制、超限报警与串口数据输出 */
        if (s_app.mode == 0U)
        {
            if ((uint32_t)(now - last_adc_ms) >= APP_ADC_SAMPLE_PERIOD_MS)
            {
                last_adc_ms = now;
                App_ProcessMode0(now, &last_alarm_ms);
            }

#if (APP_UART_REPORT_ENABLE == 1U)
            if ((uint32_t)(now - last_report_ms) >= APP_UART_REPORT_PERIOD_MS)
            {
                last_report_ms = now;
                BSP_UART_Printf(APP_UART_REPORT_FMT,
                                (unsigned int)s_app.mode,
                                (int)s_app.wq_value,
                                (unsigned int)s_app.voltage_mv,
                                (unsigned int)s_app.adc_raw,
                                (unsigned int)s_app.active_duty,
                                (unsigned int)s_app.alarm_state);
            }
#endif
        }
    }
}
