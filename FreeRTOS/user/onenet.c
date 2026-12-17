/* onenet.c */
#include "onenet.h"
#include "esp01s.h"
#include "sensor_data.h"
#include "usart.h"

#include <stdio.h>
#include <string.h>

static uint8_t  mqtt_buf[1024];
static char     json_buf[768];
static char     topic_buf[160];
static uint32_t json_msg_id = 0;

/* ---------------- MQTT 报文拼装 ---------------- */

static size_t mqtt_encode_len(uint8_t *p, uint32_t len)
{
    size_t i = 0;

    do
    {
        uint8_t d = (uint8_t)(len % 128U);
        len /= 128U;
        if (len > 0)
            d |= 0x80;
        p[i++] = d;
    } while (len > 0);

    return i;
}

/* CONNECT：clientId + username + password，clean session，keepalive 60s */
static size_t mqtt_build_connect(uint8_t *buf, size_t cap)
{
    size_t cl = strlen(ONENET_CLIENT_ID);
    size_t ul = strlen(ONENET_USERNAME);
    size_t pl = strlen(ONENET_PASSWORD);
    uint32_t rem = 10U + (uint32_t)(2 + cl) + (uint32_t)(2 + ul) + (uint32_t)(2 + pl);
    size_t n = 0;

    if (cap < (size_t)rem + 5U)
        return 0;

    buf[n++] = 0x10;                       /* CONNECT */
    n += mqtt_encode_len(&buf[n], rem);

    buf[n++] = 0x00; buf[n++] = 0x04;      /* 协议名长度 */
    buf[n++] = 'M'; buf[n++] = 'Q'; buf[n++] = 'T'; buf[n++] = 'T';
    buf[n++] = 0x04;                       /* MQTT 3.1.1 */
    buf[n++] = 0xC2;                       /* username | password | clean session */
    buf[n++] = 0x00; buf[n++] = 60;        /* keepalive 60s */

    buf[n++] = (uint8_t)(cl >> 8); buf[n++] = (uint8_t)cl;
    memcpy(&buf[n], ONENET_CLIENT_ID, cl); n += cl;

    buf[n++] = (uint8_t)(ul >> 8); buf[n++] = (uint8_t)ul;
    memcpy(&buf[n], ONENET_USERNAME, ul); n += ul;

    buf[n++] = (uint8_t)(pl >> 8); buf[n++] = (uint8_t)pl;
    memcpy(&buf[n], ONENET_PASSWORD, pl); n += pl;

    return n;
}

/* PUBLISH QoS0 */
static size_t mqtt_build_publish(uint8_t *buf, size_t cap,
                                 const char *topic, const char *payload)
{
    size_t tl = strlen(topic);
    size_t pl = strlen(payload);
    uint32_t rem = (uint32_t)(2 + tl + pl);
    size_t n = 0;

    if (cap < (size_t)rem + 5U)
        return 0;

    buf[n++] = 0x30;                       /* PUBLISH, QoS0 */
    n += mqtt_encode_len(&buf[n], rem);

    buf[n++] = (uint8_t)(tl >> 8); buf[n++] = (uint8_t)tl;
    memcpy(&buf[n], topic, tl); n += tl;

    memcpy(&buf[n], payload, pl); n += pl;

    return n;
}

/* ---------------- JSON（新版物模型 OneJSON） ---------------- */

/* 不用 printf 的浮点格式化（MicroLIB 下 %f 不可靠），手动拆整数/小数 */
static void fmt_float(char *out, size_t cap, float v, uint8_t dec)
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

