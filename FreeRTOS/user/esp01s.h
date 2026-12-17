/* esp01s.h */
/* ESP-01S (ESP8266) AT 指令驱动
 * 只用到基础 AT 固件：WiFi 连接 + TCP 透传（普通 CIPSEND 模式），
 * MQTT 协议由 STM32 自己拼包，不依赖 ESP 固件是否带 MQTT 指令。
 */
#ifndef __ESP01S_H
#define __ESP01S_H

#include "main.h"
#include "FreeRTOS.h"
#include "task.h"

HAL_StatusTypeDef ESP_Init(UART_HandleTypeDef *huart);
HAL_StatusTypeDef ESP_JoinAP(const char *ssid, const char *pwd);
HAL_StatusTypeDef ESP_TcpConnect(const char *host, uint16_t port);
HAL_StatusTypeDef ESP_TcpClose(void);
HAL_StatusTypeDef ESP_Send(const uint8_t *data, uint16_t len);

/* 清空接收缓冲 */
void ESP_Flush(void);

/* 等待一帧 "+IPD,<len>:<data>"，把 data 拷到 out。
 * 返回数据长度，超时返回 -1。 */
int ESP_WaitIPD(uint8_t *out, uint16_t cap, uint32_t timeout_ms);

#endif
