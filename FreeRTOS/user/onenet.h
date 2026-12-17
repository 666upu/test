/* onenet.h */
/* OneNET 新版物联网平台（物联网开放平台 / Studio）物模型 MQTT 上传
 * 传输链路：USART1 <-> ESP-01S <-> WiFi <-> OneNET MQTT Broker
 * MQTT 协议由 STM32 自己拼包，走 TCP，不依赖 ESP 固件是否支持 MQTT 指令。
 */
#ifndef __ONENET_H
#define __ONENET_H

#include "main.h"
#include "FreeRTOS.h"
#include "task.h"

/* ---------------- 按你的设备信息修改 ---------------- */
/* OneNET 新版物联网平台（"物联网开放平台 / Studio"）：
 *   ONENET_HOST/PORT : mqtts.heclouds.com / 1883（明文 TCP；8883 是 TLS）
 *   CLIENT_ID        : 设备名称
 *   USERNAME         : 产品 ID
 *   PASSWORD         : 鉴权 Token（平台生成，带有效期，不是 APIKey）
 *   上传主题          : $sys/{产品ID}/{设备名称}/thing/property/post（代码自动拼）
 *   负载格式          : OneJSON 物模型属性
 */
#define ONENET_HOST              "mqtts.heclouds.com"
#define ONENET_PORT              1883
#define ONENET_CLIENT_ID         "weather"
#define ONENET_USERNAME          "tRZH386ha5"
#define ONENET_PASSWORD          "version=2018-10-31&res=products%2FtRZH386ha5%2Fdevices%2Fweather&et=2051222400&method=sha1&sign=M1cu4o8sOBedhjqN6UJmjLkxx28%3D"

/* WiFi 账号 */
#define WIFI_SSID                "222"
#define WIFI_PASSWORD            "123456789"

/* 正式运行：0=发送真实传感器值 */
#define ONENET_FIXED_TEST            0

/* 最小化测试：0=发送全部属性 */
#define ONENET_TEST_ONLY_TEMP        0

/* 上传/心跳周期 */
#define ONENET_PUBLISH_INTERVAL_MS   10000U
#define ONENET_PING_INTERVAL_MS      30000U

void vOneNetTask(void *pvParameters);

#endif
