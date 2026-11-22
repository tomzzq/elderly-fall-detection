#ifndef __COMPONENT_CAM2640_H
#define __COMPONENT_CAM2640_H

#include "stm32f4xx_hal.h"

#include <stddef.h>

/*
 * 返回值：1=成功，0=失败。
 * CAM2640_CaptureJpeg 成功时通过 length 返回 JPEG 的真实字节数。
 */
uint8_t CAM2640_Init(void);
uint8_t CAM2640_CaptureJpeg(uint8_t *buffer, size_t capacity, size_t *length);
void CAM2640_PowerOff(void);

#endif
