#include "stm32f4xx_hal.h"
#include "bsp_config.h"
#include "bsp.h"
#include "MPU6050.h"
#include "OLED.h"
#include "fall_detect.h"
#include "ml_fall.h"
#include "ESP8266.h"
#include "onenet.h"
#include "cam2640.h"
#include "base64.h"
#include "debug.h"
#include "app_runtime.h"
#include <stdio.h>
#include <string.h>

UART_HandleTypeDef huart1;
UART_HandleTypeDef huart2;

void SystemClock_Config(void);
static void MX_USART1_UART_Init(void);
static void MX_USART2_UART_Init(void);
void Error_Handler(void);

int main(void)
{
	HAL_Init();
	SystemClock_Config();
	MX_USART1_UART_Init();
	MX_USART2_UART_Init();
	BSP_Init();

	/*
	 * MPU6050 配置为 100Hz 输出、±16g 加速度量程和 ±2000°/s 角速度量程。
	 * ±16g 是为了让落地冲击不会被传感器满量程削顶。
	 */
	MPU6050_Init();
	/* 当前硬件清单没有 MAX30102；保留驱动但默认不初始化。 */
	OLED_Init();
	/* 清空跌倒状态机的所有计时变量，从正常状态开始运行。 */
	FallDetect_Init();
	ML_Init();
	Debug_Init(&huart1);

	printf("\r\n===== Fall Detection (IMU, STM32F407ZG) =====\r\n");
	printf("MPU6050 WHO_AM_I = 0x%X\r\n", MPU6050_GetID());
	printf("Threshold: free-fall<0.5g, impact>2.5g, tilt>60deg for 2s\r\n");

	App_Run();

	/* 旧版单传感器主循环保留作迁移对照，不参与当前固件编译。 */
#if 0
	while (1)
	{
		MPU6050_Data_t d;
		FallEvent_t evt;
		const FallAngle_t *ang;

		/*
		 * ReadData 同时产生两组数据：
		 * 1. 滤波后的加速度/角速度，供姿态角和显示使用。
		 * 2. AccNormRaw 未滤波合加速度，供跌倒状态机判断失重和冲击。
		 */
		MPU6050_ReadData(&d);
		/* 状态机返回本次采样产生的事件；没有事件时返回 FALL_EVT_NONE。 */
		evt = FallDetect_Update(&d);
		ang = FallDetect_GetAngle();

		/* 血氧/心率：读 FIFO，攒够 4 秒数据后算一次 */
		MAX30102_Update();
		if (MAX30102_GetResult(&hr, &spo2))
		{
			ppgValid = 1;
			printf("[PPG] HR=");
			Debug_PrintFloat(hr, 1);
			printf(" bpm  SpO2=");
			Debug_PrintFloat(spo2, 1);
			printf(" %%\r\n");
		}

		/* 这些串口信息用于观察状态机当前处于跌倒识别的哪一步。 */
		if (evt == FALL_EVT_FREE_FALL)
		{
			printf("[free fall]\r\n");
		}
		if (evt == FALL_EVT_IMPACT)
		{
			printf("[impact]\r\n");
		}
		if (evt == FALL_EVT_ALARM)
		{
			printf("[ALARM] fall detected! tilt=");
			Debug_PrintFloat(ang->tilt, 1);
			printf(" deg\r\n");
		}
		if (evt == FALL_EVT_CLEAR)
		{
			printf("[CLEAR] alarm reset.\r\n");
		}

		/* 没有按键：蜂鸣器完全由状态机自动控制
		 * 跌倒 -> 自动响；重新站立 1.5s 或报警 10s -> 自动停
		 */
		{
			uint8_t on = FallDetect_IsAlarm();
			if (on != buzzerOn)
			{
				buzzerOn = on;
				if (on)
				{
					Buzzer_On();
				}
				else
				{
					Buzzer_Off();
				}
			}
		}

		/* OLED：每 500ms 刷新一次 */
		if (HAL_GetTick() - lastOled >= 500)
		{
			lastOled = HAL_GetTick();

			if (FallDetect_IsAlarm())
			{
				OLED_ShowString(1, 1, "Status:FALL!  ");
			}
			else
			{
				OLED_ShowString(1, 1, "Status:Normal ");
			}

			OLED_ShowString(2, 1, "HR:");
			if (ppgValid)
			{
				OLED_ShowFloat(2, 4, hr, 1, 6);
				OLED_ShowString(2, 10, "bpm ");
			}
			else
			{
				OLED_ShowString(2, 4, "--      ");
			}

			OLED_ShowString(3, 1, "SpO2:");
			if (ppgValid)
			{
				OLED_ShowFloat(3, 6, spo2, 1, 5);
				OLED_ShowString(3, 11, "%   ");
			}
			else
			{
				OLED_ShowString(3, 6, "--     ");
			}

			OLED_ShowString(4, 1, "Tilt:");
			OLED_ShowFloat(4, 6, ang->tilt, 1, 5);
			OLED_ShowString(4, 11, "deg  ");

			OLED_Refresh();
		}

		if (HAL_GetTick() - lastPrint >= 500)
		{
			lastPrint = HAL_GetTick();
			printf("A=(");
			Debug_PrintFloat(d.Ax, 2); printf(",");
			Debug_PrintFloat(d.Ay, 2); printf(",");
			Debug_PrintFloat(d.Az, 2); printf(") g  tilt=");
			Debug_PrintFloat(ang->tilt, 1);  printf(" P=");
			Debug_PrintFloat(ang->pitch, 1); printf(" R=");
			Debug_PrintFloat(ang->roll, 1);  printf(" deg\r\n");
		}

		/*
		 * 约 50Hz 采样。MPU6050 内部输出为 100Hz，
		 * 这里每 20ms 读取一次最新数据，兼顾识别实时性和 I2C 负载。
		 */
		HAL_Delay(20);
	}
#endif
}

