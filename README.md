# 老年人跌倒腰带（STM32F407 + OneNET）

基于 STM32F407ZGT6 的老年人跌倒检测腰带：MPU6050 姿态采集、阈值状态机 + 轻量 AI 模型双路判定、OLED 显示、蜂鸣器报警，并通过 ESP8266 + MQTT 上报 OneNET，报警时可抓拍 OV2640 图片上传。

## 功能

- MPU6050 100Hz 采样，±16g / ±2000°/s
- 跌倒判定：失重 → 撞击 → 持续躺倒 2s → 报警
- 2 秒滑动窗口 6 特征 + 逻辑回归模型（权重编译进固件）
- 阈值法与模型并联：模型高分且持续大倾角才强制报警，降低误报
- OLED 显示状态 / AI 分数 / 电量 / 倾角 / 云端连接状态
- KEY1 取消报警，KEY2 切换云端上报
- ESP8266 + MQTT 3.1.1 → OneNET 属性上报与命令下发
- 跌倒后 OV2640 抓拍 JPEG → Base64 → 上报
- 云端断线时本地检测与蜂鸣器仍然工作

## 目录

```
User/           main.c、串口与时钟
App/            主流程、跌倒状态机、AI 模型、Base64
Cloud/          MQTT、OneNET、连接配置
Hardware/       MPU6050、OLED、ESP8266、摄像头、BSP
Core/           HAL 配置与中断
Drivers/        STM32 HAL / CMSIS
```

## 编译与烧录

Keil MDK（ARMCC 5.06）打开 `Project.uvprojx`，或命令行：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\flash.ps1
```

VS Code 用法见 `VSCODE使用说明.md`。

## 使用前配置

编辑 `Cloud/onenet_config.h`：

```c
#define ONENET_WIFI_SSID       "你的WiFi"
#define ONENET_WIFI_PASSWORD   "你的密码"
#define ONENET_PRODUCT_ID      "产品ID"
#define ONENET_DEVICE_NAME     "设备名称"
#define ONENET_TOKEN           "OneNET Token"
```

Token 可用 `tools/onenet_token.py` 生成。

## 接线

见 `接线图_OneNET版.md`。

## 说明

本项目为课程/竞赛原型，跌倒阈值需按实际佩戴位置重新标定，不能作为医疗器械使用。
