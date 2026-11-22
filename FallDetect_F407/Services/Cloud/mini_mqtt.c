/**
 * @file    mini_mqtt.c
 * @brief   适用于 STM32 + ESP8266 透传模式的最小 MQTT 3.1.1 客户端。
 *
 * ESP8266 只负责建立 TCP 连接和透明传输，MQTT CONNECT、SUBSCRIBE、
 * PUBLISH、PING 报文都由 STM32 构造，因此不依赖 MQTT 专用 AT 固件。
 */
/** @file mini_mqtt.c */
#include "mini_mqtt.h"
#include "ESP8266.h"

#include <stdio.h>
#include <string.h>

static MQTT_Status_t MQTT_SendAll(const uint8_t *data, size_t length, size_t total)
{
	(void)total;
	return ESP8266_SendRaw(data, length) == ESP_OK
		? MQTT_OK : MQTT_ERR_TRANSPORT;
}

static uint8_t MQTT_EncodeRemaining(size_t remaining, uint8_t encoded[4])
{
	uint8_t count = 0;
	do
	{
		uint8_t digit = (uint8_t)(remaining % 128U);
		remaining /= 128U;
		if (remaining > 0U)
		{
			digit |= 0x80U;
		}
		encoded[count++] = digit;
	} while (remaining > 0U && count < 4U);
	return count;
}

static size_t MQTT_AppendString(uint8_t *buffer, size_t offset,
	                            const char *text)
{
	size_t length = strlen(text);
	buffer[offset++] = (uint8_t)(length >> 8);
	buffer[offset++] = (uint8_t)(length & 0xFFU);
	memcpy(buffer + offset, text, length);
	return offset + length;
}

MQTT_Status_t MQTT_Connect(const char *client_id,
	                       const char *username,
	                       const char *password,
	                       uint16_t keepalive_s)
{
	uint8_t packet[512];
	uint8_t remaining_bytes[4];
	uint8_t response[32];
	size_t remaining;
	size_t offset = 0;
	size_t used = 0;
	uint32_t start;

	remaining = 10U
	          + 2U + strlen(client_id)
	          + 2U + strlen(username)
	          + 2U + strlen(password);
	if (remaining + 5U > sizeof(packet))
	{
		return MQTT_ERR_SIZE;
	}

	/* MQTT 3.1.1 CONNECT：Clean Session=1，用户名和密码均为 UTF-8 字符串。 */
	packet[offset++] = 0x10U;
	uint8_t count = MQTT_EncodeRemaining(remaining, remaining_bytes);
	memcpy(packet + offset, remaining_bytes, count);
	offset += count;

	offset = MQTT_AppendString(packet, offset, "MQTT");
	packet[offset++] = 0x04U;
	packet[offset++] = 0xC2U;
	packet[offset++] = (uint8_t)(keepalive_s >> 8);
	packet[offset++] = (uint8_t)(keepalive_s & 0xFFU);
	offset = MQTT_AppendString(packet, offset, client_id);
	offset = MQTT_AppendString(packet, offset, username);
	offset = MQTT_AppendString(packet, offset, password);

	if (MQTT_SendAll(packet, offset, offset) != MQTT_OK)
	{
		return MQTT_ERR_TRANSPORT;
	}

	/* CONNACK 固定为 20 02 00 00。 */
	start = HAL_GetTick();
	while (HAL_GetTick() - start < 5000U)
	{
		uint8_t byte;
		if (ESP8266_Read(&byte, 1) == 1U)
		{
			if (used < sizeof(response))
			{
				response[used++] = byte;
			}
			for (size_t i = 0; i + 3U < used; i++)
			{
				if (response[i] == 0x20U && response[i + 1U] == 0x02U &&
				    response[i + 2U] == 0x00U && response[i + 3U] == 0x00U)
				{
					return MQTT_OK;
				}
			}
		}
		else
		{
			HAL_Delay(5);
		}
	}
	return MQTT_ERR_TIMEOUT;
}

