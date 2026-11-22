/** @file cloud_service.c */
#include "cloud_service.h"
#include "bsp.h"
#include "ESP8266.h"
#include "onenet.h"
#include "onenet_config.h"
#include "cam2640.h"
#include "base64.h"

#include <stdio.h>
#include <string.h>

#define CAMERA_JPEG_BUFFER_SIZE 32768U
#define CAMERA_B64_BUFFER_SIZE  ((CAMERA_JPEG_BUFFER_SIZE / 3U + 1U) * 4U + 1U)
#define CLOUD_RECONNECT_MS      30000U

static uint8_t s_camera_jpeg[CAMERA_JPEG_BUFFER_SIZE];
static char s_camera_base64[CAMERA_B64_BUFFER_SIZE];
static uint8_t s_enabled = 1U;
static uint8_t s_configured;
static uint8_t s_snapshot_attempted;
static uint32_t s_last_cloud_attempt;
static uint32_t s_last_report;

static uint8_t CloudService_Configured(void)
{
	return strstr(ONENET_WIFI_SSID, "CONFIG_") == NULL &&
	       strstr(ONENET_PRODUCT_ID, "CONFIG_") == NULL &&
	       strstr(ONENET_DEVICE_NAME, "CONFIG_") == NULL &&
	       strstr(ONENET_TOKEN, "CONFIG_") == NULL;
}

static void CloudService_MakeTelemetry(
	const CloudService_Telemetry_t *source,
	OneNET_Telemetry_t *target)
{
	target->fall_alarm = source->fall_alarm;
	target->model_score = source->model_score;
	target->battery_percent = source->battery_percent;
	target->tilt_deg = source->tilt_deg;
	target->accel_g = source->accel_g;
}

static uint8_t CloudService_Connect(void)
{
	if (!s_enabled || !s_configured)
	{
		return 0U;
	}

	s_last_cloud_attempt = HAL_GetTick();
	if (OneNET_Connect())
	{
		printf("[CLOUD] OneNET connected\r\n");
		return 1U;
	}

	printf("[CLOUD] connect failed\r\n");
	return 0U;
}

static uint8_t CloudService_PublishTelemetry(
	const CloudService_Telemetry_t *telemetry)
{
	OneNET_Telemetry_t one_net_telemetry;

	if (telemetry == NULL || !OneNET_IsConnected())
	{
		return 0U;
	}

	CloudService_MakeTelemetry(telemetry, &one_net_telemetry);
	return OneNET_PublishTelemetry(&one_net_telemetry);
}

void CloudService_Init(UART_HandleTypeDef *esp_uart)
{
	ESP8266_Attach(esp_uart);
	s_configured = CloudService_Configured();
	BSP_CameraPower(0);

	printf("[CONFIG] cloud %s\r\n",
	       s_configured ? "configured" : "not configured");
	if (s_configured)
	{
		(void)CloudService_Connect();
	}
}

uint8_t CloudService_CaptureSnapshot(
	const CloudService_Telemetry_t *telemetry)
{
#if ONENET_UPLOAD_SNAPSHOT
	size_t jpeg_length = 0U;
	size_t base64_length;

	if (s_snapshot_attempted || telemetry == NULL || !OneNET_IsConnected())
	{
		return 0U;
	}

	printf("[CAM] power on and capture\r\n");
	if (!CAM2640_Init())
	{
		printf("[CAM] init failed; check DCMI/SCCB/power wiring\r\n");
		CAM2640_PowerOff();
		return 0U;
	}

	if (!CAM2640_CaptureJpeg(s_camera_jpeg, sizeof(s_camera_jpeg),
	                         &jpeg_length))
	{
		printf("[CAM] JPEG capture failed\r\n");
		CAM2640_PowerOff();
		return 0U;
	}
	printf("[CAM] JPEG %u bytes\r\n", (unsigned)jpeg_length);

	base64_length = Base64_Encode(s_camera_jpeg, jpeg_length,
	                              s_camera_base64);
	if (base64_length >= sizeof(s_camera_base64) ||
	    !OneNET_PublishSnapshot(s_camera_base64))
	{
		printf("[CLOUD] snapshot upload failed\r\n");
		CAM2640_PowerOff();
		return 0U;
	}

	/* 图片发布后再补一帧报警数据，使平台状态立即更新。 */
	(void)CloudService_PublishTelemetry(telemetry);
	CAM2640_PowerOff();
	s_snapshot_attempted = 1U;
	printf("[CLOUD] snapshot uploaded\r\n");
	return 1U;
#else
	(void)telemetry;
	return 0U;
#endif
}

void CloudService_OnAlarm(const CloudService_Telemetry_t *telemetry)
{
	if (telemetry == NULL)
	{
		return;
	}

	if (!OneNET_IsConnected())
	{
		(void)CloudService_Connect();
	}

	(void)CloudService_PublishTelemetry(telemetry);
	(void)CloudService_CaptureSnapshot(telemetry);
}

void CloudService_Update(const CloudService_Telemetry_t *telemetry)
{
	uint32_t now;

	if (telemetry == NULL)
	{
		return;
	}

	OneNET_KeepAlive();
	now = HAL_GetTick();

	if (s_enabled && s_configured && !OneNET_IsConnected() &&
	    (now - s_last_cloud_attempt >= CLOUD_RECONNECT_MS))
	{
		(void)CloudService_Connect();
	}

	if (OneNET_IsConnected() &&
	    (now - s_last_report >= ONENET_REPORT_INTERVAL_MS))
	{
		s_last_report = now;
		if (!CloudService_PublishTelemetry(telemetry))
		{
			printf("[CLOUD] telemetry failed\r\n");
		}
	}
}

CloudService_Command_t CloudService_PollCommand(void)
{
	OneNET_Command_t command = OneNET_PollCommand();

	if (command == ONENET_CMD_CLEAR_ALARM)
	{
		return CLOUD_CMD_CLEAR_ALARM;
	}
	if (command == ONENET_CMD_CAPTURE_SNAPSHOT)
	{
		return CLOUD_CMD_CAPTURE_SNAPSHOT;
	}
	return CLOUD_CMD_NONE;
}

void CloudService_SetEnabled(uint8_t enabled)
{
	s_enabled = enabled ? 1U : 0U;
	if (!s_enabled)
	{
		OneNET_Disconnect();
	}
}

void CloudService_ResetSnapshotLatch(void)
{
	s_snapshot_attempted = 0U;
}

uint8_t CloudService_IsEnabled(void)
{
	return s_enabled;
}

uint8_t CloudService_IsConfigured(void)
{
	return s_configured;
}

uint8_t CloudService_IsOnline(void)
{
	return OneNET_IsConnected();
}
