/*
 * 修改（v2.0 拆分）：拍照链路。
 *
 * camera_grab_jpeg()：切 MJPEG 抓一帧到内存，再切回 YUYV；
 * snapshot_mjpeg()：在上面基础上写文件；
 * snapshot_save()：部分写 + EINTR 的文件写入。
 *
 * 这里会 stop/start 流，所以调用方必须保证此刻没有别的线程在动 camera。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <linux/videodev2.h>

#include "snapshot.h"
#include "camera.h"
#include "config.h"
#include "log.h"

/* 把一段内存原样写到文件；处理部分写和 EINTR */
static int snapshot_save(const char *path, const unsigned char *data, size_t len)
{
	size_t off = 0;
	int fd;

	fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
	if (fd < 0) {
		LOG_ERROR("open snapshot %s: %s", path, strerror(errno));
		return -1;
	}

	while (off < len) {
		ssize_t n = write(fd, data + off, len - off);

		if (n < 0) {
			if (errno == EINTR)
				continue;
			LOG_ERROR("write snapshot %s: %s", path, strerror(errno));
			close(fd);
			return -1;
		}
		off += (size_t)n;
	}

	close(fd);
	return 0;
}

/*
 * 返回值：
 *	 0	拍照成功，预览已恢复
 *	 1	拍照失败，但预览已恢复（可以继续跑）
 *	-1	预览恢复失败（必须退出）
 */
int camera_grab_jpeg(camera_t *cam, const app_config_t *cfg,
		unsigned char **outdata, size_t *out_len)
{
	struct v4l2_buffer buf;
	struct pollfd pfd;
	size_t n;
	unsigned char *data = NULL;
	int ret = 1;

	*outdata = NULL;
	*out_len = 0;

	/* camera_stop */
	camera_stop(cam);

	/* set format: jpeg */
	if (camera_set_format(cam, (int)cam->width, (int)cam->height,
	                      V4L2_PIX_FMT_MJPEG) < 0) {
		goto restore;
	}
	/* camera_start */
	if (camera_start(cam, cfg->buffers) < 0) {
		goto restore;
	}

	pfd.fd = cam->fd;
	pfd.events = POLLIN;
	if (poll(&pfd, 1, 2000) <= 0) {
		LOG_ERROR("snapshot: poll timeout");
		goto stop;
	}

	/* camera_dequeue */
	if (camera_dequeue(cam, &buf) < 0) {
		goto stop;
	}

	n = buf.bytesused;
	if (n == 0) {
		LOG_ERROR("snapshot: empty frame");
		camera_queue(cam, &buf);
		goto stop;
	}

	data = malloc(n);
	if (data == NULL) {
		LOG_ERROR("snapshot: malloc %lu: %s", (unsigned long)n, strerror(errno));
		camera_queue(cam, &buf);
		goto stop;
	}

	memcpy(data, cam->mem[buf.index], n);
	camera_queue(cam, &buf);

	*outdata = data;
	*out_len = n;
	ret = 0;

stop:
	camera_stop(cam);

restore:
	if (camera_set_format(cam, (int)cam->width, (int)cam->height,
	                      V4L2_PIX_FMT_YUYV) < 0) {
		ret = -1;
		goto restore_fail;
	}

	camera_set_fps_if_needed(cam, 1, 30);

	if (camera_start(cam, cfg->buffers) < 0) {
		ret = -1;
		goto restore_fail;
	}
restore_fail:
	if (ret == -1)
		LOG_ERROR("snapshot: failed to restore preview");

	return ret;
}

/*
 * 返回值：
 *	 0	拍照成功，预览已恢复
 *	 1	拍照失败，但预览已恢复（可以继续跑）
 *	-1	预览恢复失败（必须退出）
 */
int snapshot_mjpeg(camera_t *cam, const app_config_t *cfg,
		const char *path, size_t *out_len)
{
	unsigned char *buf = NULL;
	size_t len = 0;
	int ret = camera_grab_jpeg(cam, cfg, &buf, &len);

	if (ret == 0) {
		if (snapshot_save(path, buf, len) < 0)
			ret = 1;
		else
			*out_len = len;
	}

	free(buf);
	return ret;
}