/**
  * 函    数：系统时钟配置
  * 作    用：HSE 8MHz -> PLL -> 168MHz（AHB=168M, APB1=42M, APB2=84M）
  */
void SystemClock_Config(void)
{
	RCC_OscInitTypeDef osc = {0};
	RCC_ClkInitTypeDef clk = {0};

	__HAL_RCC_PWR_CLK_ENABLE();
	__HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

	osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
	osc.HSEState = RCC_HSE_ON;
	osc.PLL.PLLState = RCC_PLL_ON;
	osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
	osc.PLL.PLLM = 8;
	osc.PLL.PLLN = 336;
	osc.PLL.PLLP = RCC_PLLP_DIV2;
	osc.PLL.PLLQ = 7;
	if (HAL_RCC_OscConfig(&osc) != HAL_OK)
	{
		Error_Handler();
	}

	clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
	                RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
	clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
	clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
	clk.APB1CLKDivider = RCC_HCLK_DIV4;   /* 42MHz */
	clk.APB2CLKDivider = RCC_HCLK_DIV2;   /* 84MHz */
	if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_5) != HAL_OK)
	{
		Error_Handler();
	}
}

/**
  * 函    数：USART1 初始化（PA9=TX, PA10=RX, 115200-8-N-1）
  */
static void MX_USART1_UART_Init(void)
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
	huart1.Init.BaudRate = 115200;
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

/**
  * @brief ESP8266 串口：PA2=TX, PA3=RX, 115200-8-N-1
  */
static void MX_USART2_UART_Init(void)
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
	huart2.Init.BaudRate = 115200;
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
	HAL_NVIC_SetPriority(ESP_UART_IRQn, 6, 0);
	HAL_NVIC_EnableIRQ(ESP_UART_IRQn);
}

void Error_Handler(void)
{
	__disable_irq();
	while (1)
	{
	}
}
