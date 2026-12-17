/* bmp280.h */
#ifndef __BMP280_H
#define __BMP280_H

#include "main.h"
#include "FreeRTOS.h"
#include "task.h"

/* 7 位地址 0x76(SDO 接 GND) / 0x77(SDO 接 VDD)，HAL 要 8 位地址 */
#define BMP280_ADDR_8BIT       (0x76 << 1)
#define BMP280_CHIP_ID         0x58        /* BMP280 固定为 0x58，BME280 是 0x60 */

/* 寄存器地址 */
#define BMP280_REG_CALIB       0x88        /* 校准系数起始地址，共 24 字节 */
#define BMP280_REG_CHIPID      0xD0
#define BMP280_REG_RESET       0xE0
#define BMP280_REG_CTRL_MEAS   0xF4        /* 过采样 + 工作模式 */
#define BMP280_REG_CONFIG      0xF5        /* 待机时间 + IIR 滤波 */
#define BMP280_REG_PRESS_MSB   0xF7        /* 0xF7~0xFC：气压 3 字节 + 温度 3 字节 */

#define BMP280_RESET_CMD       0xB6

/* 驱动里的延时用 FreeRTOS 延时，避免 HAL_Delay 忙等。
   注意：BMP280_Init/BMP280_Read 只能在调度器启动之后（任务里）调用。 */
#define BMP280_DELAY_MS(ms)    vTaskDelay(pdMS_TO_TICKS(ms))

HAL_StatusTypeDef BMP280_Init(I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef BMP280_Read(float *temp_c, float *press_pa);
void vBMP280Task(void *pvParameters);

#endif
