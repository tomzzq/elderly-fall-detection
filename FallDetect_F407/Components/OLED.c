#include "OLED.h"
#include "OLED_Font.h"
#include "board_config.h"
#include <string.h>

#define OLED_ADDRESS   0x78      /* 0x3C << 1，若模块是 0x3D 改成 0x7A */
#define OLED_WIDTH     128
#define OLED_PAGES     8
#define OLED_DELAY_US  2         /* I2C 半周期延时，约 250kHz */

/* OLED 独占 PB5/PB6，独立于 MPU6050/MAX30102 的 PB10/PB11 */
#define SCL_W(x)  HAL_GPIO_WritePin(OLED_GPIO_PORT, OLED_SCL_PIN, (GPIO_PinState)(x))
#define SDA_W(x)  HAL_GPIO_WritePin(OLED_GPIO_PORT, OLED_SDA_PIN, (GPIO_PinState)(x))

/* 显存：8 页 x 128 列，刷新时整页突发写入，速度快很多 */
static uint8_t s_fb[OLED_PAGES][OLED_WIDTH];

static void OLED_DelayUs(uint32_t us)
{
	uint32_t start = DWT->CYCCNT;
	uint32_t cycles = us * (SystemCoreClock / 1000000UL);
	while ((DWT->CYCCNT - start) < cycles)
	{
	}
}

static void OLED_I2C_Init(void)
{
	GPIO_InitTypeDef g = {0};

	OLED_GPIO_CLK_EN();
	g.Pin   = OLED_SCL_PIN | OLED_SDA_PIN;
	g.Mode  = GPIO_MODE_OUTPUT_OD;
	g.Pull  = GPIO_NOPULL;
	g.Speed = GPIO_SPEED_FREQ_HIGH;
	HAL_GPIO_Init(OLED_GPIO_PORT, &g);

	SCL_W(1);
	SDA_W(1);

	CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
	DWT->CYCCNT = 0;
	DWT->CTRL   |= DWT_CTRL_CYCCNTENA_Msk;
}

static void OLED_I2C_Start(void)
{
	SDA_W(1);
	OLED_DelayUs(OLED_DELAY_US);
	SCL_W(1);
	OLED_DelayUs(OLED_DELAY_US);
	SDA_W(0);
	OLED_DelayUs(OLED_DELAY_US);
	SCL_W(0);
	OLED_DelayUs(OLED_DELAY_US);
}

static void OLED_I2C_Stop(void)
{
	SDA_W(0);
	OLED_DelayUs(OLED_DELAY_US);
	SCL_W(1);
	OLED_DelayUs(OLED_DELAY_US);
	SDA_W(1);
	OLED_DelayUs(OLED_DELAY_US);
}

static void OLED_I2C_SendByte(uint8_t byte)
{
	uint8_t i;

	for (i = 0; i < 8; i++)
	{
		SDA_W((byte & 0x80) ? 1 : 0);
		byte <<= 1;
		OLED_DelayUs(OLED_DELAY_US);
		SCL_W(1);
		OLED_DelayUs(OLED_DELAY_US);
		SCL_W(0);
		OLED_DelayUs(OLED_DELAY_US);
	}

	/* 第 9 个时钟，忽略应答 */
	SDA_W(1);
	OLED_DelayUs(OLED_DELAY_US);
	SCL_W(1);
	OLED_DelayUs(OLED_DELAY_US);
	SCL_W(0);
	OLED_DelayUs(OLED_DELAY_US);
}

static void OLED_WriteCmd(uint8_t cmd)
{
	OLED_I2C_Start();
	OLED_I2C_SendByte(OLED_ADDRESS);
	OLED_I2C_SendByte(0x00);        /* 控制字节：命令 */
	OLED_I2C_SendByte(cmd);
	OLED_I2C_Stop();
}

void OLED_Refresh(void)
{
	uint8_t page;
	uint8_t i;

	for (page = 0; page < OLED_PAGES; page++)
	{
		OLED_WriteCmd((uint8_t)(0xB0 | page));
		OLED_WriteCmd(0x00);
		OLED_WriteCmd(0x10);

		OLED_I2C_Start();
		OLED_I2C_SendByte(OLED_ADDRESS);
		OLED_I2C_SendByte(0x40);    /* 控制字节：数据 */
		for (i = 0; i < OLED_WIDTH; i++)
		{
			OLED_I2C_SendByte(s_fb[page][i]);
		}
		OLED_I2C_Stop();
	}
}

void OLED_Clear(void)
{
	memset(s_fb, 0, sizeof(s_fb));
	OLED_Refresh();
}

