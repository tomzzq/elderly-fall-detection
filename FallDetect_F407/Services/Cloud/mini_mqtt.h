#ifndef __SERVICE_MINI_MQTT_H
#define __SERVICE_MINI_MQTT_H

#include "stm32f4xx_hal.h"

#include <stddef.h>

typedef enum
{
	MQTT_OK = 0,
	MQTT_ERR_TRANSPORT,
	MQTT_ERR_PROTOCOL,
	MQTT_ERR_TIMEOUT,
	MQTT_ERR_SIZE
} MQTT_Status_t;

MQTT_Status_t MQTT_Connect(const char *client_id,
	                       const char *username,
	                       const char *password,
	                       uint16_t keepalive_s);
MQTT_Status_t MQTT_Subscribe(const char *topic, uint16_t packet_id);
MQTT_Status_t MQTT_Publish(const char *topic,
	                       const uint8_t *payload,
	                       size_t payload_length);
MQTT_Status_t MQTT_PublishParts(const char *topic,
	                            const uint8_t *part1, size_t length1,
	                            const uint8_t *part2, size_t length2,
	                            const uint8_t *part3, size_t length3);
MQTT_Status_t MQTT_Ping(void);

#endif
