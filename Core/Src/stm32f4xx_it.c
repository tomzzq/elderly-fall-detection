#include "stm32f4xx_hal.h"

void ESP8266_UART_IRQHandler(void);
void CAM2640_DCMI_IRQHandler(void);
void CAM2640_DMA_IRQHandler(void);

/**
  * 函    数：SysTick 中断服务函数
  * 作    用：为 HAL 提供 1ms 时基，HAL_Delay / HAL_GetTick 依赖它
  */
void SysTick_Handler(void)
{
	HAL_IncTick();
}

void USART2_IRQHandler(void)
{
	ESP8266_UART_IRQHandler();
}

void DCMI_IRQHandler(void)
{
	CAM2640_DCMI_IRQHandler();
}

void DMA2_Stream1_IRQHandler(void)
{
	CAM2640_DMA_IRQHandler();
}
