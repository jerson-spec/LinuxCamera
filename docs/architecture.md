# 架构说明

> 当前状态：**v2.0（2026-12-17 发布）**：v1.5 的本地预览/触摸/OSD/拍照/HTTP，加 W8–W9
> 自写驱动、M1 产品闭环、v2.0 分层/采集线程、Buildroot 自建精简镜像和 imx2-wdt 看门狗。
>
> 本文描述当前真实代码结构，不描述理想中的最终架构。
> 新会话请先读 `docs/handoff.md`，再读本文；驱动细节看 `docs/driver.md`。

---

## 1. 项目定位

基于 i.MX6ULL + Linux 的相机项目。

目标链路：

```text
V4L2 采集 → YUYV 转换 → LCD 显示 → 拍照/存卡 → 网络推流
```

当前已经完成：

```text
摄像头 YUYV → yuyv_to_rgb()（定点）→ 按行写 framebuffer → 双缓冲 flip
              ↑ 触摸事件（左拍照 / 右切分辨率）
              ↑ OSD（分辨率 / 帧率 / 丢帧）

拍照：camera_stop → S_FMT(MJPG) → start → 取一帧 → 写 .jpg → 切回 YUYV
分辨率：800×600 / 640×480 / 352×288 轮换，letterbox 居中
网络：浏览器 GET / → HTML；/snapshot.jpg → 单张；/stream → multipart MJPEG
按键：KEY1 → KEY_F1 → 拍照；KEY2 → KEY_F2 → 切分辨率（driver/button_plat）
```

```text
v1.5：预览 + 触摸 + 按键 + 拍照 + 切分辨率 + OSD + 8h 长跑 + 网页推流
W8–W9：hello_misc（字符设备/poll） + button_plat（platform/input） + ap3216c（I2C 光感/IIO） + 自动亮度
```

---

## 2. 当前数据流

### 2.1 采集/保存

```text
/dev/video1
    │
    ▼
V4L2 MMAP 采集
    │
    ├── MJPEG → 保存 .jpg
    │
    └── YUYV → 连续预览
```

对应程序：

```text
tests/manual/test_Get_images.c
```

### 2.2 摄像头预览（v0.1 单帧 → v0.5 循环）

```text
open video
  → QUERYCAP
  → S_FMT(YUYV, 请求 1024×600)
  → 驱动实际返回 800×600（或 640×480）
  → VIDIOC_S_PARM 请求 30 fps（驱动按支持情况给）
  → REQBUFS(4)
  → mmap
  → QBUF × 4
  → STREAMON
  → poll(2000ms) → DQBUF
  → yuyv_to_rgb()（定点）
  → QBUF（尽早归还）
  → 算居中偏移 (xres-w)/2、(yres-h)/2
  → 逐行 lcd_write_line_rgb888(y0+i, x0, ...)
  → lcd_flip()（FBIOPAN_DISPLAY）
  → 每秒统计 fps/wait/conv/draw/dropped/rss
  → 循环直到 Ctrl-C
  → STREAMOFF
  → munmap
```

对应程序：

```text
tests/manual/test_camera_preview.c   （入口，实际逻辑在 src/app.c）
```

v2.0 线程化之后，上面这条链路被拆成两段：

```text
采集线程：poll → DQBUF → 短帧检查 → yuyv_to_rgb 到内部帧 → QBUF
主线程  ：poll(10ms) → capture_copy 到 rgbbuf → 逐行写屏 → OSD → flip
```

拍照、切分辨率、推流前先 `capture_pause()`，等线程 ack 再动相机；切分辨率后
`capture_resize()` 换内部帧尺寸。细节见 `docs/refactor-v2.md` 第 9 节。

### 2.3 合成色条测试

```text
generate_yuyv_region()
  → yuyv_to_rgb()
  → lcd_put_pixel()
  → /dev/fb0
```

对应程序：

```text
tests/manual/test_Trans_YUYV.c
```

---

## 3. 当前实际分辨率

板子：

- 摄像头请求：`1024×600`
- 摄像头实际：`800×600` YUYV
- `bytesperline = 1600 = 800 × 2`
- LCD：`1024×600`
- 显示：letterbox 居中，800×600 时左右各 112 像素黑色

原因：

- 摄像头不支持 1024×600；
- `VIDIOC_S_FMT` 会协商并调整；
- 代码读取 `vfmt.fmt.pix.width/height` 使用实际值；
- W3 起用 letterbox 居中，不缩放。

---

## 4. 目录职责

