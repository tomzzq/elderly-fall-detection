/** @file MAX30102.c */
#include "MAX30102.h"
#include "MyI2C.h"
#include <math.h>

/* ===================== 寄存器 ===================== */
#define REG_INT_STATUS_1     0x00
#define REG_INT_STATUS_2     0x01
#define REG_INT_ENABLE_1     0x02
#define REG_INT_ENABLE_2     0x03
#define REG_FIFO_WR_PTR      0x04
#define REG_OVF_COUNTER      0x05
#define REG_FIFO_RD_PTR      0x06
#define REG_FIFO_DATA        0x07
#define REG_FIFO_CONFIG      0x08
#define REG_MODE_CONFIG      0x09
#define REG_SPO2_CONFIG      0x0A
#define REG_LED1_PA          0x0C    /* RED */
#define REG_LED2_PA          0x0D    /* IR  */
#define REG_PART_ID          0xFF

/* 4 秒 @ 100Hz */
#define MAX30102_WINDOW      400
#define MAX30102_FS          100.0f

static uint32_t s_red[MAX30102_WINDOW];
static uint32_t s_ir[MAX30102_WINDOW];
static float    s_dev[MAX30102_WINDOW];
static uint16_t s_count = 0;

/* ---------------- 软件 I2C 读写 ---------------- */
static void WriteReg(uint8_t reg, uint8_t val)
{
	MyI2C_Start();
	MyI2C_SendByte(MAX30102_ADDRESS);
	MyI2C_ReceiveAck();
	MyI2C_SendByte(reg);
	MyI2C_ReceiveAck();
	MyI2C_SendByte(val);
	MyI2C_ReceiveAck();
	MyI2C_Stop();
}

static void ReadRegs(uint8_t reg, uint8_t *buf, uint16_t len)
{
	uint16_t i;

	MyI2C_Start();
	MyI2C_SendByte(MAX30102_ADDRESS);
	MyI2C_ReceiveAck();
	MyI2C_SendByte(reg);
	MyI2C_ReceiveAck();

	MyI2C_Start();
	MyI2C_SendByte(MAX30102_ADDRESS | 0x01);
	MyI2C_ReceiveAck();

	for (i = 0; i < len; i++)
	{
		buf[i] = MyI2C_ReceiveByte();
		MyI2C_SendAck(i == (len - 1));
	}
	MyI2C_Stop();
}

uint8_t MAX30102_GetID(void)
{
	uint8_t id = 0;
	ReadRegs(REG_PART_ID, &id, 1);
	return id;
}

uint8_t MAX30102_Init(void)
{
	MyI2C_Init();

	WriteReg(REG_MODE_CONFIG, 0x40);      /* 软复位 */
	HAL_Delay(50);

	WriteReg(REG_INT_ENABLE_1, 0x00);
	WriteReg(REG_INT_ENABLE_2, 0x00);

	/* 清 FIFO 指针 */
	WriteReg(REG_FIFO_WR_PTR, 0x00);
	WriteReg(REG_OVF_COUNTER, 0x00);
	WriteReg(REG_FIFO_RD_PTR, 0x00);

	WriteReg(REG_FIFO_CONFIG, 0x1F);      /* 不平均、允许覆盖、almost full=15 */
	WriteReg(REG_MODE_CONFIG, 0x03);      /* SpO2 模式：RED + IR */
	WriteReg(REG_SPO2_CONFIG, 0x27);      /* 4096nA、100Hz、411us(18bit) */
	WriteReg(REG_LED1_PA,     0x24);      /* RED 约 7.2mA */
	WriteReg(REG_LED2_PA,     0x24);      /* IR  约 7.2mA */

	s_count = 0;

	return (MAX30102_GetID() == 0x15) ? 1 : 0;
}

