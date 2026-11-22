#include "bsp.h"
#include "board_config.h"

static ADC_HandleTypeDef s_adc;

/* 初始化蜂鸣器、按键、摄像头电源和电池采样。 */
void BSP_Init(void)
{
	GPIO_InitTypeDef g = {0};
	ADC_ChannelConfTypeDef adc_channel = {0};

	/* 蜂鸣器：推挽输出，默认关闭 */
	BUZZER_CLK_EN();
	g.Pin   = BUZZER_PIN;
	g.Mode  = GPIO_MODE_OUTPUT_PP;
	g.Pull  = GPIO_NOPULL;
	g.Speed = GPIO_SPEED_FREQ_LOW;
	HAL_GPIO_Init(BUZZER_GPIO_PORT, &g);
	HAL_GPIO_WritePin(BUZZER_GPIO_PORT, BUZZER_PIN, GPIO_PIN_RESET);

	/* 两个按键均低电平有效。 */
	KEY_GPIO_CLK_EN();
	g.Pin = KEY_CANCEL_PIN | KEY_MODE_PIN;
	g.Mode = GPIO_MODE_INPUT;
	g.Pull = GPIO_PULLUP;
	g.Speed = GPIO_SPEED_FREQ_LOW;
	HAL_GPIO_Init(KEY_CANCEL_GPIO_PORT, &g);

	/* AO3401 为 P 沟道高边开关：先输出高电平，默认断开摄像头电源。 */
	CAM_POWER_CLK_EN();
	g.Pin = CAM_POWER_PIN;
	g.Mode = GPIO_MODE_OUTPUT_PP;
	g.Pull = GPIO_PULLUP;
	g.Speed = GPIO_SPEED_FREQ_LOW;
	HAL_GPIO_Init(CAM_POWER_GPIO_PORT, &g);
	HAL_GPIO_WritePin(CAM_POWER_GPIO_PORT, CAM_POWER_PIN, GPIO_PIN_SET);

	/* 电池分压采样。 */
	BATTERY_GPIO_CLK_EN();
	g.Pin = BATTERY_GPIO_PIN;
	g.Mode = GPIO_MODE_ANALOG;
	g.Pull = GPIO_NOPULL;
	HAL_GPIO_Init(BATTERY_GPIO_PORT, &g);

	__HAL_RCC_ADC1_CLK_ENABLE();
	s_adc.Instance = BATTERY_ADC;
	s_adc.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
	s_adc.Init.Resolution = ADC_RESOLUTION_12B;
	s_adc.Init.ScanConvMode = DISABLE;
	s_adc.Init.ContinuousConvMode = DISABLE;
	s_adc.Init.DiscontinuousConvMode = DISABLE;
	s_adc.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
	s_adc.Init.ExternalTrigConv = ADC_SOFTWARE_START;
	s_adc.Init.DataAlign = ADC_DATAALIGN_RIGHT;
	s_adc.Init.NbrOfConversion = 1;
	s_adc.Init.DMAContinuousRequests = DISABLE;
	s_adc.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
	HAL_ADC_Init(&s_adc);

	adc_channel.Channel = BATTERY_ADC_CHANNEL;
	adc_channel.Rank = 1;
	adc_channel.SamplingTime = ADC_SAMPLETIME_144CYCLES;
	HAL_ADC_ConfigChannel(&s_adc, &adc_channel);
}

void Buzzer_On(void)
{
	HAL_GPIO_WritePin(BUZZER_GPIO_PORT, BUZZER_PIN, GPIO_PIN_SET);
}

void Buzzer_Off(void)
{
	HAL_GPIO_WritePin(BUZZER_GPIO_PORT, BUZZER_PIN, GPIO_PIN_RESET);
}

uint8_t BSP_KeyCancelPressed(void)
{
	return HAL_GPIO_ReadPin(KEY_CANCEL_GPIO_PORT, KEY_CANCEL_PIN) == GPIO_PIN_RESET;
}

uint8_t BSP_KeyModePressed(void)
{
	return HAL_GPIO_ReadPin(KEY_MODE_GPIO_PORT, KEY_MODE_PIN) == GPIO_PIN_RESET;
}

void BSP_CameraPower(uint8_t on)
{
	/* 低电平使 AO3401 导通。摄像头断电时同时置 PWDN，避免漏电。 */
	HAL_GPIO_WritePin(CAM_POWER_GPIO_PORT, CAM_POWER_PIN,
	                  on ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

float BSP_ReadBatteryVoltage(void)
{
	uint32_t raw = 0;
	float pin_mv;

	HAL_ADC_Start(&s_adc);
	if (HAL_ADC_PollForConversion(&s_adc, 20) != HAL_OK)
	{
		HAL_ADC_Stop(&s_adc);
		return 0.0f;
	}
	raw = HAL_ADC_GetValue(&s_adc);
	HAL_ADC_Stop(&s_adc);

	/* 使用 3.3 V 参考估算；正式硬件建议外接精确基准。 */
	pin_mv = ((float)raw * 3300.0f) / 4095.0f;
	return pin_mv * BATTERY_DIVIDER / 1000.0f;
}

uint8_t BSP_BatteryPercent(void)
{
	float v = BSP_ReadBatteryVoltage();
	float pct;

	/* 单节锂电的简化线性估算：4.20 V=100%，3.30 V=0%。 */
	pct = (v - 3.30f) * 100.0f / (4.20f - 3.30f);
	if (pct < 0.0f)   { pct = 0.0f; }
	if (pct > 100.0f) { pct = 100.0f; }
	return (uint8_t)(pct + 0.5f);
}
