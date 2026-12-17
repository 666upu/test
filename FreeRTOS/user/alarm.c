/* alarm.c */
#include "alarm.h"
#include "jr6001.h"
#include "usart.h"

static uint8_t alarm_mute = 0;

/* ---------------- 初始化 ---------------- */

void Alarm_Init(void)
{
    JR6001_Init(&huart3);       /* 语音模块接 USART3：PB10=TX，PB11=RX */
    JR6001_SetVolume(30);       /* 0~30，答辩现场建议最大 */

#if ALARM_USE_BUZZER
    GPIO_InitTypeDef g = {0};
    __HAL_RCC_GPIOB_CLK_ENABLE();
    g.Pin   = ALARM_BUZZER_PIN;
    g.Mode  = GPIO_MODE_OUTPUT_PP;
    g.Pull  = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(ALARM_BUZZER_PORT, &g);
    HAL_GPIO_WritePin(ALARM_BUZZER_PORT, ALARM_BUZZER_PIN, ALARM_BUZZER_OFF_LEVEL);
#endif

    alarm_mute = 0;
}

void Alarm_SetMute(uint8_t mute)
{
    alarm_mute = mute ? 1U : 0U;

    if (alarm_mute)
        JR6001_Stop();
}

/* ---------------- 阈值判断 ---------------- */

static int sensor_valid(const SensorSnapshot_t *s, SensorId_t id)
{
    return (s->valid_mask & (1UL << (uint32_t)id)) != 0U;
}

AlarmLevel_t Alarm_Evaluate(const SensorSnapshot_t *s)
{
    AlarmLevel_t level = ALARM_NONE;

    /* ---- 警告级 ---- */
    if (sensor_valid(s, SENSOR_GP2Y) && s->pm25 >= ALARM_PM25_WARN)
        level = ALARM_WARN;
    if (sensor_valid(s, SENSOR_GUVA) && s->uvi >= ALARM_UV_WARN)
        level = ALARM_WARN;
    if (sensor_valid(s, SENSOR_WIND) && s->wind_mps >= ALARM_WIND_WARN)
        level = ALARM_WARN;
    if (sensor_valid(s, SENSOR_SHT30))
    {
        if (s->sht_temp >= ALARM_TEMP_HIGH_WARN ||
            s->sht_temp <= ALARM_TEMP_LOW_WARN ||
            s->sht_humi >= ALARM_HUMI_HIGH_WARN)
            level = ALARM_WARN;
    }
    if (sensor_valid(s, SENSOR_YL83) && s->rain_wet >= ALARM_RAIN_WET_WARN)
        level = ALARM_WARN;

    /* ---- 严重级 ---- */
    if (sensor_valid(s, SENSOR_GP2Y) && s->pm25 >= ALARM_PM25_CRIT)
        level = ALARM_CRIT;
    if (sensor_valid(s, SENSOR_GUVA) && s->uvi >= ALARM_UV_CRIT)
        level = ALARM_CRIT;
    if (sensor_valid(s, SENSOR_WIND) && s->wind_mps >= ALARM_WIND_CRIT)
        level = ALARM_CRIT;
    if (sensor_valid(s, SENSOR_SHT30) && s->sht_temp >= ALARM_TEMP_HIGH_CRIT)
        level = ALARM_CRIT;

    return level;
}

/* ---------------- 语音播报 ---------------- */

static void Alarm_PlayLevel(AlarmLevel_t level)
{
    if (alarm_mute)
        return;

    switch (level)
    {
    case ALARM_WARN:
        JR6001_Play(ALARM_TRACK_WARN);
        break;
    case ALARM_CRIT:
        JR6001_Play(ALARM_TRACK_CRIT);
        break;
    default:
        JR6001_Play(ALARM_TRACK_NORMAL);
        break;
    }
}

/* ---------------- 报警任务 ---------------- */

void vAlarmTask(void *pvParameters)
{
    SensorSnapshot_t s;
    AlarmLevel_t level;
    AlarmLevel_t last_level = ALARM_NONE;
    uint32_t last_voice;

    Alarm_Init();
    last_voice = HAL_GetTick();

    for (;;)
    {
        uint32_t now;

        SensorData_GetSnapshot(&s);
        level = Alarm_Evaluate(&s);
        now = HAL_GetTick();

        /* 等级变化：立刻播报；恢复时播报"正常" */
        if (level != last_level)
        {
            if (level == ALARM_NONE)
            {
                if (last_level != ALARM_NONE)
                    Alarm_PlayLevel(ALARM_NONE);
            }
            else
            {
                Alarm_PlayLevel(level);
            }

            last_level = level;
            last_voice = now;
        }
        /* 持续报警：每 ALARM_REPEAT_MS 重复一次 */
        else if (level != ALARM_NONE &&
                 (now - last_voice) >= ALARM_REPEAT_MS)
        {
            Alarm_PlayLevel(level);
            last_voice = now;
        }

#if ALARM_USE_BUZZER
        {
            uint8_t on = 0;

            if (!alarm_mute && level != ALARM_NONE)
            {
                if (level == ALARM_WARN)
                    on = ((now % 2000U) < 200U) ? 1 : 0;
                else
                    on = ((now % 400U) < 250U) ? 1 : 0;
            }

            HAL_GPIO_WritePin(ALARM_BUZZER_PORT, ALARM_BUZZER_PIN,
                              on ? ALARM_BUZZER_ON_LEVEL : ALARM_BUZZER_OFF_LEVEL);
        }
#endif

        vTaskDelay(pdMS_TO_TICKS(200));
    }
}
