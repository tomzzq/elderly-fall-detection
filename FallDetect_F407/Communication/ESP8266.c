/**
 * @file    ESP8266.c
 * @brief   ESP8266-01S AT 指令和 USART2 透明传输驱动。
 *
 * 上电流程：
 * AT -> 关闭回显 -> 连接 WiFi -> 关闭多连接 -> 开启透明模式
 * -> 连接 OneNET TCP -> 发送 AT+CIPSEND -> 收到 '>' 后进入透传。
 *
 * USART2 中断把收到的字节存入环形缓冲区，MQTT 客户端可逐字节读取。
 */
#include "ESP8266.h"
#include "board_config.h"

#include <stdio.h>
#include <string.h>

#define ESP_RX_RING_SIZE 2048U
#define ESP_RESPONSE_SIZE 256U

static UART_HandleTypeDef *s_uart;
static uint8_t s_rx_byte;
static volatile uint16_t s_rx_head;
static volatile uint16_t s_rx_tail;
static volatile uint8_t s_rx_buffer[ESP_RX_RING_SIZE];
static uint8_t s_transparent;

static void ESP_ClearResponse(void)
{
	s_rx_head = 0;
	s_rx_tail = 0;
}

static uint8_t ESP_RxPop(uint8_t *value)
{
	if (s_rx_tail == s_rx_head)
	{
		return 0;
	}
	*value = s_rx_buffer[s_rx_tail];
	s_rx_tail = (uint16_t)((s_rx_tail + 1U) % ESP_RX_RING_SIZE);
	return 1;
}

void ESP8266_UART_IRQHandler(void)
{
	HAL_UART_IRQHandler(s_uart);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
	if (huart == s_uart)
	{
		uint16_t next = (uint16_t)((s_rx_head + 1U) % ESP_RX_RING_SIZE);
		if (next != s_rx_tail)
		{
			s_rx_buffer[s_rx_head] = s_rx_byte;
			s_rx_head = next;
		}
		HAL_UART_Receive_IT(s_uart, &s_rx_byte, 1);
	}
}

void ESP8266_Attach(UART_HandleTypeDef *huart)
{
	s_uart = huart;
	s_transparent = 0;
	ESP_ClearResponse();
	HAL_UART_Receive_IT(s_uart, &s_rx_byte, 1);
}

void ESP8266_FlushRx(void)
{
	ESP_ClearResponse();
}

size_t ESP8266_Read(uint8_t *data, size_t max_length)
{
	size_t count = 0;
	uint8_t value;

	while (count < max_length && ESP_RxPop(&value))
	{
		data[count++] = value;
	}
	return count;
}

uint8_t ESP8266_IsTransparent(void)
{
	return s_transparent;
}

static ESP_Status_t ESP_WaitFor(const char *token, uint32_t timeout_ms)
{
	char response[ESP_RESPONSE_SIZE];
	size_t used = 0;
	uint32_t start = HAL_GetTick();
	uint8_t value;

	response[0] = '\0';
	while (HAL_GetTick() - start < timeout_ms)
	{
		while (ESP_RxPop(&value))
		{
			if (used < sizeof(response) - 1U)
			{
				response[used++] = (char)value;
				response[used] = '\0';
			}
			else
			{
				memmove(response, response + 96, sizeof(response) - 97U);
				used = sizeof(response) - 97U;
				response[used++] = (char)value;
				response[used] = '\0';
			}

			if (strstr(response, token) != NULL)
			{
				return ESP_OK;
			}
			if (strstr(response, "ERROR") != NULL ||
			    strstr(response, "FAIL") != NULL)
			{
				printf("[ESP] %s\r\n", response);
				return ESP_ERR_RESPONSE;
			}
		}
		HAL_Delay(1);
	}

	printf("[ESP] timeout waiting '%s', rx='%s'\r\n", token, response);
	return ESP_ERR_TIMEOUT;
}