static size_t build_json(char *buf, size_t cap)
{
    SensorSnapshot_t s;
    char temp[16], humi[16], press[16], lux[16];
    char uv[16], pm[16], wind[16], rain[16];
    int n;

    SensorData_GetSnapshot(&s);

#if ONENET_FIXED_TEST
    /* 联调阶段固定值，确认链路通后再改回 0 */
    s.sht_temp = 25.3f;
    s.sht_humi = 60.1f;
    s.press_pa = 101320.0f;   /* 1013.2 hPa */
    s.lux      = 50.0f;
    s.uvi      = 3.2f;
    s.pm25     = 0.035f;
    s.wind_mps = 2.3f;
    s.rain_wet = 35.0f;
#endif

    fmt_float(temp,  sizeof(temp),  s.sht_temp,          1);
    fmt_float(humi,  sizeof(humi),  s.sht_humi,          1);
    fmt_float(press, sizeof(press), s.press_pa / 100.0f, 1);   /* Pa -> hPa */
    fmt_float(lux,   sizeof(lux),   s.lux,               0);
    fmt_float(uv,    sizeof(uv),    s.uvi,               1);
    fmt_float(pm,    sizeof(pm),    s.pm25,              3);
    fmt_float(wind,  sizeof(wind),  s.wind_mps,          1);
    fmt_float(rain,  sizeof(rain),  s.rain_wet,          1);

#if ONENET_TEST_ONLY_TEMP
    (void)humi; (void)press; (void)lux; (void)uv; (void)pm; (void)wind; (void)rain;

    n = snprintf(buf, cap,
        "{\"id\":\"%lu\",\"version\":\"1.0\",\"params\":{"
        "\"temp\":{\"value\":%s}"
        "}}",
        (unsigned long)json_msg_id++, temp);
#else
    n = snprintf(buf, cap,
        "{\"id\":\"%lu\",\"version\":\"1.0\",\"params\":{"
        "\"temp\":{\"value\":%s},"
        "\"humi\":{\"value\":%s},"
        "\"press\":{\"value\":%s},"
        "\"lux\":{\"value\":%s},"
        "\"uv\":{\"value\":%s},"
        "\"pm25\":{\"value\":%s},"
        "\"wind\":{\"value\":%s},"
        "\"rain\":{\"value\":%s}"
        "}}",
        (unsigned long)json_msg_id++, temp, humi, press, lux, uv, pm, wind, rain);
#endif

    if (n < 0 || (size_t)n >= cap)
        return 0;

    return (size_t)n;
}

/* ---------------- MQTT 动作 ---------------- */

static HAL_StatusTypeDef onenet_mqtt_connect(void)
{
    size_t len = mqtt_build_connect(mqtt_buf, sizeof(mqtt_buf));

    if (len == 0)
        return HAL_ERROR;

    if (ESP_Send(mqtt_buf, (uint16_t)len) != HAL_OK)
        return HAL_ERROR;

    /* 这里不再强制等 CONNACK。
     * ESP 的 "SEND OK" 和服务器 CONNACK 到达顺序不固定，
     * 如果 CONNACK 先到，会被 SEND OK 的等待过程吞掉，
     * 导致误判连接失败、反复重连（表现为设备在线但没有数据）。
     * 认证失败时会由后续 PUBLISH/PING 失败触发重连。 */
    vTaskDelay(pdMS_TO_TICKS(1000));

    return HAL_OK;
}

static HAL_StatusTypeDef onenet_publish(void)
{
    size_t jl = build_json(json_buf, sizeof(json_buf));
    size_t ml;

    if (jl == 0)
        return HAL_ERROR;

    ml = mqtt_build_publish(mqtt_buf, sizeof(mqtt_buf), topic_buf, json_buf);
    if (ml == 0)
        return HAL_ERROR;

    return ESP_Send(mqtt_buf, (uint16_t)ml);
}

static HAL_StatusTypeDef onenet_ping(void)
{
    uint8_t ping[2] = { 0xC0, 0x00 };

    return ESP_Send(ping, sizeof(ping));
}

/* ---------------- FreeRTOS 任务 ---------------- */

void vOneNetTask(void *pvParameters)
{
    uint32_t last_pub;
    uint32_t last_ping;
    uint8_t  online = 0;

    /* ESP 模块初始化失败就每 5s 重试，不放弃 */
    while (ESP_Init(&huart1) != HAL_OK)
        vTaskDelay(pdMS_TO_TICKS(5000));

    /* $sys/{产品ID}/{设备名称}/thing/property/post */
    snprintf(topic_buf, sizeof(topic_buf),
             "$sys/%s/%s/thing/property/post", ONENET_USERNAME, ONENET_CLIENT_ID);

    for (;;)
    {
        uint32_t now = HAL_GetTick();

        if (!online)
        {
            if (ESP_JoinAP(WIFI_SSID, WIFI_PASSWORD) == HAL_OK &&
                ESP_TcpConnect(ONENET_HOST, ONENET_PORT) == HAL_OK &&
                onenet_mqtt_connect() == HAL_OK)
            {
                online    = 1;
                last_pub  = now;
                last_ping = now;
            }
            else
            {
                ESP_TcpClose();
                vTaskDelay(pdMS_TO_TICKS(5000));
                continue;
            }
        }

        now = HAL_GetTick();

        if ((now - last_pub) >= ONENET_PUBLISH_INTERVAL_MS)
        {
            last_pub = now;

            if (onenet_publish() != HAL_OK)
            {
                online = 0;
                ESP_TcpClose();
                continue;
            }
        }

        if ((now - last_ping) >= ONENET_PING_INTERVAL_MS)
        {
            last_ping = now;
            if (onenet_ping() != HAL_OK)
            {
                online = 0;
                ESP_TcpClose();
                continue;
            }
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
