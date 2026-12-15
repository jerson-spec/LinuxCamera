# Buildroot 镜像：过程、现状与精简路线

> 2026-12-15：第一次把 LinuxCamera 做成自己的 Buildroot 镜像。
> 新会话先读 `docs/handoff.md`，再读本文；本文记录当天的时间线、踩坑、
> 当前镜像状态，以及精简镜像 / 启动时间 / 看门狗的计划。

## 0. 一句话现状

- 分支：`buildroot`，基于 master 的 `af3ed3b`；`threading-milestone` 已打到合并提交上；
- 板子已经能跑 **自己构建的 Buildroot 镜像**：内核、设备树、U-Boot、rootfs 和镜像都是 Buildroot 出来的；
- 开机自启已通（`/etc/init.d/S99camera`），POKY 动画、网络、按键的问题都已修掉；
- 当前镜像 `100ask-imx6ull-pro-512d-systemv-v1.img` 约 1.5 GB（稀疏文件，实际占盘约 152 MB），
  rootfs.ext2 500 MB（内容是 ext4，rootfs.ext4 是指向它的符号链接）；分区表声明
  1000M / 1500M / 500M，但镜像文件只写到 p2 内 rootfs 的末尾（见 3.1）；启动到相机画面偏慢；
  按键核对和完整回归已完成；**精简和看门狗还没做**；
- Buildroot 树里的集成改动（overlay、kernel patch、defconfig、genimage.cfg）文本已归档到
  本仓库 `buildroot/`（只文本，二进制不入库，路径对照见 `buildroot/README.md`）；实际构建
  仍在 VM 的 `~/100ask_imx6ull-sdk/Buildroot_2020.02.x`，两边要同步。

## 1. 环境与目标

| 项 | 值 |
|---|---|
| 开发板 | 100ask i.MX6ULL Pro（14x14 EVK，eMMC 启动） |
| 原厂内核 | Linux 4.9.88，100ask 定制 |
| Buildroot | `~/100ask_imx6ull-sdk/Buildroot_2020.02.x` |
| 实际构建目录 | `output-camera/`（独立的 `O=` 目录，旧的原厂 `output/` 没动） |
| 目标 | 自建 rootfs + 开机自启 + 可控制/可精简的镜像 |
| 这次没做的事 | 内核移植、内核裁剪（用的是 100ask 的 4.9.88 BSP + DTS 补丁，内核 config 没动） |

这里说的**移植**是把内核/驱动适配到新的板子或 SoC；**裁剪**是通过内核 menuconfig
去掉不用的驱动和子系统来减小 zImage、模块和启动时间。本项目板子已有 100ask 的
BSP，所以没有做移植；内核裁剪这次也没做，只改了 DTS。

## 2. 操作时间线

### 节点 0：摸 SDK 和板子

**操作**

```bash
ls ~/100ask_imx6ull-sdk/
ls ~/100ask_imx6ull-sdk/Buildroot_2020.02.x/configs/
# 板子上：
cat /proc/cmdline          # root=/dev/mmcblk1p2
uname -r                   # 4.9.88
cat /proc/device-tree/model
ls /etc/init.d/
```

**现象/结论**

- SDK 里 Buildroot 2020.02.x、Linux-4.9.88、U-Boot、BusyBox、工具链都在；
- 板子根文件系统在 **eMMC 第二个分区**（`/dev/mmcblk1p2`），`/boot` 不是独立挂载点，
  zImage 和设备树就放在 `/boot` 里；
- 原厂 rootfs 672 MB / 772 MB，几乎满了；init.d 里有 dbus、network-manager、
  pulseaudio、mosquitto、swupdate、sshd、telnet、adbd 等一堆服务；
- 原厂镜像分区是 `100M / 800M / 50M`（p1/p2/p3），和 Buildroot SDK 里的
  `genimage.cfg` 不一致。

**踩坑**：有一轮把 `/proc`、`/etc/init.d`、`mount` 的命令跑在了 Ubuntu 虚拟机上，
结果看到 Ubuntu 的服务列表。以后分清 **VM 命令** 和 **板子命令**。

### 节点 1：选配置——core 不是“没有内核”

**操作**

```bash
grep -E '^BR2_(INIT|LINUX_KERNEL|TARGET_UBOOT|PACKAGE_QT5|ROOTFS_POST)' \
     configs/100ask_imx6ull_pro_ddr512m_systemV_*_defconfig
```

**现象/问题**

- `..._qt5_defconfig` 是出厂完整配置：BUSYBOX init、内核、U-Boot、Qt5、librsync；
- `..._core_defconfig` 直接 grep 看不到内核，看起来像只做 rootfs；但它里面是
  `#include "100ask_imx6ull_Kernel.config"`、`#include "100ask_imx6ull_Bootloaders.config"` 等；
  Buildroot 的 `utils/defconfig_hook.py` 会展开这些 include；
