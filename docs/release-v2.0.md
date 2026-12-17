# LinuxCamera v2.0 发布说明

> 2026-12-17
>
> v2.0 是这个项目第一个完整可交付的版本：在 v1.5 的本地预览、触摸/按键和
> 网页推流基础上，完成了应用分层、采集线程、Buildroot 自建精简镜像和应用内
> 看门狗。尚未完成的增强统一列在文末的 v2.1/后续中，**不属于 v2.0**。

## 演示视频

[![LinuxCamera v2.0 演示视频封面](https://raw.githubusercontent.com/jerson-spec/LinuxCamera/v2.0/docs/pic/v2.0-demo-cover.svg)](https://github.com/jerson-spec/LinuxCamera/releases/download/v2.0/LinuxCamera-v2.0-demo.mp4)

点击封面观看演示视频。视频以 GitHub Release asset 形式发布，文件名使用
`LinuxCamera-v2.0-demo.mp4`。

- Release 页面：<https://github.com/jerson-spec/LinuxCamera/releases/tag/v2.0>
- 演示内容：开机启动到本地预览 → 触摸 / 按键 / 设置 → 浏览器 `/stream` →
  看门狗在异常退出后触发复位。

## v2.0 完成的功能

- **应用架构**：主程序拆成 `app` / `display` / `snapshot` / `keys` / `capture` /
  `watchdog`；相机由采集线程独占，主线程通过 `capture_copy()` 取帧；
- **本地相机**：V4L2 MMAP 采集、YUYV → RGB、framebuffer 双缓冲、800×600@15 /
  640×480@30 / 352×288@30、letterbox、OSD、触摸/按键拍照、JPEG 存卡；
- **调试与体验**：触摸调节背光、AP3216C 自动亮度、锁定屏、设置页（governor /
  亮屏时长）、熄屏与唤醒；
- **网页**：HTTP `/`、`/snapshot.jpg`、`/stream`，单客户端，约 280–310 ms 延迟；
- **自写内核驱动**：`hello_misc`（字符设备/poll）、`button_plat`（platform + input）、
  `ap3216c`（I2C + IIO 光感）以及 DTS 补丁；
- **Buildroot 镜像**：内核、U-Boot、rootfs、设备树和镜像均可自建，开机由
  `/etc/init.d/S99camera` 自启；OpenSSH/telnet 可用，没有 adbd；
- **精简镜像**：rootfs.ext2 128M，整机镜像 134MiB；相比 1.5GB 逻辑基线，启动到相机
  进程从 14.65s 降到 9.07s（该启动数据在 2026-12-16 精简镜像上测得）；
- **看门狗**：应用持有 `/dev/watchdog`，主循环和 `/stream` 长循环喂狗；进程崩溃、
  主循环卡死或 `kill -9` 后由 `imx2-wdt` 触发复位；正常长跑不会误复位；
- **工程文档**：本发布说明、[README](https://github.com/jerson-spec/LinuxCamera/blob/v2.0/README.md)、
  [Buildroot 记录](https://github.com/jerson-spec/LinuxCamera/blob/v2.0/docs/buildroot.md)、
  [板子说明](https://github.com/jerson-spec/LinuxCamera/blob/v2.0/docs/board.md)、
  [架构](https://github.com/jerson-spec/LinuxCamera/blob/v2.0/docs/architecture.md)、
  [性能记录](https://github.com/jerson-spec/LinuxCamera/blob/v2.0/docs/performance.md) 和
  [交接](https://github.com/jerson-spec/LinuxCamera/blob/v2.0/docs/handoff.md)。

## 关键验证

| 项 | 结果 |
|---|---|
| 最终镜像 | `rootfs.ext2` 134,217,728 字节（128M）；整机镜像 140,510,208 字节（134MiB） |
| 最终镜像 sha256 | `9bd5c976af3213c69fa69ca82a37415d6a67afbefb80672ff9bc0425ec4bdd87` |
| 启动 | 正常重启 `camera_start` 14.65s → 9.07s；烧写后首启 20.54s（含一次性 SSH host key） |
| 网页推流稳定性 | 1 小时推流共 26856 帧，RSS/fd 不增长，dropped 8（0.03%） |
| 本地稳定性 | 8 小时运行 610390 帧，0 错误，RSS/fd 不增长 |
| 网页延迟 | 800×600 约 311 ms，640×480 约 276 ms |
| 看门狗（2026-12-17） | `imx2-wdt 20bc000.wdog: timeout 60 sec (nowayout=0)`；`watchdog: armed on /dev/watchdog` |
| 看门狗异常退出 | `kill -9 test_camera_preview` 后一分钟内复位，U-Boot 打印 `Reset cause: WDOG` |
| 看门狗正常路径 | 正常预览、`/stream` 均超过 2 分钟不复位 |
| 主机单测 | `watchdog_test` PASS（临时文件验证 open/write/close，未碰真实硬件） |

其中 8 小时本地长跑和 1 小时推流是 v1.0/v1.5 阶段的历史测试数据；v2.0 最终改动
另外完成了功能回归和看门狗真机验证。`9.07s` 是 2026-12-16 精简版的数据，
加入看门狗后的当前镜像没有单独重测 `camera_start`。

## 构建与烧写

主机上交叉编译：

```bash
cmake -S . -B build-arm \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/toolchain-arm.cmake" \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build-arm -j"$(nproc)"
file build-arm/test_camera_preview     # 应为 ARM
```

主机单测（看门狗模块）：

```bash
cmake -S . -B build-test
cmake --build build-test --target watchdog_test -j"$(nproc)"
./build-test/watchdog_test
```

完整镜像由 Buildroot 构建，步骤、镜像布局和烧写方法见
[docs/buildroot.md](https://github.com/jerson-spec/LinuxCamera/blob/v2.0/docs/buildroot.md) 与
[docs/board.md](https://github.com/jerson-spec/LinuxCamera/blob/v2.0/docs/board.md)。当前镜像默认
开机自启相机；调试走串口或 SSH，路径为 `/root/LinuxCamera`，配置在
`config/{camera.ini,lcd.ini}`，服务脚本为 `/etc/init.d/S99camera`。

## v2.0 不包含（移到 v2.1/后续）

- 完整单元测试套件与 CI（v2.0 只有 `watchdog_test`）；
- 多客户端、鉴权、HTTPS；
- 本地 LCD 预览与网页推流同时进行（仍受摄像头单一输出格式限制）；
- 缩放、相册 / Web 管理、设置持久化；
- 内核配置裁剪里程碑，以及 U-Boot `findtee` / `Unrecognized filesystem type`、
  `S09modload` 演示模块等启动链清理；
- 独立看门狗线程/守护进程；当前看门狗由应用主循环和 `/stream` 循环喂狗；
- UVC stop/start 路径的 `vunmap_page_range` 警告。

## 已知行为与限制

- 看门狗是严格模式：不写 magic `'V'`，所以 `S99camera stop`、Ctrl+C、崩溃、`kill -9`
  都会在约 60s 后复位；开发期可在手动启动时使用 `CAMERA_WATCHDOG=0` 临时关闭；
- 当前实现不检测“采集线程单独卡死但主循环仍正常喂狗”的情况；
- 当前内核未启用 `CONFIG_WATCHDOG_SYSFS`，`/sys/class/watchdog/watchdog0/{timeout,nowayout}`
  不存在；timeout/nowayout 以启动时的 `dmesg` 为准；
- 当前是单客户端 HTTP、无鉴权、无 HTTPS；iOS Safari 只能看 `/snapshot.jpg`；
- 网页推流时本地预览暂停；触摸/按键在推流期间不响应；
- 系统日志时间为未校时的 1970 年时间，不影响功能；
- 启动日志中的 U-Boot `findtee` / `Unrecognized filesystem type` 尚未清理。

## 发布资产

- `LinuxCamera-v2.0-demo.mp4`：演示视频，放在 GitHub Release 的 asset 中；
- 如同时提供烧写镜像，建议以压缩包形式放到 Release asset，并保留上表中的
  sha256 校验值；不要把镜像或视频直接提交进 Git 历史。

## 许可

本项目自身使用 MIT License，见 [LICENSE](https://github.com/jerson-spec/LinuxCamera/blob/v2.0/LICENSE.txt)。
`inih` 使用 BSD-3-Clause，见
[third_party/inih/LICENSE.txt](https://github.com/jerson-spec/LinuxCamera/blob/v2.0/third_party/inih/LICENSE.txt)。

更详细的步骤和背景见：

- [README](https://github.com/jerson-spec/LinuxCamera/blob/v2.0/README.md)
- [docs/handoff.md](https://github.com/jerson-spec/LinuxCamera/blob/v2.0/docs/handoff.md)
- [docs/buildroot.md](https://github.com/jerson-spec/LinuxCamera/blob/v2.0/docs/buildroot.md)
- [docs/architecture.md](https://github.com/jerson-spec/LinuxCamera/blob/v2.0/docs/architecture.md)
- [docs/board.md](https://github.com/jerson-spec/LinuxCamera/blob/v2.0/docs/board.md)
- [docs/performance.md](https://github.com/jerson-spec/LinuxCamera/blob/v2.0/docs/performance.md)
