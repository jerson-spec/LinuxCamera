# v2.0 拆分记录

> 2026-12-13，v2.0 第一步：把主程序拆开。
> 这次只搬家，不改行为——上板指标和拆分前一致。

## 1. 为什么拆

拆分前，`tests/manual/test_camera_preview.c` 是 1240 行，一个 `main()` 里塞着：

- 配置、LCD、日志、背光、光感、设置页的初始化；
- 摄像头打开、设格式、起流；
- 触摸、按键、HTTP、设置页四个事件源的分发；
- YUYV 转换、letterbox 上屏、OSD、图标、翻页；
- 拍照、切分辨率；
- 每秒统计和退出清理。

v1.5 的时候这已经记成技术债了：生产代码写在测试文件里。真正逼我动手的是下一步——**线程化**。
要开采集线程，得先能回答“谁在碰 `camera_t`、谁在碰 LCD”。混在一个函数里，改一处牵连一片。

## 2. 拆成什么样

| 文件 | 行数 | 职责 |
|---|---|---|
| `src/app.c` | 891 | 初始化、主循环、`res_switch`、信号、每秒统计 |
| `src/display.c` | 136 | 按行写 letterbox 图像、三行 OSD、锁/设置图标、翻页、清屏 |
| `src/snapshot.c` | 158 | `camera_grab_jpeg()`、`snapshot_mjpeg()`、文件写入 |
| `src/keys.c` | 80 | 按名字找 event、按键解析、清空事件队列 |
| `tests/manual/test_camera_preview.c` | 28 | 只剩参数解析 + `app_run()` |

新增头文件 `include/app.h`、`display.h`、`keys.h`；`snapshot.h` 补了 `snapshot_mjpeg()` 的声明。

对外接口：

```c
/* app.h */
int  app_run(const char *camera_ini, const char *lcd_ini);

/* display.h */
int  display_image(const unsigned char *rgb, int w, int h, int x0, int y0);
void display_osd(int x0, int y0, const char *l1, const char *l2,
                 const char *l3, int locked);
int  display_flip(void);
void display_clear_all(void);
int  display_lock_icon_hit(int x, int y);
int  display_settings_icon_hit(int x, int y);

/* keys.h */
int  keys_find_event(const char *name);
int  keys_read(int fd);      /* 返回 KEYS_EVENT_SAVE / KEYS_EVENT_RES */
void keys_drain(int fd);
```

## 3. 依赖方向

```text
test_camera_preview (main)
        │
        ▼
      app.c ──┬──> camera.c / lcd.c / yuyv.c       数据通路，这次没动
              ├──> display.c ──> lcd.c / osd.c
              ├──> snapshot.c ─> camera.c
              ├──> keys.c
              ├──> settings.c / backlight.c / lux.c / autolight.c
              └──> http.c
```

没有反向依赖：`display.c` 不认识 `camera_t`，`keys.c` 不认识 app 状态。
`settings.c` 仍然是自成一页（自己画、自己命中），只由 app 调 `settings_draw/tap/tick`。

## 4. 只搬家，不改行为

函数体是原样复制过去的，只有这几处必须改：

1. `handle_buttons()` 原来直接改全局 `g_save/g_res`，现在 `keys_read()` 返回掩码，由 app 层设标志；
2. 上屏从“主循环里内联一段”改成 `display_image()` → `display_osd()` → `display_flip()` 三次调用，**顺序和原来一致**；
3. `clear_screen_buffers()` 改名 `display_clear_all()`，逻辑没动；
4. 删掉了 OSD 那段 `#if 1 ... #else ...` 里的死分支（`#else` 从来没编译过）。

另外有几处“看着怪但故意保留”的逻辑，别当成新写的 bug：

- `res_switch()` 里检查 `lb_p->x_offset < 0` 用的是**旧**偏移；
- 拍照和切分辨率之后都会把 `have_sequence`、`poll_timeout_cnt` 清零；
- 设置页/熄屏期间只 `DQBUF/QBUF`，不转换不上屏。

**没有拆** `camera.c`、`lcd.c`、`yuyv.c`。那是数据通路，本来就该独立，不能为了“拆得彻底”去动它。

