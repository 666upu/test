/* yl83.c */
#include "yl83.h"
#include "adc.h"
#include "sensor_data.h"

static ADC_HandleTypeDef *yl83_adc;

/* ---------------- 底层 ADC 读取 ---------------- */

static HAL_StatusTypeDef YL83_ReadRaw(uint32_t *raw)
{
    if (HAL_ADC_Start(yl83_adc) != HAL_OK)
        return HAL_ERROR;

    if (HAL_ADC_PollForConversion(yl83_adc, 10) != HAL_OK)
    {
        HAL_ADC_Stop(yl83_adc);
        return HAL_TIMEOUT;
    }

    *raw = HAL_ADC_GetValue(yl83_adc);
    HAL_ADC_Stop(yl83_adc);
    return HAL_OK;
}

/* ---------------- 对外接口 ---------------- */

HAL_StatusTypeDef YL83_Init(ADC_HandleTypeDef *hadc)
{
    yl83_adc = hadc;

    /* F1 的 ADC 校准 */
    if (HAL_ADCEx_Calibration_Start(yl83_adc) != HAL_OK)
        return HAL_ERROR;

    return HAL_OK;
}

/* AO 电压，单位 V */
HAL_StatusTypeDef YL83_ReadVoltage(float *sensor_v)
{
    uint32_t raw;
    uint32_t sum = 0;

    for (uint32_t i = 0; i < YL83_SAMPLE_COUNT; i++)
    {
        if (YL83_ReadRaw(&raw) != HAL_OK)
            return HAL_ERROR;
        sum += raw;
    }

    *sensor_v = ((float)sum / (float)YL83_SAMPLE_COUNT) * YL83_ADC_VREF / YL83_ADC_FULL_SCALE;
    return HAL_OK;
}

/* 湿润度 0~100%：
 * 干燥时 AO 接近 YL83_DRY_VOLTAGE -> 0%
 * 完全湿润时 AO 接近 YL83_WET_VOLTAGE -> 100%
 */
HAL_StatusTypeDef YL83_ReadWetness(float *percent)
{
    float v;
    float span;
    float p;

    if (YL83_ReadVoltage(&v) != HAL_OK)
        return HAL_ERROR;

    span = YL83_DRY_VOLTAGE - YL83_WET_VOLTAGE;
    if (span <= 0.0f)
        return HAL_ERROR;

    p = (YL83_DRY_VOLTAGE - v) * 100.0f / span;
    if (p < 0.0f)
        p = 0.0f;
    if (p > 100.0f)
        p = 100.0f;

    *percent = p;
    return HAL_OK;
}

/* DO 数字输出：1 = 有雨（比较器翻转） */
uint8_t YL83_IsRaining(void)
{
    return (HAL_GPIO_ReadPin(YL83_DO_PORT, YL83_DO_PIN) == YL83_DO_ACTIVE_LEVEL) ? 1U : 0U;
}

/* ---------------- FreeRTOS 任务 ---------------- */

void vYL83Task(void *pvParameters)
{
    float wet;
    uint8_t raining;

    if (YL83_Init(&hadc3) != HAL_OK)
    {
        /* 初始化失败：可以先点灯提示，或者让本任务停在这里 */
        vTaskDelete(NULL);
    }

    for (;;)
    {
        if (YL83_ReadWetness(&wet) == HAL_OK)
        {
            raining = YL83_IsRaining();
            SensorData_Publish(SENSOR_YL83, wet, (float)raining);
        }
        vTaskDelay(pdMS_TO_TICKS(1000));   /* 1s 采一次 */
    }
}
