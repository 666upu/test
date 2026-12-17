/* esp01s.c */
#include "esp01s.h"
#include <stdio.h>
#include <string.h>

#define ESP_RX_SIZE  1024

static UART_HandleTypeDef *esp_uart;
static uint8_t  esp_rx_byte;
static uint8_t  esp_rx_buf[ESP_RX_SIZE];
static volatile uint16_t esp_rx_head;
static volatile uint16_t esp_rx_tail;

/* ---------------- 接收环形缓冲 ---------------- */

static void esp_push(uint8_t b)
{
    uint16_t next = (uint16_t)((esp_rx_head + 1U) % ESP_RX_SIZE);

    if (next != esp_rx_tail)
    {
        esp_rx_buf[esp_rx_head] = b;
        esp_rx_head = next;
    }
}

static int esp_pop(uint8_t *b)
{
    if (esp_rx_head == esp_rx_tail)
        return 0;

    *b = esp_rx_buf[esp_rx_tail];
    esp_rx_tail = (uint16_t)((esp_rx_tail + 1U) % ESP_RX_SIZE);
    return 1;
}

void ESP_Flush(void)
{
    esp_rx_tail = esp_rx_head;
}

/* USART1 接收中断回调：收一个字节存一个，再重新挂接收 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (esp_uart != NULL && huart->Instance == esp_uart->Instance)
    {
        esp_push(esp_rx_byte);
        HAL_UART_Receive_IT(huart, &esp_rx_byte, 1);
    }
}

/* ---------------- AT 应答匹配 ---------------- */

/* 按长度比较，避免 +IPD 里的 0x00 让 strstr 提前截断 */
static int esp_contains(const uint8_t *buf, uint16_t len, const char *tok)
{
    size_t tl = strlen(tok);
    uint16_t i;

    if (len < tl)
        return 0;

    for (i = 0; i + tl <= len; i++)
    {
        if (memcmp(&buf[i], tok, tl) == 0)
            return 1;
    }

    return 0;
}

/* 返回 1=收到 token，0=收到 ERROR/FAIL，-1=超时 */
static int esp_wait_token(const char *token, uint32_t timeout_ms)
{
    uint8_t resp[256];
    uint16_t n = 0;
    uint8_t ch;
    uint32_t start = HAL_GetTick();

    while ((HAL_GetTick() - start) < timeout_ms)
    {
        if (!esp_pop(&ch))
        {
            vTaskDelay(pdMS_TO_TICKS(2));
            continue;
        }

        /* 窗口满了丢掉前半段，保留最近的字节 */
        if (n >= sizeof(resp))
        {
            memmove(resp, resp + sizeof(resp) / 2, sizeof(resp) / 2);
            n = sizeof(resp) / 2;
        }

        resp[n++] = ch;

        if (esp_contains(resp, n, token))
            return 1;

        if (esp_contains(resp, n, "ERROR") || esp_contains(resp, n, "FAIL"))
            return 0;
    }

    return -1;
}

static int esp_wait_char(char c, uint32_t timeout_ms)
{
    uint8_t ch;
    uint32_t start = HAL_GetTick();

    while ((HAL_GetTick() - start) < timeout_ms)
    {
        if (esp_pop(&ch))
        {
            if ((char)ch == c)
                return 1;
        }
        else
        {
            vTaskDelay(pdMS_TO_TICKS(2));
        }
    }

    return -1;
}

static int esp_cmd(const char *cmd, const char *token, uint32_t timeout_ms)
{
    if (esp_uart == NULL)
        return -1;

    ESP_Flush();
    HAL_UART_Transmit(esp_uart, (uint8_t *)cmd, (uint16_t)strlen(cmd), 1000);
    HAL_UART_Transmit(esp_uart, (uint8_t *)"\r\n", 2, 1000);

    return esp_wait_token(token, timeout_ms);
}

/* ---------------- 对外接口 ---------------- */

