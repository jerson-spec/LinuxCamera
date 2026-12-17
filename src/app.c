/*
 * 修改（v2.0 拆分）：应用主体。
 *
 * 从 test_camera_preview.c 里搬出来的初始化和主循环，逻辑没动：
 * 采集 → 转换 → 上屏 → OSD，外加触摸/按键/设置页/HTTP。
 * 上屏交给 display.c，拍照交给 snapshot.c，按键解析交给 keys.c。
 */
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <stdio.h>
#include <string.h>
#include <poll.h>
#include <errno.h>
#include <stdlib.h>
#include <signal.h>
#include <time.h>
#include <linux/videodev2.h>

#include "app.h"
#include "config.h"
#include "lcd.h"
#include "yuyv.h"
#include "log.h"
#include "camera.h"
#include "touch.h"
#include "http.h"
#include "snapshot.h"
#include "backlight.h"
#include "lux.h"
#include "autolight.h"
#include "settings.h"
#include "display.h"
#include "keys.h"
#include "capture.h"
#include "watchdog.h"

static volatile sig_atomic_t g_stop = 0;
static volatile sig_atomic_t g_save = 0;
static volatile sig_atomic_t g_res = 0;
/* 上下滑的亮度增减，+1 加一档，-1 减一档 */
static volatile sig_atomic_t g_bright = 0;
/* 触摸屏锁定状态，1 = 已上锁，点击只认图标 */
static int g_locked = 0;

typedef struct {
	unsigned int width;
	unsigned int height;
} res_switch_t;

/* 返回当前进程的 VmRSS，单位 kB；失败返回 -1 */
static long get_vmrss_kb(void)
{
	FILE *fp = fopen("/proc/self/status", "r");
	char line[256];
	long kb = -1;

	if (fp == NULL)
		return -1;

	while (fgets(line, sizeof(line), fp) != NULL) {
		if (strncmp(line, "VmRSS:", 6) == 0) {
			sscanf(line + 6, "%ld", &kb);
			break;
		}
	}
	fclose(fp);

	return kb;
}

/* 单调时钟，单位 ms */
static double get_time_ms(void)
{
	struct timespec ts;

	if (clock_gettime(CLOCK_MONOTONIC, &ts) == -1) {
		LOG_ERROR("clock_gettime");
		return 0.0;
	}

	return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1000000.0;
}

static void on_sigint(int sig)
{
	(void)sig;
	g_stop = 1;
}

static void on_sigusr1(int sig)
{
	(void)sig;
	g_save = 1;
}

static void on_sigusr2(int sig)
{
	(void)sig;
	g_res = 1;
}

/*
 * 返回值：
 *   0  转换成功，预览已恢复
 *   1  转换失败，但预览已恢复（可以继续跑）
 *  -1  预览恢复失败（必须退出）
 */
