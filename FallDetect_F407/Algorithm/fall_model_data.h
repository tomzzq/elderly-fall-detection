#ifndef __ALGORITHM_FALL_MODEL_DATA_H
#define __ALGORITHM_FALL_MODEL_DATA_H

/*
 * 基线 TinyML 参数。
 *
 * 这不是用真实老人跌倒数据训练出的最终模型，而是可直接运行的初始模型；
 * 采集自己的数据后执行 tools/train_fall_model.py，会覆盖本文件。
 *
 * 特征顺序：
 *   0 平均合加速度(g)
 *   1 最小合加速度(g)
 *   2 最大合加速度(g)
 *   3 合加速度标准差(g)
 *   4 最大合角速度(deg/s)
 *   5 平均倾角(deg)
 */

#define FALL_MODEL_FEATURE_COUNT 6
#define FALL_MODEL_VERSION "baseline-1"

static const float g_fall_model_mean[FALL_MODEL_FEATURE_COUNT] =
{
	0.98f, 0.55f, 2.20f, 0.24f, 115.0f, 42.0f
};

static const float g_fall_model_scale[FALL_MODEL_FEATURE_COUNT] =
{
	0.30f, 0.35f, 1.30f, 0.20f, 150.0f, 28.0f
};

/* 逻辑回归权重，输出越大越像跌倒。 */
static const float g_fall_model_weight[FALL_MODEL_FEATURE_COUNT] =
{
	-1.00f, /* 窗口平均加速度低，失重可能性高 */
	-1.60f, /* 出现很小合加速度，说明有自由落体 */
	 1.10f, /* 出现大冲击 */
	 0.70f, /* 动态变化大 */
	 1.10f, /* 快速翻转 */
	 2.20f  /* 持续大倾角最关键 */
};

#define FALL_MODEL_BIAS (-2.10f)

#endif
