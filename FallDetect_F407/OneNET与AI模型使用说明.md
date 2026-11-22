# OneNET 与边缘 AI 模型使用说明

## 1. 先完成本地功能

先不接 ESP8266，单独确认：

1. MPU6050 串口数据持续更新；
2. OLED 显示状态、模型分数、倾角和电量；
3. 蜂鸣器可以报警；
4. 持续躺倒约 2 秒后进入报警；
5. KEY1 可以取消报警。

云端断线时，本地检测和蜂鸣器必须始终独立工作。

## 2. OneNET 物模型

创建 MQTT 产品和设备后，添加以下属性：

| 标识符 | 类型 | 建议范围 | 含义 |
|---|---|---|---|
| `fall_alarm` | int32 | 0/1 | 是否跌倒报警 |
| `tilt` | float | 0~180 | 相对直立方向的倾角 |
| `accel_g` | float | 0~16 | 未滤波合加速度 |
| `model_score` | int32 | 0~100 | 模型跌倒概率 |
| `battery` | int32 | 0~100 | 电池百分比 |
| `snapshot` | string | 足够长 | Base64 JPEG，可选 |
| `alarm_clear` | bool | true | 平台下发：取消报警 |
| `capture_image` | bool | true | 平台下发：立即抓拍 |

## 3. 填写连接参数

编辑：

```text
FallDetect_F407/Services/Cloud/onenet_config.h
```

填写 WiFi、产品 ID、设备名和 Token。默认端口为：

```text
studio-mqtt.heclouds.com:1883
```

ESP8266-01S 使用普通 AT 固件即可；STM32 直接组 MQTT 3.1.1 报文。

## 4. 生成 Token

```powershell
cd FallDetect_F407
python .\tools\onenet_token.py `
  --product-id 你的产品ID `
  --device-name 你的设备名称 `
  --device-key 你的设备Key `
  --days 3650
```

把输出的 `ONENET_TOKEN` 填入
`Services/Cloud/onenet_config.h`。Token 过期后需要重新生成并烧录。

## 5. MQTT 主题

```text
属性上报：
$sys/{产品ID}/{设备名称}/thing/property/post

平台属性设置：
$sys/{产品ID}/{设备名称}/thing/property/set
```

## 6. 报警执行顺序

```text
持续躺倒或模型确认
  -> 蜂鸣器立即响
  -> 立即上传报警属性
  -> 摄像头按需上电
  -> 抓取 JPEG 并转 Base64
  -> 上传 snapshot
  -> 摄像头断电
```

图片上传耗时较长，仅在报警或手动抓拍时执行。若不需要图片，将
`ONENET_UPLOAD_SNAPSHOT` 设为 `0`。

## 7. 模型结构

当前模型是逻辑回归，权重直接编译进固件。每 2 秒形成一个窗口：

| 特征 | 含义 |
|---|---|
| `mean_g` | 平均合加速度 |
| `min_g` | 最小合加速度，检测失重 |
| `max_g` | 最大合加速度，检测冲击 |
| `std_g` | 合加速度波动 |
| `max_gyro` | 最大合角速度 |
| `mean_tilt` | 平均倾角 |

特征提取位于 `Algorithm/fall_features.c`，推理位于
`Algorithm/fall_model.c`。

## 8. 训练自己的模型

CSV 表头：

```csv
mean_g,min_g,max_g,std_g,max_gyro,mean_tilt,label
```

正常站立、坐下、弯腰、上下床等使用 `label=0`；真实跌倒使用 `label=1`。
建议至少采集 8~10 人，并包含快走、跳、蹲下、坐床、捡东西等困难负样本。

```powershell
python .\tools\train_fall_model.py .\data\fall.csv
```

脚本默认覆盖：

```text
Algorithm/fall_model_data.h
```

然后重新编译：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
```

## 9. 安全策略

- 阈值状态机确认跌倒：直接报警；
- 模型高概率且平均倾角大于 55°：允许强制报警；
- 单纯模型分数高、身体仍然直立：不报警；
- 云端离线：本地报警不受影响。

最终产品必须进行真人受控测试，不能把未经验证的原型当作医疗设备使用。
