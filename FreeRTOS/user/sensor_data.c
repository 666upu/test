/* sensor_data.c */
#include "sensor_data.h"
#include <string.h>

QueueHandle_t xSensorQueue = NULL;

static SensorSnapshot_t snapshot;

void SensorData_Init(void)
{
    xSensorQueue = xQueueCreate(16, sizeof(SensorMsg_t));
    memset(&snapshot, 0, sizeof(snapshot));
}

BaseType_t SensorData_Publish(SensorId_t id, float value1, float value2)
{
    SensorMsg_t msg;
    BaseType_t res;

    if (xSensorQueue == NULL)
        return pdFAIL;

    msg.id     = id;
    msg.value1 = value1;
    msg.value2 = value2;

    /* 用 0 超时：宁可丢一帧，也不要让传感器任务被显示/上传任务拖住 */
    res = xQueueSend(xSensorQueue, &msg, 0);

    /* 同时维护最新值快照，给显示和云端上传任务用 */
    taskENTER_CRITICAL();
    switch (id)
    {
    case SENSOR_SHT30:
        snapshot.sht_temp = value1;
        snapshot.sht_humi = value2;
        break;
    case SENSOR_BMP280:
        snapshot.bmp_temp = value1;
        snapshot.press_pa = value2;
        break;
    case SENSOR_GY302:
        snapshot.lux = value1;
        break;
    case SENSOR_GUVA:
        snapshot.uvi = value1;
        break;
    case SENSOR_GP2Y:
        snapshot.pm25 = value1;
        break;
    case SENSOR_YL83:
        snapshot.rain_wet = value1;
        snapshot.raining  = (value2 > 0.5f) ? 1U : 0U;
        break;
    case SENSOR_WIND:
        snapshot.wind_mps = value1;
        break;
    default:
        break;
    }
    snapshot.valid_mask |= (1UL << (uint32_t)id);
    taskEXIT_CRITICAL();

    return res;
}

void SensorData_GetSnapshot(SensorSnapshot_t *out)
{
    taskENTER_CRITICAL();
    *out = snapshot;
    taskEXIT_CRITICAL();
}
