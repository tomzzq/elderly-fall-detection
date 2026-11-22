#ifndef __BOARD_BSP_H
#define __BOARD_BSP_H

#include "stm32f4xx_hal.h"

void BSP_Init(void);
void Buzzer_On(void);
void Buzzer_Off(void);
uint8_t BSP_KeyCancelPressed(void);
uint8_t BSP_KeyModePressed(void);
void BSP_CameraPower(uint8_t on);
float BSP_ReadBatteryVoltage(void);
uint8_t BSP_BatteryPercent(void);

#endif