MQTT_Status_t MQTT_Subscribe(const char *topic, uint16_t packet_id)
{
	uint8_t header[5];
	uint8_t id_bytes[2];
	uint8_t topic_length[2];
	uint8_t remaining_bytes[4];
	size_t topic_len = strlen(topic);
	size_t remaining = 2U + 2U + topic_len + 1U;
	uint8_t count = MQTT_EncodeRemaining(remaining, remaining_bytes);

	header[0] = 0x82U;  /* SUBSCRIBE，QoS 1 固定头 */
	memcpy(header + 1, remaining_bytes, count);
	if (MQTT_SendAll(header, count + 1U, count + 1U) != MQTT_OK)
	{
		return MQTT_ERR_TRANSPORT;
	}
	id_bytes[0] = (uint8_t)(packet_id >> 8);
	id_bytes[1] = (uint8_t)(packet_id & 0xFFU);
	if (MQTT_SendAll(id_bytes, 2U, 2U) != MQTT_OK)
	{
		return MQTT_ERR_TRANSPORT;
	}
	topic_length[0] = (uint8_t)(topic_len >> 8);
	topic_length[1] = (uint8_t)(topic_len & 0xFFU);
	if (MQTT_SendAll(topic_length, 2U, 2U) != MQTT_OK)
	{
		return MQTT_ERR_TRANSPORT;
	}
	if (MQTT_SendAll((const uint8_t *)topic, topic_len, topic_len) != MQTT_OK)
	{
		return MQTT_ERR_TRANSPORT;
	}
	{
		uint8_t qos = 0U;
		return MQTT_SendAll(&qos, 1U, 1U);
	}
}

MQTT_Status_t MQTT_Publish(const char *topic,
	                       const uint8_t *payload,
	                       size_t payload_length)
{
	return MQTT_PublishParts(topic,
	                         payload, payload_length,
	                         NULL, 0U,
	                         NULL, 0U);
}

MQTT_Status_t MQTT_PublishParts(const char *topic,
	                            const uint8_t *part1, size_t length1,
	                            const uint8_t *part2, size_t length2,
	                            const uint8_t *part3, size_t length3)
{
	uint8_t fixed[5];
	uint8_t topic_length[2];
	uint8_t remaining_bytes[4];
	size_t topic_len = strlen(topic);
	size_t remaining = 2U + topic_len + length1 + length2 + length3;
	uint8_t count;

	if ((part1 == NULL && length1 != 0U) ||
	    (part2 == NULL && length2 != 0U) ||
	    (part3 == NULL && length3 != 0U))
	{
		return MQTT_ERR_SIZE;
	}
	count = MQTT_EncodeRemaining(remaining, remaining_bytes);
	fixed[0] = 0x30U;  /* PUBLISH，QoS 0，不保留 */
	memcpy(fixed + 1, remaining_bytes, count);
	if (MQTT_SendAll(fixed, count + 1U, count + 1U) != MQTT_OK)
	{
		return MQTT_ERR_TRANSPORT;
	}
	topic_length[0] = (uint8_t)(topic_len >> 8);
	topic_length[1] = (uint8_t)(topic_len & 0xFFU);
	if (MQTT_SendAll(topic_length, 2U, 2U) != MQTT_OK)
	{
		return MQTT_ERR_TRANSPORT;
	}
	if (MQTT_SendAll((const uint8_t *)topic, topic_len, topic_len) != MQTT_OK)
	{
		return MQTT_ERR_TRANSPORT;
	}
	if (length1 > 0U && MQTT_SendAll(part1, length1, length1) != MQTT_OK)
	{
		return MQTT_ERR_TRANSPORT;
	}
	if (length2 > 0U && MQTT_SendAll(part2, length2, length2) != MQTT_OK)
	{
		return MQTT_ERR_TRANSPORT;
	}
	if (length3 > 0U && MQTT_SendAll(part3, length3, length3) != MQTT_OK)
	{
		return MQTT_ERR_TRANSPORT;
	}
	return MQTT_OK;
}

MQTT_Status_t MQTT_Ping(void)
{
	static const uint8_t ping[2] = {0xC0U, 0x00U};
	return MQTT_SendAll(ping, sizeof(ping), sizeof(ping));
}
