#ifndef __ALGORITHM_FALL_CONFIG_H
#define __ALGORITHM_FALL_CONFIG_H

/*
 * 算法参数集中配置。
 *
 * 本文件只描述姿态方向、判定阈值和采样节奏，不包含任何 STM32 外设定义。
 * 更换佩戴方向或使用 SisFall/RH IMU 数据重新标定时，优先修改这里。
 */

#define FALL_SAMPLE_PERIOD_MS       20U
#define FALL_FEATURE_WINDOW_SAMPLES 100U  /* 50 Hz x 2 s */
#define FALL_FEATURE_COUNT           6U

/* 模块正常直立时，重力在三轴上的方向。 */
#define UPRIGHT_X                   0.0f
#define UPRIGHT_Y                   0.0f
#define UPRIGHT_Z                   1.0f

/* 阈值状态机参数。 */
#define FREE_FALL_G                 0.50f
#define IMPACT_G                    2.50f
#define FALL_TILT_DEG               60.0f
#define UPRIGHT_TILT_DEG            30.0f
#define FALL_GYRO_DPS               120.0f

#define FREE_FALL_CONFIRM_MS        40U
#define FREE_FALL_TIMEOUT           1000U
#define FREE_FALL_TO_FALL_MS        300U
#define POSTURE_MS                  2000U
#define IMPACT_CANCEL_MS            120U
#define IMPACT_TIMEOUT_MS           5000U
#define UPRIGHT_CLEAR_MS            1500U
#define ALARM_HOLD_MS               10000U

/* 模型只有在“高概率 + 持续大倾角”同时满足时才可强制报警。 */
#define FALL_MODEL_ALARM_SCORE      72U
#define FALL_MODEL_MIN_TILT_DEG     55.0f

#endif
