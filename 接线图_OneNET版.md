# 老年人跌倒腰带接线图（OneNET 版）

## 1. 系统结构

```text
MPU6050 ──I2C── STM32F407ZGT6 ──USART2── ESP8266-01S ──TCP/MQTT── OneNET
OV2640  ──DCMI──┘       │  │
SSD1306 ─I2C────────────┘  ├─ 有源蜂鸣器
按键、电池、LDO、AO3401 ────┘
```

主控负责：

1. 采集加速度、角速度并运行阈值状态机；
2. 提取 2 秒窗口特征，运行轻量 AI 模型；
3. 跌倒后蜂鸣器报警、OLED 显示；
4. 给摄像头上电、抓取 QVGA JPEG；
5. 通过 ESP8266 把属性和可选图片上报 OneNET；
6. 接收云端“取消报警”和“抓拍”命令。

## 2. ESP8266-01S

| ESP8266 引脚 | 接到 | 说明 |
|---|---|---|
| VCC | 独立 3.3 V，建议 ≥500 mA | 禁止接 5 V |
| GND | GND | 必须共地 |
| EN / CH_PD | 3.3 V | 使能模块 |
| GPIO0 | 3.3 V | 正常启动，不进下载模式 |
| RST | 3.3 V；或经 10 kΩ 上拉 | 可加复位按键 |
| TXD | PA3 / USART2_RX | TX 接 RX |
| RXD | PA2 / USART2_TX | RX 接 TX |

ESP8266 启动瞬间电流会明显增大。电源附近放 100 µF 电解电容和 0.1 µF 陶瓷电容。

## 3. MPU6050

| MPU6050 | STM32F407 |
|---|---|
| VCC | 3.3 V |
| GND | GND |
| SCL | PB10 |
| SDA | PB11 |
| AD0 | GND，地址 0x68 |
| INT | 可不接 |

## 4. OLED SSD1306

| OLED | STM32F407 |
|---|---|
| VCC | 3.3 V |
| GND | GND |
| SCL | PB5 |
| SDA | PB6 |

OLED 使用独立软件 I²C，避免和 MPU6050 抢总线。

## 5. OV2640

### DCMI 并口

| OV2640 | STM32F407 |
|---|---|
| D0 | PC6 |
| D1 | PC7 |
| D2 | PC8 |
| D3 | PC9 |
| D4 | PC11 |
| D5 | PD3 |
| D6 | PE5 |
| D7 | PE6 |
| PCLK | PA6 |
| HSYNC / HREF | PA4 |
| VSYNC | PB7 |
| XCLK | PA8 / MCO1 8 MHz |

### SCCB 配置口

| OV2640 | STM32F407 |
|---|---|
| SCCB_SCL / SIOC | PB8 |
| SCCB_SDA / SIOD | PB9 |
| RESET / RST | PD4 |
| PWDN | PD5 |

### 电源开关

```text
3.3V ── AO3401 Source
              Drain ── OV2640 VCC
STM32 PB12 ── 10kΩ ── AO3401 Gate
                     Gate 再经 10kΩ 上拉到 3.3V
```

- PB12 输出高：AO3401 关闭，摄像头断电；
- PB12 输出低：AO3401 导通，摄像头供电；
- 摄像头 VCC 与 GND 间就近放 0.1 µF，LDO 输出放 100 µF。

摄像头平时断电，只有跌倒报警或云端下发抓拍命令时上电。

## 6. 按键、蜂鸣器、电池采样

| 功能 | STM32F407 | 说明 |
|---|---|---|
| KEY1 取消报警 | PB0 | 低电平按下，内部上拉 |
| KEY2 云端上报开关 | PB1 | 低电平按下，内部上拉 |
| 有源蜂鸣器控制 | PC1 | 高电平响 |
| 电池检测 | PA0 / ADC1_IN0 | 电池经 100 kΩ + 100 kΩ 分压 |

电池分压：

```text
VBAT ──100kΩ──┬── PA0
              │
            100kΩ
              │
             GND
```

只能把分压后的电压接 PA0，不能把 4.2 V 电池直接接 ADC 输入。

## 7. 电源建议

1. 3.7 V 锂电池经 TP4056 充电和保护。
2. 主控与传感器用一路 ME6211-3.3 V。
3. 摄像头用单独 ME6211-3.3 V。
4. ESP8266 最好再单独用一路 ME6211 或至少使用能提供 500 mA 瞬时电流的 3.3 V 电源。
5. 所有 3.3 V 电源和电池 GND 必须共地。
6. ST-Link 只接 SWDIO、SWCLK、GND；不要在目标板已由电池供电时把调试器 3.3 V 反向灌入。

## 8. 编译与烧录

```powershell
cd FallDetect_F407
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\flash.ps1
```

当前工程已通过 Keil ARMCC 5.06 编译：

```text
0 Error(s), 0 Warning(s)
```
