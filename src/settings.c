/*
 * 修改：设置页（两行 + 确定 + 返回）。
 *
 * 交互：点行改"待应用"值，值变黄；点 OK 才写 sysfs，成功后闪 APPLIED
 * 并自动回预览；点 BACK 直接丢弃。按钮高亮由 settings_tick() 到点清除。
 * 只画页面，不碰背光、不碰主循环——熄屏逻辑在主程序里。
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

#include "settings.h"
#include "lcd.h"
#include "osd.h"
#include "log.h"

/*
 * 修改：cpufreq 目录不一定是 cpu0/cpufreq，新一点的内核是 cpufreq/policy0。
 * 两个都试，找不到就是这台机器没开 cpufreq，页面上显示 N/A。
 */
static const char *gov_dir(void)
{
	static const char *const dirs[] = {
		"/sys/devices/system/cpu/cpu0/cpufreq",
		"/sys/devices/system/cpu/cpufreq/policy0",
	};
	size_t i;

	for (i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++) {
		if (access(dirs[i], F_OK) == 0)
			return dirs[i];
	}

	return NULL;
}

static int gov_path(char *buf, size_t cap, const char *name)
{
	const char *dir = gov_dir();

	if (dir == NULL)
		return -1;

	snprintf(buf, cap, "%s/%s", dir, name);

	return 0;
}

#define CLR_APPLIED	0x0040FF40
#define CLR_DISCARD	0x00FF6060

#define CLR_BG		0x00101010
#define CLR_ROW		0x001E1E1E
#define CLR_ROW_SEL	0x002A2A2A
#define CLR_ACCENT	0x0040C0FF
#define CLR_TEXT	0x00FFFFFF
#define CLR_DIM		0x00A0A0A0
#define CLR_PENDING	0x00FFD040
#define CLR_BTN		0x00303030
#define CLR_BTN_HL	0x0040C0FF

static const char *const timeout_names[SETTINGS_TIMEOUT_N] = {
	"30s", "1min", "5min", "10min", "NEVER"
};

/* ---------- 小工具 ---------- */

static void draw_text(int x, int y, const char *s, unsigned int color)
{
	osd_show_text_shadow((unsigned int)x, (unsigned int)y,
	                     (const unsigned char *)s, color, 0x00000000);
}

static void draw_text_right(int right, int y, const char *s, unsigned int color)
{
	osd_show_text_right((unsigned int)right, (unsigned int)y,
	                    (const unsigned char *)s, color);
}

static void draw_button(int x, int y, int w, int h, const char *label, int hl)
{
	int tx = x + (w - (int)strlen(label) * 8) / 2;
	int ty = y + (h - 16) / 2;

	osd_show_rect((unsigned int)x, (unsigned int)y, (unsigned int)w,
	              (unsigned int)h, hl ? CLR_BTN_HL : CLR_BTN);
	draw_text(tx, ty, label, hl ? 0x00000000 : CLR_TEXT);
}

static int read_text(const char *path, char *buf, int cap)
{
	int fd, n;

	fd = open(path, O_RDONLY);
	if (fd < 0)
		return -1;

	n = (int)read(fd, buf, (size_t)cap - 1);
	close(fd);
	if (n <= 0)
		return -1;

	buf[n] = '\0';
	buf[strcspn(buf, "\n")] = '\0';

	return 0;
}

static int write_text(const char *path, const char *val)
{
	int fd, n;
	int len = (int)strlen(val);

	fd = open(path, O_WRONLY);
	if (fd < 0)
		return -1;

	n = (int)write(fd, val, (size_t)len);
	close(fd);

	return (n == len) ? 0 : -1;
}

/* ---------- governor ---------- */

static void gov_load(settings_t *st)
{
	char path[160];
	char buf[256];
	char cur[SETTINGS_GOV_LEN];
	char *tok;
	int i = 0;

	st->gov_n = 0;
	st->gov_pending = -1;
	st->gov_applied = -1;

	if (gov_path(path, sizeof(path), "scaling_available_governors") < 0 ||
	    read_text(path, buf, sizeof(buf)) < 0)
		return;

	tok = strtok(buf, " \t");
	while (tok != NULL && i < SETTINGS_GOV_MAX) {
		snprintf(st->govs[i], SETTINGS_GOV_LEN, "%s", tok);
		i++;
		tok = strtok(NULL, " \t");
	}
	st->gov_n = i;

	if (st->gov_n > 0 &&
	    gov_path(path, sizeof(path), "scaling_governor") == 0 &&
	    read_text(path, cur, sizeof(cur)) == 0) {
		for (i = 0; i < st->gov_n; i++) {
			if (strcmp(st->govs[i], cur) == 0) {
				st->gov_pending = i;
				st->gov_applied = i;
				break;
			}
		}
	}

	if (st->gov_pending < 0) {
		st->gov_pending = 0;
		st->gov_applied = 0;
	}

	/* 修改：把读到的列表打出来，只有一项时也能一眼看出来 */
	for (i = 0; i < st->gov_n; i++)
		LOG_INFO("settings: governor[%d]=%s", i, st->govs[i]);
	if (st->gov_n == 0)
		LOG_INFO("settings: no cpufreq, governor row disabled");
}

