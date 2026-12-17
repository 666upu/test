/* alarm.h */
/* JR6001 语音报警（无灯光）
 * 报警等级变化时播报对应曲目，持续报警按固定间隔重复播报。
 */
#ifndef __ALARM_H
#define __ALARM_H

#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "sensor_data.h"

/* ---------------- JR6001 曲目号 ----------------
 * 模块里的文件按 00001.mp3、00002.mp3、00003.mp3 命名
 * 00001 = 警告，00002 = 严重，00003 = 恢复正常
 */
#define ALARM_TRACK_WARN        1U
#define ALARM_TRACK_CRIT        2U
#define ALARM_TRACK_NORMAL      3U

/* 持续报警时重复播报的间隔 */
#define ALARM_REPEAT_MS         15000U

/* 可选蜂鸣器做兜底：默认关闭，改成 1 并接 PB8 即可 */
#define ALARM_USE_BUZZER        0
#if ALARM_USE_BUZZER
#define ALARM_BUZZER_PORT       GPIOB
#define ALARM_BUZZER_PIN        GPIO_PIN_8
#define ALARM_BUZZER_ON_LEVEL   GPIO_PIN_SET
#define ALARM_BUZZER_OFF_LEVEL  GPIO_PIN_RESET
#endif

/* ---------------- 报警阈值（按需修改） ---------------- */

/* PM2.5：单位 mg/m3 */
#define ALARM_PM25_WARN         0.075f
#define ALARM_PM25_CRIT         0.150f

/* 紫外线指数 */
#define ALARM_UV_WARN           5.0f
#define ALARM_UV_CRIT           8.0f

/* 风速：m/s（10.8≈6级，17.2≈8级） */
#define ALARM_WIND_WARN         10.8f
#define ALARM_WIND_CRIT         17.2f

/* 温湿度 */
#define ALARM_TEMP_HIGH_WARN    35.0f
#define ALARM_TEMP_HIGH_CRIT    40.0f
#define ALARM_TEMP_LOW_WARN     5.0f
#define ALARM_HUMI_HIGH_WARN    85.0f

/* 雨滴湿润度 % */
#define ALARM_RAIN_WET_WARN     60.0f

typedef enum
{
    ALARM_NONE = 0,
    ALARM_WARN,
    ALARM_CRIT
} AlarmLevel_t;

void         Alarm_Init(void);
AlarmLevel_t Alarm_Evaluate(const SensorSnapshot_t *s);
void         Alarm_SetMute(uint8_t mute);
void         vAlarmTask(void *pvParameters);

#endif
