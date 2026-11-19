#ifndef __FALL_DETECT_H
#define __FALL_DETECT_H

#include "stm32f4xx_hal.h"
#include "MPU6050.h"

typedef enum
{
	FALL_EVT_NONE = 0,   /* 本次采样没有产生新事件 */
	FALL_EVT_FREE_FALL,  /* 检测到并确认了失重 */
	FALL_EVT_IMPACT,     /* 检测到撞击或快速翻转，进入跌倒候选 */
	FALL_EVT_ALARM,      /* 持续躺倒达到时间，确认跌倒并开始报警 */
	FALL_EVT_CLEAR       /* 重新直立或报警超时，解除报警 */
} FallEvent_t;

/* 姿态角 */
typedef struct
{
	float pitch;   /* 俯仰角，单位：度 */
	float roll;    /* 横滚角，单位：度 */
	float tilt;    /* 相对“直立参考方向”的倾角，单位：度（0=直立，90=躺倒） */
} FallAngle_t;

void        FallDetect_Init(void);
/* 主循环每取得一组新的 MPU6050 数据，就调用一次。 */
FallEvent_t FallDetect_Update(const MPU6050_Data_t *d);
/* 返回 1 表示状态机当前处于报警状态，返回 0 表示正常。 */
uint8_t     FallDetect_IsAlarm(void);
/* 取得最近一次计算出的姿态角。 */
const FallAngle_t *FallDetect_GetAngle(void);
/* 模型或云平台命令强制进入/退出报警。 */
void        FallDetect_ForceAlarm(void);
void        FallDetect_ClearAlarm(void);

/*
 * TinyML 模型接入点：
 * 训练完成后，把 .tflite 用 TFLite Micro / Cube.AI 转成 C 数组，
 * 在此函数内推理，返回 1=跌倒, 0=正常, -1=模型未就绪（走阈值法）。
 */
int8_t FallModel_Predict(const float feat[6]);

#endif
