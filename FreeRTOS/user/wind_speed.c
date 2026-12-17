/* wind_speed.c */
#include "wind_speed.h"
#include "sensor_data.h"

/* 由 EXTI 中断累加，32 位在 700Hz 下约 70 天才溢出，差值计算天然处理回绕 */
static volatile uint32_t wind_pulse_count;

/* CubeMX 生成的 EXTI9_5_IRQHandler 会调用这个弱回调 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == WIND_PULSE_PIN)
        wind_pulse_count++;
}

/* ---------------- 对外接口 ---------------- */

HAL_StatusTypeDef WIND_Init(void)
{
    wind_pulse_count = 0;
    return HAL_OK;
}

/* 在 window_ms 时间窗口内数脉冲，换算成赫兹。
 * 不用临界区：任务只读 32 位变量（M3 上是原子读），窗口两端各取一次差值即可。 */
HAL_StatusTypeDef WIND_ReadFrequency(float *hz, uint32_t window_ms)
{
    uint32_t c0, c1, t0, t1, dt;

    c0 = wind_pulse_count;
    t0 = HAL_GetTick();

    vTaskDelay(pdMS_TO_TICKS(window_ms));

    c1 = wind_pulse_count;
    t1 = HAL_GetTick();

    dt = t1 - t0;
    if (dt == 0)
        return HAL_ERROR;

    *hz = (float)(c1 - c0) * 1000.0f / (float)dt;
    return HAL_OK;
}

/* 风速，单位 m/s */
HAL_StatusTypeDef WIND_ReadSpeed(float *mps, uint32_t window_ms)
{
    float hz;

    if (WIND_ReadFrequency(&hz, window_ms) != HAL_OK)
        return HAL_ERROR;

    *mps = hz * WIND_MPS_PER_HZ;
    return HAL_OK;
}

/* ---------------- FreeRTOS 任务 ---------------- */

void vWINDTask(void *pvParameters)
{
    float mps;

    WIND_Init();

    for (;;)
    {
        if (WIND_ReadSpeed(&mps, 1000) == HAL_OK)
        {
            SensorData_Publish(SENSOR_WIND, mps, 0.0f);
        }
        vTaskDelay(pdMS_TO_TICKS(1000));   /* 1s 测量窗口 + 1s 间隔 */
    }
}

