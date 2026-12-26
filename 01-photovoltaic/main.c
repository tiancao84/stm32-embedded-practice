/**
 * @file    main.c
 * @brief   题目1：光伏电压采集与 PWM 调光控制单元
 * @details 对应母题全部 5 项小任务 + 说明要求：
 *          1. 按键 1 切换工作模式 0 / 1，数码管第 1 位显示当前模式编号；
 *          2. 第 2、3 位显示光伏电压整数，第 4 位显示字符 'U'（如 12U），后 3 位显示占空比；
 *          3. 模式 0：ADC 采样电位器并线性映射得到占空比给定值，PWM 控制 LED6 亮度；
 *          4. 模式 1：通过串口设定占空比给定值，校验范围后更新 PWM；
 *          5. 占空比限幅调节 + 光伏电压超限报警 + 串口实时回显与周期监视。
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

/* 运行期状态结构体，便于在调试器 Watch 窗口一次查看所有关键变量 */
typedef struct
{
    uint8_t  mode;             /* 当前工作模式：0=电位器自动，1=串口设定 */
    uint16_t adc_raw;          /* 滤波后的 12 位 ADC 原始值（0~4095） */
    int32_t  pv_volt;          /* 折算后的光伏电压整数（如 5~15V） */
    uint8_t  pot_duty;         /* 电位器映射得到的占空比（0~100） */
    uint8_t  uart_duty;        /* 模式 1 下串口设定的占空比（0~100） */
    uint8_t  active_duty;      /* 当前实际输出到 PWM 的占空比 */
    uint8_t  alarm_state;      /* 0=正常，1=欠压，2=过压 */
} App_State_t;

static App_State_t s_app;

/* ----------------------------------------------------------------------------
 * 辅助函数：将占空比限制在 config.h 规定的 [APP_DUTY_MIN, APP_DUTY_MAX] 内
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
 * 辅助函数：读取一帧串口文本指令
 * 原因：考场串口助手可能勾选“发送新行”也可能不勾选。这里优先调用 ReadLine
 * 捕获以 \r/\n 结尾的帧；若无换行符但空闲超过 APP_UART_FRAME_TIMEOUT_MS，
 * 则调用 ReadAll 整帧取出，两种发送方式都能稳定响应。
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

            /* 去掉末尾可能残留的回车、换行和空白字符 */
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
 * 辅助函数：从串口字符串中解析整数值
 * 兼容 "50"、"D=50"、"DUTY=50"、"50%" 等常见上位机输入格式。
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

    /* 跳过前导空格 */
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
    /* 宽松模式：允许前缀字母与 '=' / ':'（如 D=50、DUTY:80），直接定位到数字或符号 */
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
 * 刷新状态指示 LED（模式灯 + 报警灯，绝不改动用作 PWM 的 LED6）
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
 * 布局：[0]模式 + [1..2]光伏电压整数 + [3]'U' + [4]分隔符 + [5..7]占空比
 * 示例：模式0、电压12V、占空比50% -> "012U  50"
 * ---------------------------------------------------------------------------- */
static void App_UpdateDisplay(void)
{
    BSP_SMG_SetDigit(APP_SMG_MODE_POS, s_app.mode, 0U);
    BSP_SMG_ShowNumber(APP_SMG_VOLT_POS, APP_SMG_VOLT_WIDTH,
                       s_app.pv_volt, APP_SMG_VOLT_LEAD_ZERO);
    BSP_SMG_SetChar(APP_SMG_UNIT_POS, APP_SMG_UNIT_CHAR, 0U);
    BSP_SMG_SetChar(APP_SMG_SEP_POS, APP_SMG_SEP_CHAR, 0U);
    BSP_SMG_ShowNumber(APP_SMG_DUTY_POS, APP_SMG_DUTY_WIDTH,
                       (int32_t)s_app.active_duty, APP_SMG_DUTY_LEAD_ZERO);
}

