#ifndef _CAPTURE_H
#define _CAPTURE_H

/*
 * 修改（v2.0 线程化，第 2 步）：采集线程。
 *
 * 这一版线程已经接管 DQBUF/QBUF，但还不做转换、不建 RGB 环：
 * 取一帧就还回去，只统计帧数和 sequence 跳号。主线程此时还不画。
 *
 * 约定（很重要）：
 *   - camera 由调用方 open/set_format/start，capture_start 之前必须已经 streaming；
 *   - camera_t 和 cam->fd 归采集线程，主线程只能在 capture_pause() 返回 0 后碰；
 *   - capture_stop() 之后由调用方负责 camera_stop/close；
 *   - 暂停超时返回 -1，调用方必须当致命错误处理。
 */

#include <pthread.h>

#include "camera.h"
#include "config.h"

typedef struct {
	pthread_t tid;
	camera_t *cam;
	app_config_t *cfg;

	pthread_mutex_t lock;
	pthread_cond_t cond;		/* 暂停/恢复和退出都在这上面等 */

	int run;			/* 0 = 让线程退出 */
	int pause_req;			/* 主线程请求暂停 */
	int pause_ack;			/* 线程已停在安全点 */
	int err;			/* 线程遇到致命错误，主线程负责退出 */
	int thread_started;		/* pthread 是否已创建、还没 join */

	int width;
	int height;

	/* 一块内部 RGB 帧：线程转换到这里，主线程 capture_copy() 拷走 */
	unsigned char *frame;
	size_t frame_bytes;
	unsigned long frame_seq;	/* 每转换一帧 +1 */
	unsigned long copied_seq;	/* 上一次 capture_copy 拷走的 seq */
	double conv_ms;			/* 最近一帧转换耗时 */

	int have_seq;			/* 是否已经收过第一帧的 sequence */
	unsigned long last_seq;
	unsigned long produced;		/* 成功 DQBUF 并转换的帧数 */
	unsigned long dropped;		/* 按 sequence 跳号 + 短帧累计 */
} capture_t;

/* 返回 0 成功；-1 创建线程失败。要求 cam 已经 streaming */
int  capture_start(capture_t *cap, camera_t *cam, app_config_t *cfg,
                   int w, int h);

/* 停线程并 join；可重复调用 */
void capture_stop(capture_t *cap);

/* 等线程停在安全点。返回 0 成功，-1 超时（调用方应退出） */
int  capture_pause(capture_t *cap);

/* 恢复线程；如果根本没暂停，直接返回 */
void capture_resume(capture_t *cap);

/* 统计/状态，内部加锁读取 */
unsigned long capture_produced(capture_t *cap);
unsigned long capture_dropped(capture_t *cap);
int  capture_has_error(capture_t *cap);

/* 把最新一帧拷到 dst；没新帧返回 0，有则返回 1 */
int  capture_copy(capture_t *cap, unsigned char *dst, size_t dst_len);

/* 只有采集线程暂停之后才能调：按新分辨率重分配内部帧 */
int  capture_resize(capture_t *cap, int w, int h);

/* 最近一帧的转换耗时，ms */
double capture_conv_ms(capture_t *cap);

#endif
