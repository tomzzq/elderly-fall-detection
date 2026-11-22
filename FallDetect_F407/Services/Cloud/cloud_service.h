#ifndef __SERVICE_CLOUD_SERVICE_H
#define __SERVICE_CLOUD_SERVICE_H

#include "stm32f4xx_hal.h"

#include <stdint.h>

typedef struct
{
	uint8_t fall_alarm;
	uint8_t model_score;
	uint8_t battery_percent;
	float   tilt_deg;
	float   accel_g;
} CloudService_Telemetry_t;

typedef enum
{
	CLOUD_CMD_NONE = 0,
	CLOUD_CMD_CLEAR_ALARM,
	CLOUD_CMD_CAPTURE_SNAPSHOT
} CloudService_Command_t;

/*
 * 云服务层：管理 ESP8266/OneNET 生命周期、重连、周期上报和抓图上传。
 * 应用层只提供遥测快照并处理云端命令，不直接依赖 MQTT 实现。
 */
void CloudService_Init(UART_HandleTypeDef *esp_uart);
void CloudService_Update(const CloudService_Telemetry_t *telemetry);

void CloudService_OnAlarm(const CloudService_Telemetry_t *telemetry);
uint8_t CloudService_CaptureSnapshot(
	const CloudService_Telemetry_t *telemetry);
void CloudService_ResetSnapshotLatch(void);

CloudService_Command_t CloudService_PollCommand(void);
void CloudService_SetEnabled(uint8_t enabled);

uint8_t CloudService_IsEnabled(void);
uint8_t CloudService_IsConfigured(void);
uint8_t CloudService_IsOnline(void);

#endif
