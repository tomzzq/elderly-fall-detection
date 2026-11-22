#ifndef __BOARD_BOARD_H
#define __BOARD_BOARD_H

#include "stm32f4xx_hal.h"

void Board_Init(void);
UART_HandleTypeDef *Board_GetEspUart(void);

#endif
