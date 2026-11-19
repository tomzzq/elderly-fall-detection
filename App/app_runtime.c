/**
 * @file    app_runtime.c
 * @brief   老年人跌倒腰带的主运行流程。
 *
 * 数据流：
 * MPU6050 -> 跌倒状态机/2秒特征窗口 -> 蜂鸣器、OLED
 *                                  -> OneNET 属性上报
 * 跌倒确认 -> OV2640 抓图 -> Base64 -> OneNET 图片属性
 *
 * 云端断线时，本地跌倒检测和蜂鸣器仍会工作。
 */
#include "app_runtime.h"
#include "stm32f4xx_hal.h"
#include "bsp.h"
#include "MPU6050.h"
#include "OLED.h"
#include "fall_detect.h"
#include "ml_fall.h"
#include "ESP8266.h"
#include "onenet.h"
#include "onenet_config.h"
#include "cam2640.h"
#include "base64.h"
#include "debug.h"

#include <stdio.h>
#include <string.h>

extern UART_HandleTypeDef huart2;

#define CAMERA_JPEG_BUFFER_SIZE 32768U
#define CAMERA_B64_BUFFER_SIZE  ((CAMERA_JPEG_BUFFER_SIZE / 3U + 1U) * 4U + 1U)

static uint8_t s_camera_jpeg[CAMERA_JPEG_BUFFER_SIZE];
static char s_camera_base64[CAMERA_B64_BUFFER_SIZE];
static uint8_t s_cloud_enabled = 1U;
static uint8_t s_cloud_configured;
static uint32_t s_last_cloud_attempt;
static uint32_t s_last_report;

static uint8_t Runtime_CloudConfigured(void)
{
	return strstr(ONENET_WIFI_SSID, "CONFIG_") == NULL &&
	       strstr(ONENET_PRODUCT_ID, "CONFIG_") == NULL &&
	       strstr(ONENET_DEVICE_NAME, "CONFIG_") == NULL &&
	       strstr(ONENET_TOKEN, "CONFIG_") == NULL;
}

static uint8_t Runtime_ConnectCloud(void)
{
	if (!s_cloud_enabled || !s_cloud_configured)
	{
		return 0;
	}
	s_last_cloud_attempt = HAL_GetTick();
	if (OneNET_Connect())
	{
		printf("[CLOUD] OneNET connected\r\n");
		return 1;
	}
	printf("[CLOUD] connect failed\r\n");
	return 0;
}

static void Runtime_MakeTelemetry(const MPU6050_Data_t *data,
	                              const FallAngle_t *angle,
	                              OneNET_Telemetry_t *telemetry)
{
	telemetry->fall_alarm = FallDetect_IsAlarm();
	telemetry->model_score = ML_GetScore();
	telemetry->battery_percent = BSP_BatteryPercent();
	telemetry->tilt_deg = angle->tilt;
	telemetry->accel_g = data->AccNormRaw;
}

static uint8_t Runtime_CaptureAndUpload(const MPU6050_Data_t *data,
	                                   const FallAngle_t *angle)
{
#if ONENET_UPLOAD_SNAPSHOT
	size_t jpeg_length = 0;
	size_t base64_length;
	OneNET_Telemetry_t telemetry;

	if (!OneNET_IsConnected())
	{
		return 0;
	}
	printf("[CAM] power on and capture\r\n");
	if (!CAM2640_Init())
	{
		printf("[CAM] init failed; check DCMI/SCCB/power wiring\r\n");
		CAM2640_PowerOff();
		return 0;
	}
	if (!CAM2640_CaptureJpeg(s_camera_jpeg, sizeof(s_camera_jpeg), &jpeg_length))
	{
		printf("[CAM] JPEG capture failed\r\n");
		CAM2640_PowerOff();
		return 0;
	}
	printf("[CAM] JPEG %u bytes\r\n", (unsigned)jpeg_length);

	base64_length = Base64_Encode(s_camera_jpeg, jpeg_length, s_camera_base64);
	if (base64_length >= sizeof(s_camera_base64) ||
	    !OneNET_PublishSnapshot(s_camera_base64))
	{
		printf("[CLOUD] snapshot upload failed\r\n");
		CAM2640_PowerOff();
		return 0;
	}

	/* 图片发布后再补一帧报警数据，让仪表盘状态立即更新。 */
	Runtime_MakeTelemetry(data, angle, &telemetry);
	(void)OneNET_PublishTelemetry(&telemetry);
	CAM2640_PowerOff();
	printf("[CLOUD] snapshot uploaded\r\n");
	return 1;
#else
	(void)data;
	(void)angle;
	return 0;
#endif
}

static uint8_t Button_PressedOnce(uint8_t current, uint8_t *previous)
{
	uint8_t pressed = (current && !*previous);
	*previous = current;
	return pressed;
}