```text
LinuxCamera/
├── CMakeLists.txt
├── README.md
├── LICENSE.txt
├── cmake/
│   └── toolchain-arm.cmake
├── config/
│   ├── camera.ini
│   ├── lcd.ini
│   └── trans.ini
├── include/                    # app/capture/display/keys/settings/watchdog 等公共头文件
├── src/                        # 生产代码；main.c 是配置检查占位
├── src/thread/                 # 线程学习过程的中间文件（thread_*.c 被忽略）
├── driver/                     # hello_misc / button_plat / ap3216c（不参与 CMake）
├── tests/
│   ├── manual/                 # test_camera_preview、test_capture 等板级测试
│   └── unit/                   # config_test、watchdog_test
├── third_party/
│   └── inih/
├── buildroot/                  # Buildroot 文本归档（config / kernel / overlay）
├── docs/
├── scripts/
├── build-*/                    # 本机构建产物（忽略）
└── stage/                      # cmake --install 产物（忽略）
```

| 路径 | 职责 |
|---|---|
| `src/` | 生产代码，不带 `main` |
| `include/` | 公共头文件 |
| `tests/manual/` | 需要板子/摄像头/LCD 的手动测试 |
| `tests/unit/` | 无硬件依赖的自动测试（当前 `config_test`、`watchdog_test`） |
| `config/` | ini 配置 |
| `third_party/` | 第三方 inih |
| `buildroot/` | Buildroot 集成文本归档（不含二进制） |
| `cmake/` | 交叉工具链 |
| `docs/` | 架构、板子、路线、交接、调试记录 |
| `scripts/` | 构建/部署/gdb 辅助脚本 |
| `build-*/`、`stage/` | 生成物，不提交 |

---

## 5. 模块说明

### 5.1 `config`

文件：

```text
include/config.h
src/config.c
```

职责：

- inih 解析 ini；
- 字符串转 `app_config_t`；
- 范围校验；
- 打印最终配置。

`app_config_t` 当前包含：

```text
camera / storage / log / lcd / lcd_log / trans
```

这是当前技术债。

### 5.2 `log`

文件：

```text
include/log.h
src/log.c
```

能力：

- DEBUG / INFO / WARN / ERROR；
- 时间戳；
- `文件:行号`；
- 终端 + 文件；
- `errno` 保存/恢复；
- `flockfile` 防多线程交错。

限制：

- 无日志轮转；
- 单线程；
- `lcd_init()` 会重新 `log_init()` 到 `lcd.log`；
- `lcd_deinit()` 会 `log_close()`，日志生命周期与 LCD 耦合。

### 5.3 `yuyv`

文件：

```text
include/yuyv.h
src/yuyv.c
```

能力：

- `yuyv_to_rgb()`：YUYV → RGB888；
- `rgb_to_yuyv()`：RGB888 → YUYV；
- `rgb_to_yuyv_pair()`：两个 RGB 像素 → 4 字节；
- `generate_yuyv_region()`：8 色条；
- `Is_full_range()`：设置 FULL / LIMIT。

关键限制：

- 使用文件内 `static int full`；
- 调用 `yuyv_to_rgb()` 前必须先调用 `Is_full_range()`；
- `yuyv_to_rgb()` 没有 `src_stride` 参数；
- 当前只支持 `bytesperline == width*2`；
- 转换使用浮点，适合验证，不是最终性能实现。

### 5.4 `lcd`

文件：

```text
include/lcd.h
src/lcd.c
```

API：

```c
int  lcd_init(char *lcd_cfg_path, app_config_t *lcd_cfg_p);
int  lcd_deinit(void);
int  lcd_put_pixel(unsigned int x, unsigned int y, unsigned int color);
int  lcd_flip(void);                 /* FBIOPAN_DISPLAY 切页 */
int  lcd_doublebuffering_on(void);
int  lcd_write_line_rgb888(int line, int x_offset,
                           unsigned char *rgb, int width);
void Get_lcd_parameters(struct fb_fix_screeninfo *fix,
                        struct fb_var_screeninfo *var);
```

能力：

- 读 lcd.ini；
- open `/dev/fb0`；
- `FBIOGET_FSCREENINFO` / `FBIOGET_VSCREENINFO`；
- 设 `yres_virtual = 2 * yres`，PUT 后回读校验；
- `mmap`；
- 16bpp RGB565 / 32bpp 写像素；
- `lcd_flip()` 切前后台缓冲，pan 失败自动降级；
- `lcd_deinit()` 清理。

限制：

