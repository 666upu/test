/* wind_speed.h */
/* 三杯式风速传感器（脉冲 NPN 输出）
 * 原理：风杯每转一圈输出固定个数的脉冲，风速正比于脉冲频率。
 * 信号脚接 PB5，用 EXTI 下降沿计数；不走 I2C/ADC。
 */
#ifndef __WIND_SPEED_H
#define __WIND_SPEED_H

#include "main.h"
#include "FreeRTOS.h"
#include "task.h"

/* 脉冲信号脚：PB5（CubeMX 配成 GPIO_EXTI5，下降沿触发） */
#define WIND_PULSE_PORT      GPIOB
#define WIND_PULSE_PIN       GPIO_PIN_5

/* 脉冲当量 K：风速(m/s) = 脉冲频率(Hz) × K
 * 常见同类产品 0~70m/s 对应 0~700Hz，即 K = 0.1。
 * 请以卖家手册的"脉冲当量/每转脉冲数"为准，测出来不对就改这里。 */
#define WIND_MPS_PER_HZ      0.1f

HAL_StatusTypeDef WIND_Init(void);
HAL_StatusTypeDef WIND_ReadFrequency(float *hz, uint32_t window_ms);
HAL_StatusTypeDef WIND_ReadSpeed(float *mps, uint32_t window_ms);
void              vWINDTask(void *pvParameters);

#endif