static ESP_Status_t ESP_SendCommand(const char *command,
	                                const char *expected,
	                                uint32_t timeout_ms)
{
	if (s_uart == NULL)
	{
		return ESP_ERR_NOT_READY;
	}

	HAL_UART_Transmit(s_uart, (uint8_t *)command, (uint16_t)strlen(command), 1000);
	return ESP_WaitFor(expected, timeout_ms);
}

ESP_Status_t ESP8266_Test(void)
{
	ESP_Status_t status;

	for (uint8_t i = 0; i < 3; i++)
	{
		ESP8266_FlushRx();
		status = ESP_SendCommand("AT\r\n", "OK", 1500);
		if (status == ESP_OK)
		{
			return ESP_OK;
		}
		HAL_Delay(300);
	}
	return status;
}

ESP_Status_t ESP8266_ConnectTcp(const char *ssid,
	                            const char *password,
	                            const char *host,
	                            uint16_t port)
{
	char command[192];
	ESP_Status_t status;

	if (ESP8266_Test() != ESP_OK)
	{
		return ESP_ERR_NOT_READY;
	}

	(void)ESP_SendCommand("ATE0\r\n", "OK", 1500);
	(void)ESP_SendCommand("AT+CIPMODE=0\r\n", "OK", 1500);
	(void)ESP_SendCommand("AT+CIPCLOSE\r\n", "OK", 1000);

	status = ESP_SendCommand("AT+CWMODE=1\r\n", "OK", 2000);
	if (status != ESP_OK)
	{
		return status;
	}

	snprintf(command, sizeof(command), "AT+CWJAP=\"%s\",\"%s\"\r\n", ssid, password);
	status = ESP_SendCommand(command, "WIFI GOT IP", 25000);
	if (status != ESP_OK)
	{
		/* 某些固件不打印 WIFI GOT IP，只返回 OK。 */
		status = ESP_SendCommand("AT+CWJAP?\r\n", "OK", 2000);
		if (status != ESP_OK)
		{
			return status;
		}
	}

	status = ESP_SendCommand("AT+CIPMUX=0\r\n", "OK", 2000);
	if (status != ESP_OK)
	{
		return status;
	}
	status = ESP_SendCommand("AT+CIPMODE=1\r\n", "OK", 2000);
	if (status != ESP_OK)
	{
		return status;
	}

	snprintf(command, sizeof(command),
	         "AT+CIPSTART=\"TCP\",\"%s\",%u\r\n", host, (unsigned)port);
	ESP8266_FlushRx();
	HAL_UART_Transmit(s_uart, (uint8_t *)command, (uint16_t)strlen(command), 1000);
	status = ESP_WaitFor("CONNECT", 15000);
	if (status != ESP_OK)
	{
		return status;
	}

	ESP8266_FlushRx();
	HAL_UART_Transmit(s_uart, (uint8_t *)"AT+CIPSEND\r\n", 13, 1000);
	status = ESP_WaitFor(">", 3000);
	if (status != ESP_OK)
	{
		return status;
	}

	s_transparent = 1;
	return ESP_OK;
}

ESP_Status_t ESP8266_SendRaw(const uint8_t *data, size_t length)
{
	if (s_uart == NULL || data == NULL || !s_transparent)
	{
		return ESP_ERR_NOT_READY;
	}
	if (length > 0xFFFFU)
	{
		return ESP_ERR_RESPONSE;
	}

	if (HAL_UART_Transmit(s_uart, (uint8_t *)data, (uint16_t)length, 15000) != HAL_OK)
	{
		return ESP_ERR_TIMEOUT;
	}
	return ESP_OK;
}

void ESP8266_Disconnect(void)
{
	if (s_uart == NULL)
	{
		return;
	}

	if (s_transparent)
	{
		HAL_Delay(1100);
		HAL_UART_Transmit(s_uart, (uint8_t *)"+++", 3, 1000);
		HAL_Delay(1100);
		s_transparent = 0;
	}
	ESP8266_FlushRx();
	(void)ESP_SendCommand("AT+CIPCLOSE\r\n", "OK", 1500);
}
