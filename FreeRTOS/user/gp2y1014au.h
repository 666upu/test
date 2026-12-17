/* gp2y1014au.h */
/* Sharp GP2Y1014AU0F 粉尘传感器
 * 特点：5V 供电，内部红外 LED 需要脉冲驱动，LED 点亮后约 280us 采样 Vo。
 * 输出是模拟电压，接 ADC（这里用 ADC2），不走 I2C 互斥量。
 */
#ifndef __GP2Y1014AU_H
#define __GP2Y1014AU_H

#include "main.h"
#include "FreeRTOS.h"
#include "task.h"

/* LED 控制引脚：CubeMX 里把 PB0 配成 GPIO_Output 即可（推挽、低速、无上下拉） */
#define GP2Y_LED_PORT        GPIOB
#define GP2Y_LED_PIN         GPIO_PIN_0

/* LED 点亮电平。
 * - 经 NPN 三极管驱动（推荐，手册典型电路）：GPIO 高电平点亮 -> SET
 * - GPIO 直接接传感器 LED 脚（常见教程接法，低电平点亮）：改成 RESET
 * 接错的表现：读数几乎不随灰尘变化，或一直贴近 0。 */
#define GP2Y_LED_ON_LEVEL    GPIO_PIN_SET
#define GP2Y_LED_OFF_LEVEL   GPIO_PIN_RESET

/* 1) 转接板内部：VO -- R10 10k -- AOUT -- R6 1k -- GND
 *    AOUT = VO × 1/(10+1) = VO/11，还原 VO 要 × 11
 * 2) 主板分压：AOUT -- R4 10k -- PA1 -- R3 10k -- GND
 *    PA1 = AOUT/2，还原 AOUT 要 × 2
 * 总还原系数：VO = ADC × 11 × 2 = ADC × 22
 * 如果主板没有焊 10k/10k 分压（直连 PA1），把 BOARD 改成 1.0 */
#define GP2Y_MODULE_DIVIDER_RATIO   11.0f
#define GP2Y_BOARD_DIVIDER_RATIO    2.0f
#define GP2Y_DIVIDER_RATIO  (GP2Y_MODULE_DIVIDER_RATIO * GP2Y_BOARD_DIVIDER_RATIO)

/* 调试：1=上云/屏幕显示 Vo 电压(V)，0=显示浓度(mg/m3) */
#define GP2Y_DEBUG_VOLTAGE   0

/* 调试：1=强制 LED 常亮后采样（不按时序脉冲），用于确认 ILED 极性和模块输出。
 * 正常值：洁净空气约 0.9V；如果换成 RESET 也一样是 0.012V，说明模块没有输出。 */
#define GP2Y_DEBUG_FORCE_ON  0

/* 浓度拟合公式（来自 GP2Y1010AU0F 特性曲线）：
 * 浓度(mg/m3) = 0.18 × VO(V) - 0.162 */
#define GP2Y_DENSITY_SLOPE   0.18f
#define GP2Y_DENSITY_OFFSET  0.162f

#define GP2Y_ADC_VREF        3.3f
#define GP2Y_ADC_FULL_SCALE  4095.0f

/* 每次读多少个 LED 脉冲取平均（10 个脉冲约 100ms） */
#define GP2Y_SAMPLE_COUNT    10

HAL_StatusTypeDef GP2Y_Init(ADC_HandleTypeDef *hadc);
HAL_StatusTypeDef GP2Y_ReadVoltage(float *sensor_v);   /* 传感器 Vo 电压，单位 V */
HAL_StatusTypeDef GP2Y_ReadDensity(float *mg_m3);      /* 粉尘浓度，单位 mg/m3 */
void vGP2YTask(void *pvParameters);

#endif
