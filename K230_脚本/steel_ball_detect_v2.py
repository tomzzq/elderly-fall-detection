# ============================================================
# K230 电赛小钢珠识别（OpenMV风格 / 无需cv_lite依赖）
# 使用 img.find_circles + img.find_blobs 双模式检测
# ============================================================

import time, os
from media.sensor import *
from media.display import *
from media.media import *

try:
    from ybUtils.YbUart import YbUart
    uart = YbUart(baudrate=115200)
    UART_ENABLE = True
except:
    uart = None
    UART_ENABLE = False

WIDTH  = 640
HEIGHT = 480

sensor = Sensor(id=2, width=WIDTH, height=HEIGHT, fps=90)
sensor.reset()
sensor.set_framesize(width=WIDTH, height=HEIGHT)
sensor.set_pixformat(Sensor.RGB565)

Display.init(Display.ST7701, width=WIDTH, height=HEIGHT, to_ide=True)
MediaManager.init()
sensor.run()

clock = time.clock()

# ==================== 检测参数 ====================
CIRCLE_THRESHOLD = 3500      # 圆检测阈值（越低越灵敏）
CIRCLE_R_MIN     = 3         # 最小半径
CIRCLE_R_MAX     = 25        # 最大半径
CIRCLE_R_STEP    = 2         # 半径搜索步长

# 灰度阈值用于色块检测（钢珠反光=亮色）
BLOB_THRESHOLD   = [(200, 255)]
BLOB_AREA_MIN    = 20
BLOB_MERGE       = True

FRAME_SEND_EVERY = 5        # 每N帧发送一次数据（避免串口堵塞）
frame_cnt = 0

while True:
    os.exitpoint()
    clock.tick()

    img = sensor.snapshot()

    # --- 高斯模糊去噪 ---
    img.gaussian(1)

    # --- 圆检测 ---
    circles = img.find_circles(l
        x_margin=10, y_margin=10,
        r_min=CIRCLE_R_MIN, r_max=CIRCLE_R_MAX,
        r_step=CIRCLE_R_STEP
    )

    # --- 色块检测 ---
    blobs = img.find_blobs(
        BLOB_THRESHOLD,
        area_threshold=BLOB_AREA_MIN,
        merge=BLOB_MERGE
    )

    send_list = []

    # ========== 绘制圆检测结果 ==========
    if circles:
        for c in circles:
            x, y, r = c.x(), c.y(), c.r()
            send_list.append((x, y, r))
            img.draw_circle(x, y, r, color=(255, 255, 0), thickness=2)
            img.draw_cross(x, y, color=(255, 255, 0), size=8, thickness=1)

    # ========== 绘制色块检测结果 ==========
    if blobs:
        for b in blobs:
            img.draw_rectangle(b.rect(), color=(0, 255, 0), thickness=1)
            img.draw_cross(b.cx(), b.cy(), color=(0, 255, 0), size=5, thickness=1)

    # ========== OSD叠加信息 ==========
    fps = clock.fps()
    img.draw_string(5, 5,  "FPS:%.1f" % fps, scale=2, color=(255,255,255))
    img.draw_string(5, 35, "Balls:%d" % len(send_list), scale=2, color=(255,255,0))

    # ========== UART发送 ==========
    if UART_ENABLE and send_list and frame_cnt % FRAME_SEND_EVERY == 0:
        for idx, (cx, cy, r) in enumerate(send_list):
            data = bytearray([
                0xA5,
                idx & 0xFF,
                (cx >> 8) & 0xFF,
                cx & 0xFF,
                (cy >> 8) & 0xFF,
                cy & 0xFF,
                r & 0xFF,
                0x5A
            ])
            uart.send(data)
            time.sleep_ms(1)

    frame_cnt += 1
    Display.show_image(img)

sensor.stop()
Display.deinit()
os.exitpoint(os.EXITPOINT_ENABLE_SLEEP)
time.sleep_ms(100)
MediaManager.deinit()