- core 展开后是 SYSV init、有内核和 U-Boot，共 326 条 `BR2_PACKAGE_*` 配置。

**结论**：core 是完整、偏精简（但不是极简）的基准，选它；qt5 不用。

### 节点 2：DTS 补丁与第一次构建

**操作**

1. 对比 Buildroot 内核树和 SDK 内核树的 DTS：

   ```bash
   diff -u output/build/linux-origin_master/arch/arm/boot/dts/100ask_imx6ull-14x14.dts \
           ~/100ask_imx6ull-sdk/Linux-4.9.88/arch/arm/boot/dts/100ask_imx6ull-14x14.dts
   ```

   补丁包括：`lc_button`、`ap3216c@1e`、`dht11`（实验节点）、禁用 `gpio-keys`、
   key1/key2 pinctrl。生成补丁放到：

   ```text
   board/100ask/nxp-imx6ull/linuxcamera/0001-dts-lc-button-ap3216c.patch
   ```

   在 defconfig/.config 里设置 `BR2_LINUX_KERNEL_PATCH` 指向它。

2. 创建独立输出目录（不动原厂 `output/`）：

   ```bash
   make O=output-camera 100ask_imx6ull_pro_ddr512m_systemV_core_defconfig
   ```

3. 构建中依次遇到：

   | 现象 | 原因 | 处理 |
   |---|---|---|
   | libical configure 报 `Compatibility with CMake < 3.5...` | 主机 CMake 4.x 移除了旧策略兼容 | 换 CMake 3.x，或 `export CMAKE_POLICY_VERSION_MINIMUM=3.5`；二者选一 |
   | swupdate 编译 `librsync.h: No such file` | 手册 §6.5.1 也提醒过 core 要选 librsync | menuconfig 打开 `BR2_PACKAGE_LIBRSYNC`，删掉 `output-camera/build/swupdate-2019.11` 重编 |
   | `make savedefconfig BR2_DEFCONFIG=...` 卡死 | 100ask 的 defconfig hook 在 `O=` 下执行 `grep "#include" > .split` 少了文件名，grep 等标准输入 | 不要再用 `savedefconfig`；改完 `.config` 直接 `cp output-camera/.config configs/...defconfig` |
   | genimage 警告 `no sub-section title/index for 'config'` | libconfuse 的已知提示 | 忽略；镜像仍能生成 |
   | genimage 到 `writing MBR` 后看起来不动 | 之后在静默写分区数据，不是卡死 | 等它写完，检查 `output-camera/images/*.img` |

**结果**

- `output-camera/images/` 有 `zImage`、三个 dtb、`u-boot-dtb.imx`、`rootfs.ext2`（500M）、
  `rootfs.tar`、`100ask-imx6ull-pro-512d-systemv-v1.img`（1.5G）等；
- `output-camera/target/boot/` 里有 zImage 和 dtb；
- 用 `dtc` 反编 `100ask_imx6ull-14x14.dtb` 能看到 `lc_button`、`ap3216c@1e`，说明补丁生效。

### 节点 3：烧写与第一版启动

**操作**

```text
files/emmc.img        ← output-camera/images/100ask-imx6ull-pro-512d-systemv-v1.img
files/u-boot-dtb.imx  ← output-camera/images/u-boot-dtb.imx
```

启动拨码切 USB 模式（手册表格 `X X OFF ON`），整机烧写；烧完切回 EMMC
（`OFF OFF ON OFF`）。

**现象**

- 串口显示内核 4.9.88、Buildroot 镜像启动，rootfs 在 `/dev/mmcblk1p2`；
- 第一次启动做了 rootfs 扩容（500M 镜像 → 1500M 分区，`resize2fs` 约 3 秒）；
- 开机后有 POKY + 进度条；相机程序没起来；`/etc/init.d` 有大量无关服务。

**注意**：`write_all.clst` 会先写 `emmc.img`，再写 `files/u-boot-dtb.imx`。
**两个文件都要替换**，只换 `emmc.img` 会把旧 U-Boot 写回去。原厂镜像备份要留一份。

### 节点 4：POKY、权限、网络

#### 4.1 相机程序 Permission denied

- 现象：`/etc/init.d/S99camera: line 8: ./test_camera_preview: Permission denied`；
  `camera.log` 不存在；
- 原因：从板子 `adb pull` 下来的二进制是 0644，没有执行位；
- 解决：在 overlay 里 `chmod +x root/LinuxCamera/test_camera_preview`。以后从板子
  拉回来的可执行文件都要重新 `chmod +x`。

#### 4.2 POKY 开机画面

