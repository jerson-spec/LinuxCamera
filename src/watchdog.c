/*
 * 修改（v2.0 看门狗）：Linux watchdog 设备的最小封装。
 *
 * 只做三件事：open、带 EINTR 处理的单字节 write、close。
 * 喂狗字节用 '1' 而不是 magic close 字符 'V'，因此进程退出或被
 * kill -9 后，imx2-wdt 不会停止计时，约 60s 后复位。
 */
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#include "watchdog.h"
#include "log.h"

static const char k_ping_byte = '1';

int watchdog_open(watchdog_t *wd, const char *dev)
{
	int fd;

	if (wd == NULL || dev == NULL) {
		errno = EINVAL;
		return -1;
	}

	wd->fd = -1;
	fd = open(dev, O_WRONLY | O_CLOEXEC);
	if (fd < 0) {
		LOG_ERROR("watchdog: open %s: %s", dev, strerror(errno));
		return -1;
	}

	wd->fd = fd;
	LOG_INFO("watchdog: armed on %s", dev);

	return 0;
}

int watchdog_ping(watchdog_t *wd)
{
	ssize_t n;

	if (wd == NULL) {
		errno = EINVAL;
		return -1;
	}

	if (wd->fd < 0)
		return 0;

	do {
		n = write(wd->fd, &k_ping_byte, 1);
	} while (n < 0 && errno == EINTR);

	if (n != 1) {
		if (n >= 0)
			errno = EIO;
		return -1;
	}

	return 0;
}

void watchdog_close(watchdog_t *wd)
{
	if (wd == NULL || wd->fd < 0)
		return;

	/* 不写 'V'：magic close 被禁用，关闭 fd 只会让驱动停止 ping */
	(void)close(wd->fd);
	wd->fd = -1;
}
