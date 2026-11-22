#ifndef __COMPONENT_MAX30102_H
#define __COMPONENT_MAX30102_H

#include "stm32f4xx_hal.h"

/* 7 位地址 0x57，写地址 0xAE */
#define MAX30102_ADDRESS     0xAE

/*
 * 初始化（内部会初始化软件 I2C，可与 MPU6050 共用 PB10/PB11）
 * 返回：1=找到传感器，0=未找到
 */
uint8_t MAX30102_Init(void);

/* 读 PART_ID，正常为 0x15 */
uint8_t MAX30102_GetID(void);

/* 读 FIFO 并存入内部窗口，主循环里反复调用即可 */
void    MAX30102_Update(void);

/*
 * 计算心率/血氧。内部攒够 4 秒数据才出结果。
 * 返回：1=本次有有效结果，0=数据不足/无手指
 * hr 单位 bpm，spo2 单位 %
 */
uint8_t MAX30102_GetResult(float *hr, float *spo2);

#endif
