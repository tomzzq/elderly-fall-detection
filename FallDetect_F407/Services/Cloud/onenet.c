/**
 * @file    onenet.c
 * @brief   OneNET 物模型属性上报和平台命令处理。
 *
 * 属性上报 Topic：
 * $sys/{产品ID}/{设备名称}/thing/property/post
 *
 * 平台设置 Topic：
 * $sys/{产品ID}/{设备名称}/thing/property/set
 */
#include "onenet.h"
/* OneNET 协议适配层：只负责 MQTT/OneJSON，不包含设备业务动作。 */
#include "onenet_config.h"
#include "ESP8266.h"
#include "mini_mqtt.h"

#include <stdio.h>
#include <string.h>

#define ONENET_TOPIC_SIZE 192U
#define ONENET_PAYLOAD_SIZE 768U
#define ONENET_RX_ACCUM_SIZE 512U

static uint8_t s_connected;
static uint16_t s_message_id = 1U;
static uint32_t s_last_ping;
static char s_rx_accum[ONENET_RX_ACCUM_SIZE];
static size_t s_rx_used;

static void OneNET_MakeTopic(char *buffer, size_t size, const char *suffix)
{
	snprintf(buffer, size, "$sys/%s/%s/%s",
	         ONENET_PRODUCT_ID, ONENET_DEVICE_NAME, suffix);
}

static size_t OneNET_AppendFloat(char *buffer, size_t offset, float value,
	                             uint8_t decimals)
{
	char number[24];
	snprintf(number, sizeof(number), "%.*f", (int)decimals, (double)value);
	size_t length = strlen(number);
	memcpy(buffer + offset, number, length);
	return offset + length;
}

uint8_t OneNET_Connect(void)
{
#if ONENET_ENABLE
	MQTT_Status_t mqtt_status;
	char topic[ONENET_TOPIC_SIZE];

	if (ESP8266_ConnectTcp(ONENET_WIFI_SSID,
	                       ONENET_WIFI_PASSWORD,
	                       ONENET_MQTT_HOST,
	                       ONENET_MQTT_PORT) != ESP_OK)
	{
		s_connected = 0;
		return 0;
	}

	mqtt_status = MQTT_Connect(ONENET_DEVICE_NAME,
	                           ONENET_PRODUCT_ID,
	                           ONENET_TOKEN,
	                           ONENET_KEEPALIVE_S);
	if (mqtt_status != MQTT_OK)
	{
		ESP8266_Disconnect();
		s_connected = 0;
		return 0;
	}

	OneNET_MakeTopic(topic, sizeof(topic), "thing/property/set");
	mqtt_status = MQTT_Subscribe(topic, 1U);
	s_connected = (mqtt_status == MQTT_OK) ? 1U : 0U;
	s_last_ping = HAL_GetTick();
	s_rx_used = 0;
	return s_connected;
#else
	return 0;
#endif
}

uint8_t OneNET_IsConnected(void)
{
	return s_connected;
}

void OneNET_Disconnect(void)
{
	if (s_connected)
	{
		ESP8266_Disconnect();
	}
	s_connected = 0;
}

uint8_t OneNET_PublishTelemetry(const OneNET_Telemetry_t *telemetry)
{
#if ONENET_ENABLE
	char topic[ONENET_TOPIC_SIZE];
	char payload[ONENET_PAYLOAD_SIZE];
	size_t used = 0;
	MQTT_Status_t status;

	if (!s_connected || telemetry == NULL)
	{
		return 0;
	}

	/* 手动拼 OneJSON，避免 MicroLib 的浮点 printf 配置影响。 */
	used += (size_t)snprintf(payload + used, sizeof(payload) - used,
	                         "{\"id\":\"%u\",\"version\":\"1.0\",\"params\":{"
	                         "\"fall_alarm\":{\"value\":%u},"
	                         "\"tilt\":{\"value\":",
	                         (unsigned)s_message_id++,
	                         (unsigned)telemetry->fall_alarm);
	used = OneNET_AppendFloat(payload, used, telemetry->tilt_deg, 1U);
	used += (size_t)snprintf(payload + used, sizeof(payload) - used,
	                         "},\"accel_g\":{\"value\":");
	used = OneNET_AppendFloat(payload, used, telemetry->accel_g, 2U);
	used += (size_t)snprintf(payload + used, sizeof(payload) - used,
	                         "},\"model_score\":{\"value\":%u},"
	                         "\"battery\":{\"value\":%u}}}}",
	                         (unsigned)telemetry->model_score,
	                         (unsigned)telemetry->battery_percent);

	if (s_message_id == 0U)
	{
		s_message_id = 1U;
	}

	OneNET_MakeTopic(topic, sizeof(topic), "thing/property/post");
	status = MQTT_Publish(topic, (const uint8_t *)payload, used);
	if (status != MQTT_OK)
	{
		s_connected = 0;
		return 0;
	}
	return 1;
#else
	(void)telemetry;
	return 0;
#endif
}

