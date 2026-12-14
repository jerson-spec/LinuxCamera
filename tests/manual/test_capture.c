/*
 * 修改（v2.0 线程化，第 2 步）：采集线程的测试程序。
 *
 * 和上一步不同，这一版线程真的在 DQBUF/QBUF，所以测试程序要先把相机
 * 打开、设格式、起流，再 capture_start。
 *
 * 输入：p = 暂停，r = 恢复，q = 退出；Ctrl-D 等同 q。
 *
 * 验收：
 *   - 起线程后 frames 持续增长，dropped 基本不动；
 *   - p 之后 frames 不再增长，r 之后恢复；
 *   - q 能干净退出，join 不挂。
 */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <linux/videodev2.h>

#include "capture.h"
#include "camera.h"
#include "yuyv.h"

static long long now_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);

	return (long long)ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;
}

int main(void)
{
	camera_t cam;
	capture_t cap;
	char buf[64];

	memset(&cam, 0, sizeof(cam));
	cam.fd = -1;

	if (camera_open(&cam, "/dev/video1") < 0) {
		fprintf(stderr, "camera_open failed\n");
		return -1;
	}
	if (camera_set_format(&cam, 800, 600, V4L2_PIX_FMT_YUYV) < 0) {
		fprintf(stderr, "camera_set_format failed\n");
		camera_close(&cam);
		return -1;
	}
	(void)camera_set_fps(&cam, 1, 30);

	/* 采集线程现在会做 YUYV→RGB，先把 FULL/LIMIT 定下来 */
	{
		app_config_t trans_cfg;

		memset(&trans_cfg, 0, sizeof(trans_cfg));
		snprintf(trans_cfg.trans_range, sizeof(trans_cfg.trans_range),
		         "FULL");
		Is_full_range(&trans_cfg);
	}

	if (camera_start(&cam, 4) < 0) {
		fprintf(stderr, "camera_start failed\n");
		camera_close(&cam);
		return -1;
	}

	printf("camera %ux%u streaming\n", cam.width, cam.height);

	if (capture_start(&cap, &cam, NULL, (int)cam.width, (int)cam.height) < 0) {
		fprintf(stderr, "capture_start failed\n");
		camera_stop(&cam);
		camera_close(&cam);
		return -1;
	}

	printf("p=pause r=resume q=quit\n");

	while (fgets(buf, sizeof(buf), stdin) != NULL) {
		if (buf[0] == 'p') {
			long long t0 = now_ms();
			int r = capture_pause(&cap);

			printf("pause %s (%lld ms), frames=%lu dropped=%lu\n",
			       r == 0 ? "ok" : "TIMEOUT",
			       now_ms() - t0,
			       capture_produced(&cap), capture_dropped(&cap));
		} else if (buf[0] == 'r') {
			long long t0 = now_ms();

			capture_resume(&cap);
			printf("resume ok (%lld ms)\n", now_ms() - t0);
		} else if (buf[0] == 'q') {
			break;
		}
	}

	capture_stop(&cap);
	printf("capture: frames=%lu dropped=%lu err=%d\n",
	       capture_produced(&cap), capture_dropped(&cap),
	       capture_has_error(&cap));

	camera_stop(&cam);
	camera_close(&cam);

	return 0;
}
