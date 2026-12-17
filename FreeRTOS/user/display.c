/* display.c */
#include "display.h"
#include "usart.h"
#include "sensor_data.h"
#include "guva_s12sd.h"
#include "gp2y1014au.h"

#include <stdio.h>
#include <string.h>

static UART_HandleTypeDef *disp_uart;

/* ---------------- 底层指令发送 ---------------- */

HAL_StatusTypeDef DISP_Init(UART_HandleTypeDef *huart)
{
    disp_uart = huart;
    return HAL_OK;
}

void DISP_SendCmd(const char *cmd)
{
    static const uint8_t tail[3] = { 0xFF, 0xFF, 0xFF };

    if (disp_uart == NULL)
        return;

    HAL_UART_Transmit(disp_uart, (uint8_t *)cmd, (uint16_t)strlen(cmd), 100);
    HAL_UART_Transmit(disp_uart, (uint8_t *)tail, 3, 100);
}

void DISP_SetText(const char *obj, const char *text)
{
    char buf[64];

    snprintf(buf, sizeof(buf), "%s.txt=\"%s\"", obj, text);
    DISP_SendCmd(buf);
}

void DISP_SetNumber(const char *obj, int32_t value)
{
    char buf[48];

    snprintf(buf, sizeof(buf), "%s.val=%ld", obj, (long)value);
    DISP_SendCmd(buf);
}

void DISP_SetPage(uint8_t page)
{
    char buf[16];

    snprintf(buf, sizeof(buf), "page %u", (unsigned)page);
    DISP_SendCmd(buf);
}

/* MicroLIB 下 %f 不可靠，手动拆整数/小数 */
static void disp_fmt_float(char *out, size_t cap, float v, uint8_t dec)
{
    char sign[2] = "";
    uint32_t scale = 1;
    uint32_t iv, whole, frac;
    uint8_t i;

    if (v < 0.0f)
    {
        sign[0] = '-';
        sign[1] = 0;
        v = -v;
    }

    for (i = 0; i < dec; i++)
        scale *= 10U;

    iv    = (uint32_t)(v * (float)scale + 0.5f);
    whole = iv / scale;
    frac  = iv % scale;

    switch (dec)
    {
    case 0:
        snprintf(out, cap, "%s%lu", sign, (unsigned long)whole);
        break;
    case 1:
        snprintf(out, cap, "%s%lu.%01lu", sign, (unsigned long)whole, (unsigned long)frac);
        break;
    case 2:
        snprintf(out, cap, "%s%lu.%02lu", sign, (unsigned long)whole, (unsigned long)frac);
        break;
    default:
        snprintf(out, cap, "%s%lu.%03lu", sign, (unsigned long)whole, (unsigned long)frac);
        break;
    }
}

void DISP_SetFloatText(const char *obj, float value, uint8_t dec, const char *unit)
{
    char num[16];
    char buf[40];

    disp_fmt_float(num, sizeof(num), value, dec);
    snprintf(buf, sizeof(buf), "%s%s", num, (unit != NULL) ? unit : "");
    DISP_SetText(obj, buf);
}

/* 带缩放的数字：value * scale 取整后发给控件。
 * 屏幕端该控件的 vvs0 要设成对应小数位，例如温度 x10 时 vvs0=1。 */
static void DISP_SetScaled(const char *obj, float value, float scale)
{
    float v = value * scale;
    int32_t iv;

    if (v >= 0.0f)
        iv = (int32_t)(v + 0.5f);
    else
        iv = (int32_t)(v - 0.5f);

    DISP_SetNumber(obj, iv);
}

/* ---------------- 显示任务 ---------------- */

void vDisplayTask(void *pvParameters)
{
    SensorMsg_t msg;

    DISP_Init(&huart2);
    DISP_SetPage(0);

    /* 上电先显示占位符，等传感器数据到来再更新 */
    DISP_SetText("t0", "--");
    DISP_SetText("t1", "--");
    DISP_SetText("t2", "--");
    DISP_SetText("t3", "--");

    DISP_SetText("t14", "--");
    DISP_SetText("t15", "--");
    DISP_SetText("t16", "--");
    DISP_SetText("t17", "--");

    for (;;)
    {
        if (xQueueReceive(xSensorQueue, &msg, portMAX_DELAY) != pdPASS)
            continue;

        switch (msg.id)
        {
        /* 温度 */
        case SENSOR_SHT30:
            DISP_SetFloatText("t0", msg.value1, 1, " C");
            DISP_SetFloatText("t1", msg.value2, 1, " %");
            break;

        /* 污染度（PM2.5） */
        case SENSOR_GP2Y:
#if GP2Y_DEBUG_VOLTAGE
            DISP_SetFloatText("t2", msg.value1, 3, " V");
#else
            DISP_SetFloatText("t2", msg.value1, 3, " mg/m3");
#endif
            break;

        /* 风速 */
        case SENSOR_WIND:
            DISP_SetFloatText("t3", msg.value1, 1, " m/s");
            break;

        /* 大气压（BMP280，value2 单位 Pa） */
        case SENSOR_BMP280:
            DISP_SetFloatText("t14", msg.value2 / 100.0f, 1, " hPa");
            break;

        /* 光照（GY302，单位 lux，整数） */
        case SENSOR_GY302:
            DISP_SetFloatText("t15", msg.value1, 0, " Lux");
            break;

        /* 紫外线（GUVA） */
        case SENSOR_GUVA:
#if GUVA_DEBUG_VOLTAGE
            DISP_SetFloatText("t16", msg.value1, 2, " V");
#else
            DISP_SetFloatText("t16", msg.value1, 1, " UVI");
#endif
            break;

        /* 雨水（YL83，value1 为湿润度 %） */
        case SENSOR_YL83:
            DISP_SetFloatText("t17", msg.value1, 1, " %");
            break;

        default:
            break;
        }
    }
}
