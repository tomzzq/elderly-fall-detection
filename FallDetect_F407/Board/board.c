/** @file board.c */
#include "board.h"
#include "board_config.h"
#include "bsp.h"
#include "MPU6050.h"
#include "OLED.h"
#include "debug.h"

#include <stdio.h>

UART_HandleTypeDef huart1;
UART_HandleTypeDef huart2;

void Error_Handler(void);

static void Board_SystemClockConfig(void)
{
	RCC_OscInitTypeDef osc = {0};
	RCC_ClkInitTypeDef clk = {0};

	__HAL_RCC_PWR_CLK_ENABLE();
	__HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

	osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
	osc.HSEState = RCC_HSE_ON;
	osc.PLL.PLLState = RCC_PLL_ON;
	osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
	osc.PLL.PLLM = 8U;
	osc.PLL.PLLN = 336U;
	osc.PLL.PLLP = RCC_PLLP_DIV2;
	osc.PLL.PLLQ = 7U;
	if (HAL_RCC_OscConfig(&osc) != HAL_OK)
	{
		Error_Handler();
	}

	clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
	                RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
	clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
	clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
	clk.APB1CLKDivider = RCC_HCLK_DIV4;
	clk.APB2CLKDivider = RCC_HCLK_DIV2;
	if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_5) != HAL_OK)
	{
		Error_Handler();
	}
}

static void Board_USART1Init(void)
{
	GPIO_InitTypeDef gpio = {0};

	__HAL_RCC_USART1_CLK_ENABLE();
	__HAL_RCC_GPIOA_CLK_ENABLE();

	gpio.Pin = GPIO_PIN_9 | GPIO_PIN_10;
	gpio.Mode = GPIO_MODE_AF_PP;
	gpio.Pull = GPIO_NOPULL;
	gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
	gpio.Alternate = GPIO_AF7_USART1;
	HAL_GPIO_Init(GPIOA, &gpio);

	huart1.Instance = USART1;
	huart1.Init.BaudRate = 115200U;
	huart1.Init.WordLength = UART_WORDLENGTH_8B;
	huart1.Init.StopBits = UART_STOPBITS_1;
	huart1.Init.Parity = UART_PARITY_NONE;
	huart1.Init.Mode = UART_MODE_TX_RX;
	huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
	huart1.Init.OverSampling = UART_OVERSAMPLING_16;
	if (HAL_UART_Init(&huart1) != HAL_OK)
	{
		Error_Handler();
	}
}

static void Board_USART2Init(void)
{
	GPIO_InitTypeDef gpio = {0};

	__HAL_RCC_USART2_CLK_ENABLE();
	ESP_GPIO_CLK_EN();

	gpio.Pin = ESP_TX_PIN | ESP_RX_PIN;
	gpio.Mode = GPIO_MODE_AF_PP;
	gpio.Pull = GPIO_PULLUP;
	gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
	gpio.Alternate = GPIO_AF7_USART2;
	HAL_GPIO_Init(ESP_TX_GPIO_PORT, &gpio);

	huart2.Instance = ESP_UART;
	huart2.Init.BaudRate = 115200U;
	huart2.Init.WordLength = UART_WORDLENGTH_8B;
	huart2.Init.StopBits = UART_STOPBITS_1;
	huart2.Init.Parity = UART_PARITY_NONE;
	huart2.Init.Mode = UART_MODE_TX_RX;
	huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
	huart2.Init.OverSampling = UART_OVERSAMPLING_16;
	if (HAL_UART_Init(&huart2) != HAL_OK)
	{
		Error_Handler();
	}

	HAL_NVIC_SetPriority(ESP_UART_IRQn, 6U, 0U);
	HAL_NVIC_EnableIRQ(ESP_UART_IRQn);
}

void Board_Init(void)
{
	Board_SystemClockConfig();
	Board_USART1Init();
	Board_USART2Init();
	BSP_Init();

	/* 100 Hz 输出；±16g / ±2000dps 保留落地冲击峰值。 */
	MPU6050_Init();
	OLED_Init();
	Debug_Init(&huart1);
}

UART_HandleTypeDef *Board_GetEspUart(void)
{
	return &huart2;
}

void Error_Handler(void)
{
	__disable_irq();
	while (1)
	{
	}
}
