/**
 * @file    app_runtime.c
 * @brief   腰带应用编排层。
 *
 * 数据流：
 * MPU6050 -> 阈值状态机 + 滑窗特征/模型 -> 本地报警
 *         -> UI 显示
 *         -> CloudService -> OneNET 遥测/抓图
 *
 * 本文件只处理业务顺序和事件，不直接操作 MQTT、ESP8266、摄像头或 OLED。
 */
#include "app_runtime.h"
#include "app_ui.h"
#include "board.h"
#include "bsp.h"
#include "MPU6050.h"
#include "fall_detect.h"
#include "fall_config.h"
#include "fall_features.h"
#include "fall_model.h"
#include "cloud_service.h"

#include <stdio.h>

static uint8_t App_ButtonPressedOnce(uint8_t current, uint8_t *previous)
{
	uint8_t pressed = (current && !*previous) ? 1U : 0U;
	*previous = current;
	return pressed;
}

void App_Run(void)
{
	uint32_t last_print = 0U;
	uint8_t last_alarm = 0U;
	uint8_t key_cancel_previous = 0U;
	uint8_t key_mode_previous = 0U;
	uint8_t model_score = 0U;
	uint8_t model_is_fall = 0U;
	float features[FALL_FEATURE_COUNT];
	CloudService_Telemetry_t cloud_telemetry;
	AppUI_State_t ui_state;

	FallDetect_Init();
	FallFeatures_Init();
	AppUI_Init();
	CloudService_Init(Board_GetEspUart());

	printf("\r\n===== Elderly Fall Belt: MPU6050 + TinyML + OneNET =====\r\n");

	while (1)
	{
		MPU6050_Data_t data;
		const FallAngle_t *angle;
		FallEvent_t event;
		uint8_t alarm;
		uint32_t now;

		MPU6050_ReadData(&data);
		event = FallDetect_Update(&data);
		angle = FallDetect_GetAngle();

		/*
		 * 阈值状态机负责安全兜底；模型必须同时满足“高概率 + 大倾角”
		 * 才强制报警，避免挥手、快速坐下等动作单凭分类分数误报。
		 */
		if (FallFeatures_Push(&data, angle, features))
		{
			FallModelResult_t model =
				FallModel_Predict((const float *)features);
			model_score = model.score;
			model_is_fall = model.is_fall;

			printf("[ML] score=%u fall=%u min=%.2f max=%.2f tilt=%.1f\r\n",
			       (unsigned)model_score, (unsigned)model_is_fall,
			       (double)features[1], (double)features[2],
			       (double)features[5]);
			if (model_is_fall && !FallDetect_IsAlarm())
			{
				FallDetect_ForceAlarm();
			}
		}

		alarm = FallDetect_IsAlarm();
		cloud_telemetry.fall_alarm = alarm;
		cloud_telemetry.model_score = model_score;
		cloud_telemetry.battery_percent = BSP_BatteryPercent();
		cloud_telemetry.tilt_deg = angle->tilt;
		cloud_telemetry.accel_g = data.AccNormRaw;

		if (alarm != last_alarm)
		{
			if (alarm)
			{
				Buzzer_On();
				CloudService_ResetSnapshotLatch();
				printf("[ALARM] tilt=%.1f AI=%u%%\r\n",
				       (double)angle->tilt, (unsigned)model_score);
				CloudService_OnAlarm(&cloud_telemetry);
			}
			else
			{
				Buzzer_Off();
				printf("[CLEAR] alarm cleared\r\n");
			}
			last_alarm = alarm;
		}

		/* KEY1 取消报警，KEY2 切换云端上报。 */
		if (App_ButtonPressedOnce(BSP_KeyCancelPressed(),
		                          &key_cancel_previous))
		{
			FallDetect_ClearAlarm();
			Buzzer_Off();
			CloudService_ResetSnapshotLatch();
		}
		if (App_ButtonPressedOnce(BSP_KeyModePressed(), &key_mode_previous))
		{
			CloudService_SetEnabled(CloudService_IsEnabled() ? 0U : 1U);
		}

		switch (CloudService_PollCommand())
		{
		case CLOUD_CMD_CLEAR_ALARM:
			FallDetect_ClearAlarm();
			Buzzer_Off();
			CloudService_ResetSnapshotLatch();
			break;
		case CLOUD_CMD_CAPTURE_SNAPSHOT:
			(void)CloudService_CaptureSnapshot(&cloud_telemetry);
			break;
		default:
			break;
		}

		CloudService_Update(&cloud_telemetry);
		alarm = FallDetect_IsAlarm();
		cloud_telemetry.fall_alarm = alarm;

		now = HAL_GetTick();
		ui_state.fall_alarm = alarm;
		ui_state.model_score = model_score;
		ui_state.battery_percent = cloud_telemetry.battery_percent;
		ui_state.tilt_deg = angle->tilt;
		ui_state.cloud_enabled = CloudService_IsEnabled();
		ui_state.cloud_configured = CloudService_IsConfigured();
		ui_state.cloud_online = CloudService_IsOnline();
		AppUI_Update(&ui_state, now);

		if (now - last_print >= 1000U)
		{
			last_print = now;
			printf("A=%.2fg tilt=%.1f AI=%u event=%u\r\n",
			       (double)data.AccNormRaw, (double)angle->tilt,
			       (unsigned)model_score, (unsigned)event);
		}

		if (event == FALL_EVT_CLEAR)
		{
			CloudService_ResetSnapshotLatch();
		}
		HAL_Delay(FALL_SAMPLE_PERIOD_MS);
	}
}
