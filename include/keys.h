#ifndef _KEYS_H
#define _KEYS_H

/*
 * 修改（v2.0 拆分）：按键/输入设备的公共入口。
 *
 * 不叫 input.h，避免和内核的 <linux/input.h> 混淆。
 * keys_read() 一次把积压事件读完，用位掩码告诉调用方要做什么，
 * 不直接改全局变量——这样 app 层怎么处理都行。
 */

#define KEYS_EVENT_SAVE	0x01
#define KEYS_EVENT_RES	0x02

/* 按名字找 /dev/input/eventN，返回 N；找不到返回 -1 */
int  keys_find_event(const char *name);

/* 读完积压事件，返回 KEYS_EVENT_* 的按位或；0 表示没有动作 */
int  keys_read(int fd);

/* 只把事件读掉不处理，用于熄屏/设置页里吞按键 */
void keys_drain(int fd);

#endif
