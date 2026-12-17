/* i2c_bus.c */
#include "i2c_bus.h"

/* 一条总线一把锁，锁的是 bus 而不是某个器件 */
static SemaphoreHandle_t i2c1_mutex = NULL;
static SemaphoreHandle_t i2c2_mutex = NULL;

static SemaphoreHandle_t I2C_BusGetMutex(I2C_HandleTypeDef *hi2c)
{
    if (hi2c == NULL)
        return NULL;

    if (hi2c->Instance == I2C1)
        return i2c1_mutex;

    if (hi2c->Instance == I2C2)
        return i2c2_mutex;

    return NULL;
}

void I2C_BusInit(void)
{
    /* 用 Mutex 而不是二值信号量：带优先级继承，避免优先级反转 */
    i2c1_mutex = xSemaphoreCreateMutex();
    i2c2_mutex = xSemaphoreCreateMutex();
}

BaseType_t I2C_BusLock(I2C_HandleTypeDef *hi2c, TickType_t timeout)
{
    SemaphoreHandle_t m = I2C_BusGetMutex(hi2c);

    if (m == NULL)
        return pdFAIL;

    return xSemaphoreTake(m, timeout);
}

void I2C_BusUnlock(I2C_HandleTypeDef *hi2c)
{
    SemaphoreHandle_t m = I2C_BusGetMutex(hi2c);

    if (m != NULL)
        (void)xSemaphoreGive(m);
}
