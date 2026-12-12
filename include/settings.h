#ifndef _SETTINGS_H
#define _SETTINGS_H

/*
 * 修改：设置页。
 *
 * 两行设置：调频策略（governor）、亮屏时长。
 * 点行只改"待应用"的值，点 OK 才真正写下去；点 BACK 丢弃修改回预览。
 * 页面只管画和命中，不碰背光——熄屏逻辑在主循环里，靠 settings_timeout_s() 取档位。
 */

#define SETTINGS_GOV_MAX	8
#define SETTINGS_GOV_LEN	24
#define SETTINGS_TIMEOUT_N	5

typedef struct {
	int active;			/* 页面是否打开 */
	int dirty;			/* 有没有还没应用的修改 */
	int selected;			/* 最近点的行：0 调频，1 亮屏时长 */
	int feedback;			/* 0 无，1 按了 OK，2 按了 BACK */
	long long feedback_until_ms;
	long long exit_at_ms;		/* >0 表示到点退出（BACK 的反馈时间） */

	char govs[SETTINGS_GOV_MAX][SETTINGS_GOV_LEN];
	int  gov_n;			/* 0 表示这台机器没有 cpufreq */
	int  gov_pending;
	int  gov_applied;

	int  to_values[SETTINGS_TIMEOUT_N];	/* 秒，0 = 永久 */
	int  to_pending;
	int  to_applied;
} settings_t;

/* timeout_s：初始亮屏时长，0 = 永久 */
void settings_init(settings_t *st, int timeout_s);

void settings_open(settings_t *st);
void settings_close(settings_t *st);

void settings_draw(const settings_t *st, long long now_ms);

/* 返回 1：这次点击需要重画；0：没点中 */
int  settings_tap(settings_t *st, int x, int y, long long now_ms);

/* 返回 2：该退出了；1：反馈过期要重画；0：什么都不用做 */
int  settings_tick(settings_t *st, long long now_ms);

/* 已应用的亮屏时长，秒；0 = 永久 */
int  settings_timeout_s(const settings_t *st);

#endif
