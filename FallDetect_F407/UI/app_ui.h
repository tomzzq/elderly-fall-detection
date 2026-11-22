#ifndef __UI_APP_UI_H
#define __UI_APP_UI_H

#include <stdint.h>

typedef struct
{
	uint8_t fall_alarm;
	uint8_t model_score;
	uint8_t battery_percent;
	float   tilt_deg;
	uint8_t cloud_enabled;
	uint8_t cloud_configured;
	uint8_t cloud_online;
} AppUI_State_t;

void AppUI_Init(void);
void AppUI_Update(const AppUI_State_t *state, uint32_t now);

#endif
