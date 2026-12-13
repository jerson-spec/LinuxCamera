/*
 * 修改（v2.0 线程化，第 1 步）：采集线程骨架的测试程序。
 *
 * 这一版线程不碰相机，只验证暂停/恢复/退出协议。
 * 输入：p = 暂停，r = 恢复，q = 退出；Ctrl-D 等同 q。
 *
 * 第 1 步的验收：
 *   - p/r 各 100 次不死锁；
 *   - 暂停期间 loops 不再增长；
 *   - q 能干净退出，join 不挂。
 */
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "capture.h"

static long long now_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);

	return (long long)ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;
}

int main(void)
{
	capture_t cap;
	char buf[64];

	if (capture_start(&cap, NULL, NULL, 800, 600) < 0) {
		fprintf(stderr, "capture_start failed\n");
		return -1;
	}

	printf("p=pause r=resume q=quit\n");

	while (fgets(buf, sizeof(buf), stdin) != NULL) {
		if (buf[0] == 'p') {
			long long t0 = now_ms();
			int r = capture_pause(&cap);

			printf("pause %s (%lld ms), loops=%lu\n",
			       r == 0 ? "ok" : "TIMEOUT",
			       now_ms() - t0, capture_loops(&cap));
		} else if (buf[0] == 'r') {
			long long t0 = now_ms();

			capture_resume(&cap);
			printf("resume ok (%lld ms)\n", now_ms() - t0);
		} else if (buf[0] == 'q') {
			break;
		}
	}

	capture_stop(&cap);
	printf("final loops=%lu\n", capture_loops(&cap));

	return 0;
}
