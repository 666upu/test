/* i2c_bus.h */
#ifndef __I2C_BUS_H
#define __I2C_BUS_H

#include "main.h"
#include "FreeRTOS.h"
#include "semphr.h"

/* 等锁超时：单次 I2C 事务最长约 50ms（HAL 超时），100ms 足够 */
#define I2C_BUS_LOCK_TIMEOUT   pdMS_TO_TICKS(100)

/* 必须在 vTaskStartScheduler() 之前调用一次 */
void I2C_BusInit(void);

/* 按总线加锁：同一个 hi2c 上的所有器件（SHT30、BMP280……）共用一把锁。
   返回 pdTRUE 表示拿到锁，pdFAIL 表示超时/未初始化。 */
BaseType_t I2C_BusLock(I2C_HandleTypeDef *hi2c, TickType_t timeout);
void       I2C_BusUnlock(I2C_HandleTypeDef *hi2c);

#endif
