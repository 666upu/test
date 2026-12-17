/* sht30.h */
#ifndef __SHT30_H
#define __SHT30_H

#include "main.h"
#include "FreeRTOS.h"
#include "task.h"

#define SHT30_ADDR_8BIT      (0x44 << 1)   /* ADDR 接 GND，7 位地址 0x44 */
#define SHT30_CMD_MEAS_HIGH  0x2400        /* 单次测量，高重复性，不启用时钟拉伸 */
#define SHT30_CMD_SOFT_RESET 0x30A2

/* 驱动里的延时用 FreeRTOS 延时，避免 HAL_Delay 忙等 */
#define SHT30_DELAY_MS(ms)   vTaskDelay(pdMS_TO_TICKS(ms))

HAL_StatusTypeDef SHT30_Init(I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef SHT30_Read(float *temp_c, float *humi_rh);
void vSHT30Task(void *pvParameters);

#endif
