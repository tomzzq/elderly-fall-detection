# ============================================================
# K230 电赛小钢珠识别程序 / Steel Ball Detection for E-Contest
# 使用 cv_lite 灰度图 + 霍夫圆检测 / Hough Circle + Blob
# ============================================================

import time, os, gc
from machine import Pin
from media.sensor import *
from media.display import *
from media.media import *
import cv_lite
import ulab.numpy as np

# UART通信（发送坐标给主控MCU）
try:
    from ybUtils.YbUart import YbUart
    uart = YbUart(baudrate=115200)
    UART_ENABLE = True
except:
    uart = None
    UART_ENABLE = False

# ==================== 图像参数 ====================
IMAGE_WIDTH  = 640
IMAGE_HEIGHT = 480
image_shape  = [IMAGE_HEIGHT, IMAGE_WIDTH]

# ==================== 初始化摄像头（灰度模式） ====================
sensor = Sensor(id=2, width=1280, height=960, fps=90)
sensor.reset()
sensor.set_framesize(width=IMAGE_WIDTH, height=IMAGE_HEIGHT)
sensor.set_pixformat(Sensor.GRAYSCALE)

# ==================== 初始化显示 ====================
Display.init(Display.ST7701, width=IMAGE_WIDTH, height=IMAGE_HEIGHT,
             to_ide=True, quality=50)

MediaManager.init()
sensor.run()

clock = time.clock()

# ==================== 检测参数（可调） ====================
# --- 霍夫圆检测参数 ---
dp        = 1          # 累加器分辨率比
minDist   = 15         # 圆心最小间距
param1    = 80         # Canny高阈值
param2    = 18         # 累加器阈值(越低越灵敏)
minRadius = 3          # 最小钢珠半径
maxRadius = 25         # 最大钢珠半径

# --- 色块检测参数（辅助） ---
THRESH_MIN  = 160      # 灰度阈值下限（钢珠反光偏亮）
THRESH_MAX  = 255      # 灰度阈值上限
MIN_AREA    = 10       # 最小面积
KERNEL_SIZE = 1        # 腐蚀核大小

# ==================== 主循环 ====================
while True:
    os.exitpoint()
    clock.tick()

    img = sensor.snapshot()
    img_np = img.to_numpy_ref()

    # ---------- 方法1：霍夫圆检测 ----------
    circles = cv_lite.grayscale_find_circles(
        image_shape, img_np,
        dp, minDist, param1, param2,
        minRadius, maxRadius
    )

    # ---------- 方法2：灰度斑块检测（辅助） ----------
    blobs = cv_lite.grayscale_find_blobs(
        image_shape, img_np,
        THRESH_MIN, THRESH_MAX,
        MIN_AREA, KERNEL_SIZE
    )

    # ========== 处理圆检测结果 ==========
    ball_count = len(circles) // 3
    send_list = []  # 待发送的钢珠坐标

    if ball_count > 0:
        for i in range(ball_count):
            cx = circles[3 * i]
            cy = circles[3 * i + 1]
            r  = circles[3 * i + 2]

            # 仅保留合理的钢珠（半径过滤）
            if r < minRadius or r > maxRadius:
                continue

            send_list.append((cx, cy, r))

            # 绘制绿色圆圈标注
            img.draw_circle(cx, cy, r, color=(255, 255, 0), thickness=2)
            # 绘制十字准心
            img.draw_cross(cx, cy, color=(255, 255, 0), thickness=1, size=6)

    # ========== 处理斑块检测结果 ==========
    blob_count = len(blobs) // 4
    for i in range(blob_count):
        bx = blobs[4 * i]
        by = blobs[4 * i + 1]
        bw = blobs[4 * i + 2]
        bh = blobs[4 * i + 3]

        # 绘制蓝色矩形框标注色块
        img.draw_rectangle(bx, by, bw, bh, color=(0, 0, 0), thickness=2)

    # ========== 绘制FPS ==========
    fps = clock.fps()
    img.draw_string(10, 10, "FPS:%.1f" % fps, scale=2, color=(255, 255, 255))

    # ========== 绘制检测到的钢珠数量 ==========
    img.draw_string(10, 40, "Balls:%d" % len(send_list), scale=2, color=(255, 255, 0))

    # ========== UART发送钢珠坐标 ==========
    if UART_ENABLE and len(send_list) > 0:
        # 打包格式: 每颗钢珠6字节 -> [ID, cxH, cxL, cyH, cyL, SUM]
        for idx, (cx, cy, r) in enumerate(send_list):
            data = bytearray([
                0xA5,              # 帧头 / Frame header
                idx & 0xFF,        # 钢珠编号 / Ball ID
                (cx >> 8) & 0xFF,  # 中心X高字节 / Center X high
                cx & 0xFF,         # 中心X低字节 / Center X low
                (cy >> 8) & 0xFF,  # 中心Y高字节 / Center Y high
                cy & 0xFF,         # 中心Y低字节 / Center Y low
                r & 0xFF,          # 半径 / Radius
                0x5A               # 帧尾 / Frame tail
            ])
            uart.send(data)

    # ========== 显示 ==========
    Display.show_image(img)

    # 垃圾回收
    gc.collect()

# ==================== 程序退出清理 ====================
sensor.stop()
Display.deinit()
os.exitpoint(os.EXITPOINT_ENABLE_SLEEP)
time.sleep_ms(100)
MediaManager.deinit()