static int res_switch(camera_t *cam, const app_config_t *cfg,
                      res_switch_t *res_switch_p,
                      unsigned char **rgbbuf_p, letterbox_t *lb_p)
{
	int ret = 1;
	size_t size;
	struct pollfd pfd;
	struct fb_var_screeninfo lcd_var_screeninfo;
	unsigned char *newbuf = NULL;

	unsigned int width = res_switch_p->width;
	unsigned int height = res_switch_p->height;

	unsigned int restore_width = cam->width;
	unsigned int restore_height = cam->height;

	if (cam->width == width && cam->height == height)
		return 0;

	Get_lcd_parameters(NULL, &lcd_var_screeninfo);

	if ((int)width > (int)lcd_var_screeninfo.xres ||
	    (int)height > (int)lcd_var_screeninfo.yres) {
		LOG_ERROR("res_switch: %ux%u larger than screen %ux%u",
		          width, height,
		          lcd_var_screeninfo.xres, lcd_var_screeninfo.yres);
		return 1;
	}

	/* camera_stop */
	camera_stop(cam);

	/* set format: width * height */
	if (camera_set_format(cam, (int)width, (int)height, cam->pixfmt) < 0)
		goto restore;

	if (lb_p->x_offset < 0 || lb_p->y_offset < 0) {
		LOG_ERROR("camera %ux%u larger than screen %ux%u",
		          cam->width, cam->height,
		          lcd_var_screeninfo.xres, lcd_var_screeninfo.yres);
		goto restore;
	}

	/* 重新申请 RGB 缓冲 */
	size = (size_t)cam->width * (size_t)cam->height * 3;
	newbuf = malloc(size);
	if (newbuf == NULL) {
		LOG_ERROR("malloc rgb buffer (%lu bytes): %s",
		          (unsigned long)size, strerror(errno));
		goto restore;
	}
	memset(newbuf, 0, size);

	camera_set_fps_if_needed(cam, 1, 30);

	/* camera_start */
	if (camera_start(cam, cfg->buffers) < 0)
		goto restore;

	pfd.fd = cam->fd;
	pfd.events = POLLIN;
	if (poll(&pfd, 1, 5000) <= 0 || !(pfd.revents & POLLIN)) {
		LOG_ERROR("res_switch: poll error");
		goto stop;
	}

	/* 更新 offset、rgbbuf */
	lb_p->x_offset = ((int)lcd_var_screeninfo.xres - (int)cam->width) / 2;
	lb_p->y_offset = ((int)lcd_var_screeninfo.yres - (int)cam->height) / 2;

	free(*rgbbuf_p);
	*rgbbuf_p = newbuf;
	newbuf = NULL;

	lcd_clear();
	return 0;

stop:
	camera_stop(cam);

restore:
	free(newbuf);
	if (camera_set_format(cam, (int)restore_width, (int)restore_height,
	                      cam->pixfmt) < 0) {
		ret = -1;
		goto restore_fail;
	}

	camera_set_fps_if_needed(cam, 1, 30);

	if (camera_start(cam, cfg->buffers) < 0) {
		ret = -1;
		goto restore_fail;
	}
restore_fail:
	if (ret == -1)
		LOG_ERROR("res_switch: failed to restore preview");

	return ret;
}

/* 画设置页并切页：双缓冲下不 flip 看不到新内容 */
static void settings_show(settings_t *st, long long now_ms)
{
	settings_draw(st, now_ms);

	if (lcd_doublebuffering_on())
		(void)lcd_flip();
}

