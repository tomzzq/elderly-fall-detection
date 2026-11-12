#include "stm32f4xx_hal.h"

/**
  * 函    数：SysTick 中断服务函数
  * 作    用：为 HAL 提供 1ms 时基，HAL_Delay / HAL_GetTick 依赖它
  */
void SysTick_Handler(void)
{
	HAL_IncTick();
}