- 现象：屏幕一直是 POKY + 进度条，相机程序起来后也被盖住；
- 原因：厂商 `rcS` 里有 `psplash -n &`，PSplash 占用 `/dev/fb0`；
- 解决：`linuxcamera-overlay/etc/init.d/rcS` 用厂商 rcS 复制一份并 `sed '/psplash/d'`，
  覆盖掉厂商的 rcS；`S99camera` 里保留 `killall psplash` 做兜底。

#### 4.3 网络 ping 不通

- 现象：`/etc/network/interfaces` 一开始配的是 `eth1`，`ip link set eth1 up` 报
  `RTNETLINK answers: No such device`；`ip addr` 中 eth1 有 IP 但状态 DOWN；
  板子 `ifconfig` 只剩 lo；
- 关键日志：`ip link set eth0 up` 时内核出现
  `Generic PHY 20b4000.ethernet-1:01: attached PHY driver`；
  **这个内核下 eth0 才是有 PHY 的口**，eth1 打开失败（没有 PHY 绑定）；
- 旧 debug-log 里“用 eth1”是原厂内核时期的结论，不能沿用；
- 解决：overlay 的 `/etc/network/interfaces` 改成 `eth0` 静态
  `192.168.10.50/24`；网线插到 eth0 对应的物理网口。之后 VM 能 ping 通板子。

#### 4.4 新镜像的登录方式

- 镜像打开 OpenSSH（`PermitRootLogin yes`、`PermitEmptyPasswords yes`，
  root 密码为空），有 telnet，**没有 adbd**；
- 板子还接串口（`ttymxc0`，115200），串口最稳；网络通了以后也可以 `ssh/scp root@192.168.10.50`；
- 因此部署方式从 ADB 换成了串口 / SSH。

### 节点 5：按键问题（最绕的一处）

**背景**：`button_plat` 驱动原来的逻辑是双边沿中断，读 GPIO 电平后与
`last_state` 比较，按下沿做 20ms 去抖。

#### 5.1 现象：上电前几分钟按键完全没反应

- 每次上电后的前几分钟，按 KEY1/KEY2 没反应；过一段时间（或执行那串
  `dmesg -c > /dev/null`、按几次、`dmesg | tail -40` 之后）就恢复正常；
- `lsmod` 里 `button_plat` 已加载；`/proc/interrupts` 的 `lc-button` 计数
  会随着按下增长；`dmesg` 里没有 `evbug` 的按键事件；
- `camera.log` 的 `fps:` 行一直在更新，app 本身没有卡住。

#### 5.2 第一次错误推断和错误修改

- 当时以为“中断里读到的 GPIO 电平一直是同一个值”，把驱动改成：
  只申请下降沿中断，不再读电平，每次中断直接上报 `press(1) + release(0)`；
- 结果：**老现象没变**（因为还有一个 5 分钟的坑），而且一次按键触发两次切分辨率
  （松开沿/机械抖动被当成新的按下）；
- 这个改动没有提交，后来全部撤回。

#### 5.3 真正原因：jiffies 初值不是 0

- Linux 内核启动时 `jiffies` 的初值是 `INITIAL_JIFFIES = -300*HZ`，大约 **5 分钟后**
  才回绕到 0；
- 驱动里每个按键的 `last_jiffies` 初始为 0，中断里判断：

  ```c
  if (pressed &&
      time_before(jiffies, b->last_jiffies + msecs_to_jiffies(20)))
      return IRQ_HANDLED;
  ```

  上电前 5 分钟内 `jiffies` 是一个接近 `ULONG_MAX` 的大数，`time_before(jiffies, 20ms)`
  恒为真，每次按下都被当作“还在去抖窗口内”丢掉；等 jiffies 回绕后恢复正常；
- 这解释了：中断计数增长、没有 input 事件、前几分钟无效、过一会儿突然恢复；
  `dmesg -c` 只是时机巧合（不是命令治好了）。

#### 5.4 最终修复

`driver/button_plat/button_plat.c` 恢复原结构（双边沿、读电平、`last_state`），
只在 probe 里对每个按键加：

```c
b->last_jiffies = jiffies;
```

以及解释根因的注释。这样第一次按下不会被“初始 0 + jiffies 偏移”误判为去抖；
电平状态机保持原来的按下/松开语义，不会出现一次按下两次事件。

**验证**：上板后按键恢复正常，一次按下只触发一次动作。按键修复后的最终模块：

```bash
cd ~/LinuxCamera/driver/button_plat
make clean
make KDIR=~/100ask_imx6ull-sdk/Buildroot_2020.02.x/output-camera/build/linux-origin_master \
     CROSS_COMPILE=~/100ask_imx6ull-sdk/Buildroot_2020.02.x/output-camera/host/bin/arm-buildroot-linux-gnueabihf-
```

