/*
 * 修改（v2.0 线程化，第 2 步）：采集线程接管 DQBUF/QBUF。
 *
 * 线程循环：检查暂停 → poll(500ms) → DQBUF → 统计 → QBUF。
 * 还不做 YUYV 转换、不建 RGB 环，主线程也还不画——这一步只验证
 * “相机归线程独占”和暂停/恢复时出队确实停了。
 *
 * 三个协议点（和练习 D 一致）：
 *   1. pause_ack 只能在持有锁、确认 pause_req 之后置位；
 *   2. 暂停等待同时看 pause_req 和 run；
 *   3. 暂停超时要回滚 pause_req。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <poll.h>
#include <linux/videodev2.h>

#include "capture.h"
#include "yuyv.h"
#include "log.h"

#define CAPTURE_PAUSE_TIMEOUT_MS	2000
#define CAPTURE_POLL_TIMEOUT_MS		500

static long long now_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);

	return (long long)ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;
}

static void capture_set_error(capture_t *cap)
{
	pthread_mutex_lock(&cap->lock);
	cap->err = 1;
	pthread_mutex_unlock(&cap->lock);
}

/*
 * 线程主体
 */
static void *capture_thread(void *arg)
{
	capture_t *cap = arg;
	camera_t *cam = cap->cam;

	for (;;) {
		struct pollfd pfd;
		struct v4l2_buffer buf;
		long long t_conv;
		int run, pr;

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

		/* 2. 等帧；超时就回顶部，重新看 pause/run */
		pfd.fd = cam->fd;
		pfd.events = POLLIN;
		pfd.revents = 0;

		pr = poll(&pfd, 1, CAPTURE_POLL_TIMEOUT_MS);
		if (pr < 0) {
			if (errno == EINTR)
				continue;
			LOG_ERROR("capture: poll failed: %s", strerror(errno));
			capture_set_error(cap);
			break;
		}
		if (pr == 0)
			continue;

		if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) {
			LOG_ERROR("capture: poll revents=0x%x", pfd.revents);
			capture_set_error(cap);
			break;
		}
		if (!(pfd.revents & POLLIN))
			continue;

		/* 3. 取一帧 */
		if (camera_dequeue(cam, &buf) < 0) {
			if (errno == EAGAIN)
				continue;
			LOG_ERROR("capture: dequeue failed: %s", strerror(errno));
			capture_set_error(cap);
			break;
		}

		/* 4. 短帧：还回去，记一次丢帧 */
		if (buf.bytesused <
		    (unsigned int)(cap->width * cap->height * 2)) {
			LOG_WARN("capture: short frame %u", buf.bytesused);
			pthread_mutex_lock(&cap->lock);
			cap->dropped++;
			pthread_mutex_unlock(&cap->lock);
			camera_queue(cam, &buf);
			continue;
		}

		/*
		 * 5. 转换到内部帧，再归还 buffer。
		 * 转换期间持锁，主线程的 capture_copy() 会等这一下（约 14ms）；
		 * 15fps 下每帧预算 66ms，这个等待可以接受。
		 */
		pthread_mutex_lock(&cap->lock);

		if (cap->have_seq && buf.sequence > cap->last_seq + 1)
			cap->dropped += buf.sequence - cap->last_seq - 1;
		cap->have_seq = 1;
		cap->last_seq = buf.sequence;

		t_conv = now_ms();
		if (yuyv_to_rgb(cam->mem[buf.index], cap->frame,
		                cap->width, cap->height) < 0) {
			pthread_mutex_unlock(&cap->lock);
			LOG_ERROR("capture: yuyv_to_rgb failed");
			camera_queue(cam, &buf);
			capture_set_error(cap);
			break;
		}
		cap->conv_ms = (double)(now_ms() - t_conv);
		cap->frame_seq++;
		cap->produced++;
		pthread_mutex_unlock(&cap->lock);

		if (camera_queue(cam, &buf) < 0) {
			LOG_ERROR("capture: queue failed: %s", strerror(errno));
			capture_set_error(cap);
			break;
		}
	}

	return NULL;
}

