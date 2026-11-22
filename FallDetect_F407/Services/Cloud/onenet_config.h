#ifndef __SERVICE_ONENET_CONFIG_H
#define __SERVICE_ONENET_CONFIG_H

/* -------------------------------------------------------------------------
 * OneNET Studio（旧版多协议/新版“物联网平台”均可按 MQTT 接入）
 *
 * 1. 在 OneNET 创建 MQTT 产品与设备。
 * 2. 物模型中创建以下属性：
 *      fall_alarm   int
 *      tilt         float
 *      accel_g      float
 *      model_score  int
 *      battery      int
 *      snapshot     string（仅开启图片上传时需要）
 * 3. 设备详情复制产品ID、设备名称和设备Key。
 * 4. 用 tools/onenet_token.py 生成 token，粘贴到 ONENET_TOKEN。
 * ------------------------------------------------------------------------- */

#define ONENET_ENABLE                  1
#define ONENET_UPLOAD_SNAPSHOT         1

#define ONENET_WIFI_SSID               "CONFIG_WIFI_SSID"
#define ONENET_WIFI_PASSWORD           "CONFIG_WIFI_PASSWORD"

#define ONENET_MQTT_HOST               "studio-mqtt.heclouds.com"
#define ONENET_MQTT_PORT               1883U

#define ONENET_PRODUCT_ID              "CONFIG_PRODUCT_ID"
#define ONENET_DEVICE_NAME             "CONFIG_DEVICE_NAME"
#define ONENET_TOKEN                   "CONFIG_DEVICE_TOKEN"

#define ONENET_REPORT_INTERVAL_MS      10000U
#define ONENET_KEEPALIVE_S             60U

#else
#error "onenet_config.h included twice"
#endif
