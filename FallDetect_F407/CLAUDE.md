# FallDetect_F407 项目说明

## 项目目标

STM32F407ZGT6 老年人跌倒腰带：

- MPU6050 姿态与冲击采集；
- 阈值状态机 + 轻量模型双重判定；
- OLED、本地蜂鸣器和按键；
- ESP8266 + OneNET 遥测、远程消警和按需抓图。

## 当前结构

```text
User/main.c                    启动入口
Board/                         时钟、串口、BSP、引脚配置
Components/                    MPU6050、OLED、MAX30102、OV2640
Communication/ESP8266          AT 与透明传输
Algorithm/                     状态机、窗口特征、模型推理
Services/Cloud/                MQTT、OneJSON、云服务
UI/                            OLED 页面
App/app_runtime.c              业务编排
Common/                        Base64、调试工具
Core/、Drivers/                HAL/CMSIS，禁止手工修改
```

完整的层次边界和开源资料映射见 `ARCHITECTURE.md`。

## 编译

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File build.ps1
```

成功标志：

```text
0 Error(s), 0 Warning(s)
BUILD OK
```

产物：

```text
Objects\FallDetect.axf
Objects\FallDetect.hex
```

## 烧录

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File flash.ps1
```

烧录前确认 ST-Link 已连接、板子已上电，Keil 调试会话未占用调试器。

## 修改约定

1. 不修改 `Drivers/` 和 `Core/Src/stm32f4xx_hal_msp` 以外的厂商 HAL/CMSIS 文件。
2. 引脚只改 `Board/board_config.h`，并同步接线图。
3. 算法参数放 `Algorithm/`，网络参数放 `Services/Cloud/onenet_config.h`。
4. `App/` 负责业务顺序；模块内部细节不要泄漏到 `main.c`。
5. 改完代码先编译，再烧录。
