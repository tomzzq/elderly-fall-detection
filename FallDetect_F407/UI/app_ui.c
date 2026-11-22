/** @file app_ui.c */
#include "app_ui.h"
#include "OLED.h"

#define UI_REFRESH_PERIOD_MS 500U

static uint32_t s_last_refresh;

void AppUI_Init(void)
{
	s_last_refresh = 0U;
}

void AppUI_Update(const AppUI_State_t *state, uint32_t now)
{
	if (state == NULL || (now - s_last_refresh) < UI_REFRESH_PERIOD_MS)
	{
		return;
	}
	s_last_refresh = now;

	OLED_ShowString(1, 1,
	                state->fall_alarm ? "Status:FALL!    " :
	                                    "Status:Normal  ");
	OLED_ShowString(2, 1, "AI:");
	OLED_ShowNum(2, 4, state->model_score, 3);
	OLED_ShowString(2, 7, "% BAT:");
	OLED_ShowNum(2, 13, state->battery_percent, 3);
	OLED_ShowString(3, 1, "Tilt:");
	OLED_ShowFloat(3, 6, state->tilt_deg, 1, 5);
	OLED_ShowString(3, 11, "deg");
	OLED_ShowString(4, 1, "Cloud:");

	if (!state->cloud_enabled)
	{
		OLED_ShowString(4, 7, "OFF    ");
	}
	else if (!state->cloud_configured)
	{
		OLED_ShowString(4, 7, "CONFIG ");
	}
	else
	{
		OLED_ShowString(4, 7,
		                state->cloud_online ? "ONLINE " : "RETRY  ");
	}
	OLED_Refresh();
}
