/* gp2y1014au.c */
#include "gp2y1014au.h"
#include "adc.h"
#include "sensor_data.h"

static ADC_HandleTypeDef *gp2y_adc;

/* ---------------- 微秒级延时（DWT 周期计数器） ---------------- */

static void GP2Y_DelayUs(uint32_t us)
{
    uint32_t start  = DWT->CYCCNT;
    uint32_t cycles = us * (SystemCoreClock / 1000000U);

    while ((DWT->CYCCNT - start) < cycles)
    {
        /* busy wait */
    }
}

static void GP2Y_LedOn(void)
{
    HAL_GPIO_WritePin(GP2Y_LED_PORT, GP2Y_LED_PIN, GP2Y_LED_ON_LEVEL);
}

static void GP2Y_LedOff(void)
{
    HAL_GPIO_WritePin(GP2Y_LED_PORT, GP2Y_LED_PIN, GP2Y_LED_OFF_LEVEL);
}

/* 单次 ADC 转换（轮询） */
static HAL_StatusTypeDef GP2Y_ReadAdc(uint32_t *raw)
{
    if (HAL_ADC_Start(gp2y_adc) != HAL_OK)
        return HAL_ERROR;

    if (HAL_ADC_PollForConversion(gp2y_adc, 10) != HAL_OK)
    {
        HAL_ADC_Stop(gp2y_adc);
        return HAL_TIMEOUT;
    }

    *raw = HAL_ADC_GetValue(gp2y_adc);
    HAL_ADC_Stop(gp2y_adc);
    return HAL_OK;
}

/* ---------------- 对外接口 ---------------- */

HAL_StatusTypeDef GP2Y_Init(ADC_HandleTypeDef *hadc)
{
    gp2y_adc = hadc;

    /* 使能 DWT 周期计数器，用于微秒延时（Debug 不连接也能用） */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    GP2Y_LedOff();

    /* F1 的 ADC 校准 */
    if (HAL_ADCEx_Calibration_Start(gp2y_adc) != HAL_OK)
        return HAL_ERROR;

    return HAL_OK;
}

/* 按数据手册时序读 Vo 电压：
 * LED 亮 -> 280us -> 采样 -> 40us -> LED 灭 -> 等待到下一个 10ms 周期 */
HAL_StatusTypeDef GP2Y_ReadVoltage(float *sensor_v)
{
    uint32_t raw;
    uint32_t sum = 0;
    float v_adc;

#if GP2Y_DEBUG_FORCE_ON
    /* 调试：LED 常亮，等 10ms 稳定后直接采样一次 */
    GP2Y_LedOn();
    vTaskDelay(pdMS_TO_TICKS(10));

    if (GP2Y_ReadAdc(&raw) != HAL_OK)
    {
        GP2Y_LedOff();
        return HAL_ERROR;
    }

    GP2Y_LedOff();

    v_adc = (float)raw * GP2Y_ADC_VREF / GP2Y_ADC_FULL_SCALE;
    *sensor_v = v_adc * GP2Y_DIVIDER_RATIO;
    return HAL_OK;
#else
    for (uint32_t i = 0; i < GP2Y_SAMPLE_COUNT; i++)
    {
        GP2Y_LedOn();
        GP2Y_DelayUs(280);

        if (GP2Y_ReadAdc(&raw) != HAL_OK)
        {
            GP2Y_LedOff();
            return HAL_ERROR;
        }
        sum += raw;

        GP2Y_DelayUs(40);
        GP2Y_LedOff();

        /* 10ms 采样周期；vTaskDelay 让出 CPU，比忙等 9680us 合理 */
        vTaskDelay(pdMS_TO_TICKS(10));
    }

    v_adc = ((float)sum / (float)GP2Y_SAMPLE_COUNT) * GP2Y_ADC_VREF / GP2Y_ADC_FULL_SCALE;
    *sensor_v = v_adc * GP2Y_DIVIDER_RATIO;
    return HAL_OK;
#endif
}

/* 浓度拟合公式：
 * 浓度(mg/m3) = 0.18 × VO(V) - 0.162，负值钳到 0 */
HAL_StatusTypeDef GP2Y_ReadDensity(float *mg_m3)
{
    float v;
    float d;

    if (GP2Y_ReadVoltage(&v) != HAL_OK)
        return HAL_ERROR;

    d = GP2Y_DENSITY_SLOPE * v - GP2Y_DENSITY_OFFSET;
    if (d < 0.0f)
        d = 0.0f;

    *mg_m3 = d;
    return HAL_OK;
}

/* ---------------- FreeRTOS 任务 ---------------- */

void vGP2YTask(void *pvParameters)
{
    float mg;

    if (GP2Y_Init(&hadc2) != HAL_OK)
    {
        /* 初始化失败：可以先点灯提示，或者让本任务停在这里 */
        vTaskDelete(NULL);
    }

    for (;;)
    {
#if GP2Y_DEBUG_VOLTAGE
        /* 调试：发布 Vo 电压(V)，屏幕 t2 会显示 xx V */
        if (GP2Y_ReadVoltage(&mg) == HAL_OK)
        {
            SensorData_Publish(SENSOR_GP2Y, mg, 0.0f);
        }
#else
        if (GP2Y_ReadDensity(&mg) == HAL_OK)
        {
            SensorData_Publish(SENSOR_GP2Y, mg, 0.0f);
        }
#endif
        vTaskDelay(pdMS_TO_TICKS(2000));   /* 一次读取约 100ms，2s 采一轮 */
    }
}
