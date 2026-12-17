/* bmp280.c */
#include "bmp280.h"
#include "i2c.h"
#include "i2c_bus.h"
#include "sensor_data.h"

static I2C_HandleTypeDef *bmp280_i2c;
static int32_t t_fine;          /* 温度补偿中间量，气压补偿要用 */

typedef struct
{
    uint16_t dig_T1;
    int16_t  dig_T2;
    int16_t  dig_T3;
    uint16_t dig_P1;
    int16_t  dig_P2;
    int16_t  dig_P3;
    int16_t  dig_P4;
    int16_t  dig_P5;
    int16_t  dig_P6;
    int16_t  dig_P7;
    int16_t  dig_P8;
    int16_t  dig_P9;
} BMP280_Calib_t;

static BMP280_Calib_t calib;

/* ---------------- 底层寄存器读写 ---------------- */

static HAL_StatusTypeDef BMP280_WriteReg(uint8_t reg, uint8_t val)
{
    HAL_StatusTypeDef st;

    if (I2C_BusLock(bmp280_i2c, I2C_BUS_LOCK_TIMEOUT) != pdTRUE)
        return HAL_BUSY;

    st = HAL_I2C_Mem_Write(bmp280_i2c, BMP280_ADDR_8BIT, reg,
                           I2C_MEMADD_SIZE_8BIT, &val, 1, 50);

    I2C_BusUnlock(bmp280_i2c);
    return st;
}

static HAL_StatusTypeDef BMP280_ReadRegs(uint8_t reg, uint8_t *buf, uint16_t len)
{
    HAL_StatusTypeDef st;

    if (I2C_BusLock(bmp280_i2c, I2C_BUS_LOCK_TIMEOUT) != pdTRUE)
        return HAL_BUSY;

    st = HAL_I2C_Mem_Read(bmp280_i2c, BMP280_ADDR_8BIT, reg,
                          I2C_MEMADD_SIZE_8BIT, buf, len, 50);

    I2C_BusUnlock(bmp280_i2c);
    return st;
}

/* 读 0x88~0x9F 共 24 字节出厂校准系数，全部小端序 */
static HAL_StatusTypeDef BMP280_ReadCalib(void)
{
    uint8_t b[24];

    if (BMP280_ReadRegs(BMP280_REG_CALIB, b, sizeof(b)) != HAL_OK)
        return HAL_ERROR;

    calib.dig_T1 = (uint16_t)(b[0]  | (b[1]  << 8));
    calib.dig_T2 = (int16_t) (b[2]  | (b[3]  << 8));
    calib.dig_T3 = (int16_t) (b[4]  | (b[5]  << 8));
    calib.dig_P1 = (uint16_t)(b[6]  | (b[7]  << 8));
    calib.dig_P2 = (int16_t) (b[8]  | (b[9]  << 8));
    calib.dig_P3 = (int16_t) (b[10] | (b[11] << 8));
    calib.dig_P4 = (int16_t) (b[12] | (b[13] << 8));
    calib.dig_P5 = (int16_t) (b[14] | (b[15] << 8));
    calib.dig_P6 = (int16_t) (b[16] | (b[17] << 8));
    calib.dig_P7 = (int16_t) (b[18] | (b[19] << 8));
    calib.dig_P8 = (int16_t) (b[20] | (b[21] << 8));
    calib.dig_P9 = (int16_t) (b[22] | (b[23] << 8));

    return HAL_OK;
}

/* ---------------- 对外接口 ---------------- */

