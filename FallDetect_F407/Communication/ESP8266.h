#ifndef __COMMUNICATION_ESP8266_H
#define __COMMUNICATION_ESP8266_H

#include "stm32f4xx_hal.h"

#include <stddef.h>

typedef enum
{
	ESP_OK = 0,
	ESP_ERR_TIMEOUT,
	ESP_ERR_RESPONSE,
	ESP_ERR_NOT_READY
} ESP_Status_t;

void ESP8266_Attach(UART_HandleTypeDef *huart);
ESP_Status_t ESP8266_Test(void);
ESP_Status_t ESP8266_ConnectTcp(const char *ssid,
	                            const char *password,
	                            const char *host,
	                            uint16_t port);
ESP_Status_t ESP8266_SendRaw(const uint8_t *data, size_t length);
size_t ESP8266_Read(uint8_t *data, size_t max_length);
void ESP8266_FlushRx(void);
void ESP8266_Disconnect(void);
uint8_t ESP8266_IsTransparent(void);

/* 在 stm32f4xx_it.c 的 USART2_IRQHandler 中调用。 */
void ESP8266_UART_IRQHandler(void);

#endif
