/* guva_s12sd.c */
#include "guva_s12sd.h"
#include "adc.h"
#include "sensor_data.h"

static ADC_HandleTypeDef *guva_adc;

/* ---------------- 底层 ADC 读取 ---------------- */

static HAL_StatusTypeDef GUVA_ReadRaw(uint32_t *raw)
{
    if (HAL_ADC_Start(guva_adc) != HAL_OK)
        return HAL_ERROR;

    if (HAL_ADC_PollForConversion(guva_adc, 10) != HAL_OK)
    {
        HAL_ADC_Stop(guva_adc);
        return HAL_TIMEOUT;
    }

    *raw = HAL_ADC_GetValue(guva_adc);
    HAL_ADC_Stop(guva_adc);
    return HAL_OK;
}

/* ---------------- 对外接口 ---------------- */

HAL_StatusTypeDef GUVA_Init(ADC_HandleTypeDef *hadc)
{
    guva_adc = hadc;

    /* STM32F1 的 ADC 必须做一次校准，否则有零点误差 */
    if (HAL_ADCEx_Calibration_Start(guva_adc) != HAL_OK)
        return HAL_ERROR;

    return HAL_OK;
}

/* 读模块 AOUT 电压，单位 V */
HAL_StatusTypeDef GUVA_ReadVoltage(float *voltage_v)
{
    uint32_t raw;
    uint32_t sum = 0;

    for (uint32_t i = 0; i < GUVA_SAMPLE_COUNT; i++)
    {
        if (GUVA_ReadRaw(&raw) != HAL_OK)
            return HAL_ERROR;
        sum += raw;
    }

    *voltage_v = ((float)sum / (float)GUVA_SAMPLE_COUNT) * GUVA_ADC_VREF / GUVA_ADC_FULL_SCALE;
    return HAL_OK;
}

/* UV Index 与 Vout(mV) 对应表：
 * 0:<50, 1:227, 2:318, 3:408, 4:503, 5:606,
 * 6:696, 7:795, 8:881, 9:976, 10:1079, 11:1170+ */
static const uint16_t guva_uv_mv[12] =
{
    50, 227, 318, 408, 503, 606,
    696, 795, 881, 976, 1079, 1170
};

/* 按表分段线性插值换算 UV Index */
HAL_StatusTypeDef GUVA_ReadUVIndex(float *uvi)
{
    float v;
    float mv;
    uint8_t i;

    if (GUVA_ReadVoltage(&v) != HAL_OK)
        return HAL_ERROR;

    mv = v * 1000.0f;

    if (mv <= (float)guva_uv_mv[0])
    {
        *uvi = 0.0f;
        return HAL_OK;
    }

    if (mv >= (float)guva_uv_mv[11])
    {
        *uvi = 11.0f;
        return HAL_OK;
    }

    for (i = 0; i < 11; i++)
    {
        if (mv < (float)guva_uv_mv[i + 1])
        {
            *uvi = (float)i +
                   (mv - (float)guva_uv_mv[i]) /
                   (float)(guva_uv_mv[i + 1] - guva_uv_mv[i]);
            return HAL_OK;
        }
    }

    *uvi = 11.0f;
    return HAL_OK;
}

/* ---------------- FreeRTOS 任务 ---------------- */

void vGUVATask(void *pvParameters)
{
    float uvi;

    if (GUVA_Init(&hadc1) != HAL_OK)
    {
        /* 初始化失败：可以先点灯提示，或者让本任务停在这里 */
        vTaskDelete(NULL);
    }

    for (;;)
    {
#if GUVA_DEBUG_VOLTAGE
        /* 调试：发布 AOUT 电压(V)，屏幕 t16 会显示 xx V */
        if (GUVA_ReadVoltage(&uvi) == HAL_OK)
        {
            SensorData_Publish(SENSOR_GUVA, uvi, 0.0f);
        }
#else
        if (GUVA_ReadUVIndex(&uvi) == HAL_OK)
        {
            /* 0~2 低 / 3~5 中等 / 6~7 高 / 8~10 很高 / 11+ 极高 */
            SensorData_Publish(SENSOR_GUVA, uvi, 0.0f);
        }
#endif
        vTaskDelay(pdMS_TO_TICKS(1000));   /* 1s 采一次 */
    }
}
