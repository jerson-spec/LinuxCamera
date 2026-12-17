#include "watchdog.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "watchdog_test FAIL at line %d: %s\n", \
		        __LINE__, #cond); \
		return 1; \
	} \
} while (0)

/*
 * 主机上无法打开真的 /dev/watchdog，这里用一个普通文件代替：
 * 只验证模块的 open/write/close 行为，硬件复位另上板验证。
 */
int main(void)
{
	char path[] = "/tmp/lc-watchdog-test-XXXXXX";
	char buf[8];
	watchdog_t wd;
	watchdog_t bad;
	ssize_t n;
	int fd;

	fd = mkstemp(path);
	CHECK(fd >= 0);
	close(fd);

	wd.fd = -1;
	CHECK(watchdog_open(&wd, path) == 0);
	CHECK(wd.fd >= 0);
	CHECK(watchdog_ping(&wd) == 0);
	CHECK(watchdog_ping(&wd) == 0);
	watchdog_close(&wd);
	CHECK(wd.fd == -1);

	/* 不能写 magic 'V'：关闭后文件里应恰好只有两个喂狗字节 */
	fd = open(path, O_RDONLY);
	CHECK(fd >= 0);
	n = read(fd, buf, sizeof(buf));
	close(fd);
	CHECK(n == 2);
	CHECK(buf[0] == '1' && buf[1] == '1');

	/* 没有打开时 ping 是空操作；NULL 视为调用错误 */
	memset(&bad, 0, sizeof(bad));
	bad.fd = -1;
	CHECK(watchdog_ping(&bad) == 0);
	CHECK(watchdog_ping(NULL) == -1);

	/* 设备不存在时失败，fd 必须保持 -1 */
	CHECK(watchdog_open(&bad, "/tmp/lc-watchdog-does-not-exist") == -1);
	CHECK(bad.fd == -1);

	unlink(path);
	printf("watchdog_test: PASS\n");
	return 0;
}
