#ifndef __BSP_CONFIG_H
#define __BSP_CONFIG_H

#include "stm32f4xx_hal.h"

/* ===================== 引脚分配 =====================
 * 本项目已取消按键，报警由状态机自动触发/自动解除。
 * ==================================================== */

/* ---- 软件 I2C 总线（PB10=SCL, PB11=SDA）----
 * MPU6050     : 0x68 (AD0 接 GND，写地址 0xD0)
 * 以后可并联的模块（同一组 SCL/SDA，靠地址区分，不用额外引脚）：
 *   MAX30102   血氧/心率 : 0x57
 *   MLX90614   红外测温   : 0x5A (部分模块 0x5A/0x5B)
 * 注意：OLED 单独走 PB8/PB9（见下面），不在这条总线上。
 * 这样新增模块只多占“电源和地”，不占 MCU 引脚。
 */
#define I2C_GPIO_PORT        GPIOB
#define I2C_SCL_PIN          GPIO_PIN_10
#define I2C_SDA_PIN          GPIO_PIN_11
#define I2C_GPIO_CLK_EN()    __HAL_RCC_GPIOB_CLK_ENABLE()

/* ---- OLED 独立软件 I2C（PB5=SCL, PB6=SDA）----
 * 4 针 OLED，SSD1306，地址 0x3C（写 0x78）。
 * 单独一条总线，避免和 MPU6050/MAX30102 抢总线。
 */
#define OLED_GPIO_PORT       GPIOB
#define OLED_SCL_PIN         GPIO_PIN_5
#define OLED_SDA_PIN         GPIO_PIN_6
#define OLED_GPIO_CLK_EN()   __HAL_RCC_GPIOB_CLK_ENABLE()

/* ---- 有源蜂鸣器（高电平触发） ---- */
#define BUZZER_GPIO_PORT     GPIOC
#define BUZZER_PIN           GPIO_PIN_1
#define BUZZER_CLK_EN()      __HAL_RCC_GPIOC_CLK_ENABLE()

#endif
