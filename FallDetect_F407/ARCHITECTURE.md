# FallDetect_F407 软件结构

## 1. 分层目标

本次结构参考 `01_STM32_MQTT_hbaiabai` 的“采集、业务、通信分离”思想和
`02_STM32_SisFall_Catamint` 的“特征提取与分类器分离”做法，但保留当前
超循环结构，不引入 FreeRTOS、CAN 或多 MCU 架构，以避免改变已经验证的硬件时序。

```text
main.c
  -> Board_Init()
       -> 时钟、USART1/USART2
       -> BSP、MPU6050、OLED、调试串口
  -> App_Run()
       -> MPU6050 采样
       -> FallDetect_Update()          阈值状态机，安全兜底
       -> FallFeatures_Push()          2 秒滑动窗口/6 个特征
       -> FallModel_Predict()          纯模型推理
       -> Buzzer/按键业务
       -> CloudService                 遥测、重连、抓图、OneNET
       -> AppUI                        OLED 状态显示
```

## 2. 目录职责

| 目录 | 职责 | 禁止事项 |
|---|---|---|
| `User/` | 启动入口 | 不写报警、网络、显示业务 |
| `Board/` | 时钟、UART、板级引脚、BSP | 不写跌倒判定 |
| `Components/` | MPU6050、OLED、MAX30102、摄像头等器件驱动 | 不依赖 `App/` |
| `Communication/` | ESP8266 AT/透明传输驱动 | 不解析 OneNET 业务命令 |
| `Algorithm/` | 状态机、滑窗特征、模型参数和推理 | 不直接操作 GPIO/OLED/网络 |
| `Services/Cloud/` | MQTT、OneJSON、云连接、抓图上传 | 不直接决定本地蜂鸣器状态 |
| `UI/` | OLED 页面映射 | 不修改算法状态 |
| `App/` | 采样节奏、事件顺序、模块编排 | 不直接调用 ESP8266/摄像头底层 |
| `Common/` | Base64、调试输出等通用工具 | 不包含业务状态 |
| `Core/`、`Drivers/` | CMSIS、HAL、中断入口 | 不手工改动厂商代码 |

依赖方向应保持单向：

```text
App/UI -> Services -> Communication
App     -> Algorithm -> Components
Board   -> Components/Common
```

## 3. 算法接口

### 3.1 阈值状态机

`Algorithm/fall_detect.c/.h` 负责：

- 失重、冲击、持续躺倒和恢复直立；
- 本地报警状态；
- 蜂鸣器业务所需的稳定报警结果。

### 3.2 滑动窗口特征

`Algorithm/fall_features.c/.h` 只维护 100 个采样点，并输出 6 维特征：

```text
mean_g, min_g, max_g, std_g, max_gyro, mean_tilt
```

### 3.3 模型推理

`Algorithm/fall_model.c/.h` 只接收特征并返回 `score/is_fall`。
今后替换为 SisFall 训练的 SVM、TFLite Micro 或 Cube.AI 时，保持接口不变即可。

模型参数位于 `Algorithm/fall_model_data.h`。训练脚本会默认覆盖这里：

```powershell
python .\tools\train_fall_model.py .\data\fall.csv
```

### 3.4 配置

- 判定阈值：`Algorithm/fall_config.h`；
- 采样周期和模型报警门限：`Algorithm/fall_config.h`；
- 引脚分配：`Board/board_config.h`；
- OneNET 凭据：`Services/Cloud/onenet_config.h`。

## 4. 开源资料的使用边界

| 开源资料 | 采用内容 | 未直接采用 |
|---|---|---|
| `01_STM32_MQTT_hbaiabai` | 采样/业务/通信分层；事件后再触发云上传 | FreeRTOS、CAN、三 MCU 分布式架构 |
| `02_STM32_SisFall_Catamint` | 特征提取与分类器解耦；滑窗思路 | STM32F1 标准库、DMP、570 支持向量的重型 SVM |
| `03_ESP32_FunMax-Edward` | Web/远程控制的产品化边界思路 | ESP32 Web 服务和蜂窝网络依赖 |
| `04_ESP32_Kartik9250` | jerk、负样本和误报抑制方向 | 直接替换当前状态机阈值 |
| `05_STM32F1_fengzhe-li` | 产品化文档和验证清单思路 | GPS/SMS 外设方案 |

## 5. 扩展规则

1. 新传感器驱动放 `Components/`，业务事件放 `App/`。
2. 新算法先定义输入/输出结构，再在 `Algorithm/` 内实现。
3. 云端协议变化只改 `Services/Cloud/`，不改状态机。
4. 增加任务或 RTOS 前先保持 `App_Run()` 的接口，业务事件通过明确函数传递。
5. 每次结构修改后执行：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
```

成功标准为 `0 Error(s), 0 Warning(s)`。
