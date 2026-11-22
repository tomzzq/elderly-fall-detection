# 老年人跌倒检测腰带（FallDetect_F407）

> 基于 **STM32F407ZGT6 + MPU6050 + TinyML + OneNET** 的跌倒检测与远程告警系统

[![MCU](https://img.shields.io/badge/MCU-STM32F407ZGT6-blue)](https://www.st.com/)
[![Toolchain](https://img.shields.io/badge/Toolchain-Keil%20MDK%20ARMCC%20V5.06-green)]()
[![Cloud](https://img.shields.io/badge/Cloud-OneNET-orange)]()

---

## 一、项目简介

这是一个面向老年人监护的**腰带式跌倒检测设备**。设备通过 MPU6050 实时采集三轴加速度和角速度，使用「阈值状态机 + TinyML 模型」双重判断是否发生跌倒：

- 本地：蜂鸣器报警、OLED 显示状态
- 远程：ESP8266 连接 OneNET 云平台，上传姿态、报警状态和电量
- 可选：跌倒确认后通过 OV2640 抓拍现场图片并上传

> 本项目用于课程设计 / 竞赛 / 学习，**不是医疗设备**，不能替代专业监护。

---

## 二、功能特性

- MPU6050 以 **100 Hz** 采样，加速度量程 **±16 g**，角速度量程 **±2000 °/s**
- 跌倒检测状态机：**失重 → 撞击 → 持续躺倒** 三阶段确认
- TinyML 模型辅助判断（模型未就绪时自动回退到阈值法）
- 0.96 寸 OLED 实时显示状态、AI 置信度、电量、倾角、云端状态
- 有源蜂鸣器本地报警，按键一键取消
- ESP8266 + OneNET：遥测上报、远程清除报警、远程抓拍
- 电池电压检测（ADC + 100k/100k 分压）
- 预留 MAX30102 心率/血氧驱动（当前硬件未安装，默认不初始化）

---

## 三、硬件清单

| 模块 | 型号 | 数量 | 说明 |
|---|---|---|---|
| 主控 | STM32F407ZGT6 核心板 | 1 | 168 MHz，1 MB Flash |
| 姿态传感器 | MPU6050 | 1 | 三轴加速度 + 三轴陀螺仪 |
| 显示屏 | 0.96" OLED SSD1306 | 1 | 4 针 I2C，地址 0x3C |
| 蜂鸣器 | 有源蜂鸣器 | 1 | 高电平触发 |
| 按键 | 轻触按键 | 2 | KEY1 取消报警，KEY2 云端开关 |
| WiFi | ESP8266-01S | 1（可选） | USART2，连接 OneNET |
| 摄像头 | OV2640 | 1（可选） | DCMI，用于抓拍 |
| 电源 | 3.7 V 锂电池 | 1 | 经 100k/100k 分压接 PA0 |
| 调试器 | ST-Link | 1 | SWD 接口 |

---

## 四、接线说明

> 所有模块**共地**，统一使用 **3.3 V** 供电，不要接 5 V。

### 4.1 MPU6050（软件 I2C，PB10 / PB11）

| MPU6050 | STM32F407 | 说明 |
|---|---|---|
| VCC | 3.3V | 电源 |
| GND | GND | 地 |
| SCL | PB10 | 软件 I2C 时钟 |
| SDA | PB11 | 软件 I2C 数据 |
| AD0 | GND | 地址 0x68（写 0xD0） |
| INT | 不接 | 使用轮询读取 |

### 4.2 OLED SSD1306（独立软件 I2C，PB5 / PB6）

| OLED | STM32F407 | 说明 |
|---|---|---|
| VCC | 3.3V | 电源 |
| GND | GND | 地 |
| SCL | PB5 | 独立 I2C 时钟 |
| SDA | PB6 | 独立 I2C 数据 |

> OLED 单独一条总线，避免和 MPU6050 / MAX30102 抢总线。

### 4.3 蜂鸣器与按键

| 功能 | 引脚 | 说明 |
|---|---|---|
| 蜂鸣器 | PC1 | 高电平响 |
| KEY1（取消报警） | PB0 | 低电平按下，内部上拉 |
| KEY2（云端开关） | PB1 | 低电平按下，内部上拉 |

### 4.4 ESP8266-01S（USART2）

| ESP8266 | STM32F407 | 说明 |
|---|---|---|
| TX | PA3 | ESP 发 → MCU 收 |
| RX | PA2 | MCU 发 → ESP 收 |
| VCC | 3.3V | 建议单独 LDO 供电 |
| GND | GND | 共地 |
| EN / CH_PD | 3.3V | 使能 |

### 4.5 OV2640（DCMI，可选）

| 信号 | 引脚 |
|---|---|
| D0–D3 | PC6 / PC7 / PC8 / PC9 |
| D4–D7 | PC11 / PD3 / PE5 / PE6 |
| PCLK | PA6 |
| HSYNC | PA4 |
| VSYNC | PB7 |
| XCLK | PA8（MCO1） |
| SCCB SCL | PB8 |
| SCCB SDA | PB9 |
| RST | PD4 |
| PWDN | PD5 |
| 电源高边开关 | PB12（低电平上电） |

### 4.6 电池检测

| 信号 | 引脚 | 说明 |
|---|---|---|
| 电池电压 | PA0（ADC1_IN0） | 电池正极经 100k/100k 分压 |

### 4.7 串口调试

| 功能 | 引脚 | 参数 |
|---|---|---|
| 调试串口 USART1 | PA9 = TX，PA10 = RX | 115200-8-N-1 |

---

## 五、系统结构

```mermaid
flowchart LR
    MPU[MPU6050<br/>加速度/陀螺仪] -->|I2C PB10/PB11| MCU[STM32F407ZGT6]
    OLED[OLED SSD1306] ---|I2C PB5/PB6| MCU
    KEY[KEY1 / KEY2] --> MCU
    MCU --> BUZ[蜂鸣器 PC1]
    MCU <-->|USART2 PA2/PA3| ESP[ESP8266-01S]
    ESP --> CLOUD[OneNET 云平台]
    CAM[OV2640] -->|DCMI| MCU
    BAT[电池分压] -->|ADC PA0| MCU
```

---

## 六、跌倒检测算法

### 6.1 状态机

```
IDLE（正常）
  │ 合加速度 < 0.5 g，持续 40 ms
  ▼
FREE_FALL（失重）
  │ 300 ms 内出现撞击 > 2.5 g，或倾角 > 60°
  ▼
IMPACT（撞击/快速翻转）
  │ 倾角 > 60° 持续 2 s
  ▼
ALARM（确认跌倒，蜂鸣器响）
  │ 重新直立（倾角 < 30°）持续 1.5 s，或报警 10 s 超时
  ▼
IDLE（解除报警）
```

### 6.2 关键参数

| 参数 | 数值 | 含义 |
|---|---|---|
| 采样率 | 100 Hz | MPU6050 输出 |
| 失重阈值 | 0.5 g | 合加速度低于此值判为失重 |
| 撞击阈值 | 2.5 g | 合加速度高于此值判为撞击 |
| 跌倒倾角 | 60° | 相对直立方向的倾角 |
| 直立倾角 | 30° | 小于此值视为恢复直立 |
| 失重确认时间 | 40 ms | 防止瞬时噪声误判 |
| 失重→跌倒窗口 | 300 ms | 失重后多久内出现撞击 |
| 报警确认时间 | 2 s | 持续躺倒多久确认跌倒 |
| 报警自动解除 | 10 s | 超时自动清除 |

### 6.3 TinyML 辅助判断

- 模型参数：`FallDetect_F407/Algorithm/fall_model_data.h`
- 特征提取：`FallDetect_F407/Algorithm/fall_features.c`
- 推理代码：`FallDetect_F407/Algorithm/fall_model.c`
- 模型输出跌倒概率；只有“高概率 + 持续大倾角”同时满足时才强制报警
- 阈值状态机始终运行，作为本地报警的安全兜底

---

## 七、软件结构

```
FallDetect_F407/
├─ User/main.c          启动入口
├─ Board/               时钟、串口、BSP、引脚配置
├─ Components/          MPU6050、OLED、MAX30102、OV2640
├─ Communication/       ESP8266 AT 驱动
├─ Algorithm/           状态机、滑窗特征、模型推理
├─ Services/Cloud/      MQTT、OneJSON、云服务
├─ UI/                  OLED 页面
├─ App/                 业务编排
├─ Common/              Base64、调试输出
├─ Core/                HAL 初始化与中断
├─ Drivers/             CMSIS + STM32 HAL
├─ Objects/             编译输出（.axf/.hex，不入库）
└─ Listings/            编译列表（不入库）
```

---

## 八、编译与烧录

### 8.1 环境

- Keil MDK 5，ARMCC **V5.06 update 5**
- ST-Link 驱动 / STM32CubeProgrammer
- 工程文件：`FallDetect_F407/Project.uvprojx`

### 8.2 用 Keil 编译

1. 打开 `Project.uvprojx`
2. 按 `F7` 编译
3. 输出：`Objects/FallDetect.axf`、`Objects/FallDetect.hex`

### 8.3 在 VS Code 中编译 / 烧录 / 调试

| 操作 | 快捷键 |
|---|---|
| 只编译 | `Ctrl+Shift+B` |
| 编译 + 烧录 | `Ctrl+Alt+F` |
| 只烧录 | `Ctrl+Alt+S` |
| 编译 + 烧录 + 调试 | `F5` |

调试配置：`STM32Cube: STM32 Launch STLink GDB Server`（见 `.vscode/launch.json`）

### 8.4 命令行烧录

```bash
STM32_Programmer_CLI.exe -c port=SWD mode=UR \
  -w "FallDetect_F407/Objects/FallDetect.axf" -v -rst
```

---

## 九、使用方法

1. **上电**：OLED 第一行显示 `Status:Normal`
2. **佩戴**：腰带固定在腰部，MPU6050 紧贴身体，减少晃动
3. **正常状态**：倾角较小，蜂鸣器不响
4. **发生跌倒**：
   - 蜂鸣器报警
   - OLED 显示 `Status:FALL!`
   - 若已联网，OneNET 收到报警遥测
5. **取消报警**：按 **KEY1**
6. **云端开关**：按 **KEY2** 打开/关闭上报
7. **查看调试信息**：USART1，115200，8-N-1

### OLED 显示说明

| 行 | 内容 | 示例 |
|---|---|---|
| 第 1 行 | 状态 | `Status:Normal` / `Status:FALL!` |
| 第 2 行 | AI 置信度 + 电量 | `AI: 12% BAT: 87%` |
| 第 3 行 | 倾角 | `Tilt: 8.3 deg` |
| 第 4 行 | 云端状态 | `Cloud:OFF / CONFIG / ONLINE / RETRY` |

---

## 十、OneNET 云平台配置

编辑 `FallDetect_F407/Services/Cloud/onenet_config.h`：

```c
#define ONENET_WIFI_SSID       "你的WiFi名称"
#define ONENET_WIFI_PASSWORD   "你的WiFi密码"
#define ONENET_PRODUCT_ID      "你的产品ID"
#define ONENET_DEVICE_NAME     "你的设备名称"
#define ONENET_TOKEN           "你的设备Token"
```

> ⚠️ 仓库里的默认值是 `CONFIG_...` 占位符，**不要把自己的 WiFi 密码和 Token 提交到 Git**。

---

## 十一、仓库结构

```
elderly-fall-detection/
├─ FallDetect_F407/    固件工程（Keil）
├─ K230_脚本/          K230 视觉相关脚本
├─ .vscode/            编译、烧录、调试配置
├─ .gitignore
└─ README.md
```

---

## 十二、常见问题

| 现象 | 处理 |
|---|---|
| OLED 不亮 | 检查 3.3V、GND、PB5/PB6 接线；确认地址 0x3C |
| MPU6050 读不到 | 检查 PB10/PB11；AD0 接地；串口看 `WHO_AM_I` 是否为 0x68 |
| 烧录失败 | 检查 ST-Link 接线；关闭调试会话后重试 |
| 蜂鸣器一直响 | 按 KEY1 取消；检查倾角是否长期大于 60° |
| 云端一直 RETRY | 检查 WiFi 账号密码、OneNET 配置、ESP8266 供电 |
| 误报较多 | 调整 `Algorithm/fall_config.h` 中的阈值和确认时间 |

---

## 十三、免责声明

本项目仅用于学习、课程设计和竞赛演示，**不是医疗器械**，检测结果不能作为医疗诊断或监护依据。实际使用请遵循相关法规和伦理要求。

---

## 十四、仓库地址

- GitHub：<https://github.com/tomzzq/elderly-fall-detection>
- Gitee：<https://gitee.com/zhang-zhen-qiy/falldetect_f407>