- 全局 `mem_addr`、`lcd_fix_screeninfo_t`、`lcd_var_screeninfo_t`、`draw_offset`；
- `lcd_deinit()` 先 close 再 munmap，并关闭日志；
- 错误路径清理不完整；
- 逐像素函数调用，性能不适合高帧率（480k 次/帧，约 30 ms）。

### 5.5 `camera`

`include/camera.h` / `src/camera.c`。纯 V4L2，模块里没有全局状态，`camera_t` 由调用者持有。

API：

```c
int  camera_open(camera_t *cam, const char *dev);
int  camera_set_format(camera_t *cam, unsigned int w, unsigned int h, unsigned int pixfmt);
int  camera_set_fps(camera_t *cam, unsigned int num, unsigned int den);
int  camera_set_fps_if_needed(camera_t *cam, unsigned int num, unsigned int den);
int  camera_start(camera_t *cam, unsigned int nbufs);
int  camera_dequeue(camera_t *cam, struct v4l2_buffer *buf);
int  camera_queue(camera_t *cam, struct v4l2_buffer *buf);
int  camera_stop(camera_t *cam);
void camera_close(camera_t *cam);
```

- `camera_set_format()` 在 streaming 时拒绝，必须先 `camera_stop()`；
- `camera_stop()` = `STREAMOFF → munmap → REQBUFS(0)`，可重复调用；
- `camera_start()` 失败会自己回滚；
- `camera_set_fps_if_needed()` 先 `G_PARM`，帧率已经对就不调 `S_PARM`（这颗 UVC 调一次要 2 秒）。

### 5.6 `osd`

`include/osd.h` / `src/osd.c`。8×16 点阵，`fontdata_8x16` 在 `include/font.h`。

- 直接调用 `lcd_put_pixel()`，不另开写显存的路；
- 支持换行、右对齐、1 像素阴影、填充矩形；
- 必须画在 `lcd_flip()` 之前，否则翻页后看不到。

### 5.7 `touch`

`include/touch.h` / `src/touch.c`。evdev 单点触摸。

- `O_NONBLOCK` 打开，由主循环 `poll()` 驱动；
- 先试 `ABS_X/ABS_Y`，不支持时退回 `ABS_MT_POSITION_X/Y`；
- `touch_read()` 返回 `-1 错误 / 0 无点击 / 1 点击`；
- 这颗屏驱动报 800×480、实际发 1024×600，`main` 里用 `touch_set_range()` 覆盖。

### 5.8 `http`

`include/http.h` / `src/http.c`，单客户端 HTTP 服务，端口 8888。

- `http_init()`：socket/bind/listen，`SO_REUSEADDR`；
- `http_accept()`：accept + 收发超时；
- `http_serve()`：收一次请求、解析路径，分发到：
  - `/` → 一小段 HTML（`<img src="/stream">`）；
  - `/snapshot.jpg` → `camera_grap_jpeg()` 取一帧发回；
  - `/stream` → 切一次 MJPG，循环 `DQBUF → send 分片 → QBUF`，退出恢复 YUYV；
- 客户端连接先 `poll(300ms)`，浏览器预连接不发请求就直接关掉，避免堵住主循环。

### 5.9 `backlight` / `lux` / `autolight` / `settings`

四个小模块，前三块做“屏幕跟着环境光走”，最后一块是设置页：

```text
include/backlight.h  src/backlight.c   sysfs 亮度，按档位操作
include/lux.h        src/lux.c         AP3216C 读数，IIO 优先、i2c-dev 兜底
include/autolight.h  src/autolight.c   纯策略：lux → 档位
include/settings.h   src/settings.c    设置页：绘制、命中、待应用/已应用
```

- `backlight`：只认 `/sys/class/backlight/backlight`。对外用百分比，内部按
  0..`max_brightness` 的档位走（本板 8 档），退出时恢复启动前的值；
- `lux`：先扫 `/sys/bus/iio/devices/*/name` 找 `ap3216c`，找到就读
  `in_illuminance_input`；找不到退回 `/dev/i2c-0` 直读。两条路不能同时走，
  选哪条在 `open` 时定；
- `autolight`：不碰 I/O，不打日志，输入 lux 和档位上限，输出下一档或 -1。
  阈值按实测定（0 / 80–90 / 1000 lux），连续 3 次一致才认，一次走一档，
  手动滑动后 30 秒不自动，上电 1 秒宽限；
- `settings`：整屏页面，两行（governor / 亮屏时长）+ OK / BACK。点行只改
  “待应用”值，OK 才写 sysfs，BACK 丢弃。只管画和命中，熄屏逻辑在主循环里
  （`settings_timeout_s()` 给出已应用的秒数，0 = 永久）。

