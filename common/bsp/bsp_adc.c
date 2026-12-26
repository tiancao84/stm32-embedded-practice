/**
 * @file    bsp_adc.c
 * @brief   板载旋转电位器（VR1）ADC1 采样与量程折算驱动实现
 */

#include "bsp_adc.h"
#include "bsp_delay.h"

void BSP_ADC_Init(void)
{
    GPIO_InitTypeDef gpio_init;
    ADC_InitTypeDef  adc_init;

    /* 1. 使能电位器 GPIO 时钟与 ADC1 时钟 */
    RCC_APB2PeriphClockCmd(POT_ADC_GPIO_CLK | POT_ADC_CLK, ENABLE);

    /* 2. 配置 ADC 时钟分频（72MHz / 6 = 12MHz，满足 STM32F1 <= 14MHz 要求） */
    RCC_ADCCLKConfig(POT_ADC_CLK_DIV);

    /* 3. 配置电位器采样引脚为模拟输入模式（关闭数字输入缓冲和上下拉） */
    gpio_init.GPIO_Pin  = POT_ADC_GPIO_PIN;
    gpio_init.GPIO_Mode = GPIO_Mode_AIN;
    GPIO_Init(POT_ADC_GPIO_PORT, &gpio_init);

    /* 4. 复位并初始化 ADC1 为独立单通道软件触发模式 */
    ADC_DeInit(POT_ADC);
    adc_init.ADC_Mode               = ADC_Mode_Independent;
    adc_init.ADC_ScanConvMode       = DISABLE;
    adc_init.ADC_ContinuousConvMode = DISABLE;
    adc_init.ADC_ExternalTrigConv   = ADC_ExternalTrigConv_None;
    adc_init.ADC_DataAlign          = ADC_DataAlign_Right;
    adc_init.ADC_NbrOfChannel       = 1U;
    ADC_Init(POT_ADC, &adc_init);

    /* 5. 使能 ADC1 并执行出厂上电校准，减小零点误差 */
    ADC_Cmd(POT_ADC, ENABLE);

    ADC_ResetCalibration(POT_ADC);
    while (ADC_GetResetCalibrationStatus(POT_ADC) != RESET)
    {
    }

    ADC_StartCalibration(POT_ADC);
    while (ADC_GetCalibrationStatus(POT_ADC) != RESET)
    {
    }
}

uint16_t BSP_ADC_ReadChannel(uint8_t channel)
{
    /* 配置规则组第 1 序列的采样通道与长采样周期（239.5 周期，抗电位器阻抗干扰） */
    ADC_RegularChannelConfig(POT_ADC, channel, 1U, POT_ADC_SAMPLE_TIME);

    /* 启动软件触发转换并等待 EOC 标志置位 */
    ADC_SoftwareStartConvCmd(POT_ADC, ENABLE);
    while (ADC_GetFlagStatus(POT_ADC, ADC_FLAG_EOC) == RESET)
    {
    }

    /* 读取转换结果会自动清除 EOC 标志 */
    return ADC_GetConversionValue(POT_ADC);
}

uint16_t BSP_ADC_ReadRaw(void)
{
    return BSP_ADC_ReadChannel(POT_ADC_CHANNEL);
}

uint16_t BSP_ADC_ReadAverage(uint8_t samples)
{
    uint32_t sum = 0U;
    uint8_t  i;

    if (samples == 0U)
    {
        samples = 1U;
    }

    for (i = 0U; i < samples; i++)
    {
        sum += BSP_ADC_ReadRaw();
        if ((i + 1U) < samples)
        {
            BSP_Delay_us(20U);
        }
    }

    return (uint16_t)((sum + (uint32_t)(samples / 2U)) / samples);
}

uint16_t BSP_ADC_ToMillivolt(uint16_t raw)
{
    if (raw > POT_ADC_MAX_RAW)
    {
        raw = POT_ADC_MAX_RAW;
    }
    return (uint16_t)(((uint32_t)raw * POT_ADC_VREF_MV + (POT_ADC_MAX_RAW / 2U)) / POT_ADC_MAX_RAW);
}

float BSP_ADC_ToVoltage(uint16_t raw)
{
    if (raw > POT_ADC_MAX_RAW)
    {
        raw = POT_ADC_MAX_RAW;
    }
    return ((float)raw * ((float)POT_ADC_VREF_MV / 1000.0f)) / (float)POT_ADC_MAX_RAW;
}

int32_t BSP_ADC_MapRange(uint16_t raw, int32_t out_min, int32_t out_max)
{
    int32_t span;
    int32_t delta;

    if (raw > POT_ADC_MAX_RAW)
    {
        raw = POT_ADC_MAX_RAW;
    }

    span = out_max - out_min;
    if (span >= 0)
    {
        delta = (int32_t)(((int64_t)raw * span + (POT_ADC_MAX_RAW / 2)) / POT_ADC_MAX_RAW);
    }
    else
    {
        delta = (int32_t)(((int64_t)raw * span - (POT_ADC_MAX_RAW / 2)) / POT_ADC_MAX_RAW);
    }

    return out_min + delta;
}

float BSP_ADC_MapRangeFloat(uint16_t raw, float out_min, float out_max)
{
    if (raw > POT_ADC_MAX_RAW)
    {
        raw = POT_ADC_MAX_RAW;
    }
    return out_min + ((float)raw / (float)POT_ADC_MAX_RAW) * (out_max - out_min);
}
