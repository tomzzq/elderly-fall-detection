/**
 * @file    ml_fall.c
 * @brief   STM32 上运行的轻量跌倒分类模型。
 *
 * 每 50 ms 保存一次合加速度、合角速度和倾角。攒满 100 个样本
 * （约 2 秒）后提取 6 个统计特征，使用 fall_model_data.h 中的
 * 权重计算跌倒概率。模型只输出概率；最终报警还会检查倾角，
 * 防止挥手、快坐等动作仅凭一个高分误报。
 */
#include "ml_fall.h"
#include "fall_model_data.h"

#include <math.h>
#include <string.h>

static float s_accel[ML_WINDOW_SAMPLES];
static float s_gyro[ML_WINDOW_SAMPLES];
static float s_tilt[ML_WINDOW_SAMPLES];
static uint16_t s_index;
static uint8_t s_score;
static uint8_t s_is_fall;
static float s_features[FALL_MODEL_FEATURE_COUNT];

static float ClampF(float value, float minimum, float maximum)
{
	if (value < minimum) { return minimum; }
	if (value > maximum) { return maximum; }
	return value;
}

void ML_Init(void)
{
	memset(s_accel, 0, sizeof(s_accel));
	memset(s_gyro, 0, sizeof(s_gyro));
	memset(s_tilt, 0, sizeof(s_tilt));
	memset(s_features, 0, sizeof(s_features));
	s_index = 0;
	s_score = 0;
	s_is_fall = 0;
}

static void ML_ExtractFeatureWindow(void)
{
	float acc_sum = 0.0f;
	float acc_sum2 = 0.0f;
	float acc_min = 100.0f;
	float acc_max = 0.0f;
	float gyro_max = 0.0f;
	float tilt_sum = 0.0f;

	for (uint16_t i = 0; i < ML_WINDOW_SAMPLES; i++)
	{
		float acc = s_accel[i];
		float gyro = s_gyro[i];
		acc_sum += acc;
		acc_sum2 += acc * acc;
		if (acc < acc_min) { acc_min = acc; }
		if (acc > acc_max) { acc_max = acc; }
		if (gyro > gyro_max) { gyro_max = gyro; }
		tilt_sum += s_tilt[i];
	}

	s_features[0] = acc_sum / ML_WINDOW_SAMPLES;
	s_features[1] = acc_min;
	s_features[2] = acc_max;
	s_features[3] = sqrtf(
		fmaxf(0.0f, acc_sum2 / ML_WINDOW_SAMPLES -
		            s_features[0] * s_features[0]));
	s_features[4] = gyro_max;
	s_features[5] = tilt_sum / ML_WINDOW_SAMPLES;
}

static uint8_t ML_Inference(void)
{
	float logit = FALL_MODEL_BIAS;
	float probability;

	for (uint8_t i = 0; i < FALL_MODEL_FEATURE_COUNT; i++)
	{
		float normalized = (s_features[i] - g_fall_model_mean[i]) /
		                   g_fall_model_scale[i];
		normalized = ClampF(normalized, -4.0f, 4.0f);
		logit += g_fall_model_weight[i] * normalized;
	}

	/* 数值稳定版 logistic。 */
	if (logit >= 0.0f)
	{
		float e = expf(-logit);
		probability = 1.0f / (1.0f + e);
	}
	else
	{
		float e = expf(logit);
		probability = e / (1.0f + e);
	}

	s_score = (uint8_t)(probability * 100.0f + 0.5f);
	s_is_fall = (s_score >= 72U && s_features[5] >= 55.0f) ? 1U : 0U;
	return s_is_fall;
}

uint8_t ML_Update(const MPU6050_Data_t *data, const FallAngle_t *angle)
{
	float gyro;

	if (data == NULL || angle == NULL)
	{
		return 0;
	}
	gyro = sqrtf(data->Gx * data->Gx +
	             data->Gy * data->Gy +
	             data->Gz * data->Gz);

	s_accel[s_index] = data->AccNormRaw;
	s_gyro[s_index] = gyro;
	s_tilt[s_index] = angle->tilt;
	s_index++;

	if (s_index >= ML_WINDOW_SAMPLES)
	{
		s_index = 0;
		ML_ExtractFeatureWindow();
		(void)ML_Inference();
		return 1;
	}
	return 0;
}

uint8_t ML_GetScore(void)
{
	return s_score;
}

uint8_t ML_IsFall(void)
{
	return s_is_fall;
}

void ML_GetFeatures(float features[6])
{
	if (features != NULL)
	{
		memcpy(features, s_features, sizeof(s_features));
	}
}
