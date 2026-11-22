#ifndef __BOARD_CONFIG_H
#define __BOARD_CONFIG_H

#include "stm32f4xx_hal.h"

/* ===================== 引脚分配 =====================
 * 一块 STM32F407ZGT6 同时连接传感器、摄像头、ESP8266 和交互模块。
 * 修改接线时只改本文件，并同步修改接线图.md。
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

/* ---- 按键（低电平按下，内部上拉） ---- */
#define KEY_CANCEL_GPIO_PORT GPIOB
#define KEY_CANCEL_PIN       GPIO_PIN_0
#define KEY_MODE_GPIO_PORT   GPIOB
#define KEY_MODE_PIN         GPIO_PIN_1
#define KEY_GPIO_CLK_EN()    __HAL_RCC_GPIOB_CLK_ENABLE()

/* ---- ESP8266-01S：USART2，PA2=TX，PA3=RX ---- */
#define ESP_UART             USART2
#define ESP_UART_IRQn        USART2_IRQn
#define ESP_TX_GPIO_PORT     GPIOA
#define ESP_TX_PIN           GPIO_PIN_2
#define ESP_RX_GPIO_PORT     GPIOA
#define ESP_RX_PIN           GPIO_PIN_3
#define ESP_GPIO_CLK_EN()    __HAL_RCC_GPIOA_CLK_ENABLE()

/* ---- OV2640 摄像头 ----
 * DCMI 数据线：
 *   D0=PC6  D1=PC7  D2=PC8  D3=PC9
 *   D4=PC11 D5=PD3  D6=PE5  D7=PE6
 * 同步：PCLK=PA6，HSYNC=PA4，VSYNC=PB7，XCLK=PA8(MCO1)
 * SCCB：SCL=PB8，SDA=PB9
 * 控制：RST=PD4，PWDN=PD5
 * 摄像头电源高边开关：AO3401 栅极=PB12，低电平上电。
 */
#define CAM_SCCB_GPIO_PORT   GPIOB
#define CAM_SCL_PIN          GPIO_PIN_8
#define CAM_SDA_PIN          GPIO_PIN_9
#define CAM_SCCB_CLK_EN()    __HAL_RCC_GPIOB_CLK_ENABLE()

#define CAM_RST_GPIO_PORT    GPIOD
#define CAM_RST_PIN          GPIO_PIN_4
#define CAM_PWDN_GPIO_PORT   GPIOD
#define CAM_PWDN_PIN         GPIO_PIN_5
#define CAM_CTRL_CLK_EN()    __HAL_RCC_GPIOD_CLK_ENABLE()

#define CAM_POWER_GPIO_PORT  GPIOB
#define CAM_POWER_PIN        GPIO_PIN_12
#define CAM_POWER_CLK_EN()   __HAL_RCC_GPIOB_CLK_ENABLE()

/* ---- 电池检测：PA0=ADC1_IN0，电池正极经 100k/100k 分压 ---- */
#define BATTERY_ADC          ADC1
#define BATTERY_ADC_CHANNEL  ADC_CHANNEL_0
#define BATTERY_GPIO_PORT    GPIOA
#define BATTERY_GPIO_PIN     GPIO_PIN_0
#define BATTERY_GPIO_CLK_EN() __HAL_RCC_GPIOA_CLK_ENABLE()
#define BATTERY_DIVIDER      2.0f

#endif
