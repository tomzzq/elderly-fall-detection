# FallDetect_F407 项目说明（给 Claude Code）

## 项目是什么
STM32F407ZG 跌倒检测系统：MPU6050 姿态/跌倒判定 + MAX30102 心率血氧 + SSD1306 OLED 显示，Keil MDK 工程。

- Keil 工程：`Project.uvprojx`（ARMCC V5.06，已开启 MicroLib）
- 源码目录：
  - `User/main.c`
  - `App/fall_detect.c/.h`、`App/debug.c/.h`
  - `Hardware/bsp.c/.h`、`MyI2C.c/.h`、`MPU6050.c/.h`、`MAX30102.c/.h`、`OLED.c/.h`、`OLED_Font.h`
- 引脚定义集中在 `bsp_config.h`
- 接线说明：`接线图.md`
- VS Code 用法：`VSCODE使用说明.md`

## 编译（本机工具链，不要用 cmake/make）
优先执行：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File build.ps1
```

等价底层命令：

```powershell
E:\Keil_v5\UV4\UV4.exe -b "Project.uvprojx" -j0 -o build_output.log
```

- 成功标志：`build_output.log` 里出现 `0 Error(s)`
- 产物：`Objects\FallDetect.axf`、`Objects\FallDetect.hex`

## 烧录
优先执行：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File flash.ps1
```

底层命令：

```powershell
E:\ST\STM32CubeCLT_1.20.0\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe -c port=SWD freq=4000 -w Objects\FallDetect.hex -v -rst
```

前提：ST-Link 已连接、板子上电、Keil 没有处于调试状态（会占用 ST-Link）。

## 本机其他可用软件
- **MATLAB**：`D:\bin\matlab.exe -batch "..."`，可用于算法验算、生成数据、画图
- **Python**：`python`（3.13，已装 `python-docx`、`python-pptx`、`requests`）
- **Word / PowerPoint**：Office16 已安装；可用 python-docx / python-pptx 生成文档，或用 COM 自动化
- **VS Code**：`E:\VSCode\bin\code.cmd`
- **串口**：115200-8-N-1（板载 CH340 或 USB-TTL）

## 约定
1. 不要修改 `Drivers/`、`Core/` 下的 HAL/CMSIS 文件。
2. 源码 UTF-8 编码，注释用中文。
3. 引脚改动只改 `bsp_config.h`，不要在业务代码里写死。
4. 改完代码先编译，确认 `0 Error(s)` 再烧录。
5. 涉及硬件时序/寄存器时先确认，不要臆造。
