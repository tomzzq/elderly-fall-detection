#ifndef __COMMON_DEBUG_H
#define __COMMON_DEBUG_H

#include "stm32f4xx_hal.h"

void Debug_Init(UART_HandleTypeDef *huart);
void Debug_PrintFloat(float v, int decimals);   /* 打印浮点数（不依赖 %f） */

#endif