> 注意：如果只是 `scp` 新 `.ko` 到板子热替换，**镜像里可能还是上一版（会双触发）**。
> 重新烧写前必须把新 `button_plat.ko` 放进 overlay 并再 `make O=output-camera` 一次。

### 节点 6：遗留现象

- 内核日志里偶尔出现：

  ```text
  WARNING: CPU: 0 PID: 294 at mm/vmalloc.c:69 vunmap_page_range+0xe8/0x144
  ```

  PID 是 `test_camera_preview`；现象上通常出现在拍照/切分辨率等调用
  `camera_stop()` 的地方（UVC 的 vmalloc 缓冲区回收），**还没解决**；
- `S05lvgl`、`S30dbus`、`S35resize`、`S50pulseaudio`、`S50sshd`、`S50telnet`、
  `S50mosquitto`、`S98swupdate` 等服务还在；精简时要处理；
- 镜像大、启动慢，见第 3、4 节。

## 3. 当前镜像实际是什么样

### 3.1 文件与分区

```text
output-camera/images/
  zImage                                    ~7.6 MB
  100ask_imx6ull-14x14.dtb                  ~38 KB
  rootfs.ext2                               500 MB（实际文件，内容是 ext4）
  rootfs.ext4                               -> rootfs.ext2（符号链接）
  rootfs.tar                                ~132 MB
  u-boot-dtb.imx                            ~511 KB
  bootfs.ext4                               16 MB（genimage 没用到）
  100ask-imx6ull-pro-512d-systemv-v1.img    ~1.5 GB（1,574,962,176 字节；稀疏文件，实际占盘约 152 MB）
```

`genimage.cfg` 的当前布局：

```text
u-boot      offset 1024, 2M
rootfs-1    1000M   没有 image（空分区）
rootfs-2    1500M   image = rootfs.ext4
userdate    500M
```

`/boot` 在 rootfs（rootfs-2）里，内核命令行是 `root=/dev/mmcblk1p2`（板子
`/proc/cmdline` 实际是 `console=ttymxc0,115200 root=/dev/mmcblk1p2 rootwait rw`）。
第一次启动时 rootfs 会从 500M 扩到 1500M（`resize2fs`）。

2026-12-15 核对镜像文件本身（VM 上 `stat` / `du` / `fdisk -l` / `file`）：

- `.img` 是稀疏文件：逻辑大小 1,574,962,176 字节，`du -h` 只占约 152M；
- `fdisk -l` 能看到 1000M / 1500M / 500M 的三块分区，但文件只写到 p2 中 `rootfs.ext2`
  的末尾：p2 起始偏移 1,050,674,176 字节 + `rootfs.ext2` 524,288,000 字节 =
  1,574,962,176 字节。也就是说 p2 后面的 1000M 和 p3 的 500M 不在镜像文件里，只在分区表里；
- 板子 `/proc/partitions` 看到 p1 / p2 / p3 = 1000M / 1500M / 500M；首启 `resize2fs`
  把 500M 的 ext4 扩到 p2 的 1500M；
- `rootfs.ext2` 虽然叫 ext2，`file` 看到的是 ext4 文件系统数据；`rootfs.ext4` 是指向
  `rootfs.ext2` 的符号链接。

### 3.2 overlay 里的文件

`board/100ask/nxp-imx6ull/linuxcamera-overlay/`：

```text
etc/init.d/S99camera
etc/init.d/rcS                 # 厂商 rcS 去掉 psplash
etc/network/interfaces         # eth0 static 192.168.10.50/24
root/LinuxCamera/test_camera_preview
root/LinuxCamera/config/camera.ini
root/LinuxCamera/config/lcd.ini
root/LinuxCamera/driver/button_plat.ko
root/LinuxCamera/driver/ap3216c.ko
```

`S99camera`：

```sh
#!/bin/sh
case "$1" in
start)
    insmod /root/LinuxCamera/driver/button_plat.ko 2>/dev/null
    insmod /root/LinuxCamera/driver/ap3216c.ko 2>/dev/null
    killall psplash 2>/dev/null
    sleep 1
    cd /root/LinuxCamera || exit 0
    mkdir -p images
    ./test_camera_preview >/root/camera.out 2>&1 &
    ;;
stop)
    killall test_camera_preview 2>/dev/null
    ;;
esac
exit 0
```

`interfaces`：

```text
auto lo
iface lo inet loopback

auto eth0
iface eth0 inet static
    address 192.168.10.50
    netmask 255.255.255.0
```

`rcS` 的来源：

```bash
sed '/psplash/d' board/100ask/nxp-imx6ull/rootfs-overlay/systemV/etc/init.d/rcS \
    > board/100ask/nxp-imx6ull/linuxcamera-overlay/etc/init.d/rcS
```

