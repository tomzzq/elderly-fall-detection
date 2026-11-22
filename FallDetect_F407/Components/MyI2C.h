#ifndef __MYI2C_H
#define __MYI2C_H

#include "stm32f4xx_hal.h"
#include "board_config.h"

void    MyI2C_Init(void);
void    MyI2C_Start(void);
void    MyI2C_Stop(void);
void    MyI2C_SendByte(uint8_t byte);
uint8_t MyI2C_ReceiveByte(void);
void    MyI2C_SendAck(uint8_t ack);   /* ack: 0=应答, 1=非应答 */
uint8_t MyI2C_ReceiveAck(void);       /* 返回: 0=应答, 1=非应答 */

#endif
