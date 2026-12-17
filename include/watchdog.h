#ifndef CAMERA_WATCHDOG_H
#define CAMERA_WATCHDOG_H

/*
 * 修改（v2.0 看门狗）：应用自己持有 /dev/watchdog。
 *
 * 约定：
 *   - 主循环和 HTTP /stream 的推进循环负责喂狗，保持"独立于相机/显示阻塞"；
 *   - 不写 magic 'V'，关闭 fd 后 imx2-wdt 会停止 ping 并在超时后复位；
 *   - wd.fd < 0 表示未武装（open 失败或 CAMERA_WATCHDOG=0 的开发开关）。
 */

typedef struct {
	int fd;
} watchdog_t;

/* 打开并武装看门狗；失败返回 -1，且 fd 保持 -1 */
int watchdog_open(watchdog_t *wd, const char *dev);

/*
 * 喂一次狗。未武装时是空操作并返回 0；只有写设备失败或参数非法才返回 -1。
 * 失败时不再刷日志，交给超时复位兜底。
 */
int watchdog_ping(watchdog_t *wd);

/* 仅关闭 fd，绝不写 magic 'V'；关闭后硬件继续计时 */
void watchdog_close(watchdog_t *wd);

#endif