### 3.3 启动过程观察

板子启动时能看到的阶段：

1. U-Boot 读 `u-boot-dtb.imx`，加载 `zImage` 和 dtb；
2. 内核启动约 4 s 后开始跑 init；
3. `S10udev`、`S35resize`、`S40network`、各种 `S50*`/`S98swupdate`；
4. 最后 `S99camera` 加载模块并启动相机。

已有日志中的时间（都不是用秒表统一测的，后面要重测）：

- 第一次烧写后的启动日志里，`S99` 加载模块在 **约 34 s**（首次启动还有 SSH host key
  生成和 rootfs 扩容）；
- 后续启动的 `camera.log` 中 `button:` 行在 **约 14.9 s**；
- 当前镜像里还包含大量无关服务和包，启动到相机的时间明显偏长。

### 3.4 已经在 Buildroot 镜像上确认过的功能

- 屏幕自动出相机预览（没有 POKY）；
- 相机拍照 / 切分辨率（按键问题修好后）；
- 触摸、滑动亮度、锁定、设置页；
- 网络（eth0、静态 IP、ping / SSH 通道）；
- 2026-12-15 已完成按键核对和完整回归：最终镜像中的按键模块正常，相机各功能正常。

## 4. 精简镜像与启动时间

### 4.1 先把“内核裁剪/移植”说清楚

- **移植**：把内核适配到一块新板子/新 SoC。本项目用的就是 100ask 的 4.9.88 BSP，
  只打了 DTS 补丁（lc_button、ap3216c 等），所以**没有做内核移植**；
- **裁剪**：通过内核 menuconfig 去掉不用的驱动/子系统，减小 zImage 和模块，
  也让启动更干净。这次**没有做内核裁剪**，用的是 100ask 的 `100ask_imx6ull_defconfig`；
- 内核裁剪对镜像体积的帮助不如 rootfs 大：zImage 现在约 7.6 MB，rootfs 是 500 MB；
  启动时间的大头也在 rootfs 服务和首启流程。先把 rootfs/服务/分区搞定，再考虑内核裁剪。

### 4.2 当前 1.5 GB 是怎么来的

1. `genimage.cfg` 声明了 1000M（空）+ 1500M rootfs + 500M userdata，分区表合计约 3 GB；
   但输出的 `.img` 是稀疏文件，只写到 p2 中 `rootfs.ext2` 的末尾（逻辑大小约 1.5 GB，
   实际占盘约 152 MB），p2 尾部 1000M 和 p3 500M 不在文件里（见 3.1）；
2. core 配置虽然有 326 个包的选项，但包含大量与相机无关的东西（pulseaudio、
   bluez/alsa、gdb、strace、mosquitto、swupdate、openssh/telnet、dnsmasq、
   modem-manager、dbus 等），rootfs 没有真正瘦身；
3. 首次启动把 500M 的 ext4 扩到了 1.5G 分区，`resize2fs` 又吃了几秒。

### 4.3 MB 级别能不能做到

可以，但要先把目标定清楚：

- **整机镜像 100–250 MB**：可以作为第一个目标，主要是裁剪 rootfs 包、
  缩小 `BR2_TARGET_ROOTFS_EXT2_SIZE`、把 genimage 里空着的 1000M 分区缩小
  （不要删掉它，rootfs 必须仍是第 2 个分区）；
- **整个镜像 < 100 MB**：要看保留多少东西。保留 glibc、udev、SSH、内核模块的话
  会更紧；需要进一步砍包、砍内核模块，甚至换 musl/squashfs，但不是当前最优先的事；
- 当前镜像的逻辑大小约 1.5 GB，**不是 rootfs 真有 1.5 GB**：它等于 U-Boot 2M +
  1000M 空 p1 的偏移 + p2 开头 500M 的 rootfs；分区表里另外声明的 p2 尾部 1000M
  和 p3 500M 不在文件里。实际占盘只有约 152 MB（稀疏文件）。精简时要同时看
  `fdisk -l` 的分区表和 `rootfs.ext2` 大小，不能只看 `.img` 的 `ls -l` 大小。

另外要区分“压缩”和“精简”：把 `emmc.img` 直接 gzip 会小很多（大量空分区/空块），
但解压后仍是 1.5 GB，启动时间不变，烧写工具也只认原始 img。真正要解决的是
rootfs 包、ext2 大小、分区声明和启动服务。

### 4.4 启动时间能显著缩短吗

可以，但不要期待和镜像体积同比例缩小。启动慢的主要来源：

- 首启的 rootfs 扩容（约 3.4 s，只发生一次）；
- SSH 首次 host key 生成（只发生一次）；
- 一堆不用的服务（蓝牙、pulseaudio、mosquitto、swupdate、dbus、modem-manager 等）；
- S99camera 排在最后，所有服务都跑完才轮到相机；
- rootfs 文件多、udev 冷插拔、模块加载。