/* ----------------------------------------------------------------------------
 * 将当前模式对应的目标占空比写入 LED6 PWM 硬件通道
 * ---------------------------------------------------------------------------- */
static void App_ApplyPwmOutput(void)
{
    uint8_t target = (s_app.mode == 0U) ? s_app.pot_duty : s_app.uart_duty;
    s_app.active_duty = App_ClampDuty((int32_t)target);
    BSP_PWM_SetDuty(s_app.active_duty);
}

/* ----------------------------------------------------------------------------
 * 处理串口下发命令（模式 1 设定占空比，模式 0 提示当前模式）
 * ---------------------------------------------------------------------------- */
static void App_HandleUartCommand(const char *cmd)
{
    int32_t parsed_duty = 0;

    if (App_ParseIntValue(cmd, &parsed_duty) == 0U)
    {
        BSP_UART_Printf("ERR: Invalid cmd [%s]\r\n", cmd);
        return;
    }

    /* 检查串口下发的占空比是否在允许范围内 */
    if ((parsed_duty < (int32_t)APP_DUTY_MIN) || (parsed_duty > (int32_t)APP_DUTY_MAX))
    {
        BSP_UART_SendString(APP_ALARM_DUTY_ERR_TEXT);
        return;
    }

    s_app.uart_duty = (uint8_t)parsed_duty;

    if (s_app.mode == 1U)
    {
        App_ApplyPwmOutput();
        App_UpdateDisplay();
#if (APP_UART_ECHO_ON_SET == 1U)
        BSP_UART_Printf(APP_UART_SET_OK_FMT, (unsigned int)s_app.mode,
                        (unsigned int)s_app.active_duty);
#endif
    }
    else
    {
        /* 模式 0 下仍保存串口预设值并给出清晰提示，方便考官测试切模式后立即生效 */
        BSP_UART_Printf("INFO: Saved UART duty=%u%% (Press KEY to enter MODE 1)\r\n",
                        (unsigned int)s_app.uart_duty);
    }
}

/* ----------------------------------------------------------------------------
 * 执行一次 ADC 采样、光伏电压折算、占空比映射与超限报警判断
 * ---------------------------------------------------------------------------- */
static void App_SampleAndProcess(uint32_t now_ms, uint32_t *last_alarm_tx_ms)
{
    uint8_t prev_alarm = s_app.alarm_state;

    s_app.adc_raw = BSP_ADC_ReadAverage(APP_ADC_AVG_SAMPLES);

    /* 将 12 位 AD(0~4095) 线性折算为光伏电压整数 [APP_PV_VOLT_MIN, APP_PV_VOLT_MAX] */
    s_app.pv_volt = BSP_ADC_MapRange(s_app.adc_raw, APP_PV_VOLT_MIN, APP_PV_VOLT_MAX);

    /* 模式 0：将电位器 AD 采样值线性映射为占空比 [APP_DUTY_MIN, APP_DUTY_MAX] */
    s_app.pot_duty = App_ClampDuty(
        BSP_ADC_MapRange(s_app.adc_raw, (int32_t)APP_DUTY_MIN, (int32_t)APP_DUTY_MAX));

#if (APP_PV_ALARM_ENABLE == 1U)
    if (s_app.pv_volt < APP_PV_ALARM_LOW_V)
    {
        s_app.alarm_state = 1U;
    }
    else if (s_app.pv_volt > APP_PV_ALARM_HIGH_V)
    {
        s_app.alarm_state = 2U;
    }
    else
    {
        s_app.alarm_state = 0U;
    }

    /* 刚进入报警态或达到重复提醒间隔时，通过串口上报报警内容 */
    if (s_app.alarm_state != 0U)
    {
        if ((prev_alarm != s_app.alarm_state) ||
            ((uint32_t)(now_ms - *last_alarm_tx_ms) >= APP_ALARM_UART_PERIOD_MS))
        {
            *last_alarm_tx_ms = now_ms;
            if (s_app.alarm_state == 1U)
            {
                BSP_UART_SendString(APP_ALARM_PV_LOW_TEXT);
            }
            else
            {
                BSP_UART_SendString(APP_ALARM_PV_HIGH_TEXT);
            }
        }
    }
#else
    (void)prev_alarm;
    (void)now_ms;
    (void)last_alarm_tx_ms;
    s_app.alarm_state = 0U;
#endif

    App_ApplyPwmOutput();
    App_UpdateIndicators();
    App_UpdateDisplay();
}

