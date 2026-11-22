#ifndef __SERVICE_ONENET_H
#define __SERVICE_ONENET_H

#include "stm32f4xx_hal.h"

#include <stddef.h>

typedef struct
{
	uint8_t fall_alarm;
	uint8_t model_score;     /* 0~100 */
	uint8_t battery_percent; /* 0~100 */
	float   tilt_deg;
	float   accel_g;
} OneNET_Telemetry_t;

typedef enum
{
	ONENET_CMD_NONE = 0,
	ONENET_CMD_CLEAR_ALARM,
	ONENET_CMD_CAPTURE_SNAPSHOT
} OneNET_Command_t;

/*
 * OneNET_Connect：连接 WiFi、TCP 和 MQTT，并订阅平台属性设置命令。
 * OneNET_PublishTelemetry：上报报警、倾角、加速度、模型分数和电量。
 * OneNET_PublishSnapshot：上传 Base64 JPEG，属性名必须为 snapshot。
 * OneNET_PollCommand：读取平台下发的清警/抓拍命令。
 */
uint8_t OneNET_Connect(void);
uint8_t OneNET_IsConnected(void);
void OneNET_Disconnect(void);
uint8_t OneNET_PublishTelemetry(const OneNET_Telemetry_t *telemetry);
uint8_t OneNET_PublishSnapshot(const char *jpeg_base64);
OneNET_Command_t OneNET_PollCommand(void);
void OneNET_KeepAlive(void);

#endif