int app_run(const char *camera_cfg_path, const char *lcd_cfg_path)
{
	int ret;
	int exit_code = 0;
	int lcd_ok = 0;
	int tch_ok = 0;
	int http_ok = 0;
	int bl_ok = 0;
	int lux_ok = 0;
	int http_fd = -1;
	int key_fd = -1;
	int cap_ok = 0;

	struct fb_var_screeninfo lcd_var_screeninfo;
	struct sigaction sa;
	struct timespec ts;
	struct tm tm;

	camera_t cam;
	capture_t cap;
	watchdog_t wd;
	backlight_t bl;
	lux_t lx;
	autolight_t al;
	settings_t st;
	letterbox_t lb;
	unsigned char *rgbbuf = NULL;
	size_t size = 0;
	size_t shot_len = 0;
	unsigned int pixfmt;

	app_config_t camera_cfg;
	app_config_t lcd_cfg;

	unsigned int frames;
	unsigned long dropped;
	double t0, t1, t2, t3, last_t0;
	double wait_time, conv_time, draw_time, n;
	double fps = 0.0;

	/* lux_val = -1 表示还没采到；last_lux_ms 控制 200ms 采样周期 */
	int lux_val = -1;
	long long last_lux_ms = 0;

	/* 亮屏超时用。screen_off = 1 表示已经熄屏，等下一次输入唤醒 */
	long long last_input_ms = 0;
	int screen_off = 0;

	char tbuf[32];
	char filename[512];
	const char *ext = "jpg";

	memset(&cam, 0, sizeof(cam));
	cam.fd = -1;
	memset(&cap, 0, sizeof(cap));
	memset(&wd, 0, sizeof(wd));
	wd.fd = -1;
	memset(&bl, 0, sizeof(bl));
	bl.fd = -1;
	memset(&lx, 0, sizeof(lx));
	lx.fd = -1;
	memset(&camera_cfg, 0, sizeof(camera_cfg));
	memset(&lcd_cfg, 0, sizeof(lcd_cfg));
	memset(&lb, 0, sizeof(lb));

	frames = 0;
	dropped = 0;
	last_t0 = wait_time = conv_time = draw_time = n = 0.0;

	/* 1. 相机配置（相机模块不再负责解析 ini） */
	if (config_load(camera_cfg_path, &camera_cfg) < 0) {
		fprintf(stderr, "can't load camera config: %s\n", camera_cfg_path);
		return -1;
	}
	config_print(&camera_cfg);

	if (mkdir(camera_cfg.save_dir, 0755) < 0 && errno != EEXIST) {
		fprintf(stderr, "mkdir %s: %s\n",
		        camera_cfg.save_dir, strerror(errno));
		return -1;
	}

	/* 2. LCD（注意：lcd_init 内部会把日志切到 lcd.log） */
	if (lcd_init((char*)lcd_cfg_path, &lcd_cfg) < 0) {
		fprintf(stderr, "lcd_init failed\n");
		return -1;
	}
	lcd_ok = 1;
	Is_full_range(&lcd_cfg);
	Get_lcd_parameters(NULL, &lcd_var_screeninfo);
	config_print(&lcd_cfg);

	/* 3. 日志按 camera.ini 再初始化一次，之后走 camera.log */
	{
		log_level_t log_level;

		if (log_level_parse(camera_cfg.log_level, &log_level) < 0) {
			LOG_ERROR("bad log level: %s", camera_cfg.log_level);
		} else if (log_init(log_level, camera_cfg.log_file) < 0) {
			LOG_ERROR("log_init %s failed: %s",
			          camera_cfg.log_file, strerror(errno));
		}
	}

	/*
	 * 看门狗：日志已初始化、后面的硬件初始化开始前武装；从这里开始
	 * 初始化失败或卡死也能由硬件超时复位。
	 * 默认不写 magic 'V'，任何退出都会在超时后复位；CAMERA_WATCHDOG=0
	 * 只是开发期临时关闭，正常启动不设置。
	 */
	const char *watchdog_env = getenv("CAMERA_WATCHDOG");

	if (watchdog_env != NULL && strcmp(watchdog_env, "0") == 0) {
		LOG_INFO("watchdog: disabled by CAMERA_WATCHDOG=0");
	} else if (watchdog_open(&wd, "/dev/watchdog") < 0) {
		LOG_WARN("watchdog: continue without it");
	}

	/* 3.5 背光：失败只告警，采集和显示才是主功能 */
	if (backlight_init(&bl, NULL, BACKLIGHT_DEFAULT_PERCENT) == 0)
		bl_ok = 1;
	else
		LOG_WARN("backlight init failed, continue without it");

	/* 3.6 光感 + 自动亮度；打不开就退化成纯手动 */
	autolight_init(&al, bl_ok ? backlight_level(&bl) : 0,
	               (long long)get_time_ms());
	if (lux_open(&lx, LUX_DEFAULT_DEV, LUX_DEFAULT_ADDR) == 0)
		lux_ok = 1;
	else
		LOG_WARN("lux init failed, auto brightness off");

	/* 设置页初始化。默认不自动熄屏，行为保持不变 */
	settings_init(&st, 0);
	last_input_ms = (long long)get_time_ms();

	/* 4. 相机：打开、设格式、请求帧率 */
	pixfmt = camera_pixfmt_from_string(camera_cfg.format);
	if (pixfmt == 0) {
		LOG_ERROR("unsupported format: %s", camera_cfg.format);
		exit_code = -1;
		goto cleanup;
	}
	if (camera_open(&cam, camera_cfg.device) < 0) {
		exit_code = -1;
		goto cleanup;
	}
	if (camera_set_format(&cam, camera_cfg.width, camera_cfg.height,
	                      pixfmt) < 0) {
		exit_code = -1;
		goto cleanup;
	}
	if (cam.width != lcd_var_screeninfo.xres ||
	    cam.height != lcd_var_screeninfo.yres) {
		LOG_WARN("camera %ux%u != lcd %ux%u, letterbox enabled",
		         cam.width, cam.height,
		         lcd_var_screeninfo.xres, lcd_var_screeninfo.yres);
	}
	(void)camera_set_fps(&cam, 1, 30);	/* 尽力而为 */

	/* 居中偏移只和分辨率、屏幕有关，算一次就够 */
	lb.x_offset = ((int)lcd_var_screeninfo.xres - (int)cam.width) / 2;
	lb.y_offset = ((int)lcd_var_screeninfo.yres - (int)cam.height) / 2;

	if (lb.x_offset < 0 || lb.y_offset < 0) {
		LOG_ERROR("camera %ux%u larger than screen %ux%u",
		          cam.width, cam.height,
		          lcd_var_screeninfo.xres, lcd_var_screeninfo.yres);
		exit_code = -1;
		goto cleanup;
	}

	/* 5. 触摸屏 */
	touch_t tch;
	int touch_ev;
	char touch_dev[32];

	/* 按名字找 goodix-ts，找不到再退回 event1 */
	touch_ev = keys_find_event("goodix-ts");
	if (touch_ev >= 0)
		snprintf(touch_dev, sizeof(touch_dev),
		         "/dev/input/event%d", touch_ev);
	else
		snprintf(touch_dev, sizeof(touch_dev), "/dev/input/event1");

	if (touch_open(&tch, touch_dev) < 0) {
		LOG_WARN("touch open %s failed", touch_dev);
	} else {
		tch_ok = 1;
		/*
		 * 驱动通过 EVIOCGABS 报的是 800x480，但它实际发的是 1024x600
		 * 的屏幕坐标，用 evtest 摸四角确认后在这里覆盖。
		 */
		touch_set_range(&tch, 0, 1023, 0, 599);
	}

	/* 6. HTTP 服务 */
	http_fd = http_init();
	if (http_fd < 0) {
		LOG_WARN("http init failed, continue without http");
	} else {
		http_ok = 1;
	}

	/* 7. 信号 */
	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = on_sigusr1;
	sigemptyset(&sa.sa_mask);
	sa.sa_flags = SA_RESTART;
	if (sigaction(SIGUSR1, &sa, NULL) < 0) {
		LOG_ERROR("sigaction SIGUSR1: %s", strerror(errno));
		exit_code = -1;
		goto cleanup;
	}
	sa.sa_handler = on_sigusr2;
	if (sigaction(SIGUSR2, &sa, NULL) < 0) {
		LOG_ERROR("sigaction SIGUSR2: %s", strerror(errno));
		exit_code = -1;
		goto cleanup;
	}
	sa.sa_handler = on_sigint;
	if (sigaction(SIGINT, &sa, NULL) < 0) {
		LOG_ERROR("sigaction SIGINT: %s", strerror(errno));
		exit_code = -1;
		goto cleanup;
	}

	/* 8. RGB 缓冲 */
	size = (size_t)cam.width * (size_t)cam.height * 3;
	rgbbuf = malloc(size);
	if (rgbbuf == NULL) {
		LOG_ERROR("malloc rgb buffer (%lu bytes): %s",
		          (unsigned long)size, strerror(errno));
		exit_code = -1;
		goto cleanup;
	}
	memset(rgbbuf, 0, size);

	/* 9. 起流，然后把相机交给采集线程 */
	if (camera_start(&cam, camera_cfg.buffers) < 0) {
		exit_code = -1;
		goto cleanup;
	}

	if (capture_start(&cap, &cam, &camera_cfg,
	                  (int)cam.width, (int)cam.height) < 0) {
		exit_code = -1;
		goto cleanup;
	}
	cap_ok = 1;

	/*
	 * poll 三个来源：触摸、HTTP 监听、按键。相机归采集线程，
	 * 主线程靠 poll 的 10ms 超时醒来，再 capture_copy() 取帧。
	 */
	struct pollfd fds[3];
	int nfds = 0;
	int touch_idx = -1;
	int http_idx = -1;
	int key_idx = -1;
	int key_ev;
	char key_dev[32];

	if (tch_ok) {
		touch_idx = nfds;
		fds[nfds].fd = tch.fd;  fds[nfds].events = POLLIN;  nfds++;
	}
	if (http_ok) {
		http_idx = nfds;
		fds[nfds].fd = http_fd; fds[nfds].events = POLLIN;  nfds++;
	}

	/* 按名字打开 lc-button 驱动注册的 input 设备 */
	key_ev = keys_find_event("lc-button");
	if (key_ev >= 0) {
		snprintf(key_dev, sizeof(key_dev), "/dev/input/event%d", key_ev);
		key_fd = open(key_dev, O_RDONLY | O_NONBLOCK);
		if (key_fd >= 0) {
			key_idx = nfds;
			fds[nfds].fd = key_fd;
			fds[nfds].events = POLLIN;
			nfds++;
			LOG_INFO("button: %s", key_dev);
		} else {
			LOG_WARN("open %s failed: %s", key_dev, strerror(errno));
		}
	} else {
		LOG_WARN("lc-button not found");
	}

	last_t0 = get_time_ms();
	while (!g_stop) {
		/* 主循环正常推进时喂狗；/stream 长循环在 http.c 里喂 */
		(void)watchdog_ping(&wd);

		t0 = get_time_ms();

		/* 10ms 醒一次：没有输入事件也要看看采集线程有没有新帧 */
		ret = poll(fds, nfds, 10);
		if (ret < 0) {
			if (errno == EINTR)
				continue;
			LOG_ERROR("poll: %s", strerror(errno));
			exit_code = -2;
			break;
		}

		/* 读触摸屏事件 */
		if (touch_idx >= 0 && (fds[touch_idx].revents & POLLIN)) {
			int tx, ty;
			int r = touch_read(&tch, &tx, &ty);
			if (r < 0) {
				LOG_WARN("touch read error");
			} else if (r == 1) {
				long long now = (long long)get_time_ms();

				last_input_ms = now;

				/*
				 * 熄屏后第一下只负责亮屏，不触发任何动作；
				 * 设置页里只认行和按钮；其余才走手势和左右分区。
				 */
				if (screen_off) {
					screen_off = 0;
					backlight_on(&bl);
					last_t0 = (double)now;
					LOG_INFO("screen wake");
				} else if (st.active) {
					if (settings_tap(&st, tx, ty, now))
						settings_show(&st,
						              (long long)get_time_ms());
				} else if (tch.gesture == TOUCH_GESTURE_SWIPE_UP) {
					LOG_INFO("swipe up");
					g_bright = 1;
				} else if (tch.gesture == TOUCH_GESTURE_SWIPE_DOWN) {
					LOG_INFO("swipe down");
					g_bright = -1;
				} else {
					LOG_INFO("tap: %d,%d", tx, ty);

					/*
					 * 先判图标。上锁只禁左右分区，
					 * 滑动亮度、KEY1/KEY2、HTTP 都不受影响。
					 */
					if (display_settings_icon_hit(tx, ty)) {
						settings_open(&st);
						settings_show(&st, now);
						LOG_INFO("settings open");
					} else if (display_lock_icon_hit(tx, ty)) {
						g_locked = !g_locked;
						LOG_INFO("screen %s",
						         g_locked ? "locked" : "unlocked");
					} else if (g_locked) {
						LOG_INFO("locked, tap ignored");
					} else if (tx > (int)lcd_var_screeninfo.xres / 2) {
						g_res = 1;
					} else {
						g_save = 1;
					}
				}
			}
		}

		/* 按键。熄屏时先唤醒，设置页里吞掉，其余才拍照/切分辨率 */
		if (key_idx >= 0 && (fds[key_idx].revents & POLLIN)) {
			long long now = (long long)get_time_ms();

			last_input_ms = now;

			if (screen_off) {
				keys_drain(key_fd);
				screen_off = 0;
				backlight_on(&bl);
				last_t0 = (double)now;
				LOG_INFO("screen wake (key)");
			} else if (st.active) {
				keys_drain(key_fd);
			} else {
				int ev = keys_read(key_fd);

				if (ev & KEYS_EVENT_SAVE)
					g_save = 1;
				if (ev & KEYS_EVENT_RES)
					g_res = 1;
			}
		}

		/*
		 * HTTP 只留一个入口。
		 * http_accept 拿到连接 fd 后交给 http_serve，
		 * 由它解析路径并分发到 /snapshot.jpg 或 /stream。
		 * 拍照/推流都会 stop/start 流，所以 sequence 要重置。
		 */
		if (http_idx >= 0 && (fds[http_idx].revents & POLLIN)) {
			int cfd = http_accept(http_fd);

			if (cfd >= 0) {
				/* 拍照/推流都会 stop/start 相机，先让采集线程停下 */
				if (capture_pause(&cap) < 0) {
					close(cfd);
					exit_code = -4;
					break;
				}
				http_serve(cfd, &cam, &camera_cfg, &g_stop, &wd);
				capture_resume(&cap);
			}

			/* 推流结束后把触摸队列清空，避免“补触发” */
			touch_flush(&tch);

			continue;
		}

		/*
		 * 设置页 / 熄屏期间：只处理设置页的 tick 和退出，不去取帧。
		 * 采集线程还在跑，帧会覆盖到内部缓冲里，不会堆 buffer。
		 */
		if (st.active || screen_off) {
			if (st.active) {
				int tr = settings_tick(&st,
				                       (long long)get_time_ms());

				if (tr == 1)
					settings_show(&st,
					              (long long)get_time_ms());
				else if (tr == 2) {
					settings_close(&st);
					display_clear_all();
					last_input_ms = (long long)get_time_ms();
					LOG_INFO("settings close");
				}
			}

			continue;
		}

		/* 从采集线程拷最新一帧；没有新帧就回去继续 poll */
		t1 = get_time_ms();
		if (!capture_copy(&cap, rgbbuf, size)) {
			if (capture_has_error(&cap)) {
				LOG_ERROR("capture: worker error");
				exit_code = -4;
				break;
			}
			continue;
		}

		frames++;
		dropped = capture_dropped(&cap);

		/* 上屏（按行写，letterbox 居中） */
		if (display_image(rgbbuf, (int)cam.width, (int)cam.height,
		                  lb.x_offset, lb.y_offset) < 0) {
			exit_code = -8;
			break;
		}

		t2 = get_time_ms();
		t3 = t2;
		wait_time += t1 - t0;
		conv_time += capture_conv_ms(&cap);
		draw_time += t2 - t1;
		n++;

		/* 每秒统计 */
		if ((t3 - last_t0) >= 1000.0) {
			double dt = t3 - last_t0;

			fps = n * 1000.0 / dt;
			LOG_INFO("fps: %.1f, wait: %.1f, conv: %.1f, draw: %.1f, dropped: %lu, rss: %ld kB",
			         fps, wait_time / n, conv_time / n, draw_time / n,
			         dropped, get_vmrss_kb());
			last_t0 = t3;
			wait_time = conv_time = draw_time = n = 0;
		}

		/* 亮屏超时到点就关背光，触摸/按键唤醒见上面的分支 */
		if (bl_ok && !screen_off) {
			int timeout_s = settings_timeout_s(&st);
			long long now = (long long)get_time_ms();

			if (timeout_s > 0 &&
			    now - last_input_ms >= (long long)timeout_s * 1000) {
				if (backlight_off(&bl) == 0) {
					screen_off = 1;
					LOG_INFO("screen off (idle %d s)", timeout_s);
				}
			}
		}

		/* 滑动调亮度：一次滑一档，写 sysfs 几微秒 */
		if (g_bright != 0) {
			int delta = (int)g_bright;

			g_bright = 0;
			if (bl_ok && backlight_step(&bl, delta) == 0) {
				/* 手动调过就让自动让路，并把档位同步过去 */
				autolight_manual(&al, (long long)get_time_ms());
				autolight_sync(&al, backlight_level(&bl));
				LOG_INFO("bright: %d%% (manual)",
				         backlight_percent(&bl));
			}
		}

		/* 自动亮度：200ms 采一次，不每帧读 */
		if (lux_ok && (t3 - last_lux_ms) >= AUTOLIGHT_SAMPLE_MS) {
			int lv;

			last_lux_ms = (long long)t3;
			if (lux_read(&lx, &lv) == 0) {
				lux_val = lv;

				if (bl_ok) {
					int nl = autolight_update(&al, lv,
					                          backlight_max_level(&bl),
					                          (long long)t3);

					if (nl >= 0) {
						backlight_set_level(&bl, nl);
						LOG_INFO("auto bright: %d%% (lux %d)",
						         backlight_percent(&bl), lv);
					}
				}
			}
		}

		/* 拍照：触发源只是置标志，真正处理在循环里 */
		if (g_save) {
			int r;
			double t_shot_s = get_time_ms();

			clock_gettime(CLOCK_REALTIME, &ts);
			localtime_r(&ts.tv_sec, &tm);
			strftime(tbuf, sizeof(tbuf), "%Y%m%d_%H%M%S", &tm);
			snprintf(filename, sizeof(filename), "%s/IMG_%s.%s",
			         camera_cfg.save_dir, tbuf, ext);

			/* 拍照要 stop/start 相机，先让采集线程停在安全点 */
			if (capture_pause(&cap) < 0) {
				exit_code = -9;
				g_save = 0;
				break;
			}

			r = snapshot_mjpeg(&cam, &camera_cfg, filename, &shot_len);

			capture_resume(&cap);

			if (r < 0) {
				exit_code = -9;
				g_save = 0;
				break;
			}
			if (r == 0)
				LOG_INFO("snapshot: %s (%lu bytes, %.0f ms)",
				         filename, (unsigned long)shot_len,
				         get_time_ms() - t_shot_s);
			else
				LOG_WARN("snapshot failed, preview restored");

			g_save = 0;
		}

		/* 切换分辨率 */
		if (g_res) {
			int r;
			static int sw_index = 2;
			res_switch_t res_sw[3] = {{800, 600}, {640, 480}, {352, 288}};
			double t_switch_s = get_time_ms();

			if (sw_index > 3)
				sw_index = 1;

			/* 切分辨率要 stop/start 相机，先停采集线程 */
			if (capture_pause(&cap) < 0) {
				exit_code = -10;
				g_res = 0;
				break;
			}

			r = res_switch(&cam, &camera_cfg, &res_sw[sw_index - 1],
			               &rgbbuf, &lb);

			if (r == 0) {
				/* 内部帧跟着换尺寸；失败就退出，别拿旧尺寸继续跑 */
				size = (size_t)cam.width * (size_t)cam.height * 3;
				if (capture_resize(&cap, (int)cam.width,
				                   (int)cam.height) < 0) {
					capture_resume(&cap);
					exit_code = -10;
					g_res = 0;
					break;
				}
			}

			capture_resume(&cap);

			if (r < 0) {
				exit_code = -10;
				g_res = 0;
				break;
			}
			if (r == 0) {
				LOG_INFO("res switch to %u*%u ( %.0f ms)",
				         res_sw[sw_index - 1].width,
				         res_sw[sw_index - 1].height,
				         get_time_ms() - t_switch_s);
				sw_index++;
			} else {
				LOG_WARN("res switch failed, preview restored");
			}

			g_res = 0;
		}

		/* OSD 绘制：三行文字 + 右侧图标，最后切页 */
		{
			char osd1[64];
			char osd2[64];
			char osd3[64];

			snprintf(osd1, sizeof(osd1), "res: %u*%u",
			         cam.width, cam.height);

			if (bl_ok && lux_ok)
				snprintf(osd2, sizeof(osd2),
				         "fps: %.1f  drop: %lu  bl: %d%%  lux: %d",
				         fps, dropped,
				         backlight_percent(&bl), lux_val);
			else if (bl_ok)
				snprintf(osd2, sizeof(osd2),
				         "fps: %.1f  drop: %lu  bl: %d%%",
				         fps, dropped, backlight_percent(&bl));
			else
				snprintf(osd2, sizeof(osd2),
				         "fps: %.1f  drop: %lu", fps, dropped);

			/* 上锁时把提示换成解锁方式，避免以为程序卡死 */
			if (g_locked)
				snprintf(osd3, sizeof(osd3),
				         "LOCKED: tap icon to unlock / swipe: bright");
			else
				snprintf(osd3, sizeof(osd3),
				         "tap L: shot / tap R: res / swipe: bright");

			display_osd(lb.x_offset, lb.y_offset, osd1, osd2, osd3,
			            g_locked);
			display_flip();
		}
	}

	LOG_INFO("Frames: %u, capture: produced=%lu dropped=%lu",
	         frames, capture_produced(&cap), capture_dropped(&cap));

cleanup:
	if (exit_code != 0)
		LOG_ERROR("exit_code: %d", exit_code);

	/* 先停采集线程，再关相机 */
	if (cap_ok)
		capture_stop(&cap);
	if (cam.fd >= 0)
		camera_close(&cam);
	if (http_ok)
		http_close(http_fd);
	if (key_fd >= 0)
		close(key_fd);
	free(rgbbuf);

	/* 光感 / 背光都要在 lcd_deinit 之前收，因为 lcd_deinit 会关日志 */
	if (lux_ok)
		lux_close(&lx);
	if (bl_ok)
		backlight_deinit(&bl);

	if (lcd_ok)
		lcd_deinit();
	if (tch_ok)
		touch_close(&tch);

	/* 不写 magic 'V'：关闭 fd 后由 imx2-wdt 超时复位兜底 */
	watchdog_close(&wd);

	return (exit_code != 0) ? -1 : 0;
}
