# OneNET 与边缘 AI 模型使用说明

## 1. 先完成本机功能

先不要接 ESP8266，单独测试：

1. MPU6050 串口是否持续打印加速度；
2. OLED 是否显示姿态、AI 分数和电量；
3. 蜂鸣器是否能响；
4. 跌倒状态机是否能连续躺倒 2 秒后报警；
5. KEY1 是否能取消报警。

本地检测是安全底线，云端断线时也必须工作。

## 2. OneNET 创建物模型

在 OneNET 创建 MQTT 产品和设备，添加以下属性：

| 标识符 | 类型 | 建议范围 | 含义 |
|---|---|---|---|
| `fall_alarm` | int32 | 0/1 | 是否跌倒报警 |
| `tilt` | float | 0~180 | 相对直立方向的倾角 |
| `accel_g` | float | 0~16 | 未滤波合加速度 |
| `model_score` | int32 | 0~100 | AI 模型跌倒概率百分比 |
| `battery` | int32 | 0~100 | 电池百分比 |
| `snapshot` | string | 足够长 | Base64 JPEG，可选 |
| `alarm_clear` | bool | true | 平台下发：取消报警 |
| `capture_image` | bool | true | 平台下发：立即抓拍 |

属性标识符必须与代码完全一致，大小写也不能变。

## 3. 填写连接参数

编辑：

```text
FallDetect_F407/Cloud/onenet_config.h
```

填写：

```c
#define ONENET_WIFI_SSID       "你的WiFi名称"
#define ONENET_WIFI_PASSWORD   "你的WiFi密码"
#define ONENET_PRODUCT_ID      "产品ID"
#define ONENET_DEVICE_NAME     "设备名称"
#define ONENET_TOKEN           "脚本生成的Token"
```

当前非加密 MQTT 接口：

```text
studio-mqtt.heclouds.com:1883
```

ESP8266-01S 使用基础 AT 固件即可，不需要专门刷 MQTT AT 固件。STM32 自己构造 MQTT 3.1.1 报文。

## 4. 生成 OneNET Token

设备详情里复制设备 Key，然后运行：

```powershell
cd FallDetect_F407
python .\tools\onenet_token.py `
  --product-id 你的产品ID `
  --device-name 你的设备名称 `
  --device-key 你的设备Key `
  --days 3650
```

把输出中的 `ONENET_TOKEN` 替换到 `onenet_config.h`。

Token 有有效期，过期后会连接失败。重新生成并烧录即可。

## 5. MQTT 主题

代码自动生成：

```text
属性上报：
$sys/{产品ID}/{设备名称}/thing/property/post

属性上报回复：
$sys/{产品ID}/{设备名称}/thing/property/post/reply

平台属性设置：
$sys/{产品ID}/{设备名称}/thing/property/set
```

上行 OneJSON 示例：

```json
{
  "id": "1",
  "version": "1.0",
  "params": {
    "fall_alarm": {"value": 1},
    "tilt": {"value": 82.4},
    "accel_g": {"value": 3.18},
    "model_score": {"value": 91},
    "battery": {"value": 76}
  }
}
```

## 6. 跌倒后的执行顺序

```text
持续躺倒/模型确认
    -> 蜂鸣器立即响
    -> 立即上报报警属性
    -> 摄像头电源打开
    -> 初始化 OV2640 并抓 JPEG
    -> JPEG 转 Base64
    -> 上报 snapshot
    -> 摄像机关电
```

图片上传会占用几秒串口带宽，因此只在报警或手动抓拍时执行，平时不会连续推图。

如果 OneNET 上不需要图片，把 `ONENET_UPLOAD_SNAPSHOT` 改为 `0`，可明显缩短报警上传时间。

## 7. AI 模型是什么

模型不是直接在 STM32 上跑完整 `tflite`，而是把训练后的权重以 C 常量形式直接编译进固件。

每 2 秒形成一窗特征：

| 特征 | 含义 |
|---|---|
| `mean_g` | 平均合加速度 |
| `min_g` | 最小合加速度，检测失重 |
| `max_g` | 最大合加速度，检测撞击 |
| `std_g` | 合加速度波动程度 |
| `max_gyro` | 最大合角速度，检测快速翻转 |
| `mean_tilt` | 平均倾角，检测持续躺倒 |

MCU 端先用固定均值和尺度归一化，再计算逻辑回归概率。计算量极小，RAM 和 Flash 都适合 STM32F407。

### 采集自己的训练数据

CSV 表头必须是：

```csv
mean_g,min_g,max_g,std_g,max_gyro,mean_tilt,label
```

- 正常站立、坐下、弯腰、上下床：`label=0`
- 真实跌倒、软垫跌倒、缓慢倒下：`label=1`

建议至少采集：

- 8~10 名志愿者；
- 每人正常动作不少于 30 次；
- 每类跌倒不少于 20 次；
- 包含快走、跳、蹲下、坐床、捡东西等困难负样本。

训练并覆盖模型头文件：

```powershell
python .\tools\train_fall_model.py .\data\fall.csv
```

脚本会更新：

```text
App/fall_model_data.h
```

然后重新编译。

## 8. 安全策略

阈值状态机和小模型是并联的：

- 状态机确认跌倒：直接报警；
- 模型概率高且倾角持续大于 55°：也会报警；
- 单纯概率高、但身体仍直立：不报警。

这比只看加速度峰值更抗误报。最终产品必须进行大量真人受控测试，不能把未经验证的原型当作医疗器械使用。
