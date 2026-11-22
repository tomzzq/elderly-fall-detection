#ifndef __COMPONENT_MPU6050_H
#define __COMPONENT_MPU6050_H

#include "stm32f4xx_hal.h"

/* 原始值 */
typedef struct
{
	int16_t AccX, AccY, AccZ;
	int16_t GyroX, GyroY, GyroZ;
} MPU6050_Raw_t;

/*
 * MPU6050 输出的物理量。
 * Ax/Ay/Az 和 Gx/Gy/Gz 已经低通滤波，适合计算姿态角。
 * AccNormRaw 保留未滤波合加速度，专门用于失重和撞击检测。
 */
typedef struct
{
	float Ax, Ay, Az;   /* 三轴加速度，单位 g */
	float Gx, Gy, Gz;   /* 三轴角速度，单位 °/s */
	float AccNormRaw;   /* 未滤波合加速度，单位 g，用于失重/撞击检测 */
} MPU6050_Data_t;

void    MPU6050_Init(void);
uint8_t MPU6050_GetID(void);
void    MPU6050_ReadRaw(MPU6050_Raw_t *raw);
void    MPU6050_ReadData(MPU6050_Data_t *data);

#endif