主循环里亮度链路是 `lux_read()` → `autolight_update()` →
`backlight_set_level()`，200ms 一次，不占帧时间。设置页打开时相机只做
`DQBUF/QBUF`，不转换不上屏；退出时把两块 buffer 都清黑，避免 letterbox 残影。

### 5.10 `driver`

`driver/` 是 W8–W9 的内核模块，和用户态 CMake 完全分开：

- `hello_misc/`：misc 字符设备，read/write/ioctl/poll + 等待队列；
- `button_plat/`：platform 驱动 + input 子系统，设备树匹配 `linuxcamera,button`；
  - `button-gpios` 第 0 个 → `KEY_F1`（拍照），第 1 个 → `KEY_F2`（切分辨率）；
  - input 设备名 `lc-button`，应用按名字找；
  - 设备树补丁在 `driver/button_plat/lc_button.patch`。
- `ap3216c/`：i2c_driver + IIO，设备树匹配 `linuxcamera,ap3216c`；
  - 只开一个 `IIO_LIGHT` 通道，报 processed 值；
  - 用户态读 `/sys/bus/iio/devices/iio:deviceN/in_illuminance_input`；
  - 换算（`ALS * 0.35`）在驱动里，阈值策略仍在应用里。

应用侧只从 `/dev/input/eventX` 读 `input_event`，不关心 GPIO/中断细节。

### 5.11 `tests/manual`

| 程序 | 作用 |
|---|---|
| `test_Get_images.c` | V4L2 采集/枚举/保存 JPEG |
| `test_Draw_region.c` | LCD 参数打印 + 绘制区域 |
| `test_Trans_YUYV.c` | 合成 YUYV 色条 → RGB → LCD |
| `test_camera_preview.c` | 主程序入口，只剩参数解析 + `app_run()` |
| `test_lux.c` | 光感直读小测试，5Hz 打印 lux |
| `test_capture.c` | 采集线程测试：p/r 暂停恢复，看 frames/dropped |

### 5.12 `capture`（采集线程）

```text
include/capture.h   src/capture.c
```

- 相机 `camera_t` 和 fd 归采集线程独占，主线程不能直接碰；
- 线程循环：暂停检查 → `poll(500ms)` → `DQBUF` → 短帧检查 → `yuyv_to_rgb` 到内部帧
  → `QBUF`；
- 主线程 `poll(10ms)` 醒来调 `capture_copy()` 拷到自己的 `rgbbuf` 再上屏；
- 拍照/切分辨率/推流前 `capture_pause()`（等 ack，2s 超时），之后 `capture_resume()`；
- 切分辨率后 `capture_resize()` 重分配内部帧。

只有一块内部帧（约 1.44MB），没有环、没有 pipe：当前 15fps 下够用，三槽环 + wake pipe
的设计留给双端预览，记录在 `docs/refactor-v2.md` 第 8 节。

### 5.13 `watchdog`（应用内）

```text
include/watchdog.h   src/watchdog.c
```

- 应用在日志初始化后打开 `/dev/watchdog`；主循环和 HTTP `/stream` 循环负责喂狗；
- 每次喂狗写单字节 `'1'`，不写 magic `'V'`；进程退出、被 `kill -9` 或主循环卡死后，
  硬件约 60s 复位；
- 没有独立线程或守护进程；采集线程单独卡死、主循环还在推进时当前检测不到；
- `CAMERA_WATCHDOG=0` 仅用于开发期临时关闭；
- 单测：`tests/unit/watchdog_test.c` 用临时文件验证 open/write/close；真机复位用
  `imx2-wdt` 硬件看门狗验证。

### 5.14 构建目标

```text
camera_core          # config.c + log.c + lcd.c + yuyv.c + camera.c + osd.c + touch.c + http.c
                     # + backlight.c + lux.c + autolight.c + settings.c
                     # + app.c + display.c + snapshot.c + keys.c + capture.c + watchdog.c
camera               # src/main.c，配置检查占位
test_Get_images      # 采集测试
test_Draw_region     # LCD 区域测试
test_Trans_YUYV      # YUYV 色条演示
test_camera_preview  # 主程序
test_lux             # 光感直读小测试
test_capture         # 采集线程测试
config_test          # 配置测试
watchdog_test        # 看门狗模块主机测试（临时文件，不碰硬件）
```

