/* jr6001.c */
#include "jr6001.h"
#include <stdio.h>
#include <string.h>

static UART_HandleTypeDef *jr_uart;

static void jr_send(const char *cmd)
{
    if (jr_uart == NULL)
        return;

    HAL_UART_Transmit(jr_uart, (uint8_t *)cmd, (uint16_t)strlen(cmd), 200);
}

HAL_StatusTypeDef JR6001_Init(UART_HandleTypeDef *huart)
{
    jr_uart = huart;

    /* 等模块上电启动 */
    vTaskDelay(pdMS_TO_TICKS(300));

    JR6001_Stop();
    return HAL_OK;
}

/* 播放指定曲目：文件名为 00001.mp3 ~ 99999.mp3 */
HAL_StatusTypeDef JR6001_Play(uint16_t track)
{
    char cmd[16];

    if (track == 0)
        return HAL_ERROR;

    /* 先停当前曲目，避免两段语音叠在一起 */
    JR6001_Stop();
    vTaskDelay(pdMS_TO_TICKS(30));

    snprintf(cmd, sizeof(cmd), "A7:%05u\r\n", (unsigned)track);
    jr_send(cmd);
    return HAL_OK;
}

HAL_StatusTypeDef JR6001_Stop(void)
{
    jr_send("A4\r\n");
    return HAL_OK;
}

/* 音量 0~30 */
HAL_StatusTypeDef JR6001_SetVolume(uint8_t volume)
{
    char cmd[12];

    if (volume > 30)
        volume = 30;

    snprintf(cmd, sizeof(cmd), "AF:%02u\r\n", (unsigned)volume);
    jr_send(cmd);
    return HAL_OK;
}
