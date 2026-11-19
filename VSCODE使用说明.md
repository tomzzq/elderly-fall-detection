# 在 VS Code 里编译和烧录（FallDetect_F407）

已经在本目录配好：

| 文件 | 作用 |
|------|------|
| `build.ps1` | 调用 Keil 命令行编译工程 |
| `flash.ps1` | 调用 STM32CubeProgrammer 通过 ST-Link 烧录 |
| `.vscode/tasks.json` | VS Code 任务：Build / Flash / Build+Flash |
| `.vscode/c_cpp_properties.json` | C/C++ 代码提示（头文件路径、宏） |

---

## 1. 用 VS Code 打开文件夹

```
E:\BaiduNetdiskDownload\K230视觉模块\程序源码\07.Face\新建文件夹\FallDetect_F407
```

首次打开建议装扩展（扩展商店搜索）：

- **C/C++**（Microsoft）——代码提示、跳转
- **Keil Assistant**（可选）——在 VS Code 侧边栏直接点 Build/Download
- **Serial Monitor**（可选）——看串口输出

---

## 2. 编译

- 按 **Ctrl + Shift + B**（默认构建任务就是 `Keil: Build`）
- 或菜单 **终端 → 运行生成任务**
- 看到 `0 Error(s)` 和 `BUILD OK` 就成功

---

## 3. 烧录

- 按 **Ctrl + Shift + P** → 输入 `Tasks: Run Task` → 选：
  - `Keil: Flash` —— 只烧录（用上次编译的 hex）
  - `Keil: Build + Flash` —— 先编译再烧录（推荐）
- 成功会显示 `Download verified successfully` 并自动复位

> 烧录前确保：
> 1. ST-Link 已插好、板子上电；
> 2. Keil 里没有正在调试/占用 ST-Link；
> 3. 用 Keil 调试时先点 Stop，再回 VS Code 烧录。

---

## 4. 改完代码后的标准流程

1. 在 VS Code 里改代码（Codex 改的也一样）
2. **Ctrl + S** 保存
3. **Ctrl + Shift + B** 编译
4. 运行任务 `Keil: Build + Flash` 烧录
5. 看串口（115200）或 OLED 确认现象

---

## 5. 可选：用 Keil Assistant 扩展

1. 安装 **Keil Assistant**
2. 设置里填 `Uv4.exe` 路径：
   ```
   E:\Keil_v5\UV4\UV4.exe
   ```
3. 左侧 Keil 图标里打开 `Project.uvprojx`
4. 直接点 **Build** / **Download** 按钮

---

## 6. 串口

- 波特率 **115200**
- 板载 CH340 的 USB 口插上电脑后会多出一个 COM 口
- 用 Serial Monitor 扩展或任意串口助手打开

---

## 常见问题

- **Ctrl+Shift+B 没反应**：`终端 → 运行任务 → Keil: Build`
- **Flash 报找不到 hex**：先编译一次（hex 在 `Objects\FallDetect.hex`）
- **Flash 报 No debug probe**：ST-Link 没插好或 Keil 正在占用
- **编译报错**：看 `build_output.log`，里面是 Keil 的完整输出