在没有实测基线前不要写“缩短到 X 秒”的目标；正确做法是先量：
串口时间戳从内核第一条到 S99camera 启动（或第一帧预览）。

### 4.5 精简路线（建议按顺序）

#### 第 0 步：留基线、量数据

```bash
cd ~/100ask_imx6ull-sdk/Buildroot_2020.02.x
du -sh output-camera/target
du -sh output-camera/images/*
du -sh output-camera/target/usr/{bin,sbin,lib} output-camera/target/lib/modules 2>/dev/null
ls -lh output-camera/images/100ask-imx6ull-pro-512d-systemv-v1.img
```

保存当前 img，真机上用串口记录启动时间；以后 slim 版要和它对比。

#### 第 1 步：把当前配置/overlay/补丁固定下来（2026-12-15 已完成）

文本已归档到仓库 `buildroot/`（路径对照见 `buildroot/README.md`），只文本，二进制不入库。
下面是最初的复制步骤；以后 Buildroot 树里有改动时按同样思路同步。

在 VM 上（LinuxCamera 仓库路径按实际）：

```bash
cd ~/LinuxCamera
mkdir -p buildroot/overlay/etc/init.d buildroot/overlay/etc/network \
         buildroot/kernel buildroot/config

BR=~/100ask_imx6ull-sdk/Buildroot_2020.02.x
cp $BR/board/100ask/nxp-imx6ull/linuxcamera-overlay/etc/init.d/S99camera buildroot/overlay/etc/init.d/
cp $BR/board/100ask/nxp-imx6ull/linuxcamera-overlay/etc/init.d/rcS     buildroot/overlay/etc/init.d/
cp $BR/board/100ask/nxp-imx6ull/linuxcamera-overlay/etc/network/interfaces buildroot/overlay/etc/network/
cp $BR/board/100ask/nxp-imx6ull/linuxcamera/0001-dts-lc-button-ap3216c.patch buildroot/kernel/
cp $BR/configs/100ask_imx6ull_pro_linuxcamera_defconfig buildroot/config/
cp $BR/output-camera/.config buildroot/config/config.snapshot
cp $BR/board/100ask/nxp-imx6ull/genimage.cfg buildroot/config/
```

注意：overlay 里的二进制（`test_camera_preview`、`.ko`）**不要进仓库**；上面只拷文本。
`100ask_imx6ull_pro_linuxcamera_defconfig` 和 `config.snapshot` 已在 2026-12-15 用当前
`output-camera/.config` 同步；以后 Buildroot 树里改了配置，要按这个流程重新同步。

#### 第 2 步：做一个“瘦身 defconfig”

不要直接在现有 `output-camera/.config` 上关包然后继续用旧 target：Buildroot
禁用包**不会自动删掉已装进 target 的文件**，镜像里会残留。正确做法是：

- 复制一个新的 defconfig / 配置；
- `make O=output-lite ...` 从干净目录重新构建；
- 源码下载缓存 `dl/` 还会复用，但工具链、内核、包要重编，这是为“干净 rootfs”
  付的必要代价。`output-camera/` 保留作回退，不要 `make clean` 它。

可以直接拿当前可用的 `.config` 当起点（它比旧的 linuxcamera_defconfig 更准）：

```bash
cd ~/100ask_imx6ull-sdk/Buildroot_2020.02.x
cp output-camera/.config configs/100ask_imx6ull_pro_linuxcamera_defconfig
make O=output-lite 100ask_imx6ull_pro_linuxcamera_defconfig
make O=output-lite menuconfig          # 在这里关包
make O=output-lite -j"$(nproc)"        # 干净构建
```

手工或用 `make O=output-lite menuconfig` 去掉明显不用的包。优先检查：

- `PULSEAUDIO`、`ALSA_UTILS`/`ALSA_LIB`（相机不需要音频）；
- `BLUEZ5_UTILS`/`BLUEZ_ALSA`；
- `MOSQUITTO`；
- `SWUPDATE`（当前没有 OTA 流程）；
- `GDB`、`STRACE`、`VALGRIND` 等调试工具；
- `NETWORK_MANAGER`、`DBUS`（网络已经走 `/etc/network/interfaces` + `ifup`，
  但要确认 `S40network`/`ifup` 的来源没被一起关掉）；
- `OPENSSH`、`TELNET`、`DNSMASQ`、`MODEM_MANAGER`、`BLUETOOTH` 等；
  开发阶段可以保留 SSH 一个调试口，最终发布再决定；
- `S05lvgl`、厂商示例服务和不需要的内核模块，确认没有屏幕控制冲突后再删。

