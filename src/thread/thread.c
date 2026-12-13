#include <unistd.h>
#include <stdio.h>
#include <pthread.h>
#include <string.h>
#include <time.h>
#include <errno.h>

#define SLOTS 3

struct slot {
	char data[100];
};

static struct slot ring[SLOTS];
static int  head;                 /* 生产者下一次写哪格 */
static int  tail;                 /* 消费者下一次读哪格 */
static int  count;                /* 当前有几格有效，0..SLOTS */
static unsigned long total, produced, consumed, dropped;

static int pause_req = 0;    /* 主线程请求暂停 */
static int pause_ack = 0;    /* 消费者已经停在安全点 */

static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  c = PTHREAD_COND_INITIALIZER;
static int      quit = 0;

void *worker(void *arg)
{
	(void)arg;
	for (;;) {
		char local[100];

		pthread_mutex_lock(&m);

		while (count == 0 && !quit && !pause_req)
			pthread_cond_wait(&c, &m);

		if (count == 0 && quit) {		   /* 退出且没数据了 */
			pthread_mutex_unlock(&m);
			break;
		}
		
		if (pause_req) {
			pause_ack = 1;
			pthread_cond_broadcast(&c);
			while (pause_req && !quit)
				pthread_cond_wait(&c, &m);
			pause_ack = 0;
			pthread_cond_broadcast(&c);
			pthread_mutex_unlock(&m);
			continue;
		}		
		
		memcpy(local, ring[tail].data, sizeof(local));
		tail = (tail + 1) % SLOTS;
		count--;
		consumed++;
		pthread_mutex_unlock(&m);
		
		printf("%s", local);
		sleep(1);
	}
	
	return NULL;
}

static int pause_worker(void)
{
	struct timespec ts;

	pthread_mutex_lock(&m);
	pause_req = 1;
	pthread_cond_broadcast(&c);

	clock_gettime(CLOCK_REALTIME, &ts);
	ts.tv_sec += 2;

	while (!pause_ack) {
		if (pthread_cond_timedwait(&c, &m, &ts) == ETIMEDOUT) {
			printf("pause timeout\n");
			pause_req = 0;
			pthread_cond_broadcast(&c);
			pthread_mutex_unlock(&m);
			return -1;
		}
	}
	pthread_mutex_unlock(&m);
	return 0;
}

static void resume_worker(void)
{
	pthread_mutex_lock(&m);
	pause_req = 0;
	pthread_cond_broadcast(&c);
	while (pause_ack)
		pthread_cond_wait(&c, &m);
	pthread_mutex_unlock(&m);
}

int main(void)
{
	int ret;
	pthread_t tid;
	char buff[100];
	
	ret = pthread_create(&tid, NULL, worker, NULL);
	if(ret)
	{
		printf("Create thread error\n");
		return -1;
	}
	while (fgets(buff, sizeof(buff), stdin)){
		if (strcmp(buff, "p\n") == 0){
			if (pause_worker() < 0) {
				printf("pause failed, skip this operation\n");
				continue;
			}
		}      
		else if (strcmp(buff, "r\n") == 0) resume_worker();
		else     
		{
			pthread_mutex_lock(&m);
			if (count == SLOTS) {
				dropped++;
			} else {
				snprintf(ring[head].data, sizeof(ring[head].data), "%s", buff);
				head = (head + 1) % SLOTS;
				count++;
				produced++;
				pthread_cond_signal(&c);
			}
			pthread_mutex_unlock(&m);
			total++;
		}
	}
	
	pthread_mutex_lock(&m);		 /* EOF：通知并退出 */
	quit = 1;
	pause_req = 0;
	pthread_cond_broadcast(&c);
	pthread_mutex_unlock(&m);

	/* 确保 worker 真正"退出完毕"后才让进程结束 */
	pthread_join(tid, NULL);

	/* 打印统计信息 */
	pthread_mutex_lock(&m);
	printf("total=%lu produced=%lu consumed=%lu left=%d dropped=%lu\n",
	       total, produced, consumed, count, dropped);
	pthread_mutex_unlock(&m);
	
	return 0;
}

