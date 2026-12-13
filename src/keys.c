/*
 * 修改（v2.0 拆分）：按键相关。
 *
 * keys_find_event() 按名字找 event 节点，不写死 event1/event0；
 * keys_read() 把积压的 EV_KEY 按下事件翻译成 KEYS_EVENT_* 掩码；
 * keys_drain() 只清队列，熄屏和设置页里用它吞掉按键。
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <stdlib.h>
#include <linux/input.h>

#include "keys.h"
#include "log.h"

int keys_find_event(const char *name)
{
	DIR *d = opendir("/sys/class/input");
	struct dirent *de;
	char path[320];
	char buf[128];
	int fd, n;

	if (d == NULL)
		return -1;

	while ((de = readdir(d)) != NULL) {
		if (strncmp(de->d_name, "event", 5) != 0)
			continue;

		snprintf(path, sizeof(path),
		         "/sys/class/input/%s/device/name", de->d_name);

		fd = open(path, O_RDONLY);
		if (fd < 0)
			continue;

		n = read(fd, buf, sizeof(buf) - 1);
		close(fd);
		if (n <= 0)
			continue;

		buf[n] = '\0';
		buf[strcspn(buf, "\n")] = '\0';

		if (strcmp(buf, name) == 0) {
			int ev = atoi(de->d_name + 5);
			closedir(d);
			return ev;
		}
	}

	closedir(d);
	return -1;
}

int keys_read(int fd)
{
	struct input_event ev;
	int events = 0;

	while (read(fd, &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
		if (ev.type != EV_KEY || ev.value != 1)
			continue;

		if (ev.code == KEY_CAMERA || ev.code == KEY_F1 || ev.code == KEY_1)
			events |= KEYS_EVENT_SAVE;
		else if (ev.code == KEY_F2 || ev.code == KEY_2)
			events |= KEYS_EVENT_RES;
	}

	return events;
}

void keys_drain(int fd)
{
	struct input_event ev;

	while (read(fd, &ev, sizeof(ev)) == (ssize_t)sizeof(ev))
		;
}
