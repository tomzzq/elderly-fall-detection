#ifndef __ML_FALL_H
#define __ML_FALL_H

#include "MPU6050.h"
#include "fall_detect.h"

#include <stdint.h>

#define ML_WINDOW_SAMPLES 100U  /* 50 Hz × 2 s */

/*
 * 主循环频率约 50 Hz，每次 MPU6050 采样调用一次 ML_Update。
 * 返回 1 表示本窗口刚完成一次推理，此时读取 ML_GetScore/ML_IsFall。
 */
void ML_Init(void);
uint8_t ML_Update(const MPU6050_Data_t *data, const FallAngle_t *angle);
uint8_t ML_GetScore(void);
uint8_t ML_IsFall(void);
void ML_GetFeatures(float features[6]);

#endif
