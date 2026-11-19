#include "fall_detect.h"
#include <math.h>

/*
 * ============================ 跌倒识别流程 ============================
 * 1. MPU6050 每 20ms 提供一次加速度和角速度。
 * 2. 滤波后的加速度只用于计算 pitch、roll、tilt，让姿态显示更稳定。
 * 3. 未滤波的 AccNormRaw 用于失重和撞击判断，避免滤波把冲击峰值削掉。
 * 4. 状态机按“失重 -> 撞击/快速翻转 -> 持续躺倒 -> 报警”识别跌倒。
 * 5. 没有明显失重时，强烈撞击或快速翻转也可以进入跌倒候选状态。
 * 6. 只有持续躺倒 POSTURE_MS 才会报警，短时间弯腰或坐下不会误报。
 *
 * 安装方向很重要：UPRIGHT_X/Y/Z 必须对应模块正常直立时的重力方向。
 * 默认值 (0, 0, 1) 表示模块平放且 Z 轴朝上时，tilt 为 0 度。
 * ====================================================================
 */

#define PI_F            3.14159265f
#define RAD_TO_DEG      (180.0f / PI_F)

/* ===================== 跌倒判定参数 =====================
 * 参考方向：模块“直立/正常佩戴”时的重力方向。
 * 默认 (0,0,1)，即模块平放、Z 轴朝上时为直立、倾角 0°。
 * 若安装方向不同（例如竖着贴在胸口），只需改这三个分量。
 */
#define UPRIGHT_X       0.0f
#define UPRIGHT_Y       0.0f
#define UPRIGHT_Z       1.0f

/* 失重：合加速度 < 0.5g（静止时约 1g，自由下落接近 0） */
#define FREE_FALL_G         0.50f
/* 撞击：合加速度 > 2.5g（落地瞬间通常 3~8g） */
#define IMPACT_G            2.50f
/* 倒下：倾角 > 60° 认为身体已躺倒（常见跌倒判定阈值 60°~70°） */
#define FALL_TILT_DEG       60.0f
/* 恢复：倾角 < 30° 认为重新站立 */
#define UPRIGHT_TILT_DEG    30.0f
/* 快速翻转：合角速度超过 120°/s，配合大倾角用于识别低冲击跌倒 */
#define FALL_GYRO_DPS       120.0f

/* 失重至少持续 40ms 才确认，防止一次数据毛刺触发 */
#define FREE_FALL_CONFIRM_MS 40
/* 失重后 1 秒内既没撞击也没躺倒，就认为只是设备被拿起或短暂悬空 */
#define FREE_FALL_TIMEOUT   1000
/* 失重超过 300ms 且已经大角度倾斜，按缓慢倒下处理 */
#define FREE_FALL_TO_FALL_MS 300
/* 身体持续躺倒 2000ms 才真正报警 */
#define POSTURE_MS          2000
/* 撞击候选后，稳定直立 120ms 才取消，避免单次抖动误取消 */
#define IMPACT_CANCEL_MS    120
/* 撞击候选 5 秒内仍没有形成持续躺倒，就丢弃该候选 */
#define IMPACT_TIMEOUT_MS   5000
/* 报警后重新站直并保持 1500ms，自动解除报警 */
#define UPRIGHT_CLEAR_MS    1500
/* 无人处理时，最长报警 10 秒后自动关闭蜂鸣器 */
#define ALARM_HOLD_MS       10000

typedef enum
{
	ST_IDLE,        /* 正常状态：等待失重、撞击或快速翻转 */
	ST_FREE_FALL,   /* 已检测到失重：等待落地冲击或缓慢倒下 */
	ST_IMPACT,      /* 跌倒候选：观察身体是否持续躺倒 */
	ST_ALARM        /* 已确认跌倒：蜂鸣器报警 */
} State_t;

static State_t     s_state = ST_IDLE;  /* 当前状态机状态 */
static uint32_t    s_t = 0;            /* 进入当前候选状态的时刻 */
static uint32_t    s_alarm_t = 0;      /* 开始报警的时刻 */
static uint32_t    s_upright_t = 0;    /* 开始检测到直立的时刻 */
static uint8_t     s_upright = 0;      /* 1：当前正在连续检测直立 */
static uint32_t    s_posture_t = 0;    /* 开始连续躺倒的时刻 */
static uint8_t     s_posture = 0;      /* 1：当前正在连续检测躺倒 */
static uint8_t     s_freefall_reported = 0; /* 防止同一次失重重复上报 */
static FallAngle_t s_angle = {0, 0, 0};     /* 最近一次姿态角 */

