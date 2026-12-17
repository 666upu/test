/* gy302.h */
/* GY-302 模块，板载芯片是 BH1750FVI 光照传感器 */
#ifndef __GY302_H
#define __GY302_H

#include "main.h"
#include "FreeRTOS.h"
#include "task.h"

/* 7 位地址 0x23(ADDR 悬空/接地) / 0x5C(ADDR 接 VDD)，HAL 要 8 位地址 */
#define GY302_ADDR_8BIT       (0x23 << 1)

/* BH1750 命令都是一字节，没有寄存器地址 */
#define GY302_CMD_POWER_ON    0x01
#define GY302_CMD_RESET       0x07
#define GY302_CMD_CONT_H_RES  0x10    /* 连续高分辨率模式：1 lx，测量约 120ms */
#define GY302_CMD_CONT_H_RES2 0x11    /* 连续高分辨率模式 2：0.5 lx */
#define GY302_CMD_CONT_L_RES  0x13    /* 连续低分辨率模式：4 lx，约 16ms */

/* 驱动里的延时用 FreeRTOS 延时；只能在调度器启动后（任务里）调用 */
#define GY302_DELAY_MS(ms)    vTaskDelay(pdMS_TO_TICKS(ms))

HAL_StatusTypeDef GY302_Init(I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef GY302_Read(float *lux);
void vGY302Task(void *pvParameters);

#endif