static int gov_apply(settings_t *st)
{
	char path[160];
	char cur[SETTINGS_GOV_LEN];

	if (st->gov_n <= 0)
		return -1;

	if (gov_path(path, sizeof(path), "scaling_governor") < 0)
		return -1;

	if (write_text(path, st->govs[st->gov_pending]) < 0) {
		LOG_WARN("settings: write governor failed: %s", strerror(errno));
		return -1;
	}

	if (read_text(path, cur, sizeof(cur)) < 0 ||
	    strcmp(cur, st->govs[st->gov_pending]) != 0) {
		LOG_WARN("settings: governor readback mismatch");
		return -1;
	}

	return 0;
}

/* ---------- 布局 ---------- */

static void layout(int *w, int *h)
{
	struct fb_var_screeninfo vi;

	memset(&vi, 0, sizeof(vi));
	Get_lcd_parameters(NULL, &vi);

	*w = (vi.xres > 0) ? (int)vi.xres : 1024;
	*h = (vi.yres > 0) ? (int)vi.yres : 600;
}

static int row_hit(int x, int y, int row_y, int w)
{
	return x >= 32 && x < w - 32 && y >= row_y && y < row_y + 88;
}

/* ---------- 页面 ---------- */

void settings_init(settings_t *st, int timeout_s)
{
	int i;

	memset(st, 0, sizeof(*st));

	st->to_values[0] = 30;
	st->to_values[1] = 60;
	st->to_values[2] = 300;
	st->to_values[3] = 600;
	st->to_values[4] = 0;		/* 永久 */

	st->to_pending = SETTINGS_TIMEOUT_N - 1;
	for (i = 0; i < SETTINGS_TIMEOUT_N; i++) {
		if (st->to_values[i] == timeout_s) {
			st->to_pending = i;
			break;
		}
	}
	st->to_applied = st->to_pending;

	gov_load(st);
}

void settings_open(settings_t *st)
{
	st->active = 1;
	st->dirty = 0;
	st->selected = 0;
	st->feedback = 0;
	st->feedback_until_ms = 0;
	st->exit_at_ms = 0;

	/* 重新打开时以"已生效"的值为准 */
	st->gov_pending = st->gov_applied;
	st->to_pending = st->to_applied;

	LOG_INFO("settings: open (gov=%s, blank=%d s)",
	         st->gov_n > 0 ? st->govs[st->gov_applied] : "N/A",
	         st->to_values[st->to_applied]);
}

void settings_close(settings_t *st)
{
	st->active = 0;
	st->dirty = 0;
	st->feedback = 0;
	st->exit_at_ms = 0;
	st->gov_pending = st->gov_applied;
	st->to_pending = st->to_applied;
}

