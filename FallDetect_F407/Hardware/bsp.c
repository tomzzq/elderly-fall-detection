#include "bsp.h"
#include "bsp_config.h"

/* 初始化外设：目前只有蜂鸣器（按键已取消） */
void BSP_Init(void)
{
	GPIO_InitTypeDef g = {0};

	/* 蜂鸣器：推挽输出，默认关闭 */
	BUZZER_CLK_EN();
	g.Pin   = BUZZER_PIN;
	g.Mode  = GPIO_MODE_OUTPUT_PP;
	g.Pull  = GPIO_NOPULL;
	g.Speed = GPIO_SPEED_FREQ_LOW;
	HAL_GPIO_Init(BUZZER_GPIO_PORT, &g);
	HAL_GPIO_WritePin(BUZZER_GPIO_PORT, BUZZER_PIN, GPIO_PIN_RESET);
}

void Buzzer_On(void)
{
	HAL_GPIO_WritePin(BUZZER_GPIO_PORT, BUZZER_PIN, GPIO_PIN_SET);
}

void Buzzer_Off(void)
{
	HAL_GPIO_WritePin(BUZZER_GPIO_PORT, BUZZER_PIN, GPIO_PIN_RESET);
}