## 5. 怎么验证的

编译通过后上板跑同一组检查，和拆分前对比：

- 启动 30 秒：`fps: 15.0`、`conv`/`draw` 与拆分前一致，退出时 `DQbuf = Qbuf = Frames`；
- 触摸：左半边拍照、右半边切分辨率；
- KEY1 / KEY2；
- 上下滑调亮度、遮光触发自动亮度；
- 锁图标、设置页进出、OK/BACK、熄屏与唤醒；
- `kill -USR1` 拍照、`kill -USR2` 切分辨率；
- 浏览器 `/`、`/snapshot.jpg`、`/stream`，断开后预览恢复。

全过，说明这次拆分没有改变行为。

## 6. 没做的事

- 没引入线程（下一步才是）；
- 没改摄像头/显示的数据通路；
- 没加新功能，也没改 OSD 文案；
- 测试程序还叫 `test_camera_preview`，名字没换，免得部署脚本和文档全要跟着改。

## 7. 下一步的落点

线程化要动的地方现在清楚了：

- 采集线程只碰 `camera_t`，`app_run()` 里的局部变量到时候要提升成应用状态；
- 主线程继续管 LCD、触摸、HTTP、设置页；
- `res_switch()` / `snapshot_mjpeg()` / 推流前先 pause 采集线程，等它 ack 再 `camera_stop/start`；
- 帧传递用 3 槽 RGB 环 + mutex/cond，显示慢的时候不覆盖正在读的那块。

## 8. 暂时搁置：三槽环 + wake pipe

线程化第 3 步曾经做了一版更完整的结构，上板前回退了，记在这里免得以后重新踩一遍：

- **槽状态机**：`FREE → WRITING → READY → BUSY → FREE`，四个状态；
- **丢旧保新**：没有空槽时挤掉 seq 最小的 `READY` 帧，主线程永远取最新的一帧；
  三格全 `BUSY/WRITING` 时直接丢这一帧；
- **wake pipe**：采集线程每发布一帧往 pipe 写一个字节，主线程 `poll` 它；
  pipe 两端非阻塞，写满也不会卡住采集；
- **慢消费者测试**：测试程序里按 `d` 让消费端每帧睡 300ms，能看到 fps 掉到 3、
  `dropped` 上涨，但画面始终是最新帧；
- 测试程序还会自己初始化 LCD 上屏，不依赖主程序。

回退的原因不是设计错，而是**当前用不上**：15fps 下单缓冲 + 拷贝就够，环和 pipe 是为
"显示跟不上"和"本地预览 + 推流同时"准备的，现在接进来只增加复杂度，没有可见收益。

**什么时候重启这套设计**：做双端同时的时候。前置是 libjpeg-turbo 编码实验
（encode ≤ 30ms 才有戏），那时再决定是"环 + 拷贝"还是"环 + 指针交换"，以及编码线程
放在采集线程里还是单独一条。

## 9. 主程序接入线程（单缓冲，已完成）

最终接进主程序的是最小版本，没有环、没有 pipe：

- `capture` 内部只留**一块 RGB 帧**，采集线程做 `DQBUF → 短帧检查 → yuyv_to_rgb → QBUF`；
- 主线程每 10ms `poll` 醒一次，`capture_copy()` 把最新一帧拷到自己的 `rgbbuf` 再上屏；
- 没新帧就回去继续 poll，不重画 OSD；
- 拍照、切分辨率、推流前 `capture_pause()`，之后 `capture_resume()`；
- 切分辨率成功后 `capture_resize()` 重分配内部帧，同时更新主线程 `rgbbuf` 的 size。

新增接口只有三个：`capture_copy()`、`capture_resize()`、`capture_conv_ms()`。

实测（800×600）：15.0fps、conv 14.0ms、draw 19.7–21.9ms、dropped 0、RSS 7840 kB。
`draw` 变大是口径问题（现在包含等采集线程锁和拷贝），不是写屏变慢，详见
`docs/performance.md` 的 2026-12-14 一节。

**线程化到此收口**。三槽环 + wake pipe 的设计留在第 8 节，等双端预览时再做；
下一步是 Buildroot。