`camera_core` 目前包含 Linux 专用的 `lcd.c` / `camera.c` / `touch.c` / `http.c`，所以整体是 Linux-only。
`driver/` 不参与 CMake，用各自的 Makefile 编内核模块。

---

## 6. 关键设计决策

1. 语言用 C，不用 C++/Qt；
2. 采集用 V4L2 MMAP，不用 `read()`；
3. 预览用 YUYV，拍照用 MJPEG；
4. 显示先用 `/dev/fb0`，不直接上 DRM；
5. 配置用 ini + inih；
6. 日志自己写，不引入 spdlog/zlog；
7. 先单帧，后连续；先单缓冲，后双缓冲；
8. 不提前做 Qt/LVGL/MQTT/RTSP；
9. `app_config_t` 暂不拆分。

---

## 7. 已知技术债

按优先级：

1. `capture` 内部仍是单缓冲；采集线程转换时持锁约 14ms，主线程 `capture_copy` 要等待；
2. `yuyv_to_rgb()` 没有 stride 参数；
3. `yuyv.c` 全局 `full` 状态；
4. `lcd.c` 全局状态；`lcd_init()` 重置日志、`lcd_deinit()` 关闭日志；
5. `app_config_t` 过大，touch/OSD/http 还没有配置项；
6. 配置路径分散，`lcd_init()` 会重复 load `lcd.ini`；
7. 首帧延迟 1–1.6 s；切到 800×600 固定 1.7 s；
8. HTTP 单客户端、阻塞式；推流期间触摸/按键不响应；
9. 按键驱动假设 `button-gpios` 正好两个 GPIO；`gpio-keys` 必须 disabled；
10. `poll revents mismatch` 的 WARN 已经注释掉，不要重新打开；
11. 只有看门狗的主机单测，完整单元测试/CI 移到 v2.1；
12. 看门狗由主循环/推流循环喂，没有独立守护进程；采集线程单独卡死不会触发复位；
    内核未启用 `CONFIG_WATCHDOG_SYSFS`，timeout/nowayout 要看启动 dmesg。

---

## 8. 下一步架构演进

### v1.0 已完成（2026-11-14）

- camera / osd / touch 已经拆成独立模块；
- 8 小时长跑：610390 帧、0 错误、RSS/fd 不增长。

### v1.5 已完成（2026-11-20）

- http.c：`/`、`/snapshot.jpg`、`/stream`；
- 推流切一次 MJPG，循环取帧发送，退出恢复 YUYV；
- 300ms 空连接超时；1 小时推流 RSS/fd 不涨。

### W8–W9 基本完成

- `hello_misc`：字符设备 / poll / 等待队列；
- `button_plat`：platform + input，两个按键；
- `ap3216c`：I2C 光感 + IIO，`in_illuminance_input`；
- 应用侧：背光、上下滑调亮度、按环境光自动调亮度；
- 产品侧：锁定屏、设置页（governor / 亮屏时长）、熄屏唤醒；
- 剩下相册/Web 管理，以及有余力再看 UVC/V4L2 内核代码。

### v2.0（已完成，2026-12-17 发布）

- 主循环从 `tests/manual/test_camera_preview.c` 拆到 `src/app.c`；显示、拍照/存卡、
  按键分别落到 `display.c`、`snapshot.c`、`keys.c`；
- `capture.c` 引入采集线程：相机和 V4L2 归 worker，主线程用 `capture_copy()` 取帧；
- `watchdog.c` 接入应用内看门狗（2026-12-17 真机验证）；
- `app_config_t` 拆分、`yuyv`/`autolight` 单元测试、多客户端/HTTPS、双端预览等
  **没有在 v2.0 完成**，已移到 v2.1/后续，见 `docs/release-v2.0.md`。

2026-12-17 的当前状态：

- Buildroot 镜像已跑通，开机自启、网络、按键问题已修；
- 第一版精简完成（镜像 134 MiB，rootfs.ext2 128M）；
- 应用内看门狗已接入并在真机验证（2026-12-17）：`kill -9` 后一分钟内复位，
  正常预览和推流超过 2 分钟不复位；
- 正常重启到相机进程约 9.07s 是 2026-12-16 精简版数据（看门狗版未重测）；
  内核 config 仍未裁剪；
- 下一步是 v2.1：完整单元测试、网络增强、双端预览、内核裁剪/启动链清理，细节见
  `docs/roadmap.md` 和 `docs/buildroot.md`。

---

## 9. 原则

- 先让画面连续动起来，再谈架构；
- 每次只改一个变量；
- 不为了“看起来专业”提前抽象；
- 不继续把生产代码写进测试文件；
