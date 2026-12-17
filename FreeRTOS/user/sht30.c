/* sht30.c */
#include "sht30.h"
#include "i2c.h"
#include "i2c_bus.h"
#include "sensor_data.h"

static I2C_HandleTypeDef *sht30_i2c;

/* CRC-8：多项式 0x31，初值 0xFF（数据手册 Table 6） */
static uint8_t SHT30_CRC8(const uint8_t *data, uint8_t len)
{
    uint8_t crc = 0xFF;
    for (uint8_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t b = 0; b < 8; b++)
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
    }
    return crc;
}

HAL_StatusTypeDef SHT30_Init(I2C_HandleTypeDef *hi2c)
{
    sht30_i2c = hi2c;
    uint8_t cmd[2] = { SHT30_CMD_SOFT_RESET >> 8, SHT30_CMD_SOFT_RESET & 0xFF };
    HAL_StatusTypeDef st;

    if (I2C_BusLock(sht30_i2c, I2C_BUS_LOCK_TIMEOUT) != pdTRUE)
        return HAL_BUSY;
    st = HAL_I2C_Master_Transmit(sht30_i2c, SHT30_ADDR_8BIT, cmd, 2, 20);
    I2C_BusUnlock(sht30_i2c);

    SHT30_DELAY_MS(10);   /* 软复位需要约 1.5ms，留余量 */
    return st;
}

HAL_StatusTypeDef SHT30_Read(float *temp_c, float *humi_rh)
{
    uint8_t cmd[2] = { SHT30_CMD_MEAS_HIGH >> 8, SHT30_CMD_MEAS_HIGH & 0xFF };
    uint8_t buf[6];
    HAL_StatusTypeDef st;

    /* 发测量命令，只锁这一次总线事务 */
    if (I2C_BusLock(sht30_i2c, I2C_BUS_LOCK_TIMEOUT) != pdTRUE)
        return HAL_BUSY;
    st = HAL_I2C_Master_Transmit(sht30_i2c, SHT30_ADDR_8BIT, cmd, 2, 20);
    I2C_BusUnlock(sht30_i2c);
    if (st != HAL_OK)
        return HAL_ERROR;

    SHT30_DELAY_MS(20);   /* 高重复性单次测量最长 15.5ms；测量在传感器内部进行，不持锁 */

    /* 读结果，再锁一次 */
    if (I2C_BusLock(sht30_i2c, I2C_BUS_LOCK_TIMEOUT) != pdTRUE)
        return HAL_BUSY;
    st = HAL_I2C_Master_Receive(sht30_i2c, SHT30_ADDR_8BIT, buf, 6, 20);
    I2C_BusUnlock(sht30_i2c);
    if (st != HAL_OK)
        return HAL_ERROR;

    if (SHT30_CRC8(buf, 2) != buf[2] || SHT30_CRC8(&buf[3], 2) != buf[5])
        return HAL_ERROR;   /* CRC 错：接线/上拉/干扰问题 */

    uint16_t traw = (uint16_t)(buf[0] << 8 | buf[1]);
    uint16_t hraw = (uint16_t)(buf[3] << 8 | buf[4]);

    /* 数据手册给出的换算公式 */
    *temp_c  = -45.0f + 175.0f * traw / 65535.0f;
    *humi_rh = 100.0f * hraw / 65535.0f;
    return HAL_OK;
}

void vSHT30Task(void *pvParameters)
{
    float t, rh;
    SHT30_Init(&hi2c1);

    for (;;)
    {
        if (SHT30_Read(&t, &rh) == HAL_OK)
        {
            SensorData_Publish(SENSOR_SHT30, t, rh);
        }
        vTaskDelay(pdMS_TO_TICKS(1000));   /* 1s 采一次 */
    }
}