void App_Run(void)
{
	uint32_t last_oled = 0;
	uint32_t last_print = 0;
	uint8_t last_alarm = 0;
	uint8_t snapshot_attempted = 0;
	uint8_t key_cancel_previous = 0;
	uint8_t key_mode_previous = 0;
	OneNET_Telemetry_t telemetry;

	ESP8266_Attach(&huart2);
	s_cloud_configured = Runtime_CloudConfigured();
	BSP_CameraPower(0);

	printf("\r\n===== Elderly Fall Belt: MPU6050 + TinyML + OneNET =====\r\n");
	printf("[CONFIG] cloud %s\r\n", s_cloud_configured ? "configured" : "not configured");

	/* 开机先尝试联网；即使失败，本地跌倒检测和蜂鸣器仍然工作。 */
	if (s_cloud_configured)
	{
		(void)Runtime_ConnectCloud();
	}

	while (1)
	{
		MPU6050_Data_t data;
		FallAngle_t const *angle;
		FallEvent_t event;
		uint8_t alarm;
		OneNET_Command_t command;

		MPU6050_ReadData(&data);
		event = FallDetect_Update(&data);
		angle = FallDetect_GetAngle();

		/*
		 * 阈值法负责安全兜底；模型必须同时满足“高概率 + 持续大倾角”
		 * 才强制报警，防止单纯挥手或快速坐下被模型误判。
		 */
		if (ML_Update(&data, angle))
		{
			float features[6];
			ML_GetFeatures(features);
			printf("[ML] score=%u fall=%u min=%.2f max=%.2f tilt=%.1f\r\n",
			       (unsigned)ML_GetScore(), (unsigned)ML_IsFall(),
			       (double)features[1], (double)features[2],
			       (double)features[5]);
			if (ML_IsFall() && !FallDetect_IsAlarm())
			{
				FallDetect_ForceAlarm();
			}
		}

		alarm = FallDetect_IsAlarm();
		if (alarm != last_alarm)
		{
			Buzzer_On();
			if (alarm)
			{
				printf("[ALARM] tilt=%.1f AI=%u%%\r\n",
				       (double)angle->tilt, (unsigned)ML_GetScore());
				snapshot_attempted = 0;

				if (!OneNET_IsConnected())
				{
					(void)Runtime_ConnectCloud();
				}
				Runtime_MakeTelemetry(&data, angle, &telemetry);
				(void)OneNET_PublishTelemetry(&telemetry);

				/* 先发报警，再抓图；抓图或上传失败不影响蜂鸣器。 */
				if (!snapshot_attempted)
				{
					snapshot_attempted =
						Runtime_CaptureAndUpload(&data, angle) ? 1U : 0U;
				}
			}
			else
			{
				Buzzer_Off();
				printf("[CLEAR] alarm cleared\r\n");
			}
			last_alarm = alarm;
		}

		/* 按键边沿检测：KEY1 取消报警，KEY2 切换云端上报。 */
		if (Button_PressedOnce(BSP_KeyCancelPressed(), &key_cancel_previous))
		{
			FallDetect_ClearAlarm();
		}
		if (Button_PressedOnce(BSP_KeyModePressed(), &key_mode_previous))
		{
			s_cloud_enabled = !s_cloud_enabled;
			if (!s_cloud_enabled)
			{
				OneNET_Disconnect();
			}
		}

		command = OneNET_PollCommand();
		if (command == ONENET_CMD_CLEAR_ALARM)
		{
			FallDetect_ClearAlarm();
		}
		else if (command == ONENET_CMD_CAPTURE_SNAPSHOT &&
		         !snapshot_attempted)
		{
			snapshot_attempted =
				Runtime_CaptureAndUpload(&data, angle) ? 1U : 0U;
		}

		OneNET_KeepAlive();
		if (s_cloud_enabled && s_cloud_configured &&
		    !OneNET_IsConnected() &&
		    HAL_GetTick() - s_last_cloud_attempt > 30000U)
		{
			(void)Runtime_ConnectCloud();
		}

		if (OneNET_IsConnected() &&
		    HAL_GetTick() - s_last_report >= ONENET_REPORT_INTERVAL_MS)
		{
			s_last_report = HAL_GetTick();
			Runtime_MakeTelemetry(&data, angle, &telemetry);
			if (!OneNET_PublishTelemetry(&telemetry))
			{
				printf("[CLOUD] telemetry failed\r\n");
			}
		}

		if (HAL_GetTick() - last_oled >= 500U)
		{
			last_oled = HAL_GetTick();
			OLED_ShowString(1, 1, alarm ? "Status:FALL!    " : "Status:Normal  ");
			OLED_ShowString(2, 1, "AI:");
			OLED_ShowNum(2, 4, ML_GetScore(), 3);
			OLED_ShowString(2, 7, "% BAT:");
			OLED_ShowNum(2, 13, BSP_BatteryPercent(), 3);
			OLED_ShowString(3, 1, "Tilt:");
			OLED_ShowFloat(3, 6, angle->tilt, 1, 5);
			OLED_ShowString(3, 11, "deg");
			OLED_ShowString(4, 1, "Cloud:");
			if (!s_cloud_enabled)
			{
				OLED_ShowString(4, 7, "OFF    ");
			}
			else if (!s_cloud_configured)
			{
				OLED_ShowString(4, 7, "CONFIG ");
			}
			else
			{
				OLED_ShowString(4, 7, OneNET_IsConnected() ? "ONLINE " : "RETRY  ");
			}
			OLED_Refresh();
		}

		if (HAL_GetTick() - last_print >= 1000U)
		{
			last_print = HAL_GetTick();
			printf("A=%.2fg tilt=%.1f AI=%u event=%u\r\n",
			       (double)data.AccNormRaw, (double)angle->tilt,
			       (unsigned)ML_GetScore(), (unsigned)event);
		}

		if (event == FALL_EVT_CLEAR)
		{
			snapshot_attempted = 0;
		}
		HAL_Delay(20);
	}
}