void settings_draw(const settings_t *st, long long now_ms)
{
	int w, h, row_y, right;
	const char *val;
	unsigned int color;

	(void)now_ms;	/* 反馈是否显示由 settings_tick() 清标志决定 */

	layout(&w, &h);

	osd_show_rect(0, 0, (unsigned int)w, (unsigned int)h, CLR_BG);

	draw_text(48, 28, st->dirty ? "SETTINGS *" : "SETTINGS", CLR_TEXT);
	draw_text(48, 352, "TAP A ROW TO CHANGE VALUE", CLR_DIM);

	if (st->feedback == 1)
		draw_text(48, h - 50, "APPLIED", CLR_APPLIED);
	else if (st->feedback == 2)
		draw_text(48, h - 50, "DISCARDED", CLR_DISCARD);
	else
		draw_text(48, h - 50, "OK: APPLY   BACK: CANCEL", CLR_DIM);

	for (int row = 0; row < 2; row++) {
		row_y = 120 + row * 108;
		right = w - 88;

		osd_show_rect(32, (unsigned int)row_y, (unsigned int)(w - 64), 88,
		              (st->selected == row) ? CLR_ROW_SEL : CLR_ROW);
		if (st->selected == row)
			osd_show_rect(32, (unsigned int)row_y, 6, 88, CLR_ACCENT);

		if (row == 0) {
			draw_text(64, row_y + 34, "GOVERNOR", CLR_TEXT);

			if (st->gov_n <= 0) {
				draw_text_right(right, row_y + 34, "N/A", CLR_DIM);
			} else {
				val = st->govs[st->gov_pending];
				if (st->gov_pending != st->gov_applied)
					color = CLR_PENDING;
				else if (st->gov_n == 1)
					color = CLR_DIM;	/* 只有一档，点也没用 */
				else
					color = CLR_TEXT;
				draw_text_right(right, row_y + 34, val, color);
			}
		} else {
			draw_text(64, row_y + 34, "BLANK AFTER", CLR_TEXT);
			val = timeout_names[st->to_pending];
			color = (st->to_pending != st->to_applied)
				? CLR_PENDING : CLR_TEXT;
			draw_text_right(right, row_y + 34, val, color);
		}
	}

	draw_button(w - 484, h - 130, 200, 70, "OK",
	            st->feedback == 1);
	draw_button(w - 264, h - 130, 200, 70, "BACK",
	            st->feedback == 2);
}

int settings_tap(settings_t *st, int x, int y, long long now_ms)
{
	int w, h;

	if (!st->active || st->exit_at_ms > 0)
		return 0;

	layout(&w, &h);

	/* 确定 */
	if (x >= w - 484 && x < w - 284 && y >= h - 130 && y < h - 60) {
		if (st->gov_n > 0 && st->gov_pending != st->gov_applied) {
			if (gov_apply(st) == 0)
				st->gov_applied = st->gov_pending;
		}
		st->to_applied = st->to_pending;

		st->dirty = (st->gov_pending != st->gov_applied) ||
		            (st->to_pending != st->to_applied);

		if (st->gov_n > 0)
			LOG_INFO("settings: governor=%s",
			         st->govs[st->gov_applied]);
		else
			LOG_INFO("settings: governor N/A");
		LOG_INFO("settings: blank after %d s",
		         st->to_values[st->to_applied]);

		if (st->dirty) {
			/* 有项没写成功（例如 governor 回读不一致），留在页面 */
			st->feedback = 0;
			st->exit_at_ms = 0;
		} else {
			/* 成功：闪一下 APPLIED，然后自动回预览，效果立刻能看到 */
			st->feedback = 1;
			st->feedback_until_ms = now_ms + 300;
			st->exit_at_ms = now_ms + 300;
		}
		return 1;
	}

	/* 返回：丢弃修改 */
	if (x >= w - 264 && x < w - 64 && y >= h - 130 && y < h - 60) {
		st->gov_pending = st->gov_applied;
		st->to_pending = st->to_applied;
		st->dirty = 0;
		st->feedback = 2;
		st->feedback_until_ms = now_ms + 150;
		st->exit_at_ms = now_ms + 150;
		return 1;
	}

	/* 第 1 行：调频策略 */
	if (row_hit(x, y, 120, w)) {
		st->selected = 0;

		/* 只有一档时点了也没变化，直接忽略，免得以为坏了 */
		if (st->gov_n > 1) {
			st->gov_pending = (st->gov_pending + 1) % st->gov_n;
			st->dirty = (st->gov_pending != st->gov_applied) ||
			            (st->to_pending != st->to_applied);
			LOG_INFO("settings: governor pending=%s",
			         st->govs[st->gov_pending]);
			return 1;
		}
		return 0;
	}

	/* 第 2 行：亮屏时长 */
	if (row_hit(x, y, 228, w)) {
		st->selected = 1;
		st->to_pending = (st->to_pending + 1) % SETTINGS_TIMEOUT_N;
		st->dirty = (st->gov_pending != st->gov_applied) ||
		            (st->to_pending != st->to_applied);
		LOG_INFO("settings: blank pending=%d s",
		         st->to_values[st->to_pending]);
		return 1;
	}

	return 0;
}

int settings_tick(settings_t *st, long long now_ms)
{
	if (!st->active)
		return 0;

	if (st->exit_at_ms > 0 && now_ms >= st->exit_at_ms)
		return 2;

	if (st->feedback != 0 && now_ms >= st->feedback_until_ms) {
		st->feedback = 0;
		return 1;
	}

	return 0;
}

int settings_timeout_s(const settings_t *st)
{
	return st->to_values[st->to_applied];
}
