#ifndef _CAPTURE_H
#define _CAPTURE_H

/*
 * 修改（v2.0 线程化）：采集线程。
 *
 * 第 1 步只有线程骨架和暂停/恢复协议，线程里先 usleep 假装修眠。
 * 第 2 步把 usleep 换成真正的 DQBUF/QBUF，第 3 步加 RGB 环。
 *
 * 约定：
 *   - camera_t 和 cam->fd 归采集线程；
 *   - 主线程只有在 capture_pause() 返回 0 之后才能碰 camera_t；
 *   - 暂停超时返回 -1，调用方必须当成致命错误处理，不能继续。
 */

#include <pthread.h>

#include "camera.h"
#include "config.h"

typedef struct {
	pthread_t tid;
	camera_t *cam;			/* 第 1 步没用，先挂着 */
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

	unsigned long loops;		/* 第 1 步拿来看线程还在不在转 */
	unsigned long produced;
	unsigned long dropped;
} capture_t;

/* 返回 0 成功；-1 创建线程失败 */
int  capture_start(capture_t *cap, camera_t *cam, app_config_t *cfg,
                   int w, int h);

/* 停线程并 join；可重复调用 */
void capture_stop(capture_t *cap);

/* 等线程停在安全点。返回 0 成功，-1 超时（调用方应退出） */
int  capture_pause(capture_t *cap);

/* 恢复线程；如果根本没暂停，直接返回 */
void capture_resume(capture_t *cap);

/* 线程转了多少圈（测试/统计用，内部加锁读取） */
unsigned long capture_loops(capture_t *cap);

#endif