int capture_start(capture_t *cap, camera_t *cam, app_config_t *cfg,
                  int w, int h)
{
	if (cap == NULL || cam == NULL || cam->fd < 0) {
		LOG_ERROR("capture: bad argument (cam not opened?)");
		return -1;
	}

	memset(cap, 0, sizeof(*cap));
	cap->cam = cam;
	cap->cfg = cfg;
	cap->width = w;
	cap->height = h;
	cap->run = 1;

	cap->frame_bytes = (size_t)w * (size_t)h * 3;
	cap->frame = malloc(cap->frame_bytes);
	if (cap->frame == NULL) {
		LOG_ERROR("capture: malloc frame (%lu bytes) failed",
		          (unsigned long)cap->frame_bytes);
		return -1;
	}
	memset(cap->frame, 0, cap->frame_bytes);

	if (pthread_mutex_init(&cap->lock, NULL) != 0) {
		LOG_ERROR("capture: mutex_init failed");
		free(cap->frame);
		cap->frame = NULL;
		return -1;
	}
	if (pthread_cond_init(&cap->cond, NULL) != 0) {
		LOG_ERROR("capture: cond_init failed");
		pthread_mutex_destroy(&cap->lock);
		free(cap->frame);
		cap->frame = NULL;
		return -1;
	}

	if (pthread_create(&cap->tid, NULL, capture_thread, cap) != 0) {
		LOG_ERROR("capture: pthread_create failed");
		pthread_cond_destroy(&cap->cond);
		pthread_mutex_destroy(&cap->lock);
		free(cap->frame);
		cap->frame = NULL;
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
	cap->pause_req = 0;	/* 退出压过暂停：否则线程会停在暂停态等一个不会来的 resume */
	pthread_cond_broadcast(&cap->cond);
	pthread_mutex_unlock(&cap->lock);

	pthread_join(cap->tid, NULL);
	cap->thread_started = 0;

	pthread_cond_destroy(&cap->cond);
	pthread_mutex_destroy(&cap->lock);

	free(cap->frame);
	cap->frame = NULL;
	cap->frame_bytes = 0;

	LOG_INFO("capture: thread stopped (frames=%lu, dropped=%lu)",
	         cap->produced, cap->dropped);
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
	LOG_INFO("capture: paused (ack in %lld ms, frames=%lu)",
	         t1 - t0, cap->produced);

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

unsigned long capture_produced(capture_t *cap)
{
	unsigned long v;

	if (cap == NULL)
		return 0;

	if (!cap->thread_started)
		return cap->produced;

	pthread_mutex_lock(&cap->lock);
	v = cap->produced;
	pthread_mutex_unlock(&cap->lock);

	return v;
}

unsigned long capture_dropped(capture_t *cap)
{
	unsigned long v;

	if (cap == NULL)
		return 0;

	if (!cap->thread_started)
		return cap->dropped;

	pthread_mutex_lock(&cap->lock);
	v = cap->dropped;
	pthread_mutex_unlock(&cap->lock);

	return v;
}

int capture_has_error(capture_t *cap)
{
	int v;

	if (cap == NULL)
		return 0;

	if (!cap->thread_started)
		return cap->err;

	pthread_mutex_lock(&cap->lock);
	v = cap->err;
	pthread_mutex_unlock(&cap->lock);

	return v;
}

int capture_copy(capture_t *cap, unsigned char *dst, size_t dst_len)
{
	size_t n;
	int got = 0;

	if (cap == NULL || dst == NULL || !cap->thread_started)
		return 0;

	pthread_mutex_lock(&cap->lock);

	if (cap->frame != NULL && cap->frame_seq != cap->copied_seq) {
		n = (cap->frame_bytes < dst_len) ? cap->frame_bytes : dst_len;
		memcpy(dst, cap->frame, n);
		cap->copied_seq = cap->frame_seq;
		got = 1;
	}

	pthread_mutex_unlock(&cap->lock);

	return got;
}

int capture_resize(capture_t *cap, int w, int h)
{
	unsigned char *nf;
	size_t bytes;

	if (cap == NULL || w <= 0 || h <= 0)
		return -1;

	bytes = (size_t)w * (size_t)h * 3;
	nf = malloc(bytes);
	if (nf == NULL) {
		LOG_ERROR("capture: resize malloc (%lu bytes) failed",
		          (unsigned long)bytes);
		return -1;
	}
	memset(nf, 0, bytes);

	pthread_mutex_lock(&cap->lock);
	free(cap->frame);
	cap->frame = nf;
	cap->frame_bytes = bytes;
	cap->width = w;
	cap->height = h;
	/* 旧内容作废：把两个 seq 对齐，避免主线程拷到上一次分辨率的帧 */
	cap->frame_seq++;
	cap->copied_seq = cap->frame_seq;
	pthread_mutex_unlock(&cap->lock);

	LOG_INFO("capture: resized to %dx%d", w, h);

	return 0;
}

double capture_conv_ms(capture_t *cap)
{
	double v;

	if (cap == NULL)
		return 0.0;

	if (!cap->thread_started)
		return cap->conv_ms;

	pthread_mutex_lock(&cap->lock);
	v = cap->conv_ms;
	pthread_mutex_unlock(&cap->lock);

	return v;
}