保留的底线：BusyBox、glibc、eudev（设备节点）、网络配置、内核对 UVC / fb / input /
I2C / IIO / cpufreq / watchdog 的支持，以及 V4L2/按键/光感相关模块。

#### 第 3 步：缩 rootfs.ext2 和 genimage 分区

1. 先看 target 实际大小，再把 `BR2_TARGET_ROOTFS_EXT2_SIZE` 从 **500M** 降到刚够用的值；
2. 修改 `board/100ask/nxp-imx6ull/genimage.cfg`：
   - `u-boot` 偏移不要动；
   - **保持 rootfs 是第 2 个分区**，内核命令行 `root=/dev/mmcblk1p2` 和 U-Boot
     加载 `/boot` 的路径都和它关联；
   - 当前那个 1000M 空 `rootfs-1` 没必要这么大，可以缩；`rootfs-2` 与 ext2 大小匹配；
     `userdate` 按需要缩；
   - 不要改分区顺序编号，先确认 U-Boot 的 boot script/env 仍然从 p2 读 `/boot`；
3. 如果 ext2 大小和分区大小一致，首启就不需要 `resize2fs`；可以评估去掉 `S35resize`；
4. 重新生成镜像时，会看到 `genimage.cfg` 里的 `no sub-section title/index for 'config'`
   提示，属正常；产物体积应随分区变小。

#### 第 4 步：启动顺序和快启动

- 精简包后，无关的 `S30dbus`、`S50pulseaudio`、`S50mosquitto`、`S98swupdate` 等会消失；
- 可以评估把 `S99camera` 提前到网络之后（例如 `S45camera`），让相机不再等所有服务。
  前提：`udev`、模块、fb、input、I2C 已就绪；网络可以先起来，相机绑定 0.0.0.0 即可；
- 首启 SSH host key 生成只发生一次，后续启动不受影响；
- 这些改动要和“精简包”一起测，别在同一个版本里混太多变量。

#### 第 5 步：内核裁剪（可选，后做）

- 用 kernel config fragment / `100ask_imx6ull_defconfig` 的派生配置关掉不用的：
  Wi-Fi/蓝牙/音频/CAN/红外/传感器/未用文件系统等；
- 必须保留：USB UVC、V4L2、fb/LCD、pinctrl/GPIO、input、I2C、IIO、cpufreq、
  watchdog、eMMC/ext4、串口；还要保留 DTS 补丁；
- 内核裁剪后要重编 zImage/dtbs/modules 并重新打包；
- 注意：内核改动会影响 `vermagic`，**`button_plat.ko`、`ap3216c.ko` 必须跟着重编**。

#### 第 6 步：量化结果

- 记录：img 大小、rootfs.ext2 大小、从串口上电到相机第一帧的时间；
- 记录：启动日志中各个 S 脚本的时间点，找出新的耗时点；
- 更新 `docs/performance.md` 和本文件；
- 才考虑给 `v2.0` 打标签 / 写 release。

### 4.6 是否必须“从头再 make”

- **要得到可信的精简 rootfs，建议做一次干净构建**（新 `O=output-lite`）；否则旧包文件
  残留在 target，大小和启动服务都会“看起来没变”；
- 这不是要把当前 `output-camera` 删掉：它保留作回退，`dl/` 缓存也复用；
- 干净构建会重编工具链、内核和包；请预留时间，并且不要在构建中反复改配置；
- 只调整分区大小/overlay/启动顺序可以在现有 `output-camera` 里增量做，但那不算
  真正的“包精简”。

## 5. 看门狗和剩余任务

### 5.1 看门狗（下一步之后）

- 内核已探测到 `imx2-wdt 20bc000.wdog`，默认超时约 60 s；设备是 `/dev/watchdog`；
- 目标：应用挂掉或主循环停住，板子自动复位；
- 设计时要考虑：
  - 拍照、切分辨率、HTTP 推流可能阻塞主线程/采集线程，不能在这些期间停喂狗；
  - 喂狗最好放在一个不会被长时间阻塞的地方（独立线程/守护进程，或采集线程主循环）；
  - `S99camera` 启动时打开 watchdog，退出时不要无意“magic close”关闭它；
  - 测试：`kill -9 test_camera_preview`，确认会在超时内复位；正常运行几小时不复位；
- Buildroot 里可以用 BusyBox watchdog 或自写喂狗；先做最小可用版本，别和精简混在一起。

### 5.2 其余剩余项

按键核对、完整回归和 Buildroot 文本归档已在 2026-12-15 完成，剩下的是：

