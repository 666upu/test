/* sensor_data.h */
/* 传感器数据汇总队列：各传感器任务发布，显示任务消费 */
#ifndef __SENSOR_DATA_H
#define __SENSOR_DATA_H

#include "main.h"
#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

typedef enum
{
    SENSOR_SHT30 = 0,   /* value1=温度℃  value2=湿度% */
    SENSOR_BMP280,      /* value1=温度℃  value2=气压Pa */
    SENSOR_GY302,       /* value1=光照lux */
    SENSOR_GUVA,        /* value1=UV index */
    SENSOR_GP2Y,        /* value1=PM2.5 mg/m3 */
    SENSOR_YL83,        /* value1=湿润度%  value2=1有雨/0干燥 */
    SENSOR_WIND         /* value1=风速m/s */
} SensorId_t;

typedef struct
{
    SensorId_t id;
    float      value1;
    float      value2;
} SensorMsg_t;

/* 所有传感器的最新值快照，显示任务用队列，云端上传任务用快照 */
typedef struct
{
    float    sht_temp;
    float    sht_humi;
    float    bmp_temp;
    float    press_pa;
    float    lux;
    float    uvi;
    float    pm25;
    float    rain_wet;
    float    wind_mps;
    uint8_t  raining;
    uint32_t valid_mask;
} SensorSnapshot_t;

extern QueueHandle_t xSensorQueue;

/* 必须在 vTaskStartScheduler() 之前调用 */
void       SensorData_Init(void);

/* 在传感器任务里调用，不阻塞；队列满时直接丢弃这一帧 */
BaseType_t SensorData_Publish(SensorId_t id, float value1, float value2);

/* 取最新值快照（临界区保护，可在任意任务里调用） */
void SensorData_GetSnapshot(SensorSnapshot_t *out);

#endif
