/** @file MPU6050.c */
#include "MPU6050.h"
#include "MPU6050_Reg.h"
#include "MyI2C.h"
#include <math.h>

#define MPU6050_ADDRESS   0xD0   /* I2C 从机地址（写） */

/* 满量程灵敏度：加速度 ±16g -> 2048 LSB/g；陀螺 ±2000°/s -> 16.4 LSB/(°/s) */
#define ACCEL_SENS        2048.0f
#define GYRO_SENS         16.4f

/*
 * 姿态角滤波系数。
 * 旧值 1/8 在 50Hz 采样下截止频率约 1Hz，会把落地冲击削平。
 * 新值 1/4 保留更多动态，但姿态显示仍保持稳定。
 */
#define LPF_ALPHA         0.25f

static void MPU6050_WriteReg(uint8_t reg, uint8_t val)
{
	MyI2C_Start();
	MyI2C_SendByte(MPU6050_ADDRESS);
	MyI2C_ReceiveAck();
	MyI2C_SendByte(reg);
	MyI2C_ReceiveAck();
	MyI2C_SendByte(val);
	MyI2C_ReceiveAck();
	MyI2C_Stop();
}

static void MPU6050_ReadRegs(uint8_t reg, uint8_t *buf, uint8_t len)
{
	uint8_t i;

	MyI2C_Start();
	MyI2C_SendByte(MPU6050_ADDRESS);
	MyI2C_ReceiveAck();
	MyI2C_SendByte(reg);
	MyI2C_ReceiveAck();

	MyI2C_Start();
	MyI2C_SendByte(MPU6050_ADDRESS | 0x01);
	MyI2C_ReceiveAck();

	for (i = 0; i < len; i++)
	{
		buf[i] = MyI2C_ReceiveByte();
		MyI2C_SendAck(i == (len - 1));   /* 最后一个字节发非应答 */
	}
	MyI2C_Stop();
}

void MPU6050_Init(void)
{
	MyI2C_Init();

	MPU6050_WriteReg(MPU6050_PWR_MGMT_1, 0x01);    /* 退出睡眠，时钟源为 X 轴陀螺 */
	MPU6050_WriteReg(MPU6050_PWR_MGMT_2, 0x00);
	MPU6050_WriteReg(MPU6050_SMPLRT_DIV, 0x09);    /* 采样率 = 1kHz/(1+9) = 100Hz */
	MPU6050_WriteReg(MPU6050_CONFIG, 0x03);        /* DLPF 约 44Hz（跌倒检测需较高带宽） */
	MPU6050_WriteReg(MPU6050_GYRO_CONFIG, 0x18);   /* 满量程 ±2000°/s */
	MPU6050_WriteReg(MPU6050_ACCEL_CONFIG, 0x18);  /* 满量程 ±16g */
}

uint8_t MPU6050_GetID(void)
{
	uint8_t id = 0;
	MPU6050_ReadRegs(MPU6050_WHO_AM_I, &id, 1);
	return id;
}

void MPU6050_ReadRaw(MPU6050_Raw_t *raw)
{
	uint8_t buf[14];

	/*
	 * 从 ACCEL_XOUT_H 开始连续读取 14 字节：
	 * 0~5   = 三轴加速度
	 * 6~7   = 温度（跌倒算法不使用，所以直接跳过）
	 * 8~13  = 三轴角速度
	 * 一次突发读取可尽量避免三轴数据来自不同采样时刻。
	 */
	MPU6050_ReadRegs(MPU6050_ACCEL_XOUT_H, buf, 14);   /* 一次连读 14 字节，保证同一采样时刻 */

	raw->AccX = (int16_t)((buf[0]  << 8) | buf[1]);
	raw->AccY = (int16_t)((buf[2]  << 8) | buf[3]);
	raw->AccZ = (int16_t)((buf[4]  << 8) | buf[5]);

	raw->GyroX = (int16_t)((buf[8]  << 8) | buf[9]);
	raw->GyroY = (int16_t)((buf[10] << 8) | buf[11]);
	raw->GyroZ = (int16_t)((buf[12] << 8) | buf[13]);
}

void MPU6050_ReadData(MPU6050_Data_t *data)
{
	MPU6050_Raw_t r;
	float ax, ay, az, gx, gy, gz;
	static float fAx = 0, fAy = 0, fAz = 0, fGx = 0, fGy = 0, fGz = 0;
	static uint8_t first = 1;

	MPU6050_ReadRaw(&r);

	/* 把传感器原始整数换算为物理单位：加速度用 g，角速度用 °/s。 */
	ax = r.AccX / ACCEL_SENS;
	ay = r.AccY / ACCEL_SENS;
	az = r.AccZ / ACCEL_SENS;
	gx = r.GyroX / GYRO_SENS;
	gy = r.GyroY / GYRO_SENS;
	gz = r.GyroZ / GYRO_SENS;

	if (first)
	{
		/* 第一次读取直接用当前值初始化滤波器，避免从 0 缓慢爬升。 */
		fAx = ax; fAy = ay; fAz = az;
		fGx = gx; fGy = gy; fGz = gz;
		first = 0;
	}

	/*
	 * 一阶低通滤波公式：
	 * 新滤波值 = 旧滤波值 + 0.25 * (本次测量值 - 旧滤波值)
	 * 系数越小越平滑但反应越慢；系数越大越灵敏但抖动越多。
	 */
	fAx += (ax - fAx) * LPF_ALPHA;
	fAy += (ay - fAy) * LPF_ALPHA;
	fAz += (az - fAz) * LPF_ALPHA;
	fGx += (gx - fGx) * LPF_ALPHA;
	fGy += (gy - fGy) * LPF_ALPHA;
	fGz += (gz - fGz) * LPF_ALPHA;

	data->Ax = fAx; data->Ay = fAy; data->Az = fAz;
	data->Gx = fGx; data->Gy = fGy; data->Gz = fGz;
	/*
	 * 该值故意使用未滤波的 ax/ay/az。
	 * 落地撞击可能只持续几十毫秒，低通滤波会显著削弱峰值，导致漏判。
	 */
	data->AccNormRaw = sqrtf(ax * ax + ay * ay + az * az);
}