1. 精简 rootfs / 分区 / 启动时间（第 4 节）；
2. 看门狗（第 5.1 节）；
3. 单元测试（`config`、`yuyv`、`autolight` 等）；CI 可选；
4. 设计文档/README 收尾；发布 `v2.0`（先不发布，等镜像精简+看门狗）；
5. 产品 M3：相册 / Web 管理、设置持久化（可选）；
6. v2.0 之后的多客户端 / 鉴权 / HTTPS；
7. 双端预览（先做 libjpeg-turbo 编解码实验；三槽环 + wake pipe 设计见
   `docs/refactor-v2.md` 第 8 节）；
8. 未解决的 `vunmap_page_range` 警告（UVC stop/start 路径）单独查。

## 6. 常用命令

### 构建/增量重建

```bash
cd ~/100ask_imx6ull-sdk/Buildroot_2020.02.x

# 不要在现有 .config 上再用 savedefconfig（见节点 2）
make O=output-camera -j"$(nproc)" > build-camera.log 2>&1

# 构建后检查
tail -40 build-camera.log
ls -lh output-camera/images/
```

### 改 overlay 后

```bash
BR=~/100ask_imx6ull-sdk/Buildroot_2020.02.x
$BR/... # 按需修改 overlay
make O=output-camera -j"$(nproc)"
```

Buildroot 每次都会重新执行 target-finalize/overlay 和 genimage；改 overlay 不需要重编包。
禁用包则要按第 4 节做干净构建。

### 编译按键模块

```bash
cd ~/LinuxCamera/driver/button_plat
make clean
make KDIR=~/100ask_imx6ull-sdk/Buildroot_2020.02.x/output-camera/build/linux-origin_master \
     CROSS_COMPILE=~/100ask_imx6ull-sdk/Buildroot_2020.02.x/output-camera/host/bin/arm-buildroot-linux-gnueabihf-
```

### 烧写

- 工具包：`D:\BaiduNetdiskDownload\02_100ask_imx6ull_pro_2022.08\02_开发工具\`
  下的 `100ask_imx6ull_pro开发板系统烧写工具_支持ADB.zip`（或同目录普通版）；
- 新解压一份，覆盖 `files/emmc.img` 和 `files/u-boot-dtb.imx`（两个都要），
  保留原厂备份；
- 拨码 USB：`X X OFF ON`；上电前不要插 SD 卡；烧完拨 EMMC：`OFF OFF ON OFF`；
- 串口 `ttymxc0`，115200，root 空密码；网络起来后可以
  `ssh root@192.168.10.50` / `scp`。

### 检查当前板子镜像

```bash
# 板子上
lsmod | grep -E 'button_plat|ap3216c'
cat /sys/class/net/eth0/carrier
ip addr show eth0
cat /proc/bus/input/devices | grep -A6 lc-button
tail -20 /root/LinuxCamera/camera.log
```

## 7. 新会话接手前要做什么

1. 按键核对、完整回归和 Buildroot 文本归档已在 2026-12-15 完成；接下来从精简/启动时间继续；
2. 如果 Buildroot 树里有新的 overlay/补丁/配置改动，按第 4.5 节第 1 步同步回仓库 `buildroot/`；
   只同步文本，镜像和 `.ko`/可执行文件不要进仓库；
3. 更新 `docs/handoff.md`、`docs/roadmap.md`、`docs/performance.md` 的状态；
4. `git status` 确认本仓库只包含源码/文档修改；
5. 下一次清理时从 `output-lite` 新目录开始，保留 `output-camera` 当前可用镜像作为回退；
6. 新会话先读 `docs/handoff.md`，再读本文；VM 上的 Buildroot 目录和板子在串口/SSH 中都可能仍在，
   以现场状态为准。

### 7.1 提交、tag 和 release 建议

- 按键驱动修复单独一个 commit：`driver: initialize last_jiffies to fix button debounce lockout`。
  之前“只按下降沿直接上报”的实验没有提交，最终和 HEAD 的差异只有 `last_jiffies`
  初始化和注释，不需要拆成“加改动 + 回退”两个提交；
- 文档单独一个 commit，不要和驱动混在一起：`docs: record Buildroot bring-up, image state, and slim plan`；
  `.gitignore` 可以放这个提交，也可以单独一个 `build: ignore image artifacts`；
- Buildroot 的 overlay / kernel patch / defconfig / genimage.cfg 文本归档单独一个 commit；
  镜像、rootfs、zImage、dtb、u-boot-dtb.imx、`.ko`、可执行文件都不要进 git；
- 当前只适合打里程碑标签，例如 `buildroot-image-milestone`，不要叫 `v2.0`；
  `v2.0` 等精简、启动时间和看门狗都过了再打（完整回归已于 2026-12-15 通过）；
- 二进制发布走 GitHub Releases / 网盘，release 资源用压缩包（如 `emmc.img.gz`），
  不要把 img 塞进 git 历史；发版前留 SHA256。
