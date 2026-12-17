/* display.h */
/* 陶晶驰 T1 系列串口 HMI 屏（Nextion 指令兼容）
 * 使用 USART2：PA2=TX -> 屏 RX，PA3=RX <- 屏 TX，波特率与屏一致
 */
#ifndef __DISPLAY_H
#define __DISPLAY_H

#include "main.h"
#include "FreeRTOS.h"
#include "task.h"

HAL_StatusTypeDef DISP_Init(UART_HandleTypeDef *huart);

/* TJC 指令以 0xFF 0xFF 0xFF 结尾，DISP_SendCmd 会自动补上 */
void DISP_SendCmd(const char *cmd);

/* obj 是屏幕编辑器里的控件名，例如 "t0"、"n1" */
void DISP_SetText(const char *obj, const char *text);
void DISP_SetNumber(const char *obj, int32_t value);

/* 直接把浮点数格式化成文本发到 Text 控件，例如 "25.3 C" */
void DISP_SetFloatText(const char *obj, float value, uint8_t dec, const char *unit);

void DISP_SetPage(uint8_t page);

void vDisplayTask(void *pvParameters);

#endif
