#ifndef _DISPLAY_H
#define _DISPLAY_H

/*
 * 修改（v2.0 拆分）：预览上屏。
 *
 * 只负责“把已经转好的 RGB 画到 LCD 上 + OSD + 右侧图标”，
 * 不碰采集、不碰业务状态；letterbox 偏移由调用方给。
 */

/* 按行写图像区，letterbox 居中；返回 -1 表示写屏失败 */
int  display_image(const unsigned char *rgb, int w, int h, int x0, int y0);

/* 三行 OSD + 锁图标 + 设置图标，必须在 flip 之前调用 */
void display_osd(int x0, int y0,
                 const char *line1, const char *line2, const char *line3,
                 int locked);

/* 双缓冲切页；单缓冲时什么都不做。失败返回 -1 */
int  display_flip(void);

/* 把两块 buffer 都清黑（退出设置页时用，避免 letterbox 残影） */
void display_clear_all(void);

/* 右侧两个图标的命中测试，坐标是屏幕坐标 */
int  display_lock_icon_hit(int x, int y);
int  display_settings_icon_hit(int x, int y);

#endif