/* 把向量归一化，返回原模长 */
static float Normalize3(float *x, float *y, float *z)
{
	float n = sqrtf((*x) * (*x) + (*y) * (*y) + (*z) * (*z));
	if (n > 0.0001f)
	{
		*x /= n;
		*y /= n;
		*z /= n;
	}
	return n;
}

/* 由加速度计算姿态角（重力方向近似姿态） */
static void CalcAngle(const MPU6050_Data_t *d, FallAngle_t *a)
{
	float ax = d->Ax;
	float ay = d->Ay;
	float az = d->Az;
	float n;
	float c;
	float un;

	n = Normalize3(&ax, &ay, &az);
	if (n < 0.0001f)
	{
		return;   /* 数据无效，保持上一次角度 */
	}

	/* 横滚角：绕 X 轴 */
	a->roll = atan2f(ay, az) * RAD_TO_DEG;

	/* 俯仰角：绕 Y 轴 */
	a->pitch = atan2f(-ax, sqrtf(ay * ay + az * az)) * RAD_TO_DEG;

	/* 倾角：重力方向与“直立参考方向”的夹角 */
	c = ax * UPRIGHT_X + ay * UPRIGHT_Y + az * UPRIGHT_Z;
	un = sqrtf(UPRIGHT_X * UPRIGHT_X + UPRIGHT_Y * UPRIGHT_Y + UPRIGHT_Z * UPRIGHT_Z);
	if (un > 0.0001f)
	{
		c /= un;
	}
	if (c > 1.0f)  { c = 1.0f; }
	if (c < -1.0f) { c = -1.0f; }
	a->tilt = acosf(c) * RAD_TO_DEG;
}

void FallDetect_Init(void)
{
	s_state    = ST_IDLE;
	s_t        = HAL_GetTick();
	s_alarm_t  = s_t;
	s_upright  = 0;
	s_posture  = 0;
	s_freefall_reported = 0;
	s_angle.pitch = 0.0f;
	s_angle.roll  = 0.0f;
	s_angle.tilt  = 0.0f;
}

uint8_t FallDetect_IsAlarm(void)
{
	return (s_state == ST_ALARM) ? 1 : 0;
}

const FallAngle_t *FallDetect_GetAngle(void)
{
	return &s_angle;
}

void FallDetect_ForceAlarm(void)
{
	if (s_state != ST_ALARM)
	{
		s_state = ST_ALARM;
		s_alarm_t = HAL_GetTick();
		s_upright = 0;
		s_posture = 0;
	}
}

void FallDetect_ClearAlarm(void)
{
	s_state = ST_IDLE;
	s_upright = 0;
	s_posture = 0;
	s_freefall_reported = 0;
}

int8_t FallModel_Predict(const float feat[6])
{
	(void)feat;
	return -1;   /* 统一模型入口位于 App/ml_fall.c */
}

