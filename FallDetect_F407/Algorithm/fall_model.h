#ifndef __ALGORITHM_FALL_MODEL_H
#define __ALGORITHM_FALL_MODEL_H

#include "fall_config.h"
#include "fall_model_data.h"

#include <stdint.h>

typedef struct
{
	uint8_t score;    /* 0~100 */
	uint8_t is_fall;  /* 1=跌倒 */
} FallModelResult_t;

/*
 * 纯推理接口：不读传感器、不访问 GPIO、不触发报警。
 * 后续替换为 SVM/TFLite Micro/Cube.AI 时，保持该接口不变。
 */
FallModelResult_t FallModel_Predict(
	const float features[FALL_FEATURE_COUNT]);

#endif
