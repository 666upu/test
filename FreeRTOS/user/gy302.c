/* gy302.c */
#include "gy302.h"
#include "i2c.h"
#include "i2c_bus.h"
#include "sensor_data.h"

static I2C_HandleTypeDef *gy302_i2c;

/* ---------------- 底层操作 ---------------- */

static HAL_StatusTypeDef GY302_WriteCmd(uint8_t cmd)
{
    HAL_StatusTypeDef st;

    if (I2C_BusLock(gy302_i2c, I2C_BUS_LOCK_TIMEOUT) != pdTRUE)
        return HAL_BUSY;

    st = HAL_I2C_Master_Transmit(gy302_i2c, GY302_ADDR_8BIT, &cmd, 1, 20);

    I2C_BusUnlock(gy302_i2c);
    return st;
}

/* ---------------- 对外接口 ---------------- */

HAL_StatusTypeDef GY302_Init(I2C_HandleTypeDef *hi2c)
{
    gy302_i2c = hi2c;

    /* 上电 */
    if (GY302_WriteCmd(GY302_CMD_POWER_ON) != HAL_OK)
        return HAL_ERROR;
    GY302_DELAY_MS(10);

    /* 进入连续高分辨率模式，之后数据每 120ms 自动更新一次 */
    if (GY302_WriteCmd(GY302_CMD_CONT_H_RES) != HAL_OK)
        return HAL_ERROR;

    GY302_DELAY_MS(180);   /* 等第一次测量完成（最长 180ms） */
    return HAL_OK;
}

/* 返回值：lux 单位 lx */
HAL_StatusTypeDef GY302_Read(float *lux)
{
    uint8_t buf[2];
    HAL_StatusTypeDef st;

    /* BH1750 数据读是纯读：发地址(R)直接读 2 字节，没有寄存器地址 */
    if (I2C_BusLock(gy302_i2c, I2C_BUS_LOCK_TIMEOUT) != pdTRUE)
        return HAL_BUSY;

    st = HAL_I2C_Master_Receive(gy302_i2c, GY302_ADDR_8BIT, buf, 2, 20);

    I2C_BusUnlock(gy302_i2c);
    if (st != HAL_OK)
        return HAL_ERROR;

    /* 大端序，换算公式见 BH1750 数据手册 */
    uint16_t raw = (uint16_t)((uint16_t)buf[0] << 8 | buf[1]);
    *lux = raw / 1.2f;
    return HAL_OK;
}

/* ---------------- FreeRTOS 任务 ---------------- */

void vGY302Task(void *pvParameters)
{
    float lux;

    if (GY302_Init(&hi2c1) != HAL_OK)
    {
        /* 初始化失败：可以先点灯提示，或者让本任务停在这里 */
        vTaskDelete(NULL);
    }

    for (;;)
    {
        if (GY302_Read(&lux) == HAL_OK)
        {
            SensorData_Publish(SENSOR_GY302, lux, 0.0f);
        }
        vTaskDelay(pdMS_TO_TICKS(1000));   /* 1s 采一次 */
    }
}