int main(void)
{
    uint32_t  last_adc_ms    = 0UL;
    uint32_t  last_report_ms = 0UL;
    uint32_t  last_alarm_ms  = 0UL;
    char      rx_frame[APP_UART_RX_BUF_LEN];
    BSP_Key_t key;

    /* 1. 最先初始化 SysTick 1ms 时基与全局 NVIC 优先级分组，后续所有驱动均依赖它 */
    BSP_Delay_Init();

    /* 2. 先初始化普通 LED，再初始化 LED6 的 PWM：确保 PC6 最终工作在 AF_PP 复用输出模式 */
    BSP_LED_Init();
    BSP_BEEP_Init();
    BSP_KEY_Init();
    BSP_SMG_Init();
    BSP_ADC_Init();
    BSP_PWM_Init(APP_PWM_FREQ_HZ, APP_PWM_ACTIVE_LOW);
    BSP_UART_Init(APP_UART_BAUDRATE);

    /* 3. 初始化业务状态并执行首轮采样刷新 */
    s_app.mode        = APP_INIT_MODE;
    s_app.uart_duty   = App_ClampDuty((int32_t)APP_UART_DEFAULT_DUTY);
    s_app.alarm_state = 0U;

    BSP_UART_SendString(APP_UART_BOOT_BANNER);
    App_SampleAndProcess(BSP_Delay_GetTick(), &last_alarm_ms);

    /* 4. 非阻塞主循环：按键、串口、ADC 采样与周期上报互不阻塞，数码管由 TIM2 中断自动刷新 */
    while (1)
    {
        uint32_t now = BSP_Delay_GetTick();

        /* 任务 1：检测按键 1 切换工作模式 0 <-> 1 */
        key = BSP_KEY_ScanNonBlocking();
        if (key == APP_KEY_MODE)
        {
            s_app.mode = (s_app.mode == 0U) ? 1U : 0U;
            App_ApplyPwmOutput();
            App_UpdateIndicators();
            App_UpdateDisplay();
            BSP_UART_Printf("MODE SWITCH -> %u (DUTY=%u%%)\r\n",
                            (unsigned int)s_app.mode,
                            (unsigned int)s_app.active_duty);
        }

        /* 任务 4：接收并处理串口命令 */
        if (App_UartTryReadFrame(rx_frame, (uint16_t)sizeof(rx_frame)) > 0U)
        {
            App_HandleUartCommand(rx_frame);
        }

        /* 任务 2 & 3：周期采集电位器电压、映射占空比并更新数码管与报警 */
        if ((uint32_t)(now - last_adc_ms) >= APP_ADC_SAMPLE_PERIOD_MS)
        {
            last_adc_ms = now;
            App_SampleAndProcess(now, &last_alarm_ms);
        }

        /* 上位机串口定时监视上报 */
#if (APP_UART_REPORT_ENABLE == 1U)
        if ((uint32_t)(now - last_report_ms) >= APP_UART_REPORT_PERIOD_MS)
        {
            last_report_ms = now;
            BSP_UART_Printf(APP_UART_REPORT_FMT,
                            (unsigned int)s_app.mode,
                            (int)s_app.pv_volt,
                            (unsigned int)s_app.adc_raw,
                            (unsigned int)s_app.active_duty,
                            (unsigned int)s_app.alarm_state);
        }
#endif
    }
}
