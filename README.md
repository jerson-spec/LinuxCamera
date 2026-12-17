# LinuxCamera

基于 i.MX6ULL + Linux V4L2 的相机项目。

> **当前版本：v2.0（2026-12-17）**
>
> 发布说明：[docs/release-v2.0.md](docs/release-v2.0.md)
>
> 已实现：
> - V4L2 MMAP 采集、格式/分辨率枚举、MJPEG 保存 JPEG
> - ini 配置、分级日志、CMake 交叉编译、gdbserver 调试
> - LCD framebuffer 打开、mmap、16bpp/32bpp 画像素
> - YUYV → RGB（定点，FULL / LIMIT）
> - 连续预览 + 双缓冲（FBIOPAN_DISPLAY）+ 每秒 FPS/耗时/丢帧/内存统计（v0.5）
> - 定点转换 + 按行写 framebuffer：CPU 忙占比 98% → 34%（W3）
> - 多分辨率（800×600 / 640×480 / 352×288）+ letterbox 居中（W3）
> - 触摸拍照、OSD、MJPEG 拍照存卡（v1.0）
> - 8 小时长跑：610390 帧、0 错误、内存和 fd 都不增长（v1.0）
> - **HTTP：`/` 首页、`/snapshot.jpg` 单张、`/stream` MJPEG 连续流（v1.5）**
> - **1 小时网页推流：RSS/fd 不增长，延迟约 280–310 ms（v1.5）**
> - **自写内核驱动：`hello_misc`（字符设备/poll）、`button_plat`（platform + input）、
>   `ap3216c`（I2C 光感 + IIO）（W8–W9）**
> - **v2.0 应用分层 + 采集线程：app/display/snapshot/keys/capture/watchdog，相机由采集线程独占**
> - **背光调节：上下滑屏幕加减亮度**
> - **自动亮度：环境光暗则屏暗，亮则屏亮**
> - **锁定触摸屏：右侧 `LOCK/OPEN` 图标，上锁后点屏幕不再拍照/切分辨率**
> - **设置页：调频策略、亮屏时长，点 OK 生效、点 BACK 取消**
> - **Buildroot 镜像：开机自启相机，POKY/网络/按键已修复；第一版精简完成：镜像 134 MiB、rootfs.ext2 128M、正常重启到相机进程 9.07s（首启 20.54s 含一次性 SSH host key 生成）**
> - **看门狗：应用持有 `/dev/watchdog`（imx2-wdt，timeout 60s）；`kill -9` 后一分钟内复位（`Reset cause: WDOG`），正常预览和 `/stream` 超过 2 分钟不复位（2026-12-17）**
>
> v2.1 / 后续：
> - 完整单元测试套件与 CI（v2.0 只有 `watchdog_test`）
> - 本地预览和网页推流同时进行（摄像头同一时刻只能一种格式）
> - 多客户端、鉴权、HTTPS
> - 缩放、相册 / Web 管理、设置持久化
> - 内核裁剪、启动链清理等
>

---

## 演示视频