void OLED_Init(void)
{
	OLED_I2C_Init();
	HAL_Delay(100);

	OLED_WriteCmd(0xAE);         /* 关显示 */
	OLED_WriteCmd(0xD5); OLED_WriteCmd(0x80);
	OLED_WriteCmd(0xA8); OLED_WriteCmd(0x3F);
	OLED_WriteCmd(0xD3); OLED_WriteCmd(0x00);
	OLED_WriteCmd(0x40);
	OLED_WriteCmd(0xA1);
	OLED_WriteCmd(0xC8);
	OLED_WriteCmd(0xDA); OLED_WriteCmd(0x12);
	OLED_WriteCmd(0x81); OLED_WriteCmd(0xCF);
	OLED_WriteCmd(0xD9); OLED_WriteCmd(0xF1);
	OLED_WriteCmd(0xDB); OLED_WriteCmd(0x30);
	OLED_WriteCmd(0xA4);
	OLED_WriteCmd(0xA6);
	OLED_WriteCmd(0x8D); OLED_WriteCmd(0x14);
	OLED_WriteCmd(0xAF);         /* 开显示 */

	OLED_Clear();
}

void OLED_ShowChar(uint8_t Line, uint8_t Column, char Char)
{
	uint8_t i;
	uint8_t page;
	uint8_t x;
	const uint8_t *p;

	if ((Line < 1) || (Line > 4) || (Column < 1) || (Column > 16))
	{
		return;
	}
	if ((Char < ' ') || (Char > '~'))
	{
		Char = ' ';
	}

	page = (uint8_t)((Line - 1) * 2);
	x    = (uint8_t)((Column - 1) * 8);
	p    = OLED_F8x16[Char - ' '];

	for (i = 0; i < 8; i++)
	{
		s_fb[page][x + i]     = p[i];
		s_fb[page + 1][x + i] = p[i + 8];
	}
}

void OLED_ShowString(uint8_t Line, uint8_t Column, char *String)
{
	uint8_t i;

	for (i = 0; String[i] != '\0'; i++)
	{
		if ((uint16_t)(Column + i) > 16)
		{
			break;
		}
		OLED_ShowChar(Line, (uint8_t)(Column + i), String[i]);
	}
}

static uint32_t OLED_Pow(uint32_t X, uint32_t Y)
{
	uint32_t result = 1;
	while (Y--)
	{
		result *= X;
	}
	return result;
}

void OLED_ShowNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length)
{
	uint8_t i;

	for (i = 0; i < Length; i++)
	{
		OLED_ShowChar(Line, (uint8_t)(Column + i),
			(char)(Number / OLED_Pow(10, Length - i - 1) % 10 + '0'));
	}
}

void OLED_ShowSignedNum(uint8_t Line, uint8_t Column, int32_t Number, uint8_t Length)
{
	uint8_t i;
	uint32_t n;

	if (Number >= 0)
	{
		OLED_ShowChar(Line, Column, '+');
		n = (uint32_t)Number;
	}
	else
	{
		OLED_ShowChar(Line, Column, '-');
		n = (uint32_t)(-Number);
	}

	for (i = 0; i < Length; i++)
	{
		OLED_ShowChar(Line, (uint8_t)(Column + i + 1),
			(char)(n / OLED_Pow(10, Length - i - 1) % 10 + '0'));
	}
}

/* 显示浮点数（不依赖 printf 的 %f），不足 Length 位用空格补齐 */
void OLED_ShowFloat(uint8_t Line, uint8_t Column, float Value, uint8_t Decimals, uint8_t Length)
{
	char buf[16];
	char tmp[10];
	uint8_t pos = 0;
	uint8_t t = 0;
	uint8_t i;
	int32_t ip;
	int32_t fp;
	int32_t mult = 1;
	int32_t d;

	if (Length < 2)
	{
		Length = 2;
	}
	if (Length > 15)
	{
		Length = 15;
	}

	if (Value < 0.0f)
	{
		Value = -Value;
		buf[pos++] = '-';
	}

	ip = (int32_t)Value;
	for (i = 0; i < Decimals; i++)
	{
		mult *= 10;
	}
	fp = (int32_t)((Value - (float)ip) * (float)mult + 0.5f);
	if (fp >= mult)
	{
		fp = 0;
		ip++;
	}

	if (ip == 0)
	{
		tmp[t++] = '0';
	}
	while ((ip > 0) && (t < 10))
	{
		tmp[t++] = (char)('0' + (ip % 10));
		ip /= 10;
	}
	while (t > 0)
	{
		if (pos < (uint8_t)(Length - 1))
		{
			buf[pos++] = tmp[--t];
		}
		else
		{
			t--;
		}
	}

	if (Decimals > 0)
	{
		if (pos < (uint8_t)(Length - 1))
		{
			buf[pos++] = '.';
		}
		mult /= 10;
		for (i = 0; i < Decimals; i++)
		{
			d = (fp / mult) % 10;
			if (pos < (uint8_t)(Length - 1))
			{
				buf[pos++] = (char)('0' + d);
			}
			mult /= 10;
		}
	}

	while (pos < Length)
	{
		buf[pos++] = ' ';
	}
	buf[pos] = '\0';

	OLED_ShowString(Line, Column, buf);
}
