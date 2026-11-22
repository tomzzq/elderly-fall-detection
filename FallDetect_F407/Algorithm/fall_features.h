#ifndef __ALGORITHM_FALL_FEATURES_H
#define __ALGORITHM_FALL_FEATURES_H

#include "MPU6050.h"
#include "fall_detect.h"
#include "fall_config.h"

#include <stdint.h>

/*
 * 滑动窗口特征提取器。
 *
 * 该模块只负责缓存采样并产生特征向量；模型实现和业务报警策略均不放在这里。
 */
void FallFeatures_Init(void);

/*
 * 每次读到一组 MPU6050 数据调用一次。
 * 返回 1 表示窗口刚满，features 已包含完整特征；返回 0 表示继续采样。
 */
uint8_t FallFeatures_Push(const MPU6050_Data_t *data,
                          const FallAngle_t *angle,
                          float features[FALL_FEATURE_COUNT]);

#endif