uint8_t OneNET_PublishSnapshot(const char *jpeg_base64)
{
#if ONENET_ENABLE
	char topic[ONENET_TOPIC_SIZE];
	char prefix[96];
	static const char suffix[] = "\"}}}";
	size_t image_length;
	size_t prefix_length;
	MQTT_Status_t status;

	if (!s_connected || jpeg_base64 == NULL)
	{
		return 0;
	}
	image_length = strlen(jpeg_base64);
	if (image_length < 4U || image_length > 240000U)
	{
		return 0;
	}

	prefix_length = (size_t)snprintf(
		prefix, sizeof(prefix),
		"{\"id\":\"%u\",\"version\":\"1.0\",\"params\":{"
		"\"snapshot\":{\"value\":\"",
		(unsigned)s_message_id++);
	OneNET_MakeTopic(topic, sizeof(topic), "thing/property/post");

	/* 固定头中的 remaining length 按完整 JSON 计算，正文分三段发送。 */
	status = MQTT_PublishParts(topic,
	                           (const uint8_t *)prefix, prefix_length,
	                           (const uint8_t *)jpeg_base64, image_length,
	                           (const uint8_t *)suffix, sizeof(suffix) - 1U);
	if (status != MQTT_OK)
	{
		s_connected = 0;
		return 0;
	}
	return 1;
#else
	(void)jpeg_base64;
	return 0;
#endif
}

OneNET_Command_t OneNET_PollCommand(void)
{
#if ONENET_ENABLE
	uint8_t byte;
	while (ESP8266_Read(&byte, 1U) == 1U)
	{
		if (s_rx_used < sizeof(s_rx_accum) - 1U)
		{
			s_rx_accum[s_rx_used++] = (char)byte;
			s_rx_accum[s_rx_used] = '\0';
		}
		else
		{
			memmove(s_rx_accum, s_rx_accum + 192, sizeof(s_rx_accum) - 193U);
			s_rx_used = sizeof(s_rx_accum) - 193U;
			s_rx_accum[s_rx_used++] = (char)byte;
			s_rx_accum[s_rx_used] = '\0';
		}
	}

	if (strstr(s_rx_accum, "\"alarm_clear\":true") != NULL ||
	    strstr(s_rx_accum, "\"alarm_clear\": true") != NULL ||
	    strstr(s_rx_accum, "\"alarm_clear\":1") != NULL)
	{
		s_rx_used = 0;
		s_rx_accum[0] = '\0';
		return ONENET_CMD_CLEAR_ALARM;
	}
	if (strstr(s_rx_accum, "\"capture_image\":true") != NULL ||
	    strstr(s_rx_accum, "\"capture_image\": true") != NULL ||
	    strstr(s_rx_accum, "\"capture_image\":1") != NULL)
	{
		s_rx_used = 0;
		s_rx_accum[0] = '\0';
		return ONENET_CMD_CAPTURE_SNAPSHOT;
	}
#endif
	return ONENET_CMD_NONE;
}

void OneNET_KeepAlive(void)
{
	if (!s_connected)
	{
		return;
	}
	if (HAL_GetTick() - s_last_ping >= (ONENET_KEEPALIVE_S * 500U))
	{
		if (MQTT_Ping() != MQTT_OK)
		{
			s_connected = 0;
		}
		s_last_ping = HAL_GetTick();
	}
}