[![LinuxCamera v2.0 演示视频封面](docs/pic/v2.0-demo-cover.svg)](https://github.com/jerson-spec/LinuxCamera/releases/download/v2.0/LinuxCamera-v2.0-demo.mp4)

点击封面观看 v2.0 演示视频（GitHub Release asset：`LinuxCamera-v2.0-demo.mp4`）。
[Release 页面](https://github.com/jerson-spec/LinuxCamera/releases/tag/v2.0)。

---

## 目录

- [演示视频](#演示视频)
- [功能](#功能)
- [当前验证结果](#当前验证结果)
- [数据流](#数据流)
- [目录结构](#目录结构)
- [环境要求](#环境要求)
- [构建](#构建)
- [部署到板子](#部署到板子)
- [配置文件](#配置文件)
- [运行](#运行)
- [日志](#日志)
- [GDB 调试](#gdb-调试)
- [已知限制](#已知限制)
- [Roadmap](#roadmap)
- [第三方组件与 License](#第三方组件与-license)

---

## 功能

| 功能 | 状态 |
|---|---|
| V4L2 MMAP 采集 | ✅ 已实现 |
| 4 个 V4L2 buffer（可配置 2–8） | ✅ 已实现 |
| 格式/分辨率枚举 | ✅ 基本可用 |
| MJPEG 保存 JPEG | ✅ 已验证 |
| ini 配置 | ✅ 已实现 |
| 分级日志 | ✅ 已实现 |
| CMake + Buildroot SDK 交叉编译 | ✅ 已实现 |
| gdbserver + 网络/SSH 调试 | ✅ 工具可用；当前镜像无 adbd，调试方法见下文 |
| LCD framebuffer 打开、mmap、画像素 | ✅ 已实现 |
| YUYV → RGB（FULL/LIMIT） | ✅ 已验证 |
| RGB565（16bpp）/ XRGB8888（32bpp）写像素 | ✅ 已验证 |
| 摄像头 YUYV 单帧 → LCD | ✅ v0.1 已验证 |
| 连续预览 + 双缓冲（`FBIOPAN_DISPLAY`） | ✅ v0.5 已验证 |
| FPS / 耗时 / 丢帧 / VmRSS 统计 | ✅ v0.5 已验证 |
| 多分辨率（800×600 / 640×480 / 352×288） | ✅ 已验证 |
| letterbox 居中显示 | ✅ 已验证 |
| 触摸拍照（左半边）/ 切分辨率（右半边） | ✅ v1.0 已验证 |
| OSD（分辨率 / 帧率 / 丢帧） | ✅ v1.0 已验证 |
| MJPEG 拍照存卡 | ✅ v1.0 已验证 |
| 8 小时稳定性 | ✅ 610390 帧 / 0 错误 |
| HTTP 首页 `/` | ✅ v1.5 已验证 |
| `/snapshot.jpg` 单张 | ✅ v1.5 已验证 |
| `/stream` MJPEG 连续流 | ✅ v1.5（Android Chrome；iOS Safari 不支持） |
| 网页推流 1 小时 | ✅ RSS/fd 不增长，延迟约 300 ms |
| 字符设备 `hello_misc`（read/write/ioctl/poll） | ✅ W8–W9 已验证 |
| platform + input 按键驱动 `button_plat` | ✅ W8–W9 已验证 |
| 按键拍照（KEY1）/ 切分辨率（KEY2） | ✅ 已验证 |
| 背光调节（sysfs，按档） | ✅ 已验证 |
| 上下滑调亮度（触摸手势） | ✅ 已验证 |
| I2C 光感 `ap3216c`（IIO 通道） | ✅ W8–W9 已验证 |
| 自动亮度（环境光 → 屏亮度） | ✅ 已验证 |
| 锁定触摸屏（点图标，锁后只保留滑动/按键） | ✅ 已验证 |
| 设置页（调频策略 / 亮屏时长，OK 生效） | ✅ 已验证 |
| 应用分层（app/display/snapshot/keys/capture/watchdog） | ✅ v2.0 |
| 采集线程（相机归 worker，主线程拷帧） | ✅ v2.0 |
| Buildroot 自建镜像 + 开机自启 | ✅ v2.0 |
| Buildroot 精简镜像（134 MiB，rootfs 128M） | ✅ v2.0 |
| 看门狗（imx2-wdt，异常退出复位） | ✅ v2.0（2026-12-17 真机验证） |
| 主机单测 `watchdog_test` | ✅ v2.0（完整测试套件见 v2.1） |
| 缩放（放大/缩小） | ❌ 未实现 |
| 本地预览 + 网页推流同时 | ❌ 摄像头同一时刻只能一种格式 |
| 多客户端 / 鉴权 / HTTPS | ❌ v2.1 / 后续 |

---

## 当前验证结果

当前板子：

- 板子：100ask i.MX6ULL
- 摄像头：`/dev/video1`
- 摄像头实际输出：**800×600 YUYV**
  - 配置里请求 `1024×600`，驱动调整为 `800×600`
  - `bytesperline = 1600 = 800 × 2`
- LCD：`/dev/fb0`，**1024×600**
- 显示结果：画面居中，800×600 时左右各 112 像素黑边；640×480 时四周都有黑边
- 这个黑边是**分辨率/宽高比不匹配**，不是 bug，用 letterbox 居中处理

### v2.0 发布基线

| 项 | 结果 |
|---|---|
| 最终镜像 | rootfs.ext2 134,217,728 字节（128M）；整机 140,510,208 字节（134MiB） |
| 最终镜像 sha256 | `9bd5c976af3213c69fa69ca82a37415d6a67afbefb80672ff9bc0425ec4bdd87` |
| 启动 | 正常重启 `camera_start` 14.65s → 9.07s（2026-12-16 精简镜像测得；看门狗版未重测） |
| 本地长跑 | 8 小时 610390 帧，0 错误，RSS/fd 不增长（v1.0 历史数据） |
| 网页推流 | 1 小时 26856 帧，RSS/fd 不增长（v1.5 历史数据） |
| HTTP 延迟 | 800×600 约 311 ms；640×480 约 276 ms |
| 看门狗 | `kill -9` 后一分钟内复位；预览和 `/stream` 超过 2 分钟不复位（2026-12-17） |

已验证（v0.1）：

- YUYV 色条 FULL / LIMIT 均正常；
- 摄像头 YUYV 单帧可显示到 LCD；
- 程序能正常退出，无段错误。

已验证（v0.5，连续 10 分钟，2026-11-08）：

| 指标 | 实测 |
|---|---|
| 时长 / 帧数 | 604 s / 9036 帧 |
| 平均 fps | 14.96（稳态 15.0） |
| wait（poll + DQBUF） | 0.7 ms |
| conv（YUYV → RGB888） | 35.1 ms |
| draw（480k 次 `lcd_put_pixel`） | 30.6 ms |
| dropped | 0 |
| VmRSS | 6324 kB，全程不变 |
| 收尾 | DQbuf = Qbuf = Frames = 9036 |

结论：15 fps 是摄像头在 800×600 YUYV 下的上限（`v4l2-ctl --list-formats-ext`
只给出 15/10/5 三档），不是代码限制；当时程序约 66 ms/帧，CPU 忙占比约 98%。

已验证（W3 优化，2026-11-09）：

- YUYV→RGB 定点化 + 提取色度项 + 内联 clamp：conv 35.1 → **14.0 ms**；
- 按行写 framebuffer：draw 30.6 → **8.6 ms**；
- 800×600 仍是 15 fps，但 CPU 忙占比从 98% 降到 **34%**；
- 640×480@30 跑通：`fps 30.0, wait 18.2, conv 9.4, draw 5.5, dropped 0`；
- letterbox 居中显示已生效；
- 暗光下摄像头会自动降帧（30→25），不是丢帧，详见 `docs/performance.md`。

已验证（v1.0，8 小时长跑，2026-11-14）：

| 指标 | 实测 |
|---|---|
| 时长 / 帧数 | 8 h 00 m / 610390 帧 |
| 拍照 | 47 张（每 10 分钟一张），全部可打开 |
| 分辨率切换 | 15 次，无花屏 |
| ERROR / WARN / poll timeout | 0 / 0 / 0 |
| VmRSS | 1472–6548 kB 摆动，VmHWM 7104 kB，无上升趋势 |
| fd | 7，全程不变 |
| 温度 | 68.1–70.6 ℃ |
| dropped | 41 帧（0.0067%） |
| 收尾 | DQbuf = Qbuf = Frames = 610390 |

结论：多分辨率、letterbox、触摸拍照、JPEG 存卡、OSD、8 小时稳定，v1.0 的验收项全部达标。

已验证（W8–W9，驱动接入，2026-11-26）：

- 按键：KEY1 拍照、KEY2 切分辨率，`dmesg` 两行 probe 信息；
- 背光：`max_brightness = 8`，上下滑一次走一档，OSD 显示百分比；
- 光感：AP3216C 在 `i2c-0` 的 `0x1e`，实测全黑 0、室内 80–90、手电约 1000；
- 自动亮度：遮住约 1.5 秒降到最低档，松手回到 75%，手电到 100%；
- 驱动加载后 `i2cget` 报 `EBUSY`，`rmmod` 后应用自动退回直读。

已验证（产品侧，2026-12-12）：

- 锁定屏：点右侧图标上锁，锁后点左/右半边不再拍照/切分辨率，滑动和按键照常；
- 设置页：改 governor / 亮屏时长，点 OK 立即生效并自动回预览，BACK 丢弃；
- 亮屏超时：到点背光关，触摸或按键唤醒，唤醒的第一下不触发任何动作。

结论：硬件控制闭环（按键 + 背光 + 光感）打通，画面帧率不受影响。

已验证（Buildroot 精简第一版，2026-12-16）：

- 镜像 134 MiB（140,510,208 字节；实际占盘约 72M），rootfs.ext2 128M，target 67M；
- 分区 p1/p2 从 1000M/1500M 缩到 4M/128M（p3 仍为 500M，只在分区表里）；
- 正常重启 `camera_start` 9.07s（基线 14.65s）；烧写后首次启动 20.54s（含一次性 SSH host key 生成）；
- 精简后回归：预览、KEY1/KEY2、触摸、HTTP `/`、`/snapshot.jpg`、`/stream`、SSH 均正常。

已验证（看门狗，2026-12-17）：

- 镜像 134 MiB、rootfs.ext2 128M（大小不变），sha256 `9bd5c976af3213c69fa69ca82a37415d6a67afbefb80672ff9bc0425ec4bdd87`；
- 内核驱动探测：`imx2-wdt 20bc000.wdog: timeout 60 sec (nowayout=0)`；
- 应用日志：`watchdog: armed on /dev/watchdog`；
- `kill -9 $(pidof test_camera_preview)` 后一分钟内复位，U-Boot 打印 `Reset cause: WDOG`；
- 正常预览、`/stream` 均连续运行超过 2 分钟不复位；主机 `watchdog_test` PASS。

---

## 数据流

### 环境光 → 屏幕亮度（W8–W9）

```text
AP3216C(0x1e)
   │  I2C
   ├── 无驱动：/dev/i2c-0 直读 0x0C/0x0D ── ALS*0.35 ──┐
   └── 有驱动：ap3216c.ko → IIO → in_illuminance_input ─┤
                                                       ▼
                                              autolight（200ms 采样）
                                                       │ 阈值 + 迟滞
                                                       ▼
                                        backlight → /sys/class/backlight/.../brightness
```

触摸上下滑直接调档，会暂停自动调整 30 秒。

### 采集/保存

```text
/dev/video1
    │
    ▼
V4L2 MMAP 采集
    │
    ├── MJPEG → 保存 .jpg
    │
    └── YUYV → 下一阶段连续预览
```

### 摄像头单帧预览（v0.1）

```text
DQBUF
  │
  ▼
mem[buf.index]（YUYV，bytesperline = width*2）
  │
  ▼
yuyv_to_rgb()
  │
  ▼
lcd_put_pixel()
  │
  ▼
/dev/fb0
```

### 连续预览（v1.0）

```text
while (!g_stop)
    poll(摄像头 fd, 触摸 fd, 2000ms)
      → 触摸事件：左半边置拍照标志，右半边置切换标志
      → DQBUF
      → yuyv_to_rgb()（定点，FULL/LIMIT）
      → QBUF（尽早归还）
      → 按行 lcd_write_line_rgb888(y0+i, x0, ...)   [draw]
      → OSD：分辨率 / 帧率 / 丢帧 / 操作提示
      → lcd_flip()   FBIOPAN_DISPLAY 切前后台
      → 每秒统计 fps / wait / conv / draw / dropped / VmRSS
      → 拍照标志：切 MJPG 抓一帧存 jpg，再切回 YUYV
      → 切换标志：轮换 800×600 / 640×480 / 352×288
```

双缓冲要点：

- `FBIOPUT_VSCREENINFO` 把 `yres_virtual` 设为 `2 × yres`；
- 一屏 1024×600×4 B（32bpp，`line_length = 4096`），两块共约 4.9 MB；
- 只画后台，画完 `FBIOPAN_DISPLAY` 切到前台；
- pan 失败会自动降级为单缓冲并继续运行。

### 网页推流（v1.5）

```text
浏览器 GET /            → 返回 HTML（<img src="/stream">）
浏览器 GET /stream      → 返回 multipart 响应头
    循环：DQBUF(MJPG) → send("--frame" + JPEG + CRLF) → QBUF
浏览器关闭 / FIN        → send 失败或 peek 到 0 → 退出循环
                        → camera_stop → YUYV → camera_start（恢复 LCD）
```

要点：

- 推流只切一次 MJPG，不是每帧切；
- 本地 LCD 在推流期间暂停，断开后恢复；
- 浏览器预连接 300ms 没请求就直接关，避免堵住主循环。

---

## 目录结构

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
├── include/
│   ├── app.h
│   ├── autolight.h
│   ├── backlight.h
│   ├── camera.h
│   ├── capture.h
│   ├── config.h
│   ├── display.h
│   ├── font.h
│   ├── http.h
│   ├── keys.h
│   ├── lcd.h
│   ├── log.h
│   ├── lux.h
│   ├── osd.h
│   ├── settings.h
│   ├── snapshot.h
│   ├── touch.h
│   ├── watchdog.h
│   └── yuyv.h
├── src/
│   ├── app.c
│   ├── autolight.c
│   ├── backlight.c
│   ├── camera.c
│   ├── capture.c
│   ├── config.c
│   ├── display.c
│   ├── http.c
│   ├── keys.c
│   ├── lcd.c
│   ├── log.c
│   ├── lux.c
│   ├── main.c
│   ├── osd.c
│   ├── settings.c
│   ├── snapshot.c
│   ├── touch.c
│   ├── watchdog.c
│   ├── yuyv.c
│   └── thread/
│       ├── thread.c
│       └── thread_evolution.patch
├── driver/                    # W8–W9 内核模块，不参与 CMake
│   ├── README.md
│   ├── hello_misc/
│   │   ├── hello_misc.c
│   │   ├── Makefile
│   │   ├── README.md
│   │   └── test_hello.c
│   ├── button_plat/
│   │   ├── button_plat.c
│   │   ├── Makefile
│   │   └── lc_button.patch
│   └── ap3216c/
│       ├── ap3216c.c
│       ├── Makefile
│       ├── ap3216c.patch
│       └── README.md
├── tests/
│   ├── manual/
│   │   ├── test_Get_images.c
│   │   ├── test_Draw_region.c
│   │   ├── test_Trans_YUYV.c
│   │   ├── test_camera_preview.c
│   │   └── test_lux.c
│   └── unit/
│       ├── config_test.c
│       └── watchdog_test.c
├── third_party/
│   └── inih/
├── buildroot/                  # Buildroot 文本归档，不含二进制
│   ├── config/
│   ├── kernel/
│   ├── overlay/
│   └── README.md
├── docs/
│   ├── architecture.md
│   ├── board.md
│   ├── buildroot.md
│   ├── driver.md
│   ├── roadmap.md
│   ├── handoff.md
│   ├── refactor-v2.md
│   ├── release-v1.0.md
│   ├── release-v1.5.md
│   ├── release-v2.0.md
│   ├── debug-log.md
│   ├── performance.md
│   └── pic/
│       └── ...
├── scripts/
│   ├── build.sh
│   ├── build_dbg.sh
│   ├── deploy.sh
│   ├── deploy_dbg.sh
│   ├── gdb.sh
│   ├── setup_env.sh
│   ├── soak_test.sh
│   ├── mon.sh
│   └── clock.html
├── build-*/                    # 本机构建/交叉编译产物（忽略）
└── stage/                      # cmake --install 产物（忽略）
```

说明：

- `src/`：生产代码，不带 `main`；
- `tests/manual/`：需要板子/摄像头/LCD 的手动测试；
- `tests/unit/`：无硬件依赖的自动测试（当前有 `config_test`、`watchdog_test`）；
- `buildroot/`：Buildroot 集成文本归档；服务/配置文本从这里同步，镜像和可执行文件不入库；
- `tests/manual/test_camera_preview.c`：正式主程序入口（`app_run()`），`src/main.c` 仍是配置检查占位；
- `build-*/`、`stage/`：生成物，未提交；

---

## 环境要求

### 主机

- Ubuntu 18.04/20.04 或更新版本
- CMake 3.16+
- GCC / GNU Make
- 100ask i.MX6ULL Buildroot SDK
- OpenSSH client（当前 Buildroot 镜像没有 adbd，使用串口 / SSH；原厂镜像才走 ADB）

本项目面向 Linux/V4L2，不支持 Windows MSVC 原生编译。

### 板子

- i.MX6ULL
- V4L2 摄像头节点，例如 `/dev/video1`
- framebuffer 节点，例如 `/dev/fb0`
- `gdbserver`（调试用）

Ubuntu 依赖：

```bash
sudo apt update
sudo apt install -y build-essential cmake linux-libc-dev openssh-client
```

检查设备：

```bash
ls -l /dev/video*
ls -l /dev/fb*
v4l2-ctl -d /dev/video1 --list-formats-ext
fbset -i
```

---

## 构建

### 1. 修改工具链路径

编辑 `cmake/toolchain-arm.cmake`：

```cmake
set(SDK_ROOT "/home/book/100ask_imx6ull-sdk/ToolChain/arm-buildroot-linux-gnueabihf_sdk-buildroot")
```

这是我服务器上的 SDK 路径。

### 2. 本机构建

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j"$(nproc)"
```

### 3. 交叉编译

```bash
cmake -S . -B build-arm \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/toolchain-arm.cmake" \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo

cmake --build build-arm -j"$(nproc)"
```

Debug 版：

```bash
cmake -S . -B build-arm-dbg \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/toolchain-arm.cmake" \
  -DCMAKE_BUILD_TYPE=Debug

cmake --build build-arm-dbg -j"$(nproc)"
```

检查：

```bash
file build-arm/test_camera_preview
file build-arm-dbg/test_camera_preview
```

### 4. 构建单个目标

```bash
cmake --build build-arm --target test_camera_preview -j"$(nproc)"
cmake --build build-arm --target test_Get_images -j"$(nproc)"
cmake --build build-arm --target test_Trans_YUYV -j"$(nproc)"
```

### 5. 安装到 staging（可选）

```bash
cmake --install build-arm --prefix "$PWD/stage"
```

当前 install 只安装 `camera` 和配置；测试程序需要手动推送。

### 6. 主机单测（看门狗模块，无需板子）

```bash
cmake -S . -B build-test
cmake --build build-test --target watchdog_test -j"$(nproc)"
./build-test/watchdog_test
```

当前 v2.0 只有这一个完整的主机单测；其余单元测试计划在 v2.1 补齐。完整镜像的构建、
分区和烧写流程不在本节目，见 [docs/buildroot.md](docs/buildroot.md) 和
[docs/board.md](docs/board.md)。

---

## 部署到板子

v2.0 的 Buildroot 镜像默认开机自启相机，程序目录是 `/root/LinuxCamera`，服务脚本是
`/etc/init.d/S99camera`。当前镜像**没有 adbd**，调试走串口（`ttymxc0` 115200，
root 空密码）或 `ssh root@192.168.10.50`。完整镜像的构建、分区和烧写见
[docs/buildroot.md](docs/buildroot.md) 与 [docs/board.md](docs/board.md)。

当前镜像中的主要路径：

| 项目 | 路径 |
|---|---|
| 相机程序 | `/root/LinuxCamera/test_camera_preview` |
| 配置 | `/root/LinuxCamera/config/{camera.ini,lcd.ini}` |
| 自启脚本 | `/etc/init.d/S99camera` |
| 日志 | `/root/LinuxCamera/camera.log`、`/root/camera.out` |
| 看门狗 | `/dev/watchdog`（`imx2-wdt`，timeout 60s） |

### 只更新用户态程序（开发用）

```bash
# Ubuntu：交叉编译
cmake --build build-arm --target test_camera_preview -j"$(nproc)"

# Ubuntu：先传到新文件名，避免覆盖正在执行的 inode
scp build-arm/test_camera_preview \
    root@192.168.10.50:/root/LinuxCamera/test_camera_preview.new

# 板子：改名并重启服务
cd /root/LinuxCamera
chmod +x test_camera_preview.new
mv test_camera_preview.new test_camera_preview
/etc/init.d/S99camera stop
/etc/init.d/S99camera start
```

> 注意：v2.0 的看门狗会在相机进程退出约 60s 后复位板子，所以 `stop` 和 `start` 要连续执行。
> 开发调试时可用 `CAMERA_WATCHDOG=0 ./test_camera_preview` 手动启动来临时关闭看门狗；
> 正式启动不要设置这个变量。发布版本建议直接重烧完整镜像。

---

## 配置文件

### `config/camera.ini`

```ini
[camera]
device=/dev/video1
width=1024
height=600
format=YUYV
buffers=4
flag=1

[storage]
save_count=20
save_dir=./images

[log]
log_level=INFO
log_file=./camera.log
```

| Key | 含义 |
|---|---|
| `device` | 摄像头节点 |
| `width/height` | **请求**分辨率；驱动可能调整 |
| `format` | `MJPG` / `MJPEG` / `YUYV` |
| `buffers` | V4L2 buffer 数，2–8 |
| `flag` | `1` 只枚举；`0` 采集（`test_Get_images` 使用） |
| `save_count` | 保存张数，必须 > 0 |
| `save_dir` | 保存目录 |
| `log_level` | DEBUG/INFO/WARN/ERROR |
| `log_file` | 日志文件 |

注意：

- 当前摄像头请求 `1024×600`，实际返回 `800×600`；
- 代码会在日志/终端提示实际分辨率；
- `test_camera_preview` 不使用 `flag`；

### `config/lcd.ini`

```ini
[lcd]
device=/dev/fb0
color=0xffff0000
display_size=2
display_time=300

[lcd_log]
log_level=DEBUG
log_file=./lcd.log
```

| Key | 含义 |
|---|---|
| `device` | framebuffer 节点 |
| `color` | LCD 区域测试颜色 |
| `display_size` | 区域测试尺寸 |
| `display_time` | 区域测试/色条测试的保持时间（秒）；预览已不用 |
| `lcd_log` | LCD 日志配置 |

`test_Draw_region` 用它决定画面保持多久；`test_camera_preview` 从 v0.5 起改为连续预览，不再使用。

### `config/trans.ini`

```ini
[trans]
range=FULL
trans_display_time=100
```

| Key | 含义 |
|---|---|
| `range` | `FULL` 或 `LIMIT` |
| `trans_display_time` | 色条显示时间（秒） |

---

## 运行

### 1. 配置检查

```bash
cd /root/LinuxCamera
./camera config/camera.ini
./config_test config/camera.ini
```

### 2. 采集/保存 JPEG

`camera.ini` 设置：

```ini
format=MJPG
flag=1
```

先枚举：

```bash
./test_Get_images
```

再设置：

```ini
flag=0
save_count=20
```

```bash
./test_Get_images
```

### 3. LCD 区域测试

```bash
./test_Draw_region
```

### 4. YUYV 合成色条

```bash
./test_Trans_YUYV
```

应显示：

```text
白 | 黄 | 青 | 绿 | 品红 | 红 | 蓝 | 黑
```

### 5. 摄像头连续预览（v1.0）

`camera.ini`（默认）：

```ini
format=YUYV
width=1024
height=600
save_dir=./images
```

运行：

```bash
cd /root/LinuxCamera
./test_camera_preview
```

预期：

- 摄像头实际输出 800×600（请求 1024×600，驱动协商成 800×600）；
- 画面居中，左上角 OSD 显示 `res / fps / drop / tap 提示`；
- 每秒打印一行 `fps / wait / conv / draw / dropped / rss`；
- 点屏幕**左半边**：拍一张 jpg 到 `images/`；
- 点**右半边**：在 800×600 / 640×480 / 352×288 之间轮换；
- 按 Ctrl-C 退出，收尾打印 `DQbuf = Qbuf = Frames`。

不接屏幕也能测：

```bash
kill -USR1 <pid>   # 拍照
kill -USR2 <pid>   # 切分辨率
```

暗光下自动曝光会主动降帧（30→25→20…），`dropped` 不变，属于正常现象。

### 6. 长跑测试

```bash
nohup ./test_camera_preview >/dev/null 2>&1 &
nohup ./soak_test.sh 8 >/dev/null 2>&1 &     # 8 小时；传 1 就是 1 小时
```

每 10 分钟拍一张、每 30 分钟切一次分辨率、每 60 秒记录 RSS/fd/温度，
结果写在 `soak/` 下。8 小时的实测数据见 `docs/performance.md`。

### 7. 浏览器访问（v1.5）

板子和电脑/手机在同一网络后，直接打开：

```text
http://192.168.10.50:8888/                首页（实时流 + 拍一张）
http://192.168.10.50:8888/stream          MJPEG 连续流
http://192.168.10.50:8888/snapshot.jpg    单张 JPEG
```

说明：

- 推流时摄像头切到 MJPG，**本地 LCD 预览会暂停**，浏览器断开后自动恢复；
- 网页的“拍一张”只把图发给浏览器，**不写 `images/`**；存卡还是用触摸或 `SIGUSR1`；
- iOS Safari 不支持 MJPEG 流，只能看 `/snapshot.jpg`；
- 实测延迟：800×600 约 311 ms，640×480 约 276 ms。

---

## 日志

`test_Get_images` 使用日志：

```text
[2026-11-05 14:30:12.123] [INFO] test_Get_images.c:...: ...
```

级别：

```text
DEBUG < INFO < WARN < ERROR
```

输出：

- 终端 `stderr`
- `log_file` 指定文件

查看：

```bash
tail -f camera.log
```

注意：

- 当前没有日志轮转；
- 当前是单线程写文件；
- 日志路径相对于运行目录；
- `lcd_init()` 会重新初始化日志到 `lcd.log`，`lcd_deinit()` 会关闭日志。

---

## GDB 调试

### 1. 板子上启动 gdbserver

```bash
cd /root/LinuxCamera
# 先按注意中的方法临时关闭看门狗，避免断点停住后板子复位
CAMERA_WATCHDOG=0 gdbserver :1234 ./test_camera_preview
```

### 2. Ubuntu 上连接 gdbserver

当前 Buildroot 镜像没有 adbd，板子和 Ubuntu 在同一个 `192.168.10.0/24` 网段，
直接连板子的 1234 端口，不需要 ADB 转发：

```bash
ssh root@192.168.10.50 true     # 先确认网络和 SSH 可达
```

### 3. Ubuntu 上启动交叉 gdb

```bash
GDB=$(find "$HOME/100ask_imx6ull-sdk/ToolChain/arm-buildroot-linux-gnueabihf_sdk-buildroot" \
      -type f -name '*-gdb' | head -n 1)

"$GDB" build-arm-dbg/test_camera_preview
```

gdb 里：

```gdb
set pagination off
set confirm off
target remote 192.168.10.50:1234
b main
c
```

常用断点：

```gdb
b app_run
b capture_pause
b yuyv_to_rgb
b lcd_put_pixel
```

查看变量：

```gdb
p camera_cfg
p vfmt.fmt.pix
p buf.bytesused
p mem_addr
p lcd_var_screeninfo_t
```

注意：

- 远程调试不使用 `r`，用 `c`；
- 程序退出后 gdbserver 结束；
- 当前镜像走 SSH/网络调试，ADB 只适用于原厂镜像；
- 看门狗启用时，主循环停在断点超过约 60s 板子会复位；长时间断点调试需要临时把
  `S99camera` 的启动命令改成 `CAMERA_WATCHDOG=0 ./test_camera_preview ...` 并重启，
  之后再用 `CAMERA_WATCHDOG=0 gdbserver ...` 调试；只在进程启动前设置环境变量有效；
- 程序已由 `S99camera` 自动启动时，再起 gdbserver 会发生摄像头/看门狗冲突；
  调试前先处理运行中的实例。

---

## 已知限制

1. 摄像头实际输出 800×600，LCD 1024×600，居中后左右各 112 像素黑边，正常；
2. 800×600 下摄像头只有 15 fps；640×480 可以到 30 fps；
3. 暗光下自动曝光会主动降帧（30→25→20…），不是丢帧；
4. 触摸屏驱动报的范围是 800×480，实际发的是 1024×600 坐标，代码里用 `touch_set_range()` 覆盖了；
5. `lcd_write_line_rgb888()` 只支持 32bpp，其他 bpp 会直接返回失败；
6. `yuyv_to_rgb()` 没有 `src_stride` 参数，当前仅支持 `bytesperline == width*2`；
7. `yuyv.c` 使用全局 `full` 状态，依赖先调用 `Is_full_range()`；
8. `app_config_t` 同时包含 camera/lcd/log/trans，偏大；
9. `lcd_init()` 会把日志重定向到 `lcd.log`，`lcd_deinit()` 会关闭日志；
10. 切到 800×600 固定要 1.7 s；首帧延迟约 1–1.6 s；
11. 网页推流时本地 LCD 预览暂停（摄像头只能一种格式）；
12. 网页的“拍一张”只回图给浏览器，不写 `images/`；
13. 单客户端、无鉴权、无 HTTPS；
14. iOS Safari 不支持 MJPEG 流，只能看单张；
15. 按键驱动假设 `button-gpios` 正好两个 GPIO；`gpio-keys` 必须 disabled；
16. 改完内核模块必须 `rmmod` 再 `insmod`，否则跑的是旧 `.ko`；
17. `poll revents mismatch` 的 WARN 已经注释掉，日志里不该再出现；
18. 光感驱动占了 `i2c-0` 的 `0x1e` 后，`i2cget` 会报 `EBUSY`，属正常；
19. 自动亮度上电有 1 秒宽限，手动滑动后 30 秒内不自动调；
20. 只有看门狗的主机单测，完整单元测试/CI 计划在 v2.1；没有缩放；设置只存内存，重启回默认（NEVER + 当前 governor）；
21. 采集线程转换时持锁约 14ms，主线程拷帧要等，`draw` 指标因此从 8.6ms 变成约 20ms（口径变化）；
22. 线程版 RSS 比单线程多约 1.44MB（内部 RGB 帧）；640×480@30 下 conv+draw 已贴近 33ms 预算。
23. Buildroot 镜像第一版精简后 134 MiB（rootfs.ext2 128M，分区 4M/128M/500M；p3 500M 仍只在分区表、不在镜像文件里），仍有厂商 LVGL 示例和少量库可继续裁；
24. 正常重启到相机进程约 9.07s（基线 14.65s；为 2026-12-16 精简版数据）；烧写后首次启动约 20.54s（含一次性 SSH host key 生成）；rootfs 与分区均 128M，首次启动不再扩容；
25. 新内核下 eth0 才有 PHY，eth1 打不开；网络使用 eth0 静态 `192.168.10.50/24`；
26. Buildroot 镜像有 OpenSSH/telnet（root 空密码），没有 adbd；部署走串口/SSH；
27. 相机 stop/start 路径偶发 `vunmap_page_range` 警告，尚未解决；
28. 内核没有做裁剪，Buildroot 自定义文件（overlay/patch/defconfig/genimage.cfg）文本已归档在 buildroot/，实际构建仍在 VM 的 SDK 树里；内核裁剪和启动链清理记在 v2.1/后续。
29. 看门狗由应用持有 `/dev/watchdog`，在日志初始化后武装；主循环与 `/stream` 长循环喂狗，不写 magic `'V'`，所以 `S99camera stop`、Ctrl+C、崩溃、`kill -9` 都会在约 60s 后复位；开发期临时关闭用 `CAMERA_WATCHDOG=0`。当前实现不检测“采集线程单独卡死但主循环仍在喂狗”的情况；
30. 当前内核未启用 `CONFIG_WATCHDOG_SYSFS`，`/sys/class/watchdog/watchdog0/{timeout,nowayout}` 不存在；用启动时的 `dmesg`（`imx2-wdt ... timeout 60 sec (nowayout=0)`）查看。

---

## Roadmap

### v0.1（已完成）

- [x] V4L2 YUYV 采集
- [x] YUYV → RGB
- [x] LCD 单帧显示
- [x] 实际 800×600，1:1 显示
- [x] tag `v0.1`

### v0.5（已完成）

- [x] 连续预览
- [x] 双缓冲 + `FBIOPAN_DISPLAY`
- [x] FPS / 耗时 / 丢帧 / VmRSS 统计
- [x] 10 分钟不崩（604 s，9036 帧，0 丢帧）

### W3 优化与适配（已完成）

- [x] YUYV→RGB 定点化（conv 35.1 → 14.0 ms）
- [x] 按行写 framebuffer（draw 30.6 → 8.6 ms）
- [x] CPU 忙占比 98% → 34%
- [x] 640×480@30 验证
- [x] letterbox 居中

### v1.0（已完成）

- [x] 多分辨率（800×600 / 640×480 / 352×288）
- [x] letterbox
- [x] 触摸拍照（左半边）/ 切分辨率（右半边）
- [x] JPEG 存卡（MJPEG 直存）
- [x] OSD（分辨率 / 帧率 / 丢帧）
- [x] 8 小时稳定（610390 帧，0 错误，RSS/fd 不增长）

### v1.5（已完成，tag `v1.5`）

- [x] MJPEG over HTTP（`/stream`）
- [x] 单张 JPEG（`/snapshot.jpg`）和首页（`/`）
- [x] 空连接处理（300ms 超时）
- [x] 延迟实测：800×600 约 311 ms，640×480 约 276 ms
- [x] 开关标签页 10 次稳定
- [x] 1 小时推流：RSS/fd 不增长，dropped 8/26856

### W8–W9 驱动（基本完成）

- [x] `hello_misc`：misc 字符设备 + read/write/ioctl/poll/等待队列
- [x] `button_plat`：platform + input，KEY1=KEY_F1 拍照、KEY2=KEY_F2 切分辨率
- [x] 设备树补丁 `driver/button_plat/lc_button.patch`
- [x] 应用按名字找 `lc-button`，按键已接入主循环
- [x] 背光模块（sysfs，按档）+ 上下滑调亮度
- [x] `ap3216c`：I2C 光感 + IIO，`in_illuminance_input`
- [x] 自动亮度（阈值、迟滞、手动优先）
- [x] 锁定触摸屏（右侧图标，锁后忽略左右分区）
- [x] 设置页：调频策略（governor）、亮屏时长（OK 生效 / BACK 取消）
- [x] 亮屏超时熄屏 + 触摸/按键唤醒（第一下不触发动作）

### v2.0（已完成，2026-12-17 发布）

- [x] 分层重构（app/display/snapshot/keys，测试程序只剩入口）
- [x] 采集线程（相机归 worker，主线程拷帧上屏；单缓冲）
- [x] Buildroot 镜像跑通、开机自启相机（POKY/网络/按键已修）
- [x] Buildroot 精简镜像与启动时间（第一版：134 MiB、rootfs 128M；正常重启 9.07s）
- [x] 看门狗（2026-12-17 真机验证：kill -9 后一分钟内复位，预览/推流超过 2 分钟不复位）
- [x] 发布说明与演示视频（[release-v2.0.md](docs/release-v2.0.md)；视频走 GitHub Release asset）

### v2.1 / 后续

- [ ] 完整单元测试与 CI（目前只有 `watchdog_test`）
- [ ] 多客户端 / 鉴权 / HTTPS
- [ ] 本地预览 + 网页推流同时（先测 libjpeg-turbo 编解码开销）
- [ ] 内核配置裁剪、启动链清理（U-Boot `findtee`/`Unrecognized`、`S09modload` 等）
- [ ] UVC stop/start 的 `vunmap_page_range` 警告
- [ ] 内核/驱动方向：I2C/regmap、V4L2 深入
- [ ] 缩放、相册 / Web 管理、设置持久化（M3 / 后续）

---

## 版本

当前 `v2.0`（2026-12-17 发布），包含 v1.5 的全部功能、W8–W9 驱动、v2.0
分层/采集线程、Buildroot 精简镜像和看门狗。完整发布说明见
[docs/release-v2.0.md](docs/release-v2.0.md)，演示视频见[上方](#演示视频)。

- 能演示：LCD 实时预览、触摸/按键拍照、分辨率轮换、OSD；浏览器打开
  `http://板子IP:8888/` 看连续画面、点“拍一张”；
- 能演示：上下滑调亮度、遮住光感屏幕变暗、手电照变亮；
- 能演示：自写 `hello_misc` 字符设备、`button_plat` 按键驱动、`ap3216c` 光感驱动；
- 能演示：锁定屏、设置页（governor / 亮屏时长）、熄屏后触摸/按键唤醒；
- 能演示：Buildroot 精简镜像开机自启相机（134 MiB，正常重启到相机约 9.07s），看门狗在进程异常退出后触发复位；
- 不能做（v2.1 / 后续）：完整单元测试/CI、本地预览和网页推流同时、多客户端/鉴权/HTTPS、缩放、相册/Web 管理、内核裁剪与启动链清理；
- 已知问题：见上面「已知限制」；
- 构建/运行：见「构建」「运行」两节；
- 数据：8 小时长跑见 `docs/performance.md` 的 2026-11-14 一节，
  网页延迟和 1 小时推流见 2026-11-20 一节，Buildroot 精简见 2026-12-16 一节，
  看门狗验证见 2026-12-17 一节；
- 驱动细节：见 `docs/driver.md`。
- Buildroot 过程、当前镜像、精简结果、看门狗验证和后续计划：见 `docs/buildroot.md`。

---

## 第三方组件与 License

- 本项目自身：**MIT License**，见根目录 `LICENSE.txt`。
- [inih](https://github.com/benhoyt/inih)：BSD-3-Clause，见 `third_party/inih/LICENSE.txt`。
- 100ask i.MX6ULL SDK / 开发板资料：遵循其原始许可。

---

## 致谢

- inih：Ben Hoyt 及贡献者
- 100ask i.MX6ULL 开发板与 SDK
- Linux V4L2 / framebuffer 社区文档
