/** @file MyI2C.c */
#include "MyI2C.h"

#define I2C_DELAY   2   /* 半周期延时(us)，约 250kHz 时钟 */

#define SCL_W(x)  HAL_GPIO_WritePin(I2C_GPIO_PORT, I2C_SCL_PIN, (GPIO_PinState)(x))
#define SDA_W(x)  HAL_GPIO_WritePin(I2C_GPIO_PORT, I2C_SDA_PIN, (GPIO_PinState)(x))
#define SDA_R()   HAL_GPIO_ReadPin(I2C_GPIO_PORT, I2C_SDA_PIN)

/* 使用 DWT 周期计数器做微秒级延时（不占用 SysTick） */
static void I2C_DelayUs(uint32_t us)
{
	uint32_t start = DWT->CYCCNT;
	uint32_t cycles = us * (SystemCoreClock / 1000000UL);
	while ((DWT->CYCCNT - start) < cycles)
	{
	}
}

void MyI2C_Init(void)
{
	GPIO_InitTypeDef gpio = {0};

	I2C_GPIO_CLK_EN();

	/* SCL/SDA 配置为开漏输出，靠 MPU6050 模块板载 4.7k 上拉 */
	gpio.Pin   = I2C_SCL_PIN | I2C_SDA_PIN;
	gpio.Mode  = GPIO_MODE_OUTPUT_OD;
	gpio.Pull  = GPIO_NOPULL;
	gpio.Speed = GPIO_SPEED_FREQ_HIGH;
	HAL_GPIO_Init(I2C_GPIO_PORT, &gpio);

	SCL_W(1);
	SDA_W(1);

	/* 使能 DWT 计数器用于延时 */
	CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
	DWT->CYCCNT = 0;
	DWT->CTRL   |= DWT_CTRL_CYCCNTENA_Msk;
}

void MyI2C_Start(void)
{
	SDA_W(1);
	I2C_DelayUs(I2C_DELAY);
	SCL_W(1);
	I2C_DelayUs(I2C_DELAY);
	SDA_W(0);
	I2C_DelayUs(I2C_DELAY);
	SCL_W(0);
	I2C_DelayUs(I2C_DELAY);
}

void MyI2C_Stop(void)
{
	SDA_W(0);
	I2C_DelayUs(I2C_DELAY);
	SCL_W(1);
	I2C_DelayUs(I2C_DELAY);
	SDA_W(1);
	I2C_DelayUs(I2C_DELAY);
}

void MyI2C_SendByte(uint8_t byte)
{
	uint8_t i;

	for (i = 0; i < 8; i++)
	{
		SDA_W((byte & 0x80) ? 1 : 0);
		byte <<= 1;
		I2C_DelayUs(I2C_DELAY);
		SCL_W(1);
		I2C_DelayUs(I2C_DELAY);
		SCL_W(0);
		I2C_DelayUs(I2C_DELAY);
	}
	SDA_W(1);                /* 释放 SDA */
	I2C_DelayUs(I2C_DELAY);
}

uint8_t MyI2C_ReceiveByte(void)
{
	uint8_t i, byte = 0;

	SDA_W(1);                /* 释放 SDA */
	for (i = 0; i < 8; i++)
	{
		SCL_W(1);
		I2C_DelayUs(I2C_DELAY);
		byte <<= 1;
		if (SDA_R())
		{
			byte |= 0x01;
		}
		SCL_W(0);
		I2C_DelayUs(I2C_DELAY);
	}
	return byte;
}

void MyI2C_SendAck(uint8_t ack)
{
	SDA_W(ack ? 1 : 0);
	I2C_DelayUs(I2C_DELAY);
	SCL_W(1);
	I2C_DelayUs(I2C_DELAY);
	SCL_W(0);
	I2C_DelayUs(I2C_DELAY);
	SDA_W(1);
	I2C_DelayUs(I2C_DELAY);
}

uint8_t MyI2C_ReceiveAck(void)
{
	uint8_t ack;

	SDA_W(1);
	I2C_DelayUs(I2C_DELAY);
	SCL_W(1);
	I2C_DelayUs(I2C_DELAY);
	ack = SDA_R();           /* 0=应答, 1=非应答 */
	SCL_W(0);
	I2C_DelayUs(I2C_DELAY);
	return ack;
}
