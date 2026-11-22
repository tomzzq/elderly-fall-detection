#ifndef __COMPONENT_OLED_H
#define __COMPONENT_OLED_H

#include "stm32f4xx_hal.h"

void OLED_Init(void);
void OLED_Clear(void);
void OLED_Refresh(void);

/* Line: 1~4, Column: 1~16（8x16 字体） */
void OLED_ShowChar(uint8_t Line, uint8_t Column, char Char);
void OLED_ShowString(uint8_t Line, uint8_t Column, char *String);
void OLED_ShowNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length);
void OLED_ShowSignedNum(uint8_t Line, uint8_t Column, int32_t Number, uint8_t Length);
void OLED_ShowFloat(uint8_t Line, uint8_t Column, float Value, uint8_t Decimals, uint8_t Length);

#endif