HAL_StatusTypeDef BMP280_Init(I2C_HandleTypeDef *hi2c)
{
    uint8_t chip_id = 0;

    bmp280_i2c = hi2c;

    /* 1. 读芯片 ID，确认是 BMP280(0x58) 而不是 BME280(0x60) */
    if (BMP280_ReadRegs(BMP280_REG_CHIPID, &chip_id, 1) != HAL_OK)
        return HAL_ERROR;
    if (chip_id != BMP280_CHIP_ID)
        return HAL_ERROR;

    /* 2. 软复位，复位后需要约 2ms 启动时间 */
    if (BMP280_WriteReg(BMP280_REG_RESET, BMP280_RESET_CMD) != HAL_OK)
        return HAL_ERROR;
    BMP280_DELAY_MS(10);

    /* 3. 读校准系数（复位后读一次，保存在 calib 里） */
    if (BMP280_ReadCalib() != HAL_OK)
        return HAL_ERROR;

    /* 4. config 0xA8：t_sb=101(正常模式待机 1000ms)，filter=010(IIR x4)，SPI 3 线关 */
    if (BMP280_WriteReg(BMP280_REG_CONFIG, 0xA8) != HAL_OK)
        return HAL_ERROR;

    /* 5. ctrl_meas 0x57：osrs_t=010(温度 x2)，osrs_p=101(气压 x16)，mode=11(正常模式) */
    if (BMP280_WriteReg(BMP280_REG_CTRL_MEAS, 0x57) != HAL_OK)
        return HAL_ERROR;

    BMP280_DELAY_MS(50);   /* 等第一次转换完成（x16 气压最长约 44.8ms） */

    return HAL_OK;
}

/* 返回值：temp_c 单位 ℃，press_pa 单位 Pa */
HAL_StatusTypeDef BMP280_Read(float *temp_c, float *press_pa)
{
    uint8_t d[6];
    int32_t adc_P, adc_T;
    double var1, var2, T, P;

    /* 0xF7~0xFC 一次读 6 字节：气压 20 位 + 温度 20 位 */
    if (BMP280_ReadRegs(BMP280_REG_PRESS_MSB, d, 6) != HAL_OK)
        return HAL_ERROR;

    adc_P = (int32_t)(((uint32_t)d[0] << 12) | ((uint32_t)d[1] << 4) | (d[2] >> 4));
    adc_T = (int32_t)(((uint32_t)d[3] << 12) | ((uint32_t)d[4] << 4) | (d[5] >> 4));

    /* ---- 温度补偿（数据手册 3.12.1，必须先算，得到 t_fine） ---- */
    var1 = ((double)adc_T / 16384.0 - (double)calib.dig_T1 / 1024.0) * (double)calib.dig_T2;
    var2 = ((double)adc_T / 131072.0 - (double)calib.dig_T1 / 8192.0);
    var2 = var2 * var2 * (double)calib.dig_T3;
    t_fine = (int32_t)(var1 + var2);
    T = (var1 + var2) / 5120.0;

    /* ---- 气压补偿（数据手册 3.12.2），结果单位 Pa ---- */
    var1 = (double)t_fine / 2.0 - 64000.0;
    var2 = var1 * var1 * (double)calib.dig_P6 / 32768.0;
    var2 = var2 + var1 * (double)calib.dig_P5 * 2.0;
    var2 = var2 / 4.0 + (double)calib.dig_P4 * 65536.0;
    var1 = ((double)calib.dig_P3 * var1 * var1 / 524288.0 + (double)calib.dig_P2 * var1) / 524288.0;
    var1 = (1.0 + var1 / 32768.0) * (double)calib.dig_P1;
    if (var1 == 0.0)
        return HAL_ERROR;                  /* 防止除零，校准数据异常 */

    P = 1048576.0 - (double)adc_P;
    P = (P - var2 / 4096.0) * 6250.0 / var1;
    var1 = (double)calib.dig_P9 * P * P / 2147483648.0;
    var2 = P * (double)calib.dig_P8 / 32768.0;
    P = P + (var1 + var2 + (double)calib.dig_P7) / 16.0;

    *temp_c    = (float)T;
    *press_pa  = (float)P;
    return HAL_OK;
}

/* ---------------- FreeRTOS 任务 ---------------- */

void vBMP280Task(void *pvParameters)
{
    float t, p;

    /* 与 SHT30 挂在同一条 I2C1 总线上时，这里传 &hi2c1；
       若改用 I2C2（PB10/PB11），传 &hi2c2 即可 */
    if (BMP280_Init(&hi2c1) != HAL_OK)
    {
        /* 初始化失败：可以先点灯提示，或者让本任务停在这里 */
        vTaskDelete(NULL);
    }

    for (;;)
    {
        if (BMP280_Read(&t, &p) == HAL_OK)
        {
            SensorData_Publish(SENSOR_BMP280, t, p);
        }
        vTaskDelay(pdMS_TO_TICKS(1000));   /* 1s 采一次，与 config 里的待机时间匹配 */
    }
}
