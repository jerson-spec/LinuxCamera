/*
 * 修改（v2.0 线程化，第 1 步）：采集线程骨架。
 *
 * 这一版线程里只 usleep，不碰相机。目的只有一个：
 * 把"暂停/恢复/退出"三条协议先跑对，后面换真取帧就不用再改协议。
 *
 * 三个容易出事的点，代码里的注释都标了：
 *   1. pause_ack 只能在持有锁、确认 pause_req 之后置位；
 *   2. 暂停等待必须同时看 pause_req 和 run；
 *   3. 超时要回滚 pause_req，否则下一次 pause 立刻误判。
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>

#include "capture.h"
#include "log.h"

#define CAPTURE_PAUSE_TIMEOUT_MS	2000

/*
 * camera_core 编译时带 _POSIX_C_SOURCE=200809L，usleep 在 glibc 里被藏掉了，
 * 所以统一用 nanosleep。
 */
static void sleep_ms(int ms)
{
	struct timespec ts;

	ts.tv_sec = ms / 1000;
	ts.tv_nsec = (long)(ms % 1000) * 1000000L;
	nanosleep(&ts, NULL);
}

static long long now_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);

	return (long long)ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;
}

/*
 * 线程主体。
 * 第 1 步：每次循环先检查暂停，再 usleep(100ms) 假装在取帧。
 * 第 2 步会把 usleep 换成 DQBUF/QBUF，暂停检查的位置不变。
 */
static void *capture_thread(void *arg)
{
	capture_t *cap = arg;

	for (;;) {
		int run;

		pthread_mutex_lock(&cap->lock);

		/* 1. 暂停：置 ack，睡到恢复或者退出 */
		if (cap->pause_req) {
			cap->pause_ack = 1;
			pthread_cond_broadcast(&cap->cond);

			while (cap->pause_req && cap->run)
				pthread_cond_wait(&cap->cond, &cap->lock);

			cap->pause_ack = 0;
			pthread_cond_broadcast(&cap->cond);
		}

		run = cap->run;
		pthread_mutex_unlock(&cap->lock);

		if (!run)
			break;

		/* 2. 假装在取帧；第 2 步换成 camera_dequeue/queue */
		sleep_ms(100);

		pthread_mutex_lock(&cap->lock);
		cap->loops++;
		pthread_mutex_unlock(&cap->lock);
	}

	return NULL;
}

int capture_start(capture_t *cap, camera_t *cam, app_config_t *cfg,
                  int w, int h)
{
	if (cap == NULL)
		return -1;

	memset(cap, 0, sizeof(*cap));
	cap->cam = cam;
	cap->cfg = cfg;
	cap->width = w;
	cap->height = h;
	cap->run = 1;

	if (pthread_mutex_init(&cap->lock, NULL) != 0) {
		LOG_ERROR("capture: mutex_init failed");
		return -1;
	}
	if (pthread_cond_init(&cap->cond, NULL) != 0) {
		LOG_ERROR("capture: cond_init failed");
		pthread_mutex_destroy(&cap->lock);
		return -1;
	}

	if (pthread_create(&cap->tid, NULL, capture_thread, cap) != 0) {
		LOG_ERROR("capture: pthread_create failed");
		pthread_cond_destroy(&cap->cond);
		pthread_mutex_destroy(&cap->lock);
		return -1;
	}

	cap->thread_started = 1;

	LOG_INFO("capture: thread started (%dx%d)", w, h);

	return 0;
}

void capture_stop(capture_t *cap)
{
	if (cap == NULL || !cap->thread_started)
		return;

	pthread_mutex_lock(&cap->lock);
	cap->run = 0;
	cap->pause_req = 0;		/* 退出优先于暂停，否则线程睡死在暂停里 */
	pthread_cond_broadcast(&cap->cond);
	pthread_mutex_unlock(&cap->lock);

	pthread_join(cap->tid, NULL);
	cap->thread_started = 0;

	pthread_cond_destroy(&cap->cond);
	pthread_mutex_destroy(&cap->lock);

	LOG_INFO("capture: thread stopped (loops=%lu)", cap->loops);
}

int capture_pause(capture_t *cap)
{
	struct timespec ts;
	long long t0, t1;

	if (cap == NULL || !cap->thread_started)
		return -1;

	t0 = now_ms();

	pthread_mutex_lock(&cap->lock);

	if (!cap->run) {		/* 已经停了，没什么可暂停的 */
		pthread_mutex_unlock(&cap->lock);
		return 0;
	}

	cap->pause_req = 1;
	pthread_cond_broadcast(&cap->cond);

	clock_gettime(CLOCK_REALTIME, &ts);
	ts.tv_sec += CAPTURE_PAUSE_TIMEOUT_MS / 1000;
	ts.tv_nsec += (CAPTURE_PAUSE_TIMEOUT_MS % 1000) * 1000000L;
	if (ts.tv_nsec >= 1000000000L) {
		ts.tv_sec++;
		ts.tv_nsec -= 1000000000L;
	}

	while (!cap->pause_ack) {
		if (pthread_cond_timedwait(&cap->cond, &cap->lock, &ts) ==
		    ETIMEDOUT) {
			/* 超时：回滚请求，否则下一次暂停会立刻误判 */
			cap->pause_req = 0;
			pthread_cond_broadcast(&cap->cond);
			pthread_mutex_unlock(&cap->lock);
			LOG_ERROR("capture: pause timeout after %d ms",
			          CAPTURE_PAUSE_TIMEOUT_MS);
			return -1;
		}
	}

	pthread_mutex_unlock(&cap->lock);

	t1 = now_ms();
	LOG_INFO("capture: paused (ack in %lld ms)", t1 - t0);

	return 0;
}

void capture_resume(capture_t *cap)
{
	if (cap == NULL || !cap->thread_started)
		return;

	pthread_mutex_lock(&cap->lock);

	if (!cap->pause_req && !cap->pause_ack) {
		pthread_mutex_unlock(&cap->lock);
		return;
	}

	cap->pause_req = 0;
	pthread_cond_broadcast(&cap->cond);

	/* 等线程把 ack 清掉，保证 resume 返回时它已经能干活 */
	while (cap->pause_ack)
		pthread_cond_wait(&cap->cond, &cap->lock);

	pthread_mutex_unlock(&cap->lock);

	LOG_INFO("capture: resumed");
}

unsigned long capture_loops(capture_t *cap)
{
	unsigned long v;

	if (cap == NULL)
		return 0;

	/* stop 之后锁已经销毁，直接读普通字段 */
	if (!cap->thread_started)
		return cap->loops;

	pthread_mutex_lock(&cap->lock);
	v = cap->loops;
	pthread_mutex_unlock(&cap->lock);

	return v;
}