void MAX30102_Update(void)
{
	uint8_t wr, ovf, rd, n, i;
	uint8_t raw[6 * 32];

	ReadRegs(REG_FIFO_WR_PTR, &wr, 1);
	ReadRegs(REG_OVF_COUNTER, &ovf, 1);
	ReadRegs(REG_FIFO_RD_PTR, &rd, 1);
	(void)ovf;

	n = (uint8_t)((wr - rd + 32) % 32);
	if (n == 0)
	{
		return;
	}

	ReadRegs(REG_FIFO_DATA, raw, (uint16_t)(n * 6));

	for (i = 0; i < n; i++)
	{
		uint32_t red;
		uint32_t ir;

		red = ((uint32_t)raw[i * 6 + 0] << 16) |
		      ((uint32_t)raw[i * 6 + 1] << 8)  |
		      ((uint32_t)raw[i * 6 + 2]);
		ir  = ((uint32_t)raw[i * 6 + 3] << 16) |
		      ((uint32_t)raw[i * 6 + 4] << 8)  |
		      ((uint32_t)raw[i * 6 + 5]);
		red &= 0x03FFFF;
		ir  &= 0x03FFFF;

		if (s_count < MAX30102_WINDOW)
		{
			s_red[s_count] = red;
			s_ir[s_count]  = ir;
			s_count++;
		}
	}
}

uint8_t MAX30102_GetResult(float *hr, float *spo2)
{
	uint16_t i;
	float dc_ir = 0.0f, dc_red = 0.0f;
	float min_ir = 1.0e9f, max_ir = -1.0e9f;
	float min_red = 1.0e9f, max_red = -1.0e9f;
	float maxdev = 0.0f;
	float thr;
	uint16_t last_peak = 0;
	uint16_t peaks = 0;
	uint32_t interval_sum = 0;
	uint8_t have_last = 0;
	float ac_ir, ac_red, r;

	if (s_count < MAX30102_WINDOW)
	{
		return 0;
	}

	for (i = 0; i < s_count; i++)
	{
		float v_ir  = (float)s_ir[i];
		float v_red = (float)s_red[i];

		dc_ir  += v_ir;
		dc_red += v_red;
		if (v_ir  < min_ir)  { min_ir  = v_ir;  }
		if (v_ir  > max_ir)  { max_ir  = v_ir;  }
		if (v_red < min_red) { min_red = v_red; }
		if (v_red > max_red) { max_red = v_red; }
	}
	dc_ir  /= (float)s_count;
	dc_red /= (float)s_count;

	ac_ir  = max_ir  - min_ir;
	ac_red = max_red - min_red;

	/* 手指检测：直流太弱或几乎没有脉动 -> 无效 */
	if ((dc_ir < 30000.0f) || (ac_ir < 200.0f))
	{
		s_count = 0;
		return 0;
	}

	/* 去直流，得到脉动分量 */
	for (i = 0; i < s_count; i++)
	{
		s_dev[i] = fabsf((float)s_ir[i] - dc_ir);
		if (s_dev[i] > maxdev)
		{
			maxdev = s_dev[i];
		}
	}
	thr = maxdev * 0.30f;

	/* 峰值检测：过阈值 + 局部极大 + 300ms 不应期 */
	for (i = 1; i < (uint16_t)(s_count - 1); i++)
	{
		if ((s_dev[i] > thr) &&
		    (s_dev[i] >= s_dev[i - 1]) &&
		    (s_dev[i] >= s_dev[i + 1]))
		{
			if ((!have_last) || ((i - last_peak) > 30))
			{
				if (have_last)
				{
					interval_sum += (i - last_peak);
					peaks++;
				}
				last_peak = i;
				have_last = 1;
			}
		}
	}

	if ((peaks < 2) || (interval_sum == 0))
	{
		s_count = 0;
		return 0;
	}

	/* 心率 = 60 / 平均峰间隔(秒) */
	*hr = 60.0f * MAX30102_FS / ((float)interval_sum / (float)peaks);

	/* 血氧：R = (ACred/DCred) / (ACir/DCir) */
	if (dc_red < 1.0f)
	{
		s_count = 0;
		return 0;
	}
	r = (ac_red / dc_red) / (ac_ir / dc_ir);
	*spo2 = -45.060f * r * r + 30.354f * r + 94.845f;

	if (*spo2 > 100.0f) { *spo2 = 100.0f; }
	if (*spo2 < 70.0f)  { *spo2 = 70.0f;  }

	if ((*hr < 40.0f) || (*hr > 180.0f))
	{
		s_count = 0;
		return 0;
	}

	s_count = 0;
	return 1;
}
