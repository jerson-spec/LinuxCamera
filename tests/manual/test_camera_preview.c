/*
 * v2.0 拆分后这里只剩入口。
 *
 * 真正的初始化、主循环、清理在 src/app.c（app_run）；
 * 上屏、拍照、按键、设置页分别在 display.c / snapshot.c / keys.c / settings.c。
 *
 *   ./test_camera_preview [path/camera.ini] [path/lcd.ini]
 */
#include <stdio.h>

#include "app.h"

int main(int argc, char **argv)
{
	const char *camera_cfg_path = "config/camera.ini";
	const char *lcd_cfg_path = "config/lcd.ini";

	if (argc > 3) {
		fprintf(stderr, "Usage:%s [path/camera.ini] [path/lcd.ini]\n",
		        argv[0]);
		return -1;
	}

	if (argc > 1)
		camera_cfg_path = argv[1];
	if (argc > 2)
		lcd_cfg_path = argv[2];

	return app_run(camera_cfg_path, lcd_cfg_path);
}
