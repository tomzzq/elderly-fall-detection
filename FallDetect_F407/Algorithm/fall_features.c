/** @file fall_features.c */
#include "fall_features.h"
#include "fall_config.h"

#include <math.h>
#include <string.h>

static float s_accel[FALL_FEATURE_WINDOW_SAMPLES];
static float s_gyro[FALL_FEATURE_WINDOW_SAMPLES];
static float s_tilt[FALL_FEATURE_WINDOW_SAMPLES];
static uint16_t s_index;

static void FallFeatures_Extract(float features[FALL_FEATURE_COUNT])
{
	float acc_sum = 0.0f;
	float acc_sum2 = 0.0f;
	float acc_min = 100.0f;
	float acc_max = 0.0f;
	float gyro_max = 0.0f;
	float tilt_sum = 0.0f;
	uint16_t i;

	for (i = 0U; i < FALL_FEATURE_WINDOW_SAMPLES; i++)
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

	features[0] = acc_sum / FALL_FEATURE_WINDOW_SAMPLES;
	features[1] = acc_min;
	features[2] = acc_max;
	features[3] = sqrtf(
		fmaxf(0.0f, acc_sum2 / FALL_FEATURE_WINDOW_SAMPLES -
		            features[0] * features[0]));
	features[4] = gyro_max;
	features[5] = tilt_sum / FALL_FEATURE_WINDOW_SAMPLES;
}

void FallFeatures_Init(void)
{
	memset(s_accel, 0, sizeof(s_accel));
	memset(s_gyro, 0, sizeof(s_gyro));
	memset(s_tilt, 0, sizeof(s_tilt));
	s_index = 0U;
}

uint8_t FallFeatures_Push(const MPU6050_Data_t *data,
                          const FallAngle_t *angle,
                          float features[FALL_FEATURE_COUNT])
{
	if (data == NULL || angle == NULL || features == NULL)
	{
		return 0U;
	}

	s_accel[s_index] = data->AccNormRaw;
	s_gyro[s_index] = sqrtf(data->Gx * data->Gx +
	                        data->Gy * data->Gy +
	                        data->Gz * data->Gz);
	s_tilt[s_index] = angle->tilt;
	s_index++;

	if (s_index < FALL_FEATURE_WINDOW_SAMPLES)
	{
		return 0U;
	}

	s_index = 0U;
	FallFeatures_Extract(features);
	return 1U;
}
