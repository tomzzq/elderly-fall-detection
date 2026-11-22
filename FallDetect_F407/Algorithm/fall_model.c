/** @file fall_model.c */
#include "fall_model.h"
#include "fall_config.h"

#include <math.h>
#include <stddef.h>

static float FallModel_Clamp(float value, float minimum, float maximum)
{
	if (value < minimum) { return minimum; }
	if (value > maximum) { return maximum; }
	return value;
}

FallModelResult_t FallModel_Predict(
	const float features[FALL_FEATURE_COUNT])
{
	FallModelResult_t result = {0U, 0U};
	float logit = FALL_MODEL_BIAS;
	float probability;
	uint8_t i;

	if (features == NULL)
	{
		return result;
	}

	for (i = 0U; i < FALL_FEATURE_COUNT; i++)
	{
		float normalized = (features[i] - g_fall_model_mean[i]) /
		                   g_fall_model_scale[i];
		normalized = FallModel_Clamp(normalized, -4.0f, 4.0f);
		logit += g_fall_model_weight[i] * normalized;
	}

	/* 数值稳定的 logistic 实现。 */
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

	result.score = (uint8_t)(probability * 100.0f + 0.5f);
	result.is_fall =
		(result.score >= FALL_MODEL_ALARM_SCORE &&
		 features[5] >= FALL_MODEL_MIN_TILT_DEG) ? 1U : 0U;
	return result;
}
