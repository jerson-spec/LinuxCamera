/*
 * 修改（v2.0 拆分）：预览上屏。
 *
 * 从 test_camera_preview.c 里原样搬出来的：按行写 letterbox 图像、
 * 三行 OSD、右侧的锁图标和设置入口、双缓冲切页、清屏。
 * 绘制顺序没变：图像 → OSD → 图标 → flip。
 */
#include <stdio.h>
#include <string.h>

#include "display.h"
#include "lcd.h"
#include "osd.h"
#include "log.h"

/*
 * 锁定图标。画在屏幕右侧黑边（x 912..1023）里，
 * 800×600 / 640×480 / 352×288 三种分辨率下画面都盖不到这块。
 *
 * 上锁：闭合锁梁 + 红色 + "LOCK"
 * 解锁：开口锁梁 + 绿色 + "OPEN"
 */
#define LOCK_ICON_X	944
#define LOCK_ICON_Y	8
#define LOCK_ICON_W	64
#define LOCK_ICON_H	80

/* 设置入口，放在锁图标下面一格 */
#define SET_ICON_X	944
#define SET_ICON_Y	96
#define SET_ICON_W	64
#define SET_ICON_H	56

static void lock_icon_draw(int locked)
{
	unsigned int color = locked ? 0x00FF4040 : 0x0040FF40;

	/* 底板：黑边上给个稍亮的方块，看得出这里能点 */
	osd_show_rect(LOCK_ICON_X, LOCK_ICON_Y, LOCK_ICON_W, LOCK_ICON_H,
	              0x00282828);

	/* 锁梁：左竖 + 顶横固定，右竖在上锁时闭合、解锁时只画一截 */
	osd_show_rect(LOCK_ICON_X + 20, LOCK_ICON_Y + 18, 6, 20, color);
	osd_show_rect(LOCK_ICON_X + 20, LOCK_ICON_Y + 18, 24, 6, color);
	if (locked)
		osd_show_rect(LOCK_ICON_X + 38, LOCK_ICON_Y + 18, 6, 20, color);
	else
		osd_show_rect(LOCK_ICON_X + 38, LOCK_ICON_Y + 18, 6, 8, color);

	/* 锁体 */
	osd_show_rect(LOCK_ICON_X + 16, LOCK_ICON_Y + 36, 32, 24, color);

	/* 文字压在锁体下面，两个字都是 4 字符，居中 */
	osd_show_text_shadow(LOCK_ICON_X + 16, LOCK_ICON_Y + 62,
	                     (const unsigned char *)(locked ? "LOCK" : "OPEN"),
	                     color, 0x00000000);
}

static void settings_icon_draw(void)
{
	osd_show_rect(SET_ICON_X, SET_ICON_Y, SET_ICON_W, SET_ICON_H,
	              0x00282828);
	osd_show_text_shadow(SET_ICON_X + 20, SET_ICON_Y + 20,
	                     (const unsigned char *)"SET",
	                     0x00C0C0C0, 0x00000000);
}

int display_lock_icon_hit(int x, int y)
{
	return x >= LOCK_ICON_X && x < LOCK_ICON_X + LOCK_ICON_W &&
	       y >= LOCK_ICON_Y && y < LOCK_ICON_Y + LOCK_ICON_H;
}

int display_settings_icon_hit(int x, int y)
{
	return x >= SET_ICON_X && x < SET_ICON_X + SET_ICON_W &&
	       y >= SET_ICON_Y && y < SET_ICON_Y + SET_ICON_H;
}

int display_image(const unsigned char *rgb, int w, int h, int x0, int y0)
{
	int i;

	for (i = 0; i < h; i++) {
		if (lcd_write_line_rgb888(y0 + i, x0,
		                          (unsigned char *)rgb +
		                          (size_t)i * 3 * (size_t)w, w) < 0) {
			LOG_ERROR("lcd_write_line_rgb888 failed at line %d", i);
			return -1;
		}
	}

	return 0;
}

void display_osd(int x0, int y0,
                 const char *line1, const char *line2, const char *line3,
                 int locked)
{
	osd_show_text_shadow(x0 + 8, y0 + 8,
	                     (const unsigned char *)line1,
	                     0x00FFFFFF, 0x00000000);
	osd_show_text_shadow(x0 + 8, y0 + 8 + 18,
	                     (const unsigned char *)line2,
	                     0x00FFFFFF, 0x00000000);
	osd_show_text_shadow(x0 + 8, y0 + 8 + 36,
	                     (const unsigned char *)line3,
	                     0x00FFFFFF, 0x00000000);

	/* 图标每帧重画，画在右侧黑边里，不挡画面 */
	lock_icon_draw(locked);
	settings_icon_draw();
}

int display_flip(void)
{
	if (!lcd_doublebuffering_on())
		return 0;

	if (lcd_flip() < 0) {
		LOG_ERROR("lcd_flip failed, single buffer fallback");
		return -1;
	}

	return 0;
}

void display_clear_all(void)
{
	struct fb_var_screeninfo vi;
	int i;

	memset(&vi, 0, sizeof(vi));
	Get_lcd_parameters(NULL, &vi);

	for (i = 0; i < 2; i++) {
		osd_show_rect(0, 0, (unsigned int)vi.xres,
		              (unsigned int)vi.yres, 0x00000000);
		if (lcd_doublebuffering_on())
			(void)lcd_flip();
	}
}
