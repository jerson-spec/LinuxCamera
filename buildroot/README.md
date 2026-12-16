# Buildroot 集成文本存档

这里存的是 100ask Buildroot 2020.02.x 里为 LinuxCamera 做的自定义文本，
用于备份、对比和重建；**只放文本，不放二进制**。

来源：`~/100ask_imx6ull-sdk/Buildroot_2020.02.x`，当前精简构建目录 `output-lite/`
（基线 `output-camera/` 保留作回退）。

下表中的路径都相对本目录：

| 本仓库 | Buildroot 树里的位置 | 说明 |
|---|---|---|
| `overlay/` | `board/100ask/nxp-imx6ull/linuxcamera-overlay/` | 只含文本；`test_camera_preview` 和 `*.ko` 不入库；`S05lvgl`/`S98swupdate` 是禁用原厂服务的覆盖 |
| `kernel/0001-dts-lc-button-ap3216c.patch` | `board/100ask/nxp-imx6ull/linuxcamera/` | DTS 补丁，由 `BR2_LINUX_KERNEL_PATCH` 引用 |
| `config/100ask_imx6ull_pro_linuxcamera_defconfig` | `configs/` | 2026-12-16 用 `output-lite/.config` 同步（精简版） |
| `config/config.snapshot` | `output-lite/.config` | 当前精简镜像真实配置的快照 |
| `config/genimage.cfg` | `board/100ask/nxp-imx6ull/genimage.cfg` | 分区布局（p1 4M / p2 128M / p3 500M） |

当前归档对应 2026-12-16 的精简配置：rootfs.ext2 128M，genimage p1/p2 = 4M/128M；
`output-camera/` 的 500M 基线仍保留在 VM 和 git 历史里。

注意：

- 这不是可以直接给 `BR2_ROOTFS_OVERLAY` 用的完整 overlay：缺应用二进制和内核模块；

- `BR2_ROOTFS_OVERLAY` 里还有原厂的 `board/100ask/nxp-imx6ull/rootfs-overlay/systemV`，随 100ask Buildroot 提供，不在本归档内；
- 当前 `.config` 的 `BR2_DEFCONFIG` 指向与项目无关的 stm32mp157 路径（历史遗留），不要据此判断 defconfig 来源；当前真实配置以 `config.snapshot` 为准。
- `driver/button_plat/lc_button.patch` 和这里的 DTS 补丁内容/用途不同，不要混用；
- 拷回 Buildroot 树时保持 `S99camera`、`rcS`、`S05lvgl`、`S98swupdate` 的可执行位，
  shell 脚本和 patch 保持 LF；
- 镜像、rootfs、zImage、dtb、`*.ko`、`test_camera_preview` 都不提交。
