#ifndef _APP_H
#define _APP_H

/*
 * 修改（v2.0 拆分）：应用入口。
 *
 * 初始化顺序、主循环、退出清理都在 app.c；
 * 上屏在 display.c，拍照在 snapshot.c，按键在 keys.c，设置页在 settings.c。
 */
int app_run(const char *camera_ini, const char *lcd_ini);

#endif
