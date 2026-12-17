/* guva_s12sd.h */
/* GUVA-S12SD 紫外线模块：注意它是【模拟输出】器件，不是 I2C 器件，
   输出接 STM32 的 ADC 引脚，不经过 i2c_bus 的互斥量 */
#ifndef __GUVA_S12SD_H
#define __GUVA_S12SD_H

#include "main.h"
#include "FreeRTOS.h"
#include "task.h"

/* ADC 参考电压（VDDA）和 12 位满量程 */
#define GUVA_ADC_VREF        3.3f
#define GUVA_ADC_FULL_SCALE  4095.0f

/* 每次读数取多次平均，抑制噪声 */
#define GUVA_SAMPLE_COUNT    16

#define GUVA_DELAY_MS(ms)    vTaskDelay(pdMS_TO_TICKS(ms))

/* 调试：0=显示 UV Index（正式使用） */
#define GUVA_DEBUG_VOLTAGE   0

HAL_StatusTypeDef GUVA_Init(ADC_HandleTypeDef *hadc);
HAL_StatusTypeDef GUVA_ReadVoltage(float *voltage_v);
HAL_StatusTypeDef GUVA_ReadUVIndex(float *uvi);
void vGUVATask(void *pvParameters);

#endif
