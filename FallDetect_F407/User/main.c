/** @file main.c */
#include "stm32f4xx_hal.h"
#include "board.h"
#include "MPU6050.h"
#include "app_runtime.h"

#include <stdio.h>

int main(void)
{
	HAL_Init();
	Board_Init();

	printf("\r\n===== Fall Detection (IMU, STM32F407ZG) =====\r\n");
	printf("MPU6050 WHO_AM_I = 0x%X\r\n", MPU6050_GetID());
	printf("Threshold: free-fall<0.5g, impact>2.5g, tilt>60deg for 2s\r\n");

	App_Run();
	return 0;
}