FallEvent_t FallDetect_Update(const MPU6050_Data_t *d)
{
	float a;
	float gyro;
	uint32_t now;
	FallEvent_t evt = FALL_EVT_NONE;

	/* 用滤波后的重力分量计算三个姿态角，供显示和躺倒判断使用。 */
	CalcAngle(d, &s_angle);

	/*
	 * a    ：未滤波合加速度。静止约为 1g，失重接近 0g，撞击可达数 g。
	 * gyro ：三轴角速度的合成值，用来识别快速翻转。
	 * now  ：本次处理的系统毫秒时间戳。
	 */
	a    = d->AccNormRaw;
	gyro = sqrtf(d->Gx * d->Gx + d->Gy * d->Gy + d->Gz * d->Gz);
	now  = HAL_GetTick();

	switch (s_state)
	{
	case ST_IDLE:
		/* 正常状态：优先检查是否出现失重。 */
		if (a < FREE_FALL_G)
		{
			s_state = ST_FREE_FALL;
			s_t = now;
			s_freefall_reported = 0;
		}
		/*
		 * 没有明显失重时，强烈撞击或“大倾角 + 快速翻转”也可以进入候选。
		 * 这样能覆盖过滤器或安装方式导致失重阶段不明显的情况。
		 */
		else if ((a > IMPACT_G) ||
		         ((s_angle.tilt > FALL_TILT_DEG) &&
		          (gyro > FALL_GYRO_DPS)))
		{
			s_state = ST_IMPACT;
			s_t = now;
			s_upright = 0;
			s_posture = 0;
			evt = FALL_EVT_IMPACT;
		}
		break;

	case ST_FREE_FALL:
		/* 失重后发生落地冲击，进入跌倒候选。 */
		if (a > IMPACT_G)
		{
			s_state = ST_IMPACT;
			s_t = now;
			s_upright = 0;
			s_posture = 0;
			evt = FALL_EVT_IMPACT;
		}
		/* 没有明显冲击，但失重后很快大角度倾斜，按缓慢倒下处理。 */
		else if ((s_angle.tilt > FALL_TILT_DEG) &&
		         (now - s_t > FREE_FALL_TO_FALL_MS))
		{
			/* 缓慢倒下：没有明显撞击，但姿态已经躺倒 */
			s_state = ST_IMPACT;
			s_t = now;
			s_upright = 0;
			s_posture = 0;
			evt = FALL_EVT_IMPACT;
		}
		/* 失重状态至少保持 40ms，才向主循环报告一次。 */
		else if (!s_freefall_reported &&
		         (now - s_t >= FREE_FALL_CONFIRM_MS))
		{
			s_freefall_reported = 1;
			evt = FALL_EVT_FREE_FALL;
		}
		/* 超时仍未撞击、未倒下，视为拿起设备等普通动作。 */
		else if (now - s_t > FREE_FALL_TIMEOUT)
		{
			s_state = ST_IDLE;
			s_freefall_reported = 0;
		}
		break;

	case ST_IMPACT:
		/*
		 * 跌倒候选：必须持续躺倒 POSTURE_MS。
		 * 计时从第一次 tilt > FALL_TILT_DEG 开始，中途站起会清零。
		 */
		if (s_angle.tilt > FALL_TILT_DEG)
		{
			s_upright = 0;
			if (!s_posture)
			{
				s_posture = 1;
				s_posture_t = now;
			}
			else if (now - s_posture_t >= POSTURE_MS)
			{
				s_state = ST_ALARM;
				s_alarm_t = now;
				s_upright = 0;
				s_posture = 0;
				evt = FALL_EVT_ALARM;
			}
		}
		/* 候选期间已经恢复直立，说明大概率只是坐下或撞到物体。 */
		else if (s_angle.tilt < UPRIGHT_TILT_DEG)
		{
			s_posture = 0;
			if (!s_upright)
			{
				s_upright = 1;
				s_upright_t = now;
			}
			else if (now - s_upright_t >= IMPACT_CANCEL_MS)
			{
				s_state = ST_IDLE;
				s_upright = 0;
			}
		}
		/* 倾倒角度一直处于 30°~60° 的中间区域，超时后放弃候选。 */
		else if (now - s_t >= IMPACT_TIMEOUT_MS)
		{
			s_posture = 0;
			s_state = ST_IDLE;
		}
		break;

	case ST_ALARM:
		/* 报警后重新站直，必须连续保持 1.5 秒才解除，防止晃动误解除。 */
		if (s_angle.tilt < UPRIGHT_TILT_DEG)
		{
			if (!s_upright)
			{
				s_upright = 1;
				s_upright_t = now;
			}
			else if (now - s_upright_t > UPRIGHT_CLEAR_MS)
			{
				s_state = ST_IDLE;
				s_upright = 0;
				s_posture = 0;
				evt = FALL_EVT_CLEAR;
			}
		}
		else
		{
			s_upright = 0;
		}

		/* 无人处理时，最长报警 10 秒；解除后等待下一次跌倒。 */
		if ((s_state == ST_ALARM) && (now - s_alarm_t > ALARM_HOLD_MS))
		{
			s_state = ST_IDLE;
			s_upright = 0;
			s_posture = 0;
			evt = FALL_EVT_CLEAR;
		}
		break;

	default:
		/* 理论上不会进入这里；发生异常时安全回到正常状态。 */
		s_state = ST_IDLE;
		s_upright = 0;
		s_posture = 0;
		s_freefall_reported = 0;
		break;
	}

	return evt;
}
