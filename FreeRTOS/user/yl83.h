/* yl83.h */
/* YL-83 / FC-37 雨滴传感器模块
 * AO 模拟输出：干燥时电压高（接近 VCC），越湿电压越低；
 * DO 数字输出：板上 LM393 比较器，阈值由电位器调节。
 * AO 接 ADC3（PC0），不走 I2C 互斥量。
 */
#ifndef __YL83_H
#define __YL83_H

#include "main.h"
#include "FreeRTOS.h"
#include "task.h"

/* AO 接 PC0（ADC3_IN10），模块建议用 3.3V 供电，AO 直接进 ADC */
#define YL83_ADC_VREF         3.3f
#define YL83_ADC_FULL_SCALE   4095.0f

/* 校准值：干燥时电压 / 完全湿润时电压，用实测值修改 */
#define YL83_DRY_VOLTAGE      3.30f
#define YL83_WET_VOLTAGE      0.40f

#define YL83_SAMPLE_COUNT     8

/* 可选：DO 接 PB1（CubeMX 里配成 GPIO_Input + 上拉）。
 * 不用 DO 的话这几行留着也不影响。 */
#define YL83_DO_PORT          GPIOB
#define YL83_DO_PIN           GPIO_PIN_1
#define YL83_DO_ACTIVE_LEVEL  GPIO_PIN_RESET   /* 检测到雨水时 DO 通常为低 */

HAL_StatusTypeDef YL83_Init(ADC_HandleTypeDef *hadc);
HAL_StatusTypeDef YL83_ReadVoltage(float *sensor_v);    /* AO 电压，单位 V */
HAL_StatusTypeDef YL83_ReadWetness(float *percent);     /* 湿润度 0~100 % */
uint8_t           YL83_IsRaining(void);                 /* 读 DO，1=有雨 */
void              vYL83Task(void *pvParameters);

#endif
