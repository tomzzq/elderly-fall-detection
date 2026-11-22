/**
 * @file    cam2640.c
 * @brief   OV2640 SCCB、DCMI、DMA 和按需上电驱动。
 *
 * 接线定义在 Board/board_config.h。摄像头默认断电，只有跌倒或云端抓拍命令
 * 才通过 AO3401 上电。初始化使用 QVGA 320x240 JPEG 输出。
 */
#include "cam2640.h"
#include "board_config.h"
#include "bsp.h"
#include "ov2640.h"

#include <string.h>

#define CAMERA_ADDRESS 0x60U
#define SCCB_DELAY_US  2U

static DCMI_HandleTypeDef s_dcmi;
static DMA_HandleTypeDef s_dma;
static uint8_t s_ready;

static void CAM_DelayUs(uint32_t us)
{
	uint32_t start = DWT->CYCCNT;
	uint32_t count = us * (HAL_RCC_GetHCLKFreq() / 1000000U);
	while ((DWT->CYCCNT - start) < count)
	{
	}
}

static void CAM_SCL(uint8_t high)
{
	HAL_GPIO_WritePin(CAM_SCCB_GPIO_PORT, CAM_SCL_PIN,
	                  high ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static void CAM_SDA(uint8_t high)
{
	HAL_GPIO_WritePin(CAM_SCCB_GPIO_PORT, CAM_SDA_PIN,
	                  high ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static uint8_t CAM_SDA_Read(void)
{
	return HAL_GPIO_ReadPin(CAM_SCCB_GPIO_PORT, CAM_SDA_PIN) == GPIO_PIN_SET;
}

void CAMERA_IO_Init(void)
{
	GPIO_InitTypeDef gpio = {0};
	CAM_SCCB_CLK_EN();
	gpio.Pin = CAM_SCL_PIN | CAM_SDA_PIN;
	gpio.Mode = GPIO_MODE_OUTPUT_OD;
	gpio.Pull = GPIO_PULLUP;
	gpio.Speed = GPIO_SPEED_FREQ_HIGH;
	HAL_GPIO_Init(CAM_SCCB_GPIO_PORT, &gpio);
	CAM_SCL(1);
	CAM_SDA(1);
}

static void SCCB_Start(void)
{
	CAM_SDA(1);
	CAM_SCL(1);
	CAM_DelayUs(SCCB_DELAY_US);
	CAM_SDA(0);
	CAM_DelayUs(SCCB_DELAY_US);
	CAM_SCL(0);
}

static void SCCB_Stop(void)
{
	CAM_SDA(0);
	CAM_DelayUs(SCCB_DELAY_US);
	CAM_SCL(1);
	CAM_DelayUs(SCCB_DELAY_US);
	CAM_SDA(1);
	CAM_DelayUs(SCCB_DELAY_US);
}

static uint8_t SCCB_WriteByte(uint8_t value)
{
	for (uint8_t i = 0; i < 8U; i++)
	{
		CAM_SDA((value & 0x80U) != 0U);
		value <<= 1;
		CAM_DelayUs(SCCB_DELAY_US);
		CAM_SCL(1);
		CAM_DelayUs(SCCB_DELAY_US);
		CAM_SCL(0);
	}

	CAM_SDA(1);
	CAM_DelayUs(SCCB_DELAY_US);
	CAM_SCL(1);
	CAM_DelayUs(SCCB_DELAY_US);
	uint8_t ack = CAM_SDA_Read();
	CAM_SCL(0);
	return ack; /* 0=ACK */
}

static uint8_t SCCB_ReadByte(uint8_t ack)
{
	uint8_t value = 0;
	CAM_SDA(1);
	for (uint8_t i = 0; i < 8U; i++)
	{
		CAM_DelayUs(SCCB_DELAY_US);
		CAM_SCL(1);
		CAM_DelayUs(SCCB_DELAY_US);
		value = (uint8_t)((value << 1) | CAM_SDA_Read());
		CAM_SCL(0);
	}
	CAM_SDA(ack ? 0U : 1U);
	CAM_DelayUs(SCCB_DELAY_US);
	CAM_SCL(1);
	CAM_DelayUs(SCCB_DELAY_US);
	CAM_SCL(0);
	CAM_SDA(1);
	return value;
}

void CAMERA_IO_Write(uint8_t addr, uint8_t reg, uint8_t value)
{
	(void)addr; /* 模块固定地址，保留 ST 驱动接口签名 */
	SCCB_Start();
	(void)SCCB_WriteByte(CAMERA_ADDRESS);
	(void)SCCB_WriteByte(reg);
	(void)SCCB_WriteByte(value);
	SCCB_Stop();
}

uint8_t CAMERA_IO_Read(uint8_t addr, uint8_t reg)
{
	uint8_t value;
	(void)addr;
	SCCB_Start();
	(void)SCCB_WriteByte(CAMERA_ADDRESS);
	(void)SCCB_WriteByte(reg);
	SCCB_Stop();

	SCCB_Start();
	(void)SCCB_WriteByte(CAMERA_ADDRESS | 0x01U);
	value = SCCB_ReadByte(1U);
	SCCB_Stop();
	return value;
}

void CAMERA_Delay(uint32_t delay)
{
	HAL_Delay(delay);
}

static void CAM_GPIO_Init(void)
{
	GPIO_InitTypeDef gpio = {0};

	__HAL_RCC_DCMI_CLK_ENABLE();
	__HAL_RCC_GPIOA_CLK_ENABLE();
	__HAL_RCC_GPIOB_CLK_ENABLE();
	__HAL_RCC_GPIOC_CLK_ENABLE();
	__HAL_RCC_GPIOD_CLK_ENABLE();
	__HAL_RCC_GPIOE_CLK_ENABLE();

	/* PCLK=PA6, HSYNC=PA4 */
	gpio.Pin = GPIO_PIN_4 | GPIO_PIN_6;
	gpio.Mode = GPIO_MODE_AF_PP;
	gpio.Pull = GPIO_PULLUP;
	gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
	gpio.Alternate = GPIO_AF13_DCMI;
	HAL_GPIO_Init(GPIOA, &gpio);

	/* VSYNC=PB7 */
	gpio.Pin = GPIO_PIN_7;
	HAL_GPIO_Init(GPIOB, &gpio);

	/* D0~D3=PC6~PC9, D4=PC11 */
	gpio.Pin = GPIO_PIN_6 | GPIO_PIN_7 | GPIO_PIN_8 |
	           GPIO_PIN_9 | GPIO_PIN_11;
	HAL_GPIO_Init(GPIOC, &gpio);

	/* D5=PD3 */
	gpio.Pin = GPIO_PIN_3;
	HAL_GPIO_Init(GPIOD, &gpio);

	/* D6=PE5, D7=PE6 */
	gpio.Pin = GPIO_PIN_5 | GPIO_PIN_6;
	HAL_GPIO_Init(GPIOE, &gpio);

	/* XCLK=PA8，OV2640 允许 8 MHz 时钟。 */
	HAL_RCC_MCOConfig(RCC_MCO1, RCC_MCO1SOURCE_HSE, RCC_MCODIV_1);
}

static void CAM_ResetAndPower(void)
{
	GPIO_InitTypeDef gpio = {0};
	CAM_CTRL_CLK_EN();
	gpio.Pin = CAM_RST_PIN | CAM_PWDN_PIN;
	gpio.Mode = GPIO_MODE_OUTPUT_PP;
	gpio.Pull = GPIO_NOPULL;
	gpio.Speed = GPIO_SPEED_FREQ_LOW;
	HAL_GPIO_Init(CAM_RST_GPIO_PORT, &gpio);

	HAL_GPIO_WritePin(CAM_PWDN_GPIO_PORT, CAM_PWDN_PIN, GPIO_PIN_SET);
	HAL_GPIO_WritePin(CAM_RST_GPIO_PORT, CAM_RST_PIN, GPIO_PIN_RESET);
	BSP_CameraPower(0);
	HAL_Delay(20);

	BSP_CameraPower(1);
	HAL_Delay(10);
	HAL_GPIO_WritePin(CAM_PWDN_GPIO_PORT, CAM_PWDN_PIN, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(CAM_RST_GPIO_PORT, CAM_RST_PIN, GPIO_PIN_RESET);
	HAL_Delay(10);
	HAL_GPIO_WritePin(CAM_RST_GPIO_PORT, CAM_RST_PIN, GPIO_PIN_SET);
	HAL_Delay(30);
}

static void CAM_DMA_Init(void)
{
	__HAL_RCC_DMA2_CLK_ENABLE();
	s_dma.Instance = DMA2_Stream1;
	s_dma.Init.Channel = DMA_CHANNEL_1;
	s_dma.Init.Direction = DMA_PERIPH_TO_MEMORY;
	s_dma.Init.PeriphInc = DMA_PINC_DISABLE;
	s_dma.Init.MemInc = DMA_MINC_ENABLE;
	s_dma.Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;
	s_dma.Init.MemDataAlignment = DMA_MDATAALIGN_WORD;
	s_dma.Init.Mode = DMA_NORMAL;
	s_dma.Init.Priority = DMA_PRIORITY_HIGH;
	s_dma.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
	HAL_DMA_Init(&s_dma);
	__HAL_LINKDMA(&s_dcmi, DMA_Handle, s_dma);

	HAL_NVIC_SetPriority(DMA2_Stream1_IRQn, 6, 0);
	HAL_NVIC_EnableIRQ(DMA2_Stream1_IRQn);
	HAL_NVIC_SetPriority(DCMI_IRQn, 6, 0);
	HAL_NVIC_EnableIRQ(DCMI_IRQn);
}

uint8_t CAM2640_Init(void)
{
	CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
	DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

	CAM_ResetAndPower();
	CAM_GPIO_Init();
	CAM_DMA_Init();

	s_dcmi.Instance = DCMI;
	s_dcmi.Init.SynchroMode = DCMI_SYNCHRO_HARDWARE;
	s_dcmi.Init.PCKPolarity = DCMI_PCKPOLARITY_RISING;
	s_dcmi.Init.VSPolarity = DCMI_VSPOLARITY_LOW;
	s_dcmi.Init.HSPolarity = DCMI_HSPOLARITY_LOW;
	s_dcmi.Init.CaptureRate = DCMI_CR_ALL_FRAME;
	s_dcmi.Init.ExtendedDataMode = DCMI_EXTEND_DATA_8B;
	s_dcmi.Init.JPEGMode = DCMI_JPEG_ENABLE;
	if (HAL_DCMI_Init(&s_dcmi) != HAL_OK)
	{
		return 0;
	}

	CAMERA_IO_Init();
	if (ov2640_drv.ReadID(CAMERA_ADDRESS) != OV2640_ID)
	{
		return 0;
	}
	ov2640_drv.Init(CAMERA_ADDRESS, CAMERA_R320x240);

	/* QVGA 初始化序列末尾明确选择 JPEG 输出。 */
	CAMERA_IO_Write(CAMERA_ADDRESS, 0xFF, 0x00);
	CAMERA_IO_Write(CAMERA_ADDRESS, 0xDA, 0x08);
	s_ready = 1;
	return 1;
}

uint8_t CAM2640_CaptureJpeg(uint8_t *buffer, size_t capacity, size_t *length)
{
	uint32_t start;
	uint16_t last_scan = 1U;

	if (!s_ready || buffer == NULL || length == NULL || capacity < 4096U)
	{
		return 0;
	}
	*length = 0;
	memset(buffer, 0, capacity);

	if (HAL_DCMI_Start_DMA(&s_dcmi, DCMI_MODE_CONTINUOUS,
	                       (uint32_t)buffer, (uint32_t)(capacity / 4U)) != HAL_OK)
	{
		return 0;
	}

	start = HAL_GetTick();
	while (HAL_GetTick() - start < 1500U)
	{
		uint16_t limit = (uint16_t)(capacity - 1U);
		for (uint16_t i = last_scan; i < limit; i++)
		{
			if (buffer[i] == 0xFFU && buffer[i + 1U] == 0xD9U)
			{
				*length = (size_t)i + 2U;
				(void)HAL_DCMI_Stop(&s_dcmi);
				return (*length > 2U && buffer[0] == 0xFFU && buffer[1] == 0xD8U);
			}
		}
		last_scan = (uint16_t)(limit > 128U ? limit - 128U : 1U);
		HAL_Delay(2);
	}

	(void)HAL_DCMI_Stop(&s_dcmi);
	return 0;
}

void CAM2640_PowerOff(void)
{
	if (s_ready)
	{
		(void)HAL_DCMI_Stop(&s_dcmi);
	}
	HAL_GPIO_WritePin(CAM_PWDN_GPIO_PORT, CAM_PWDN_PIN, GPIO_PIN_SET);
	HAL_GPIO_WritePin(CAM_RST_GPIO_PORT, CAM_RST_PIN, GPIO_PIN_RESET);
	BSP_CameraPower(0);
	s_ready = 0;
}

void CAM2640_DCMI_IRQHandler(void)
{
	HAL_DCMI_IRQHandler(&s_dcmi);
}

void CAM2640_DMA_IRQHandler(void)
{
	HAL_DMA_IRQHandler(&s_dma);
}