HAL_StatusTypeDef ESP_Init(UART_HandleTypeDef *huart)
{
    esp_uart = huart;
    esp_rx_head = 0;
    esp_rx_tail = 0;

    HAL_UART_Receive_IT(huart, &esp_rx_byte, 1);

    /* 等模块启动，AT 最多重试 3 次 */
    vTaskDelay(pdMS_TO_TICKS(500));

    if (esp_cmd("AT", "OK", 1000) != 1 &&
        esp_cmd("AT", "OK", 1000) != 1 &&
        esp_cmd("AT", "OK", 1000) != 1)
        return HAL_ERROR;

    esp_cmd("ATE0", "OK", 2000);        /* 关回显，方便解析 */
    esp_cmd("AT+CWMODE=1", "OK", 2000); /* STA 模式 */

    return HAL_OK;
}

HAL_StatusTypeDef ESP_JoinAP(const char *ssid, const char *pwd)
{
    char cmd[128];

    snprintf(cmd, sizeof(cmd), "AT+CWJAP=\"%s\",\"%s\"", ssid, pwd);

    if (esp_cmd(cmd, "OK", 25000) != 1)
        return HAL_ERROR;

    return HAL_OK;
}

HAL_StatusTypeDef ESP_TcpClose(void)
{
    esp_cmd("AT+CIPCLOSE", "OK", 2000);
    return HAL_OK;
}

HAL_StatusTypeDef ESP_TcpConnect(const char *host, uint16_t port)
{
    char cmd[128];

    esp_cmd("AT+CIPMUX=0", "OK", 2000);

    snprintf(cmd, sizeof(cmd), "AT+CIPSTART=\"TCP\",\"%s\",%u", host, (unsigned)port);
    if (esp_cmd(cmd, "OK", 15000) != 1)
        return HAL_ERROR;

    esp_cmd("AT+CIPMODE=0", "OK", 2000);
    return HAL_OK;
}

HAL_StatusTypeDef ESP_Send(const uint8_t *data, uint16_t len)
{
    char cmd[32];

    if (esp_uart == NULL || data == NULL || len == 0)
        return HAL_ERROR;

    snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%u", (unsigned)len);

    ESP_Flush();
    HAL_UART_Transmit(esp_uart, (uint8_t *)cmd, (uint16_t)strlen(cmd), 1000);
    HAL_UART_Transmit(esp_uart, (uint8_t *)"\r\n", 2, 1000);

    if (esp_wait_char('>', 3000) != 1)
        return HAL_ERROR;

    if (HAL_UART_Transmit(esp_uart, (uint8_t *)data, len, 3000) != HAL_OK)
        return HAL_ERROR;

    if (esp_wait_token("SEND OK", 5000) != 1)
        return HAL_ERROR;

    return HAL_OK;
}

int ESP_WaitIPD(uint8_t *out, uint16_t cap, uint32_t timeout_ms)
{
    const char *hdr = "+IPD,";
    uint8_t state = 0;      /* 0=找帧头 1=解析长度 2=收数据 */
    uint8_t m = 0;
    uint32_t total = 0;
    uint32_t got = 0;
    uint16_t n = 0;
    uint8_t ch;
    uint32_t start = HAL_GetTick();

    while ((HAL_GetTick() - start) < timeout_ms)
    {
        if (!esp_pop(&ch))
        {
            vTaskDelay(pdMS_TO_TICKS(1));
            continue;
        }

        switch (state)
        {
        case 0:   /* 找 "+IPD," */
            if ((char)ch == hdr[m])
            {
                if (++m == 5)
                {
                    state = 1;
                    total = 0;
                }
            }
            else
            {
                m = ((char)ch == '+') ? 1 : 0;
            }
            break;

        case 1:   /* 解析十进制长度，直到 ':' */
            if (ch >= '0' && ch <= '9')
            {
                total = total * 10U + (uint32_t)(ch - '0');
            }
            else if (ch == ':')
            {
                state = 2;
                got = 0;
                n = 0;
                if (total == 0)
                    return 0;
            }
            else
            {
                state = 0;
                m = 0;
            }
            break;

        default:  /* 收数据 */
            if (n < cap)
                out[n++] = ch;
            got++;
            if (got >= total)
                return (int)n;
            break;
        }
    }

    return -1;
}
