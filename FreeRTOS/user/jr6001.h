/* jr6001.h */
/* JR6001 串口语音模块驱动
 * 串口参数：9600 8N1，3.3V TTL，ASCII 指令，\r\n 结尾。
 * 常用指令：A4=停止，A7:00001=播放指定曲目，AF:30=音量最大。
 * 若你的模块手册要求不带 \r\n，把 jr_send 里的换行去掉即可。
 */
#ifndef __JR6001_H
#define __JR6001_H

#include "main.h"
#include "FreeRTOS.h"
#include "task.h"

HAL_StatusTypeDef JR6001_Init(UART_HandleTypeDef *huart);
HAL_StatusTypeDef JR6001_Play(uint16_t track);
HAL_StatusTypeDef JR6001_Stop(void);
HAL_StatusTypeDef JR6001_SetVolume(uint8_t volume);   /* 0~30 */

#endif
