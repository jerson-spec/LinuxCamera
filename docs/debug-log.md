# [ YUYV < - > RGB ]——26_11_03

- test_Trans_YUYV.c怎么链接test_Draw_region.c得到里面的lcd_put_pixel函数是个问题，得到了以后又怎么用又是个问题，我是简单的#if else,endif把test_Draw_region.c里的main注释了然后再创建了一个新函数Get_lcd_parameters把我想要的东西返回，因此加了一个test_Draw_region.h就放在LCD目录下，然后再在CMakelists里调整了一下，把test_Draw_region原来的add_executable改成了add_library，供test_Trans_YUYV调用，这样做并不规范，但确实能达到目的；

- test_Trans_YUYV.c里的clamp函数我一开始写的不对，压根没起作用，因此以下的YUYV<->RGB的代码夹逼部分都没起作用，是怎么个没起作用呢，是参数传int，里面对这个参数做变化，这样相当于对实参没一点影响，这样做的结果是，lcd上的色条full下：前四条全是白，然后后两条为品红，再一条蓝，一条黑，limit下：白，红，蓝，蓝，蓝，蓝不同程度的蓝，再青，黑，原因是没有夹逼，负值没有截到0而是溢出回绕到255，导致颜色出现混乱；

-  另一个相似的错误是Get_lcd_parameters函数，也是形参取址，调用该函数时传入一个地址，形参地址等于此，然后函数里把test_Draw_region.c里的fb_fix_screeninfo全局结构体地址再赋给形参，相当于从始至终围着形参转而从未对实参及其地址作出半点修改，这样做的后果是得不到lcd的参数，直接段错误；

- 除此之外，yuyv转rgb的公式，full情况下是正确的，以上错误都修改完后full下的显示是正确的白，黄，青，绿，品红，红，蓝，黑八条带，但limit情况下是错误的，公式写错了，一是1.596这个参数写成了1.159，二是g的公式(V1 - 128)前的0.813 ‘-’写成了‘+’，这里比如说取一个rgb，255,0,255,转一下yuyv格式，然后把转出来的数代到这个公式里就可以发现确实错了，并没有正确得到255,0,255，解决的办法就是重新检查公式，对应修改过来，修改完后，两种情况下均能正常显示了；

  
  code -> git : 
  ```
  lcd: yuyv color bars displayed
  ```
  
  ```
  tag: lcd-yuyv-milestone
  ```



# 【 整理目录结构 】——26_11_04

- lcd里面类似于struct fb_fix_screeninfo lcd_fix_screeninfo_t;  unsigned int fb_size;这样的定义不能直接放到.h文件里，如果多个文件包含，重复定义这些变量，必会出错，正确的办法是在.h文件里用extern 声明外部可用，extern struct fb_fix_screeninfo lcd_fix_screeninfo_t; 这样包含该头文件的文件中就可以使用这个变量，但更好的做法是在函数中用参数传递，否则这样使用的次数多了一是会造成混乱，二是在头文件中引入变量，包含该头文件的文件多了，内存占用也会被撑大，不是很规范的做法；我们这里实际上并不需要把这些变量引出去给别的文件用，一开始没想过来后面明白了不必要把这些东西压到头文件里；

- 另外关于头文件中的文件包含，例如在头文件中加#include <linux/fb.h>，这样引用者和源文件里都无需再额外包含该文件，即使包含了，对一般的.h文件，例如这里的fb.h，一般都会有#ifndef ,define的逻辑，所以也没事；这样的方式对引用者来说是个便利，不需要关心引用外部文件后是不是需要补上什么文件包含关系，只关心使用即可；

- 在tests/manual/test_Draw_region.c文件中，一开始是定义struct fb_fix_screeninfo *lcd_fix_screeninfo_p;，然后下面直接调用lcd.h/c的	Get_lcd_parameters(lcd_fix_screeninfo_p,lcd_var_screeninfo_p);函数，然后在下面把里面的成员引出来打印，编译上机，结果就是段错误：这里是野指针，lcd_fix_screeninfo_p在定义后没指向任何值、分配任何空间，然后直接传参，就会造成错误，又因为我们这里这个函数没有错误检查没有返回值，所以一直走到下面的 	LOG_INFO("Length of frame buffer mem : %u\n",lcd_fix_screeninfo.smem_len); 才报段错误；正确的方式是定义后先给他指向一个结构体，然后传参，传完后就可以使用这个指向的结构体，但是这里更简便的办法是直接定义struct fb_fix_screeninfo lcd_fix_screeninfo;，然后	Get_lcd_parameters(&lcd_fix_screeninfo,&lcd_var_screeninfo);，之后就可以打印；

- scripts/*.sh这些脚本文件一开始Ubuntu上运行报/bin: bad interpreter: Permission denied错误，原因是脚本是 **Windows 换行符（CRLF）**，不是 Linux 换行符（LF）。`/usr/bin/env` 看到的解释器名变成了 `bash\r`（多了个 `\r`），所以找不到。解决的办法是 sudo apt install dos2unix -y 
  dos2unix scripts/ *.sh，这是一个用于将 Windows 格式的文本文件转换为 Unix/Linux 格式的工具。这样转换了之后就可以./build.sh或其他.sh文件自动执行经常输入的那些命令了，这里也作了一个提醒，shell命令需要自己会写，光能看懂和修改还不够，短期长期来看都是这样；——另外不要忘了给这些个.sh文件chmod +x *.sh加上可执行权限，加上之后才能够运行，否则会报Permission denied的错误，这种错误加上sudo照样运行不了，因为三个组都没有可执行权限；
  
  code -> git : 
  
  ```
  Change the directory structure, add docs and scripts
  ```
  
  

# [ camera_preview ]——26_11_05

- 一开始编译成RelWithDebInfo时config打印混乱，camera.ini的配置项有的解析不出来，而lcd.ini的配置项就干脆全都没解析，在配置lcd下的config_print那里打印的还是camera.ini的信息，而且是阉割的信息，最后parse log level  error返回，后面发现问题应该是两次config_load，中间出了问题，第二次config_load会**复用同一个 buffer**，导致解析出现混乱，解决的办法是app_config_t定义camera cfg，lcd_cfg结构体后memset(&camera_cfg, 0, sizeof(camera_cfg));，memset(&lcd_cfg, 0, sizeof(camera_cfg));。先把这片空间初始成0，之后再使用，这样就没问题了，但是当我重新编译重新试验后，问题依然存在，后来这个问题我暂时没管，去调试，./build_dbg.sh，./deploy_dbg.sh，板子shell上先gdbserver :1234 ./test_camera_preview，ubuntu上再./gdb.sh test_camera_preview（后面一定要加test_camera_preview，不加的话默认调试的是test_Get_images），之后调试发现居然一点问题没有，我还以为是因为DEBUG的优化关系导致RelWithDebInfo不行DEBUG能行，后面才发现原来我修改完后没有rm -rf build-arm，直接./build.sh没有清**旧的 build 缓存**，所以依然失败，和优化并不相关；——这个错误也提示我在之后应当修改下app_config_t的形式，现在像是一锅大杂烩，各种设备的配置项全用一个结构体表示，不仅不规范，还可能造成错误，后面要把他分离一下；

- 还有一个问题是gdb调试时发现的，程序在yuyv_to_rgb函数里走到	if(full == -1)，判断成立，直接返回-1，然后程序结束，根本走不到下面的lcd_put_pixel，这就是前面留的坑，在yuyv_to_rgb之前必须先调用yuyv.c里的Is_full_range函数根据配置项里是全范围还是有限范围置全局变量full = 1或0，不事先调用这个函数的话我在yuyv.c函数里默认给这个全局变量置值为-1，所以yuyv_to_rgb时出错，这个问题不难发现，后来在test_camera_preview函数里lcd_init 后补上 Is_full_range(&lcd_cfg) 即可;

- 上机后直接执行./test_camera_preview会出现 “画面没有铺满屏幕，而是缩在左上角，并且左上角的画面显示为上面有一条混乱的雪花彩点，下面所有区域均为绿色”的情况，原因在于config/camera.ini里写的format默认是MJPEG/JPEG，而我们代码里做的是采集YUYV格式照片，然后YUYV to RGB，再lcd_put_pixel，所以把配置项里的这一项修改为YUYV即能解决问题，画面显示正常，缩在左上角，因为我们在配置项里选的分辨率是640 * 480，小于这个屏幕分辨率1024 * 600 ，又结合代码，缩在左上角是正常的；

- 把配置项分辨率选择为1024x600后屏幕高度填满，长度没满，右边依然有黑条，原因在于V4L2 的 `S_FMT` 不是“强制设置”，而是“协商”，v4l2-ctl -d /dev/video1 --list-formats-ext检查摄像头设备（video1）支持的分辨率时发现YUYV下只有800x600，下一个就到了1280x720，所以`VIDIOC_S_FMT` 之后驱动就会返回最接近的 800×600 ，因此不是我们预期设置的值，没有填满lcd，想铺满 1024×600的话后面可以采取缩放的方式；

  code -> git : 

  ```
  v0.1: camera YUYV preview on LCD
  ```
  ```
  tag: v0.1
  ```



# [ continuous preview loop ]——26_11_05

- 无调试，编写思路见obsidian；

  code -> git : 

  ```
  camera: continuous preview loop, single buffer (v0.5 step 1)
  ```

  

# [ track and count ]——26_11_06

 **最直观的两个问题：一是快速移动时有撕裂，二是帧率低，撕裂的问题后面可以通过双缓冲垂直同步等手段解决，帧率低的问题现在先测一测：**

- 首先不急，先做一个取放平衡的监测：定义三个变量dq，q和frames，在dqbuf,qbuf的位置分别成功后+1，frames也一样，在绘完一帧后++，这里我一开始没注意把他放到了两层for循环里的底部，结果frames的数当然很大，因为给他记成了绘制的像素数，合理的位置是在两层for循环后，和qbuf挨在一起，在qbuf成功后的位置，因为qbuf如果失败没有放回去的话，就不能认为是成功绘制了一帧，因而不让frames++，与之类似的是如果绘制某一帧时出现bytesused  < width * height * 2，表示短帧，那就不让他继续往下绘制，让他continue跳出本轮循环，在此之前qbuf把buf还回去；最后看结果，dqbuf,qbuf,frames三者应该是要相等的，即取、放、实际的绘制三者应相等，如果结果出现dq > q，表示取的比放的多，说明有取出来的没放回来，那表示循环内中间某环节出了问题，长期来看的话慢慢就会造成卡死，这就是这三个参数的作用，可以及时发现取放不平衡的问题，这里我们试验多次，一分钟，三分钟，几种情况三者都相等，是正常的；

- 之后就是测时间，以一秒为度量测帧率、测耗时、测跳帧，首先引入<time.h>，把获得系统启动后时间clock_gettime函数（参数传CLOCK_MONOTONIC：自系统启动以来的时间（不受系统时间调整影响））封装进一个get_time_ms函数，然后定义几个double型时间变量t0 - t3，分别在1.poll之前、2.poll和dqbuf之后，YUYV->RGB之前、3.YUYV->RGB之后，lcd_put_pixel之前、4.lcd_put_pixel之后获得系统时间，最后对应相减，即得：等待数据时间、YUYV转换时间、lcd绘制时间，我们让他们 += ，实现累加，为下面的打印做准备；——这里第一个t0一定要放在poll之前，我一开始放在poll之后，dqbuf之前，语义是不对的，没有体现记录“等待/dev/video*设备传来数据供我们读”的耗时时间的作用，结果就是这个wait_time始终接近于0；

- 关于丢帧数，buf的sequence成员（帧序列号）可以帮我们实现，如果当前buf的sequence成员比前一个buf的大一，正常，否则不正常，丢帧，把多的部分 += 记录下来，即可；

- 关于fps（每秒帧率），类似的思想，记录当前时间是否已超出前一个记录的时间一秒，是则记为dt，其接近一秒，之后frames / dt，即为fps，此外上面算出的三项耗时时间过了一秒也累加出一个结果，即这一秒内三项的耗时时间都知道了，除以这个frames一秒内绘制帧数，即得一秒内平均每一帧对应的三项耗时时间（ms）；

- 最后的实验结果是稳定后三项加起来乘以fps接近1000，即一秒，且表现为前几秒（6秒左右，第一帧wait时间最长，约一秒，fps接近1，摄像头/驱动要等曝光收敛和第一个完整帧，正常）不太稳定，后面就逐步稳定（与代码的处理、摄像头的节拍、cpu调频均有密切关系），都表现在fps: 15.0左右, wait: 2~3左右, conv: 34.8左右, draw: 28.1左右, dropped: 0，偶发性dropped出现1，即偶尔跳帧，总体表现正常；

- 后面v4l2-ctl -d /dev/video1 --list-formats-ext后看YUYV，800*600分辨率的情况下，fps到顶也就15，也就是说相机特性就是这样，降低分辨率fps能冲到30，这就是帧率的极限了；

- 这里get_time_ms函数的返回值是double，我一开始是直接在最前面加一个（double）强转，但实际上后面的 “sec * 1000”，尤其是“ nsec / 1000000“更需要加强转，原因是ts.tv_sec和nsec是整型，不给他们加强转的话就丢失了浮点精度，因此比较合适的是return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1000000.0 ;

    code -> git : 

    ```
     camera: track DQBUF/QBUF ownership; count fps,time spent on each item,dropped frames
    ```



# [ Enable double buffering ]——26_11_07

- 这里关键是在获取可变参数后设置xres_virtual和yres_virtual，把yres_virtual设置成两倍于lcd分辨率yres，然后再在mmap之前判断一下fb_size，lcd_fix_screeninfo_t.smem_len是否大于两倍的lcd分辨率大小，这里有个坑，是lcd分辨率大小计算时我一开始xres * yres 忘记乘bits_per_pixel了，结果就是这个值很小，和fb_size的34,359,738,368结果，也就是32M相去甚远，这样显然是错误的，这里我能够发现这个问题是因为恰巧这时候检查smem_len大小的判断条件我写的是fb_size == 2 * lcd_size，这个条件显然是不成立的，应该写成大于等于，所以走下面的LOG_ERROR分支把fb_size和lcd_size都打印出来；说来好笑，改完这个还不对，因为没有除以8算字节数，结果就是这个值非常大，这样显然也是错误的，不用==，就算改成>=依然走LOG_ERROR分支把错误打印出来，这两个问题都比较好发现；——一开始我还分不清fb_size，即lcd_fix_screeninfo_t.smem_len，和我们设置的yres_virtual 之间的关系，我以为既然我们设置了xres_virtual ,yres_virtual ，那再重新FBIOGET_FSCREENINFO获取lcd_fix_screeninfo_t.smem_len的时候这个“Length of frame buffer mem”值他会给我们分配为等于这个xres_virtual * yres_virtual 的字节数，实际上并不是这样的，”smem_len 是 驱动 probe 时预留的整块显存（本例 32MB），而yres_virtual  只是告诉驱动“这块内存里，前 1200 行是有效的”“，关于这个的概念模糊是引发我下面很多处错误的罪魁祸首；

- 改完了下面的lcd_init里的相应内容分配好了空间就到上面的lcd_flip函数了，这里面最关键的就是两件事，一是设置绘制翻转，一是设置显示翻转，二者取反，设置区域为绘制另一个区域就显示，设置区域为显示另一个区域就绘制，对应涉及到两个偏移，关于绘制的翻转，只需要在我们原先的pos = mem_addr + y * lcd_fix_screeninfo_t.line_length + x * lcd_var_screeninfo_t.bits_per_pixel / 8;公式基础上加上一个draw_offset ，然后draw_offset 在0和lcd_size lcd分辨率大小之间来回取值即可，这里注意我一开始把他设置的是 xres *yres *bitsperpixel /8，这样不兼容不紧凑的情况，更好的是改成lcd_var_screeninfo_t.yres * lcd_fix_screeninfo_t.line_length；关于显示的翻转，涉及到ioctl FBIOPAN_DISPLAY函数，由他来设置可见区，而这个的偏移计算就用lcd_size / lcd_fix_screeninfo_t.line_length，算出y方向像素偏移，这个值在这里就等于lcd yres分辨率，之后y_offset在0和lcd_size / lcd_fix_screeninfo_t.line_length之间来回取值即可实现可见区在两块区域间不停切换；

- 上机实验发现走到lcd.c 里ioctl FBIOPAN_DISPLAY函数后判断条件不成立走下面的LOG_ERROR("ioctl: FBIOPAN_DISPLAY, xoffset: %u, yoffset: %u",...)分支，因为一开始我没加ioctl 里返回-1的处理，和test_camera_preview.c里调用lcd_flip函数后返回值的判断，所以结果就表现为一直打印LOG_ERROR信息，但是LOG_ERROR打印出来的现象又是符合我们代码逻辑的，即xoffset一直为0，yoffset在0和600之间来回切换（lcd分辨率大小是1024*600），这实际上能证明双缓冲切换是成功了的；这就很奇怪，一开始我还以为设备不支持FBIOPAN_DISPLAY，都已经找好了后备方案（自己 `malloc` 一块  RGB565 后台缓冲，画完 `memcpy` 到 fb），后面重新编译debug，上机gdb调试，结果发现好了，lcd_flip函数成功执行完返回，再去执行lcd_put_pixel（这个时候没注意lcd_put_pixel和lcd_flip的先后顺序，实际上lcd_flip应该在lcd_put_pixel之后，否则最后绘制的一帧永远显示不到，这是关于尾帧的处理，关于首帧的处理也很有意思，注意到lcd_put_pixel函数和lcd_flip函数的关联仔细琢磨能处理好，后面我都改好了），后面才发现原来和lcd的控制台消隐、屏幕休眠有关，休眠时设置ioctl FBIOPAN_DISPLAY会失败，所以结果<0走error分支，后面查询了一下方法，echo 0 > /sys/class/graphics/fb0/blank临时唤醒，echo -e "\033[9;15]" > /dev/tty0设置持续显示15分钟，15改成0完全禁止消隐（屏幕常亮），之后再实验，果然就没有再出现过ioctl FBIOPAN_DISPLAY失败的问题；——另外发现debug模式下相机显示画面明显有延迟、滞后，相比之下build type为RelWithDebInfo的情况下相机的拍摄就顺畅很多，这在我openzen-visualizer的项目里也有所体会；

  code -> git : 

  ```
   Enable double buffering
  ```

  

 # [ Add double buffering downgrade ]——26_11_07

- lcd初始化函数里如果成功分配了双缓冲空间，就置全局变量Is_lcd_doublebuffering为1，再创建一个函数int lcd_doublebuffering_on(void)在里面只做一件事——把这个全局变量返回去，这样test_camera_preview函数先调用该函数判断Is_lcd_doublebuffering的值，判断成功设置了双缓冲才执行下面的lcd_flip函数，否则降级为单缓冲：一方面由于draw_offset是全局变量，如果一开始lcd_init后Is_lcd_doublebuffering没被置为1，那执行到if(lcd_doublebuffering_on())直接跳出去，再下一轮lcd_put_pixel里pos = mem_addr + draw_offset + y * lcd_fix_screeninfo_t.line_length + x * lcd_var_screeninfo_t.bits_per_pixel / 8;，draw_offset为0，照常绘制，是单缓冲；另一方面如果一开始test_camera_preview里调用lcd_init后，lcd_init里确实把Is_lcd_doublebuffering置为1，返回来条件成立可以往下继续执行到下面的lcd_flip函数里执行ioctl FBIOPAN_DISPLAY，如果在这里失败，那就表明双缓冲切换失败，于是就去把Is_lcd_doublebuffering以及draw_offset都置为0，再返回-1，回test_camera_preview判断失败后直接continue，这样下轮循环以及之后就都不走if(lcd_doublebuffering_on())分支了，lcd_put_pixel依然照常绘制，draw_offset为0，是单缓冲；

- 这里一开始我把全局变量变量名和int lcd_doublebuffering_on(void)函数函数名都取作lcd_doublebuffering_on，结果编译错误，所以不要把函数名和变量名取作一样；

- 如上所述，最后一帧丢失、一开始黑帧：把lcd_flip放到lcd_put_pixel之后，另外不要夹在时间计算那一堆东西里，所以后面干脆放到了最后；在lcd_init最后把draw_offset 设为lcd_size（改lcd_flip里起始y_offset也行，但麻烦，还容易出错（变量赋值失败（左值？、右值？）），在lcd_init里加draw_offset起始绘制偏移最省事）；

- 设置可变参数后要更新lcd_var_screeninfo_t和lcd_fix_screeninfo_t才能继续读变量值，一开始我以为设置可变参数后只需要更新lcd_var_screeninfo_t，判断一下lcd_var_screeninfo_t.yres_virtual是不是成功设置成等于两倍lcd_var_screeninfo_t.yres就够了，实际上接下来要读lcd_fix_screeninfo_t.smem_len的话也需要更新lcd_fix_screeninfo_t后才能读，原因是“在 Linux framebuffer 框架下，调用 `FBIOPUT_VSCREENINFO`（即 `PUT_VSCREENINFO`）**确实有可能改变** `fb_fix_screeninfo` 中的 `line_length` 和 `smem_len`，`fb_fix_screeninfo` 之所以被称为“固定”，**并非指这些值在整个系统生命周期内绝对不变**，而是指**应用程序不能直接指定或修改它们**。这些值由驱动程序根据硬件能力和当前选定的视频模式计算得出，对用户空间而言是**只读**的。”——更具体的解释见obsidian；

  code -> git : 

  ```
   Add double buffering downgrade
  ```

  

# [ lcd: fix flip state update ]——26_11_08

- lcd_flip函数里如果ioctl失败，退出前置draw_offset为0有问题，假设退出时可见区设置在lcd_size那，那退出、下一轮降级为单缓冲时可见区没改过来画的一直没显示，就表现为lcd画面冻住了，这个问题我调试发现不了，因为我由双缓冲降级为单缓冲的办法是使lcd息屏/消影，所以降级为单缓冲后的画面我看不见，这里是让ai帮我审查代码时发现的，算是比较严重的一个问题，解决的办法是新增一个变量表示当前可见区，并在ioctl成功后才更新可见区和绘制区，这样如果ioctl失败，就把当前显示区返回为绘制区，以后单缓冲就继续在这片区域绘制，如果成功就正常走更新；这里我修改过一次没改对，更新应该是要放在icotl判断之后的，放在他之前，更新完，再判断，判断错误，把更新的值返回——这样相当于把没有成功更新的值返回，结果当然是出错的；

- 另外还有一些不足之处也让ai帮审查代码是时发现，一是test_camera_preview.c里while循环里几次判断失败都只break，break后走清理，然后return 0，这和正常ctrl + c退出后走的路径一模一样，没有区分，显然不合理，于是根据建议我新建了一个变量exit_code(一开始是用ret，然后在程序最后判断ret < 0，成立的话表示出错，return -1，但是这样区分还不够)初始化为0，并在循环里每一处失败break前加exit_code = 某个负值，退出后把这个值打印出来，再return -1或者这个负值，如果一路不出错的话就正常走最后的 return 0；——另外在这个过程中我还顺带修改了一会fprintf(stderr,....,...)，一会LOG_ERROR，一会perror的风格不一致的问题，都统一为用LOG_ERROR；但是循环外的那些失败打印，然后清理，然后return -1，打印方式没有改，主要太多了，而且大多用的是fprintf(stderr,....,...),也算是统一的；

- test_Get_images里之前修改过一次记录文件名的后缀的问题，但实际上只修改了一处还有一处没修改到，而且修改后后缀是.MJPEG/.MJPG和.YUYV，.MJPEG/.MJPG的情况还得改成.jpg，.YUYV的情况最好也改成.yuv，这样将来打开格式匹配更受支持，解决的办法很简单，就是做一个后缀判断，然后把判断结果设为.jpg和.yuv，然后再使用，即可；

- poll timout那个分支也有点问题，polltimeout后continue而不是break，想继续等，没问题，但是如果一直等下去日志一直空打印，不好，于是加了个判断等待次数的变量，poll走到timeout三次，即打印错误，然后break；这里还有一个问题，就是应该还要在下面dqbuffer成功后把这个变量置为0，不置为0的话相当于是判断累计出现三次超时，而不是连续出现的三次超时，我们想要的是后者的效果，即等待你连续三次都是超时，就退出，所以在下面成功dqbuffer后把变量清为0；

- 实验十分钟后得出一个实验结果，数据很好，VmRSS一直稳定在6324Kb一直没变过，内存没泄露；其他的fps、几项耗时也都和之前的实验结论类似，15fps，和0左右，三十几，三十几的值（ms）；另外dropped十分钟一直是0，零丢帧；DQbuf: 9036, Qbuf: 9036, Frames:9036，也都吻合；这里发现一个比较有意思的现象，就是明明我们在test_camera_preview.c里初始化了camera日志，然后下面lcd初始化，调用到lcd_init函数里的lcd日志初始化，两个日志都初始化了，但结果却是下面调用LOG_INFO、LOG_ERROR时信息全打印到lcd.log里了，而camera.log里是空的，原因看代码就能发现，后初始化的覆盖了先初始化的：log.c 的 `log_init()` 第一步就是：

  ```
  if (g_fp) { fclose(g_fp); g_fp = NULL; }   // 把 camera.log 关掉
  g_fp = fopen(path, "a");                    // 换成 lcd.log
  ```

​	 所以 `lcd_init` 一返回，全局 `g_fp` 就指向 `lcd.log` 了，之后所有 `LOG_*` 都只写 `lcd.log`。`camera.log` 会被创建（`fopen` 的 `"a"` 模式），但里面基本是	空的；

- code -> git : 

  ```
   lcd: fix flip state update
  - lcd_flip: only update visible/draw offset after FBIOPAN_DISPLAY succeeds
  - test_camera_preview: per-stage exit codes, poll-timeout guard, VmRSS in stats
  - test_Get_images: log file name with actual format
  ```

  ```
  tag: v0.5
  ```
  
  
# [ yuyv: integer fixed-point YUYV->RGB (conv 35.1 -> 25.9 ms) ]——26_11_08

- 解决完双缓冲降级后屏幕固定为残留帧，不显示单缓冲实时摄像头画面的问题，下一步解决延迟，也就是现在差不多是fps: 15.0, wait:0.3, conv: 35.1, draw: 31.2, dropped: 0, rss: 6384 kB这种情况，可以看到wait接近于0，我们的处理紧跟摄像头拍摄的节拍，cpu没有余量了，下一步我们要新增各种功能必须要先把这个问题给解决，把conv和draw的时间都降低，这样wait的时间扩大，cpu有余量，能休息；

- 针对conv的处理首先是把浮点数运算替换为整数和移位运算，比如说`r0 = Y0 + 1.4075 * (V1 - 128);`，`1.4075×256=360.32≈360`，我们把他转为`r0 = Y0 + ((360 * (V1 - 128) + 128) >> 8);`，这里的：`+128 >> 8`起近似、四舍五入的作用；这样处理后采一分钟数，conv从35.1降到25.9附近，wait值对应提升一些；

  code -> git : 

  ```
  yuyv: integer fixed-point YUYV->RGB (conv 35.1 -> 25.9 ms)
  ```
  
  
# [ yuyv: hoist chroma terms per pixel pair, inline clamp, drop memcpy (conv 25.9 -> 14 ms) ]——26_11_08

- 不过这样还不够，我进一步做了以下改变：一是把涉及到U、V的计算都用一个变量表示出来，这样下面都可以复用不用重复算，另外Y0、Y1两个像素重复计算的部分也可以用变量记下来，之后下面都直接代这个变量计算，这样两步能节省掉很多重复的计算；二是for循环里不做full的判断，这样每次循环都要判断一次条件，没必要，把他改为先判断full，走不同分支，再进for循环；三是直接引用yuyvbuffer里的值，处理完后在结尾把yuyvbuffer加4即可，这样不用每次memcpy，又节省了时间；四是clamp函数的调用，改成static inline类型，**表示该函数既是“文件内可见的静态函数”，又是“建议编译器在调用处内联展开的函数”，从而减少调用开销并避免多文件重定义问题**；——另外我一开始想的是在上一步整数定点运算的基础上再进一步，进到把剩余的整数乘法运算扩展为移位运算，但是容易出错，并且后面查询发现这样的做法并不能加快运算速度，反而会拖慢......“`360 * x` 拆成 `(x<<8) + (x<<6) + (x<<5) + (x<<3)` 是 **4 条指令**；而 Cortex-A7 的整数乘法器 1 个周期就能算完 `360 * x`，是 **1 条指令**。用移位代替常系数乘法是 8 位单片机时代的习惯，在 A7 上是倒退。“

- 上机实验，发现一个有意思的现象，conv是从25左右降到18左右，wait相应增长了一些，但是draw反而提升了三到四，究其原因，和cpu调频有关：6ULL 默认 ondemand 调频，conv 变快以后，每帧空出来的 wait 变多，CPU 有空降频，下一段 draw 可能就跑在低频率上——这能同时解释"conv 变快、draw 变慢、两个数都开始抖“，解决办法是执行

 ```
  cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_available_governors #查看 CPU0 当前内核支持的 governor 列表
  cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq			  #查看 CPU0 当前的实时运行频率
  
  echo performance > /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor	#将 CPU0 的调频策略切换为 performance ，始终把 CPU0 锁定																			 #在最高频率
  ./test_camera_preview          													
  
  echo ondemand > /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor   # 测完还原
 ```
​	命令锁频；这样操作之后再测，fps: 15.0, wait: 21.7, conv: 14.0, draw: 30.9, dropped: 0, rss: 6384 kB，一直保持在这附近，十分稳定，下一步就是把draw的耗时也给拉下来；

code -> git : 

```
yuyv: hoist chroma terms per pixel pair, inline clamp, drop memcpy (conv 25.9 -> 14 ms)
```



# [ lcd: add row-based RGB888 blit (draw 30.9 ->  8.6 ms) ]——26_11_09

- 原来是按像素写，两层for循环，现在改成一次写一行，lcd_write_line_rgb888里直接把某一行所有字节按r,g,b顺序三位三位的提取出来合成这width个像素，然后直接拷到pos位置，即画出来，减少了绘制时间；这里一个问题我没注意到，上机实验发现一直段错误，就是外部test_camera_preview.c文件调用lcd_write_line_rgb888函数时for(i = 0 ; i < h ; i++ )，之后ret = lcd_write_line_rgb888(i, rgbbuf ，w);并在最后我是让 rgbbuf +=  w * 3;，这样是不对的，相当于把rgbbuf移走了，这样只第一次绘制第一行是对的，后面全都错了，直接段错误，正确的方法是别移动rgbbuf，删掉对rgbbuf的操作，把参数改成ret =lcd_write_line_rgb888(i, rgbbuf + (size_t)i * 3 * (size_t)w, w);只这一个小小的改动，即可；
- 另外我发现  `rm` 命令会直接永久删除文件，不会进入回收站；

- 这样改过来以后上机实验，如果还有一些语法错误按照编译提示对应改过来即可，这里不赘述，全部修改完毕，实验结果draw有很大改善，fps: 15.0, wait: 43.1, conv: 14.1, draw: 8.6, dropped: 0, rss: 6064 kB，稳定在这附近；

  code -> git : 

  ```
  lcd: add row-based RGB888 blit (draw 30.9 -> 8.6 ms)
  ```




# [ camera: request frame rate via VIDIOC_S_PARM ]——26_11_09

- 上面对conv和draw做完降低后下一步上30fps，具体的方法是把分辨率降到640 *480，v4l2-ctl -d /dev/video1 --list-formats-ext查询设备属性，这种分辨率格式下他支持30fps，直接修改camera.ini配置把width 、height修改为640、480上机实验，发现分辨率确实改过来了，但是fps居然还是15，甚至会降到10，原因在于之前提过的：V4L2 的 `S_FMT` 不是“强制设置”，而是“协商”，所以我们需要在 `S_FMT` 之后用 ioctl VIDIOC_S_PARM加一段请求 30fps，这样操作之后上板，注意 echo performance > /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor把降频去掉，直接打这串命令会提示没权限，加sudo也不行，先后执行两个cat命令后再echo这样操作就可以了，实验结果果然更正过来：fps: 30.0, wait: 18.1, conv: 9.5, draw: 5.5, dropped: 0, rss: 4436 kB，fps变为了30且wait的时间也很足；

  code -> git : 

  ```
  camera: request frame rate via VIDIOC_S_PARM
  ```



# [ lcd: letterbox centering via x_offset ]——26_11_09

- 30fps的情况下也成功验证，下一步就是做居中显示，unsigned int w_offset = (lcd_var_screeninfo.xres - (unsigned int)w) / 2; ...unsigned int h_offset = (lcd_var_screeninfo.yres - (unsigned int)h) / 2;算出偏移后再对应修改即可，这里我修改完后上机实验，发现y方向偏移正确设置，是在中间，但是x方向并不在中间，但也不是像之前一样紧贴左边，而是在距离左边有一段位置，但不多，后面审查代码才发现：pos = mem_addr + draw_offset + line * lcd_fix_screeninfo_t.line_length + x_offset ; 这个x_offset后面我忘了加 * lcd_var_screeninfo_t.bitsperpixel  / 8  ，这里因为我是RGB888，即32位格式，所以这里只要在x_offset后面补上* 4即可，上机无错误，上下左右正确显示在中间；——另外提一嘴这里我既然实现了lcd_put_pixel和lcd_write_line_rgb888两个函数，那么在lcd_write_line_rgb888里如果判断不是32位的话其实可以不用打印错误后直接返回-1，如果能做一个不是32位比如说16位，降级到用lcd_put_pixel函数去做绘制的实现，这样会比较好，但这里我懒得做了；

- 实验过程中发现一个有意思的现象，正常情况下实验结果是：fps: 30.0, wait: 18.2, conv: 9.5, draw: 5.5, dropped: 0, rss: 4440 kB，和上面的差不多，但是如果手在摄像头面前晃的话，他接下来都会降到25fps左右，即：fps: 24.9, wait: 26.3, conv: 8.4, draw: 5.4, dropped: 0, rss: 4440 kB这样的形式，但观察可以发现，wait很充裕，dropped没丢，rss没泄露，conv和draw时间稳定，仅fps出现下降，说明这是相机自身策略的原因，后面查询资料：“ UVC **自动曝光**：手晃一下，画面里有手/阴影，AE 判断光线不足，把曝光时间拉长；曝光时间一超过帧间隔（1/30 s = 33.3 ms），驱动只能把帧率降到下一档 **25fps**（1/25 = 40 ms），正好对应上 `wait 26.3 + conv 8.2 + draw 5.5 ≈ 40`。而且它一直没恢复，说明场景亮度稳定在了较暗的状态，AE 没有把曝光调回去。”，“它不说明‘帧率掉了’，而是‘摄像头在暗光下用帧率换曝光’。“，”另外，`conv` 从 9.4 降到 8.2 是帧率降低后 USB 中断变少的副作用，并不是代码本身变快

  code -> git : 

  ```
  lcd: letterbox centering via x_offset
  ```
  ```
  tag: preview-30fps-letterbox-milestone
  ```



# [ camera: sigaction for SIGUSR1, snapshot as .rgb, log actual fps ]——26_11_10

- static int snapshot_save(unsigned char* rgbbuf,int w,int h)函数里，write函数我一开始写的是	if((size_t)write(file_fd, rgbbuf, sizeof(rgbbuf)） != (size_t)w *(size_t) h * 3)，这个执行的时候必然是判断失败的，这里sizeof(rgbbuf)算的是形参的sizeof(unsigned char*)，对64位平台，指针大小是8 字节，这个大小是8，必然和后面像素字节大小是不相等的；——另外这里write是写的一整个w * h * 3，对于我们这里的数据量，一次写这么大通常不会出什么问题，但更好的方式是write多次，条件判断后退出，这样更规范，也更通用；

- 上机实验，发现LOG_WARN("S_PARM 30fps failed: %s", strerror(errno));没打印，改成LOG_ERROR，也没反应，gdb调试发现确实是走了LOG_WARN分支，程序fps降到25（640*480，不降频，请求30fps），然后再加上fprintf(...)，这下两个都出来了，而fprintf却好像没打印，真是太奇怪了，我怀疑和strerror(errno)有关系，进LOG_WARN或LOG_ERROR内部log_write时error冲突，可能是这样；后面去调试发现并不是这样，猜测失败，log_write里在进函数之前就把error保存起来了怎么会冲突呢，这个说法不成立，实际情况是这个ioctl  G_PARM 、 ioctl S_PARM 逻辑写错了，if else分支错乱，导致程序执行有问题（调试发现执行到LOG_WARN也是错觉，实际上并没有执行到这，只是if后面紧跟着这条语句，所以执行到if后，跳到if()的空格后，LOG_WARN之前，显示出LOG_WARN但其实并没执行，很简单的验证方式，在if()后把LOG_WARN用{}括起来，就可以看出来并没有进到这个括号里）,后来仔细分析了一下代码然后对应把逻辑修正，就可以正常打印出LOG_INFO调试信息了，请求帧率后，能成功打印出我们设置的1/30，也就是说我们请求30fps是成功了的；——这也提醒我在实验发现有问题时第一时间要静下来认真思考代码逻辑，再审查代码，在不清楚代码执行逻辑的情况下盲目去进行gdb调试只会让思路越来越乱，清晰代码的逻辑了再去执行调试才会事半功倍；

- 但为什么这个帧率是一直25呢，后来想个办法试验了一下，用手挡住摄像头，帧率立马降到十几，完全遮住降得更狠，而又用手电筒照射呢，帧率立马从25飙到三十，这证明确实是相机自身曝光的问题而与我们的代码无关，白天帧率一直三十没发现这个问题，一到晚上或换个环境这个曝光降低帧率的现象就格外突出了，不过令我没想到的是晚上我也有日光灯照射啊，我觉得和白天光照没什么区别，但是实际上结果就是有差别；

- 我们注册的信号处理函数第一次存图可以，第二次再kill -USR1 < pid >直接失败，输出一个User defined signal 1，唯一存的这张图还打不开；存的图打不开这个很好解释，因为我们存的是rgb数据，文件名后缀是jpg（一开始是YUYV，复用的拍照时格式，即camera.ini下【camera】下的format=YUYV，后面在【storage】下新增了一项save_format，令他为jpg，但是实际上这部分修改对当前没什么作用，留着后面用），结果当然打不开，后面在代码中修改文件名后缀为.rgb，存下来之后用fmpeg -f rawvideo -pix_fmt rgb24 -s 640x480 -i IMG_xxx.rgb out.png做转变，转变完png后打开的图是正确的；

- 而关于信号的问题：普通的signal函数我们注册了信号处理函数，执行一次就退出了，于是查找解决方案，用更全面的sigaction函数替代，设置flag为”SA_RESTART：使被信号中断的系统调用自动重新启动。“，这样就可以多次执行kill -USR1 < pid >发信号而使这个pid进程不退出了；——不过究竟为什么我们用这个SIGUSR1信号，发一次信号执行一次信号处理函数，下次就发不了了呢，我不理解，但也没去深究了；

- INFO,WARN，包括我记录文件的filename，结果出来都是1970年开始，我想办法把他变成实际的我的pc时间，查找资料：板子上先：export TZ=CST-8 ； echo "CST-8" > /etc/TZ 设板子的时区（中国无夏令时，CST-8)，并让所有进程都生效；再在ubuntu上sudo timedatectl set-timezone "Asia/Shanghai"设置ubuntu时区为Asian/Shanghai，并sudo timedatectl set-ntp true启用NTP网络同步，之后adb shell "date -s @$(date +%s)"把ubuntu设置的时间推到板子上去，date查看，板子上时间就和ubuntu时间同步，即和pc时间一样了（或者可以自己在板子上手动设置板子的时间：date -s "2026-11-09 18:30:00"）——路径很曲折，这条流程我看起来未必规范，大概率不是永久修改，但最终确实能同步过来就是了；

- 路径思考：我用YUYV存摄像头数据，存下来之后转成RGB在屏幕上显示实时画面，之后拍照我又要把这个RGB转到JPEG存起来，那为什么我不干脆一开始就用JPEG存摄像头数据，然后转成RGB在屏幕上显示，拍照的时候我就直接把转成RGB之前的JPEG数据存起来，这样不是更方便么，用我现在的这种方式还要多一个RGB->JPEG的步骤，用libjpeg，这样看起来更繁琐；后面稍微了解了一下就知道，YUYV转RGB相对容易，耗时也低，如果换成一开始就用JPEG的话当然也可以，但是光conv一项就要比现在多花很多时间，并且是压缩画质，所以也有它的局限性；——目前做到我这个程度，后面要么用libjpeg把rgb转成jpeg存图，要么是别的办法，这里因为我之前已经做过test_Get_pictures的逻辑，已经能存图，所以可以在收到拍照信号时转变流程，由之前的预览的路径切到拍照的路径，这样就行了，延迟也可以接受，正好还可以乘机把test_camera_preview里庞大的代码量压缩，抽一个camera.c出来复用；

  code -> git : 

  ```
   camera: sigaction for SIGUSR1, snapshot as .rgb, log actual fps
  ```



# [ camera: extract camera.c from test_camera_preview.c_Problematic edits ]——26_11_10

- 我的重构上机实验后完全正常，但结构还是有点问题，交给ai审查代码发现诸多隐患和不规范：一是test_camera_preview里main中引用src/camera.c里操作的cam_t结构体，这个方式选择有点问题，我一开始是利用camera_init参数传递，主函数调用初始化函数时把camera.c里的结构体传过来，是可以的，但是位置选择有说法，我一开始放在config_load(cam_t.cfg_path, &cam_t.cfg)之后的位置，这个位置比较靠前，这个时候除了这个cam_t.cfg结构体成员被赋值外其余成员值全是0（前面有memset），之后main里接到他，下面引用他时，比如说size = (size_t)cam_t.w * (size_t)cam_t.h * 3;这里，使用这个接回来的结构体这些w，h变量应该都是0的，但是实验结果为什么又是正确的呢，原因在于：“

    ```
    /* test_camera_preview.c:27 */
    camera_t cam_t;
    
    /* camera.c:19 */
    camera_t cam_t;
    ```
    这两个同名全局变量，两个都是**文件作用域、无初始化**的定义。在 C 里这叫 **tentative definition（试探性定义）**；GCC 10 之前默认 `-fcommon`，这种定义会放进 **common 段**，**链接器会把同名 common 符号合并成一个对象**。所以：main 的 `cam_t` 和 camera.c 的 `cam_t` 是**同一块内存**；`*cam_t_p = cam_t;` 实际上是**自己赋给自己**（`cam_t_p == &cam_t`），等于什么都没做；后面 `cam_t.w = ...` 写的就是 main 读的那一块。靠的是这个巧合，而不是拷贝生效；”;
    
    所以正确的做法是把camera_init里的	*cam_t_p = cam_t;位置放到靠后一点，等camera_init里把camera_t结构体下各成员值差不多都填满了的时候再把他返回去，这样主程序拿到的就是完整的结构体信息了，但是这样的方式只是拷贝一次，也就是说把camera_init下的这一次camera_t结构体的值拷给主程序，之后如果camera.c里又对结构体成员做更改，主程序这边还是旧值不会更新，这显然在之后会造成比较大的漏洞；
    
    所以要让两边共享，我们上面一开始的这种误打误撞的方式确实是共享的，但是不规范，规范的做法是在camera.h 里加上extern camera_t cam_t; 声明外部可调用，这样主程序里写的 `cam_t.w` 和 camera.c 里操作的是**同一个对象**，能拿到实时值（和现在 `-fcommon` 合并的效果一样，但这次是“说清楚了的”），但这样又不好：	
    
    - 头文件变成“全局变量清单”，任何 .c 都能改相机状态；
    
    - 模块的封装没了，以后想支持两个摄像头、想在单元测试里 mock 一个相机，全都不可能；
    
    - 谁在什么时候改了 `fd`/`w`/`mem`，grep 都查不清。
    
    总之更推荐的做法就是每一个函数里加一个camera_t *c 指针传参，这样调用函数时获取到的值就能保证是实时的真实的值，并且是**“值从哪来”能说清楚的结构**：谁拥有实例，谁传指针，都一清二楚，将来能兼容的情况也就更多；

- 二是camera.h里的camera_t结构体成员里存放了与camera本身无关的config、log相关配置等变量，这些语义上来讲不应该放进camera结构体里，直接在函数里创建变量并使用就是了，当然这是属于规范性的问题；

- 三是camera.c里camera_init函数里做的事太多，初始化相机配置项，日志、打开设备、获取设备属性、设置视频采集参数、检查stride，分辨率、请求30fps、申请帧缓冲、映射buffer、申请到的帧缓冲放入队列，将来不好解耦使用；

- 其余的还有一些编写时没注意到的小问题，编译和调试最终也都能发现并修改过来，还有一些细节问题，就比如`strncpy(cam_t.cfg_path, path, 256)` 不保证以 `\0` 结尾、main 里 `close(cam_t.fd)`是无效的、没有考虑之后模式切换（预览->拍照）的流程问题等；

  code -> git : 

  ```
   camera: extract camera.c from test_camera_preview.c_Problematic edits
  ```



# [ camera: refactor__ai，scripts: add board bash file ]——26_11_11

- 交由ai修改了camera.c,.h，test_camera_preview.c文件，按照上面的问题对应修改，我做审查后上机实验，结果正常，提交至git，注意到代码中多处使用goto但并没有滥用，可以接受；

- 把板子上常用的指令抽成一个setup_env.sh文件：CPU 调频 + tty0 输出 + 时区配置；

  code -> git : 

  ```
   camera: refactor__ai，scripts: add board bash file
  ```



# [ camera: MJPEG snapshot via format switch ]——26_11_11


- **`buf.sequence` 要归零**：`STREAMON` 之后驱动重新计数，sequence 从 0 开始。代码现在的情况是：

  ```
  if (have_sequence && (buf.sequence - last_sequence) > 1)
      dropped += buf.sequence - last_sequence - 1;
      have_sequence = 1;
  	last_sequence = buf.sequence;
  ```

  如果拍照后不把 `have_sequence` 清零，下一帧会算出 `0 - 1830 - 1`（无符号回绕）→ `dropped` 瞬间几百万。**拍照后必须 `have_sequence = 0`。**

- **`camera_dequeue()` 是阻塞的，要先 `poll`**：现在的 `camera_dequeue` 直接 `ioctl(DQBUF)`。主循环里前面有 `poll`，所以不阻塞；但拍照时是新起的流，如果摄像头卡住（比如切格式后第一帧迟迟不来），`DQBUF` 会**永远阻塞**，Ctrl-C 都退不出来。所以拍照路径必须先 `poll` 带超时。

- **恢复必须无条件执行**：`goto restore` 的意义就在这：不管 MJPG 起流成功没有、取帧成功没有，最后都要退回 YUYV 并重新起流。否则程序会停在“相机是 MJPG、循环按 YUYV 解析”的状态——画面花屏、`bytesused` 检查失败。

- **恢复后重新申请帧率**：切格式可能把 `S_PARM` 的设置冲掉（不同驱动行为不同）。恢复 YUYV格式后再调一次 `camera_set_fps(cam, 1, 30)`能保证 640×480 下还是 30fps。

- 其余见performance.md 中“2026-11-11：MJPEG 拍照跑通”一栏；

  code -> git : 

  ```
  camera: MJPEG snapshot via format switch
  ```

  ```
  tag: mjpeg-snapshot-milestone
  ```




# [ camera: runtime resolution switch ]——26_11_12

- 一开始res_switch(camera_t *cam , const app_config_t *cfg , res_switch_t *res_switch_p , unsigned char** rgbbuf_p , letterbox_t *lb_p)里rgbbuf_p是写的 unsigned char * rgbbuf，然后下面在函数里memset(rgbbuf , 0 , (size_t)w * (size_t)h * 3 )，这样没问题，确实可以把传进来的rgbbuf这块空间清零，但是紧接着下面又size = (size_t)cam->width * (size_t)cam->height * 3;  rgbbuf= malloc(size);，这样就不对了，这样相当于把malloc出来的空间赋给形参盖住了之前本来保存的外部调用函数中rgbbuf的地址，这样以后就和外部函数没有任何关联了，而这块malloc出来给内部形参rgbbuf的空间呢，也会在函数调用结束后自动释放，所以这条语句错误，不起任何作用；正确的做法要么是到外部申请rgbbuf空间，要么坚持在res_switch函数里做，但要把unsigned char*rgbbuf改成unsigned char **rgbbuf_p，然后malloc出来的空间给 *rgbbuf_p，这样就可以实现目的了，如果理解不过来可以画图表示：

![二级指针赋值](pic/二级指针赋值.png)

- 上面所述这个问题是最严重的一个问题，其余还有一些小问题，审查一遍代码后都能改过来，另外关于res_switch函数中各个部分的执行次序的问题，比较合理的是：成功后一次性提交状态、目标分辨率比屏幕大的判断放在启动流之前，最好是一开始的位置、初始时判断预设值与当前值如果相同直接返回成功减少计算等......；

- 另外把lcd.c里用到的变量抽成了两个结构体：lcd_t、letterbox_t，并在lcd.c中新增lcd_clear清屏函数，在test_camera_preview.c中res_switch函数最后成功切换分辨率、启动流后调用；

- 还有关于while循环里有poll，res_switch函数里也有poll，看起来重复的问题，实际上res_switch函数里的poll承担了主函数承担不了的**失败检测**、**回滚**的功能，具体见obsidain；

- 这样之后上机实验，新开一个终端kill -USR1 < pid >和kill -USR2 < pid >发信号就都能成功实现理想的效果：拍照存图jpg、切换分辨率：800*600 -> 640 * 480，另外注意到 640 * 480下存图耗时是460,470ms左右，而800*600下大约是800ms，这是正常的：帧大、切流后首帧等待也更长，其余关于实验结果的内容见performance.md对应章节；

  code -> git : 

  ```
  camera: runtime resolution switch
  ```
  ```
  tag: resolution-switch-milestone
  ```



# [ OSD:  real-time display of resolution and frame rate ]——26_11_12

- 这一部分没遇到什么阻力，在linux-4.9.88内核里找到font_8x16.c字体文件，删掉里面从第126项往后的部分（一是用不上，二是往后的部分都不是UTF-8编码显示是乱码）做成项目里include下的font.h文件，之后新增osd.c和osd.h文件负责解析字符串并调用lcd_put_pixel函数绘制，我实现了osd_show_text函数（这里的知识在韦东山linux应用的教程中学过，所以进展起来有参照十分顺利，只不过他那里实现的是绘制一个ASCII字符，这里我们是实现绘制字符串——大同小异），然后在test_camera_preview文件中lcd_flip函数之前的位置调用osd_show_text（如果在他之后则osd绘制无法被显示），之后又让ai帮我新增了几个函数进一步丰富了osd功能；

- 效果演示见performance.md；

  code -> git : 

  ```
   OSD: real-time display of resolution and frame rate
  ```



# [ touch: evdev tap input and 3-way resolution cycling ]——26_11_14

- 触摸屏这部分的代码就比以上各项都难写很多，遇到很多错误层层递进，一是我读取触碰屏数据时直接用ioctl(tch_p->fd, EVIOCGABS(ABS_X), &absI);而EVIOCGABS 只是**查询该 ABS 轴“最后一次上报的值”**，他**不消费 `/dev/input/eventX` 的事件队列**、**拿不到“按下/抬起”状态**，是错误的，编译通过上板倒是能执行，但是触摸屏幕没反应，这是可以预见的；

- 后面把 `EVIOCGABS` 取快照改成 `read()` 消费事件，**保留** `EVIOCGABS(ABS_X/ABS_Y)` 的 `ioctl`——但它现在**只用来取 min/max**（这两个值几乎不变，拿一次就行，于是放到touch_open里去做），while(1)循环里消费 /dev/input/eventX，读到一帧 SYN_REPORT 为止，但是这样还是有问题，读取事件方式是对了，但链路有问题，问题在于：1.tch_p->fd = open(dev, O_RDONLY);里读取方式是阻塞模式，`read()` 在没有触摸事件时会**一直阻塞**。也就是说：每秒打完 fps 那行日志后，主循环就卡在 `read()` 里，碰一下屏幕才会继续，一直触摸屏幕呢，打印信息也还是只显示0，这就牵扯到问题 2.else if (ev.type == EV_SYN && ev.code == SYN_REPORT)   break;   /* 一帧结束，坐标已就绪 */——`SYN_REPORT` 不只属于坐标事件——按键、MSC 等其他事件也会以 `SYN_REPORT` 结尾。如果设备先报了一个 `EV_KEY`（比如 `BTN_TOUCH`），紧跟一个 `SYN_REPORT`，而 `ABS_X/ABS_Y` 还没来，循环就 `break` 了，此时 `x_val`、`y_val` 还是初始的 0，于是值一直打印0，也就是现在的逻辑是“收到一个 SYN 就返回成功”。按下、抬起、移动分不清，所以：没有触摸时也可能返回（其他事件带的 SYN）；按下之后坐标没更新就直接返回 0; 于是对应修改：打开文件时用非阻塞方式；`touch_read`用 `while` 排空，`EAGAIN` 时退出循环而不是报错；只有 `BTN_TOUCH` **抬起**并且收到过坐标，才算一次点击——避免“移动”被当成点击；

- 而这样上机实验后，点击屏幕左边确实能拍照了，但点击屏幕右边却未能实现切换分辨率而是仍然拍照，原因在于坐标位置一直显示的（0,0），这样不管触摸哪个位置，最后计算出来触点都在左半屏，于是都走拍照的分支 ； 我们在touch_open函数里添加的打印信息：LOG_INFO("touch: %s x[%d,%d] y[%d,%d]", dev, tch_p->x_min, tch_p->x_max, tch_p->y_min, tch_p->y_max);最终打印出来`x[0,0]`，后面分析原因，关键在于：这颗触摸屏（event1）是**多点触摸设备**，只报 `ABS_MT_POSITION_X/Y`，不报 `ABS_X/ABS_Y`。而有的驱动对“不支持的轴”**不返回错误**，而是把 `minimum/maximum` 都填 0——于是 `x_min = x_max = 0`，`touch_open` 表现为“成功”；解决方法是后面新增ioctl(fd, EVIOCGABS(**`ABS_MT_POSITION_X`**), &absI)获取多点触摸屏ABS信息，拿到数后判断出max <= min就返回失败，即针对多点触摸设备做兼容；这样修改完上机实验，终于第一次能实现“点左边拍照、点右边切换分辨率“；

- 但是读出来的数还是有问题，点击屏幕右边比较靠右的位置，x的值居然达到了1200多，超出了屏幕的分辨率1024，这显然是不对的，后面检查映射关系并没有问题，原因就在于touch_open里一开始打印的信息：x[0,800] y[0,480]，x最大范围到800，y最大范围到480，计算一下，如果打印出来屏幕触点位置在1200多，那按现在的映射关系原始 x触点位置就在大约900多的位置，这超出了一开始打印的这个范围的阈值，说明问题出在这，读取到的x与y最大范围存在错误，后面查找原因：`EVIOCGABS(ABS_X)` 返回的范围来自驱动的配置，通常是设备树里的：touchscreen-size-x = <800>; touchscreen-size-y = <480>;100ask 这块板子最早的 7 寸屏是 800×480，后来换成 1024×600 的屏，**设备树没跟着改**，所以：驱动“声明”的范围：800×480；而触摸控制器实际输出的范围：1024×600（控制器的固件或驱动内部按屏幕分辨率算了），两边对不上，映射数据出错，造成了这种错误；找出这个问题，解决方法就很简单了，在touch_open函数中ioctl EVIOCGABS(axis)读取到最小最大值后不相信他给出的值，我们自己设置，evtest /dev/input/event1，之后用手指依次点屏幕的**左上、右上、左下、右下**，记下 `ABS_MT_POSITION_X/Y` 的数值，不出所料点右下角的位置值应该接近于屏幕的分辨率，我们再设置最小值最大值为我们测出来的这个实测最小最大值即可，另外为了以防万一，还在touch_read根据映射关系算出屏幕触点位置后对他做一个与分辨率的判断，超出的范围我们直接截断；这样上机实验后，实验结果终于完全正常；

- 还有一个问题：
  ```
  ret = poll(fds, 1, timeout_ms);        // 第 491 行：只等摄像头
  if (ret == 0) { ... continue; }
  ...
  if (!(fds[0].revents & POLLIN)) { ... continue; }
  
  /* 读触摸屏事件 */
  ret = poll(fds, tch_ok ? 2 : 1, 2000); // 第 520 行：又等一次
  if (tch_ok && (fds[1].revents & POLLIN)) { ... }
  
  /* 然后直接 camera_dequeue，不看第二次 poll 的结果 */
  ```

  每帧等两次，虽然第一次已经拿到了帧、第二次通常立刻返回，但是流程不规范；并且第二次 `poll` 的返回值没处理；只来了触摸事件、没有帧的时候，第二次 poll 返回 1，然后去 dequeue，同样可能阻塞；正确的做法是**一次 poll 等两个 fd，然后分派**，ret = poll(fds, tch_ok ? 2 : 1, timeout_ms);，poll到数据之后先处理触摸，再看有没有帧，只有触摸、没有帧就回去重新 poll；另外`fds[1].fd` / `fds[1].events` 加一个条件判断，只在 `tch_ok` 为真时才赋值，这样流程上更安全；
  
- 分辨率轮转切换就比较好做了，用一个变量表示标签即可；最后可以实现分辨率在{{800,600},{640,480},{352,288}}三组来回切换，需要注意的是static int sw_index = 2;一开始把标签设置为第2个，设置为第一个的话第一次切换相当于从800x600切换到 800x600，没做任何变化，表现为点击屏幕第一次没反应；另外可以明显发现最后从第三个分辨率切换到第一个的时候延时比较高，大约有一到两秒；

  code -> git : 

  ```
  touch: evdev tap input and 3-way resolution cycling
  ```
  
  ```
  tag: touch-input-milestone
  ```
  
  ```
  tag: v1.0
  ```



# [ http: serve a single JPEG over HTTP (/snapshot.jpg) ]——26_11_18

- 这一块之前学习Linux应用编程基础知识的时候写过TCP的server、client的demo，那时候是收发字符串，而且都是在虚拟机框架下做的实验，用的两个客户端ip一个是vm的eth0，一个是virbr0，[eth0，lo，virbr0分别是什么-云社区-华为云](https://bbs.huaweicloud.com/blogs/317971)，本质是一个跑通的demo，所以不能直接使用，于是去补了http的相关知识，[HTTP 教程 | 菜鸟教程](https://www.runoob.com/http/http-tutorial.html)，掌握NAT和桥接两种网络配置方式之后再买网线配网络环境（[vmware与主机、开发板建立网络连接_虚拟机nat模式上网,怎样连接开发板-CSDN博客](https://blog.csdn.net/weixin_46435653/article/details/119285534)）：

  - **桥接**：把 **VM 的虚拟网卡**直接连接到**主机上的某块物理网卡**。经过桥接，VM 就在那块物理网卡所在的二层网络里；由于 USB 网卡用网线连着板子，VM 也就和板子处在同一个网段。 文章说“桥接用于连开发板”没错，但更准确的说法是：**桥接是在 VM 和主机物理网卡之间**，只是这块物理网卡正好连着板子。
  - **NAT**：VM 通过主机访问外网。VM 在 VMnet8 网段，由 VMware 做地址转换，走主机的默认路由。

  、掌握服务器、客户端的收发关系：

   ```text
      main()
       └─ poll(fds, ...)                       ← 监听 fd 有动静 = 有人连进来
           └─ accept(listen_fd) → cfd          ← 得到和这个浏览器的连接 fd
               └─ http_serve_snapshot(cfd, &cam, &camera_cfg)
                   ├─ recv(cfd, req, ...)       ← 读浏览器发来的请求
                   ├─ sscanf(req, "%s %s", ...) ← 解析出 GET 和 /snapshot.jpg
                   ├─ camera_grab_jpeg(...)     ← 拍一帧，得到 jpeg / jpeg_len
                   ├─ snprintf(hdr, ...)        ← 拼响应头
                   ├─ send_all(cfd, hdr, hlen)  ← 发头（字符串）
                   ├─ send_all(cfd, jpeg, jpeg_len) ← 发图（二进制）
                   └─ close(cfd)                ← 挂电话
   ```
  
    之后以这样的框架写代码，该抽离的抽离（server那一段若干个流程，抽成init、accept、recv、send（这里一开始我没搞清楚服务器和客户端的概念，以为服务器只能收、客户端只能发，这是当时学习时demo留下的印象，实则不然，服务器当然能发，不然为什么叫服务器，客户端自然也当然能收）（另外注意我们这不需要写客户端的程序，我们当前的电脑浏览器，之后网线能连路由器（板子网线接路由器 LAN，手机连同一 Wi-Fi，板子用 DHCP 或静态同网段地址）或能做共享网络（Windows 上开“Internet 连接共享”把 USB 网卡共享给 Wi-Fi（比较折腾））时我们的同一网段下的手机浏览器本身就是客户端，内部做好了实现，因此不需要我们来写代码））、（test_camera_preview文件里拍照函数抽成”取一帧到内存“ + ”把内存写到文件“）
  
  （	这样之后：
  
  - 拍照按钮：`camera_grab_jpeg()` → `snapshot_save()` → `free()`；
  
  - HTTP：`camera_grab_jpeg()` → `send()` → `free()`。
  
    结构清晰，另外注意grab是**要 `memcpy` 一份**：`cam->mem[buf.index]` 是驱动 mmap 的 buffer，一旦 `QBUF`/`STOP`，驱动可能重写它；而 `send()` 可能因为客户端慢而阻塞。所以 grab 里要 `malloc(bytesused)` 再 `memcpy`，把这一帧“拿出来”
  
    ）
  
  ，该封装的封装（响应头信息等。主要是注意抽离：抽离做好了，封装自然也合理），全部完成后在主程序test_camera_preview中调用：先初始化http；再在poll中加一项，等待客户端发送请求；之后再调用我们http.c下的函数处理服务器响应，包括响应头和响应内容，响应头自己查资料拼，响应内容就用上面抽好的取一帧到内存的函数，客户端那边会根据我们响应头里声明的jpeg类型对二进制文件进行解析渲染；这样处理之后的程序框架如下：
  
  ```text
      main
       ├─ http_init()                    → 监听 8888
       ├─ poll(摄像头, 触摸, http_fd)
       │    └─ http_fd 可读
       │         ├─ http_accept()        → cfd
       │         ├─ http_serve_snapshot(cfd, &cam, &cfg)
       │         │    ├─ recv(cfd)       ← 读 "GET /snapshot.jpg ..."
       │         │    ├─ sscanf          ← 解析 method/path
       │         │    ├─ camera_grap_jpeg()  ← 停流→MJPG→抓帧→拷到内存→切回 YUYV
       │         │    ├─ send(cfd, hdr)      ← 200 + Content-Type/Length
       │         │    ├─ send(cfd, jpeg)     ← 二进制
       │         │    └─ close(cfd)
       │         └─ continue             ← 这一轮不取帧，下一轮 poll 立刻拿到积压帧
       └─ 正常取帧/转换/OSD/flip
  ```
  
  另外还有一些细节问题，诸如“signal(SIGPIPE, SIG_IGN);   /* 浏览器提前断开时别把程序杀掉 */”、多处setsockopt函数的使用等，这些都是需要去了解的功能，这里不赘述，见obsidian；
  
- 按照上述文章配置网络环境时，虚拟机：192.168.10.100，主机：192.168.10.51，板子：用命令指定（ifconfig eth0 up；ifconfig eth0 192.168.10.50；ifconfig ）：192.168.10.50（用命令在终端指定，重启后就失效，因此后面改成写进/etc/network/interfaces里：

  ```text
  auto lo
  iface lo inet loopback
  
  auto eth0
  iface eth0 inet static
      address 192.168.10.50
      netmask 255.255.255.0
  ```

  vi /etc/network/interfaces后替换为以上内容，然后确认启动脚本会执行 `ifup -a`（一般在 `/etc/init.d/S40network` 里）。没有的话，手动加一个启动项，即可。），发现主机和虚拟机都ping不通板子，后面查找原因：板子有 **eth0 和 eth1 两个 MAC**，实际 PHY（**以太网物理层芯片（Physical Layer, PHY）**） 可能只焊了一个，或者网口丝印和 eth 编号对不上。所以最可能的情况就是：**IP 配在了 eth0，网线插在 eth1（或反过来）。**于是后面把 IP 配到 carrier=1 的那个口：

  ```
  ip addr flush dev eth0
  ip addr add 192.168.10.50/24 dev eth1
  ip link set eth1 up							/* 清空 eth0 上的 IP 地址，把 eth1 配置为 192.168.10.50/24，并启用 eth1 */
  ```

	​	再三者互相ping，果然就好了（但还有一个问题，虚拟机和板子ping不到主机，按照文章中的解决方案关掉pc防火墙，即可），于是顺带把上面/etc/network/interfaces里的eth0都换成eth1，这样以后板子重启就不用重新配ip了（另外最好保证USB 网卡每次插同一个 USB 口，以及换 USB 网卡后重新指定桥接设置）；

- 这些都做好后上机实验，程序运行后电脑浏览器打开http://192.168.10.50:8888/snapshot.jpg能看到拍摄的相机画面，之后一直静止，刷新后能再次显示最新拍摄的画面，手机浏览器无效，因为板子通过网线接的pc，没做手机网络的互联，这在意料之中；但我萌生出想查看服务器响应头的想法，于是查找方法：1.curl -v http://192.168.10.50:8888/snapshot.jpg -o test.jpg：

  （输出里：

  ```
  > GET /snapshot.jpg HTTP/1.1        ← 你发出去的请求
  < HTTP/1.1 200 OK                  ← 服务器回的状态行
  < Content-Type: image/jpeg         ← 告诉浏览器这是 JPEG
  < Content-Length: 29104            ← 正文长度
  < Connection: close
  ```

  `-o test.jpg` 表示把正文存成文件，而头呢，就留在终端。）

  2.浏览器按 `F12` → **Network** 面板 → 刷新页面 → 点 `snapshot.jpg` → **Headers** → 看 `Response Headers`......，方法很多；

- 我在试图理解当前Vm，pc，板子三者间的连接关系时，整理了以下这张图：

  ![Vm_PC_board.png](pic/Vm_PC_board.png)

  即：Vm通过NAT连PC访问外部Internet，Vm上通过桥接关联到PC网卡，又因为PC通过网线连接板子，于是Vm与板子成功建立互联；除此之外，Vm和板子以及PC和板子之间都有一条串口线建立连接，这就是三者之间的关系网；观察到一个有意思的现象并产生一个有趣的想法：当我给板子关机后，vm通过桥接到pc的路也断了，照理说VM桥接到PC 的 USB 网卡，再到网线，到板子，板子关闭后VM到PC的这个链路应该照样是通的，但实际却是断掉板子桥的这一边也断了，实际上：“一块以太网网卡的“链路状态”（carrier）取决于**对端有没有在发 link 信号**：

  - 板子开机：板子的 PHY 工作，和 USB 网卡协商出 100M/全双工，`carrier = 1`；
  - 板子关机：板子的 PHY 断电，USB 网卡收不到对端信号，`carrier = 0`，Windows 显示“媒体已断开”“。

​		即：**桥接是“挂到 PC 那块网卡所在的线上”，线上没有对端，物理层就 down，VM 跟着断**。

- 另外这里不桥接的话其实三者也能通：**VM 主动连板子**（出站），NAT 会把包交给主机，主机有 `192.168.10.0/24` 的路由（USB 网卡），能到板子。但**板子主动连 VM 就连不上**，因为 VM 藏在 NAT 后面。因此想实现三者互联的话要加桥接；

     code -> git : 

      ```
       http: serve a single JPEG over HTTP (/snapshot.jpg)
      ```



# [ http: MJPEG stream (/stream) with idle-connection timeout ]——26_11_19

- 这部分的代码由ai辅助生成，ai生成的代码和函数用“修改”标识，修好后上机实验，发现浏览器每刷新一次http://192.168.10.50:8888/stream dropped就增长四十到五十的问题，后面截下日志让ai找出原因，问题在于空连接，具体见performance.md，这里不赘述；——自己通过日志排查，追踪程序运行顺序的话也能找出问题所在；
  
- 这里贴一张“stream”这部分代码的编写思路：
  
  ```
      http_serve_stream(cfd, cam, cfg):
          1. 发 multipart 响应头
          2. camera_stop → S_FMT(MJPG) → camera_start     ← 只切一次
          3. while (!g_stop):
               poll/DQBUF → 发 "--frame\r\nContent-Type...\r\n\r\n" + JPEG + "\r\n" → QBUF
               send 失败就 break
          4. camera_stop → S_FMT(YUYV) → camera_start     ← 恢复预览
          5. close(cfd)
  ```

- 上面这部分完成之后调整一下结构（原先 `http_serve_snapshot` 和 `http_serve_stream` 各自 `recv` + 解析，主循环没法先知道路径再选函数。）：

	 ```
  http_serve()          ← 只收一次请求、解析一次
     ├─ /snapshot.jpg → serve_snapshot_body()
     ├─ /stream       → serve_stream_body()
     └─ 其他          → 404
  ```

  这样做之后结构更加干净，也减少了代码量；
  
  接下来主循环调用：
  
  ```
  if (http_idx >= 0 && (fds[http_idx].revents & POLLIN)) {
  	int cfd = http_accept(http_fd);
  
  	if (cfd >= 0)
  		http_serve(cfd, &cam, &camera_cfg, &g_stop);
  
  	/* 拍照/推流都会 stop/start 流，sequence 要重置 */
  	have_sequence = 0;
  	poll_timeout_cnt = 0;
  	continue;
  }
  ```
  
  这部分修改的总体框架是这样，具体见commit；
  
  code -> git : 
  
  ```
   http: MJPEG stream (/stream) with idle-connection timeout
  ```
  



# [ http: stream UX and v1.5 docs ]——26_11_20

- 增加了1.index_html，能实现：“根路径的首页，浏览器打开 http://板子IP:8888/ 就能看”，默认是/stream，点击“拍一张”切到拍照，也就是/snapshot，2.scripts/clock.html，点开之后显示报时，用摄像头拍他做对比，截屏测出延迟；但发现一个问题：点击“拍一张”之后浏览器端没有任何反应，仍然在预览；另外发现在浏览器预览阶段点击冻结的lcd触摸屏，当浏览器退出时lcd触摸屏开始对之前的点击做出反应，拍照或切换分辨率，是个比较有意思的现象；

- 实际上这两个都是代码的疏漏，点击“拍一张”后浏览器会**导航到 `/snapshot.jpg`**，也就是把当前页面替换成那张 JPEG。它不会在预览页上叠加显示，也不会自动下载：

  “因为服务器是单线程的，此刻正卡在 `serve_stream_body()` 里推流：

  1. 点击链接 → 浏览器准备导航，但旧页面的 `/stream` 连接还开着；
  2. 服务器还在给这条流发帧，**没有空去 accept `/snapshot.jpg` 这条新请求**；
  3. 浏览器在等新页面，旧页面还在显示预览，看起来就是“点了没反应”；
  4. 直到浏览器因为导航把流连接关掉，服务器才退出推流、恢复 YUYV、处理 `/snapshot.jpg`，然后显示那张图。

  所以不是按钮坏了，是**单线程 + 长连接**导致的排队。”

	于是对应修改：把链接改成按钮，点击时先把 `<img>` 的 `src` 清空，断开流，等 300ms 再导航：

    ```
    <img id="s" src="/stream">
    <a href="#" onclick="shot(); return false;">拍一张</a>
    <script>
    function shot() {
      document.getElementById('s').src = '';      // 断开 /stream
      setTimeout(function(){ location.href = '/snapshot.jpg'; }, 300);
    }
    </script>
    ```

​	这样服务器先退出推流，再处理拍照请求，就不会卡住。代价是页面会被图片替换，想继续预览要按返回/刷新；

- 而lcd屏的冻结：

  这个现象是单线程 + 内核事件队列的必然结果：

  1. 推流时主循环阻塞在 `serve_stream_body()`，不再 `DQBUF`；
  2. 摄像头处于 MJPG，LCD 没有新的 YUYV 帧可画，所以**画面停在最后一帧**；
  3. 点触摸屏时，事件并没有丢，而是被内核放进 **evdev 的队列**（有固定大小，几十个事件）；
  4. 浏览器退出后，主循环回到 `poll`，看到触摸 fd 可读，`touch_read()` 一次把队列里的事件**全部读出来**；
  5. `touch_read()` 只在 `BTN_TOUCH` 抬起时置 `tap=1`，坐标取最后一次，所以最终**只触发一次动作**——即“开始对之前的点击做出反应”。

  如果期间点了很多下，只有**最后一次**生效（前面的都被同一次 `touch_read` 吞掉了）
  
  于是对应修改：
  
   ```
      /* touch.c 加一个函数 */
      void touch_flush(touch_t *tch_p)
      {
          struct input_event ev;
          while (read(tch_p->fd, &ev, sizeof(ev)) == (ssize_t)sizeof(ev))
              ;
      }
   ```

​	在test_camera_preview中 `http_serve()` 返回后调用一次，把推流期间积压的点击丢掉；

- 关于一个小时切换的实验，启动一次标签页时出现两次“ GET /”，"http: stream end"，并且第一次“GET”最后是立马就关闭了，出现“closed，”ret = 0或“Broken pipe”，“ret = -1”， 只开一个标签页居然出现两次“GET”，并且一次出现立马就关闭，有时候是成功关闭，有时候是“Broken”关闭，一次是等到十分钟后我们自己关闭，这个实验现象也非常奇怪：

  ```
  11:04:18.467  GET /            ← 第 1 次页面加载
  11:04:18.803  GET /stream
  11:04:18.880  stream start
  11:04:19.510  Broken pipe      ← 第 1 条流被取消
  11:04:19.602  stream end (ret=-1)
  11:04:19.602  GET /            ← 第 2 次页面加载
  11:04:19.682  GET /stream
  11:04:19.729  stream start
  11:14:04.533  stream client closed   ← 这条流活了 10 分钟
  ```

  后面经ai介绍，常见原因有：

  1. **刷新了一次**（打开后觉得没出来，按了 F5)；
  2. Chrome 的“预加载页面”（Preload pages）先取了一次，真正导航时又取一次，预加载那条被取消；
  3. 会话恢复/重新打开标签页，Chrome 先恢复一次再走一次；
  4. 浏览器扩展的自动刷新；
  5. 双击书签/连按两次回车。

  服务端日志只记录了请求行，没有 `User-Agent`/`Referer`，所以分不清是哪种；
-  而为什么第一条流后面“立马就关了”，而且有时 `ret=0`、有时 `ret=-1`：

  因为第一条流所属的页面被第二次导航替换掉了，浏览器会关掉那条连接。关闭方式不同，服务端看到的结果就不同：

  | 浏览器行为                         | 服务端看到                 | 返回     |
  | ---------------------------------- | -------------------------- | -------- |
  | 正常关闭（FIN），且 peek 先看到    | `stream client closed`     | `ret=0`  |
  | 取消请求时发 RST，或 `send` 先撞上 | `stream send: Broken pipe` | `ret=-1` |

  两者都是正常关闭，只是 FIN 和 RST 的时机不同，日志里第二段： `client closed / ret=0` 就是手动关页面/刷新时的“正常关闭”。

  所以归根结底，上述现象都不是代码问题，而在于浏览器行为的差异，我们的代码能正确处理上述“异常”，不影响相机正常功能；

   code -> git : 

      http: stream UX and v1.5 docs
  
  ```
  tag: v1.5
  ```



# [ driver: platform button input and app integration ]——26_11_23

- 字符设备驱动这块没什么好说的，看代码五分钟就能懂，比较简单，之后想实现按下板子上的按键就能拍照或切换，于是这样去做，先查看板子原理图，按“key”关键词索引查找按键原理图，之后知道是哪个口、触发方式，便去对应修改设备树，配置Pinctrl（结合NXP公司推出的设备树生成工具）和GPIO子系统，之后写驱动，最后再在test_camera_preview测试程序里用，驱动这边等待按键触发中断、上报输入事件，应用这边打开输入设备节点，poll等待可读输入事件，再对应置全局变量，便可实现按键拍照、按键切换分辨率的目的；——思路是这样，过程让ai帮写代码，我做审查，他实现的很多功能和接口函数有的我接触过，有的换了一种形式，还有的完全没见过，于是跳转到对应的地方查看注释或上网搜索，也都能弄懂，程序毫无疑问没有运行问题，上机可用；值得一提的是ai一开始并没有按照我设想的方案走，就比如更改设备数和枚举设备树设备节点GPIO个数那一块，他的实现要么想走捷径要么想走完美的那条路，与我设想的不一样，这个时候坚持自己的实现方案并让他实施，而不是随着他怎么改就怎么改脱离我的掌控，并且我也不想让问题复杂化，能用即可，健壮性以后再说；

- 期间有很多问题，一是实验之前直接把修改后的dts给拷贝到/root/boot下，这里有两个错误，一是要拷贝机器能懂的dtb而不是dts，那就需要先编译我们的dts，去Ubuntu上内核源目录下make dtbs编译，注意先把自己的dts拷贝覆盖到对应的dts文件夹下，这样才是编译这个，规范一点的话要把待覆盖的这个dts、dtb备份一下；二是要拷贝到板子上的/boot/目录下而不是/root/boot，这些问题只有自己动手、参考资料和ai的指南才能发现，这里犯了这两个错误，主要在于太生疏了；

- 另外设备树修改的时候没注意到一些语法错误，比如说分号、我们按键冲突的引脚，解决方法是把冲突的置disabled或直接删除即可，这些问题比较简单，make dtbs的时候看报错就能改过来；

- 另外实验发现出错了需要重头来的时候，要注意设备树中如果修改了，那就重新编译一下设备树，没修改板子boot就不用动；驱动文件修改了，那就板子上驱动先卸载，然后ubuntu上重新编译改过的驱动文件，再传到板子重新insmod，也就是驱动文件动了一定要先卸载，再编译，再装载，驱动文件没动就不要动；另外应用程序动了就重新./build.sh编译，没动就不改，这些说起来都很简单，但是极易遗忘，并且这样的问题最难排查，所以一定要注意；

- 调试的时候可以 hexump /dev/input/eventX 对应的输入事件，再按按键，来判断这个数据链究竟成不成立，成立的话说明不用大改，能确立信心；不成立的话就要去查数据链：按键正确否、设备树正确否、驱动程序正确否、应用程序读数正确否，这样一步步排查，顺藤摸瓜，再加上ai辅助，绝对能定位问题；

- test_camera_preview检查帧 “if (!(fds[0].revents & POLLIN))” 这里第711那行：“//LOG_WARN("poll revents mismatch: %hd", fds[0].revents);” 没删，导致按下按键（其实不止按下按键，触摸lcd屏这些也都会这样）会打印出两条这个warn信息：

  ```
  按下 KEY1
    → poll 被按键唤醒，handle_buttons 读到“按下”，g_save=1
    → 这一轮没有摄像头帧，先打一条 WARN，continue
  
  下一轮 poll 等到摄像头帧
    → 取帧、上屏
    → if (g_save) 拍照，打印 snapshot（738 ms）
  
  你手指松开
    → 按键的“松开”事件到达，poll 被按键 fd 唤醒
    → handle_buttons 读到 value=0，忽略
    → 但这一轮摄像头 fd 还是没有新帧
    → 又打一条 WARN，continue
  ```

  拍照本身是成功的，WARN 只是“松开事件把 poll 叫醒了，但没帧可取”，于是把这个删掉，更清朗一些；

  ——为什么会没有新帧？

  ```
  因为摄像头是**按帧率出帧**的，不是随时都有帧。
  
  - 800×600 只有 15fps，大约 **66ms 一帧**；
  - 主循环取走一帧、把 buffer 还回去后，驱动要等下一帧采集完成，摄像头 fd 才再次可读；
  - 按键事件可以在任意时刻到达，正好落在“上一帧已处理、下一帧还没好”的空档里。
  
  这时 `poll` 只会因为按键 fd 返回，摄像头 fd 的 `revents` 就是 0——不是丢帧，只是**这一瞬间没有新帧**，等几十毫秒下一帧到了就有了。
  
  拍照后那条更明显：`snapshot_mjpeg()` 会 `STOP → MJPG → START → 再切回 YUYV`，摄像头刚重启，首帧要等几百毫秒；你手指松开的事件正好在这段空档里到达，所以又看到一次 `revents=0`。
  ```

  code -> git : 

  ```
  driver: platform button input and app integration
  ```

  ```
  tag: driver-button-milestone
  ```

  

# [ light_app ]——26_11_24

-  （backlight: sysfs brightness control 、  touch: swipe gesture to adjust brightness ）、 (lux: AP3216C userland ALS reader 、  autolight: ambient light driven backlight 、 app: fix key_fd init and input name buffer)；

- 这一部分代码全是 ai 写的，没有什么需要调试解决的问题，除了代码编译的几处警告，后面问 ai 对应修改都能解决；

- 第一部分是直接命令读取 sysfs 背光模块数据，再与触摸屏“滑动”动作结合，往里写数据，实现“上滑->使背光亮度增加、下滑->使背光亮度降低”的效果，sysfs 背光最大值是 8，最低到 0，代码里需要做百分比和这个 0~8 档位的换算，显示用百分比，计算用档位；（backlight.c/h 、 touch.c/h 、test_camera_preview.c）

- 第二部分是继续做的动作，实现 sysfs 背光模块数据与光感传感器数据的结合，先做一个小实验使能光感传感器，发送命令读光强值后分别看默认、遮挡、手电照射时这个值是多少，之后根据值划档分出百分比档位，之后程序里实现读值函数，根据值和划好的百分比档位分档判定是哪一个百分比，再对应到 0~8 档数值写进 sysfs，最后显示当然还是显示档位对应的百分比，按照之前程序的实现；三个 commit 层层递进，第一个测试程序，简单读取数据并打印，第二个增加 autolight 相关函数，提供传感器数据处理接口给主函数 test_camera_preview 调用，和测试程序一样每 200ms 读取一次光感传感器数值，之后划档、写入 sysfs 文件，至此实现应用程序端光感传感器与屏幕背光的联系，第三个修改一些编译警告问题；（第一个commit：lux.c/h 、test_lux.c）（第二个commit： autolight.c/h 、test_camera_preview.c）

  code -> git : 

    ```
     以上五个commit;
    ```



# [ light_driver ]——26_11_25

- driver: AP3216C IIO light sensor、 lux: prefer iio sysfs, fall back to i2c-dev；

- 同上，ai 写的代码，没有编译错误，装载驱动模块后正常读值，暗->正常->亮 数值变化正常，此时再尝试 i2cget 读数会报 busy 错误，属于正常；之后第二个 commit 实现了兼容“应用程序直读 AP3216C（挂在 /dev/i2c-0）” 和 “走内核驱动读” 两条路径，两者本质上都会走内核，区别在于后者是我们自己主动添加实现，在里面做原来在应用端做的传感器初始化、数据读取工作，据此实现代码解耦，支持长期维护；

- 第一部分驱动函数的逻辑代码实现不难理解，一些细节函数调用的地方进去内核源码里看，结合 ai 的解释，很快能弄懂，这里不赘述；（driver/ap3216c/ap3216c.c  、driver/ap3216c/ap3216c.patch ）

- 第二部分对应的是驱动函数这边实现完后应用代码这边读 sysfs 下生成的 IIO 节点下设备文件（/sys/bus/iio/devices/iio:deviceN/in_illuminance_input）数据的实现，如上所述也是内核帮我们实现底层的 I2C 协议数据收发，我们只管数据的发、收而不用关心底层的具体实现；除此之外，把这条读 I2C 数据的路径同之前的应用直读 /dev/i2c-0 的路径结合起来，优先走驱动，驱动在 sysfs 下找不到设备的话就退到应用直读，同时这样主程序 test_camera_preview.c 中不需要修改任何代码，原因在于我们只是在 lux.c 中新增了一条读数路径的实现与选择，而与主程序无关，主程序读数时只需要调用读数接口即可；（lux.c/h）

  code -> git : 

    ```
   以上两个commit;
    ```
	```
   tag: driver-light-milestone
  ```
	
	

#  [ UI ]——26_12_12

- app: lock screen toggle in right letterbox bar、 backlight: raise minimum brightness for dark rooms、 app: settings page with governor and screen timeout、（docs: settings page, powersave drop and brightness floor）；
- 在 lcd 屏上做一些 UI 显示，就两部分：“锁”、“设置”：“锁”的作用在于使画面冻结，手指点击不触发拍照/切换分辨率，但不影响上下滑调整屏幕亮度、光感、按钮等功能；“设置”的作用在于点击后暂停画面预览，后台正常取放帧，在新界面里点击设置 “governer” 即 cpu 调频策略和 “brightness” 即屏幕亮屏时长，本质上都是对应修改文件系统相关文件完成设置，据此进一步体会到 linux “一切皆文件”的设计理念；
- app: lock screen toggle in right letterbox bar 这一部分即 “锁” 做完后板子烧坏了，表现为一开始上机接串口还能收到消息，但是板子啸叫，屏幕花屏，比较严重，评估官方送修，周期太长（超过两礼拜），于是放弃官方维修咸鱼买二手板再重新把项目拾回，中间一到两个礼拜去进行新项目“Robot platfrom”的准备工作去了，虽然没做多少工作；——反思原因：一是之前的热插拔，这类行为一定要避免！+ 之后没有重视换 lcd 和板子的接线 + 板子没做任何保护，不管是日常还是实验都应该加亚克力板保护起来，并且最好把板子和 lcd 固定住，或者分别固定住，总之不要乱扯 lcd 和板子之间的接线 + lcd 屏不是官方屏，这方面可能也有一定影响；
- “锁”的实现原理很简单，判断触摸位置 + 置全局变量 g_locked + 决定走不同分支，逻辑很简单，剩下的就是 UI 显示这些具体的东西，直接交给 ai 实现的，效果不错；
- “设置”的实现稍微复杂一些，相当于多了一层点击 “设置” 后旧预览的停止和新界面的显示，以及在新界面的各项上触摸操作选择（后续有想过再扩展为按按键也能操作选择，不过这属于锦上添花而不是必须功能，如果要做也有一定工作量虽然有 ai ；不过按按键操作选择的思路还可以进一步服务于后续 "相册" 功能，这也不是必须，但是要进一步做到“产品化”，这是最直接的思路），上层逻辑还是一样：根据触摸位置进到设置分支，之后进行新界面上选择操作的实现（修改对应文件系统下内容以完成设置（包括 “governer”：cpu 调频、“brightness” ：熄屏时间，二者设置实现略有不同，前者是直接修改文件内容，后者间接一点，和之前的 "backlight" 部分有一个关联，不过最终都是修改底层的文件内容））。此外还要考虑到设置熄屏时间后“到点熄屏”及熄屏后“唤醒”的处理等，这一部分非看一遍代码才能了解得比较清楚，自己写的话还有一段距离，主要太繁琐，思路上不难；
- 其余实验现象记录见 performance.md；
	

	 code -> git : 

    ```
     以上四个commit;
    ```
	```
	 tag: ui-settings-milestone
	```




# [ refactor and capture thread ]——26_12_14

- [ refactor: split app/display/snapshot/keys out of test program ]、 [ add my thread codes, prepare for later capture multithreading ]、 [ capture: threaded skeleton with pause/resume protocol、 docs: capture thread pause/resume 100-cycle result ]、[ capture: drain camera in a worker thread with pause/resume、docs: capture thread 100-cycle results (sleep and real camera) ] 、 [ capture: convert frames in the worker, expose capture_copy、 app: consume frames from the capture thread、 docs: record the shelved ring/pipe design、docs: v2.0 threading results and module map ]；
- 重构这一块 ai 做的，从原来的 test_camera_preview.c 测试程序里拆出 app.c（主要承载文件）、display.c（设置界面渲染文件）、keys.c （按键相关文件）、snapshot.c （捕捉一帧到内存、将一帧转成  JPG 等函数相关文件，同时服务于 “拍照” 和 “网页推流”），这样 test_camera_preview.c 中就仅保留输入参数的解析（/配置文件的解析），代码量从 1000+ 行减少到 30 行，作为测试程序而言清爽了很多；——refactor: split app/display/snapshot/keys out of test program

- 下一步是 ”线程化“ ，先根据我之前课程练习的”多线程 + 信号量条件变量“的代码，结合 ai agent 的方向的提示、需要补充的内容增加修改，再交给网页端 ai 审查，写出三版线程文件，记录在 src/thread 文件夹下，git 提交只提交了最终版和 patch 文件，学习到了”谓词“的概念了解了其重要性，另外对于线程间的通信（休眠唤醒）方式和互相配合有了进一步了解和加深的印象，但是归根结底，这些代码让我盲写我还是做不到的，也没有试，只是说能看懂，可能再过一段时间就又看不懂需要回来补了；——add my thread codes, prepare for later capture multithreading

- 练习完代码后就是用起来，也是分了几步：第一步是简单地在项目程序中用上线程间“暂停”和“恢复”的功能，这一步所做的事和练习代码的最终版几乎无区别；第二步和第三步是真正把“多线程”运用到项目中：把相机数据采集线程抽出来，在这个线程中做相机采集的那一套的假动作（DQBUF，REBUF），并沿用“暂停”、“恢复”的功能，这是第二步；接下来在第二步基础上做真正的数据处理，把 YUYV 到 RGB 转换的逻辑也写到线程里，这样原始数据的整条处理链路都从 app.c 中搬到了 capture.c 的线程函数中，之后 app.c 要数据——或是绘制 RGB，或是拍照，或是网页推流，就调用函数接口拿，拿到后 app.c 再调用之前分好层的各函数的函数接口处理，这样层次就变得非常清晰了（要注意切换分辨率要对应重新设置数据链路，于是 capture.c 中提供了 capture_resize 函数应对这种情况）。不过第三步相比第二步第一步及之前的代码来说——也即没有做线程化时的代码来说，因为线程化增加了拿锁放锁的时间消耗，所以对应就会挤压相机空闲时间段，wait 时间表现得更短。不过为了之后的双端预览等工作来说，线程化是必须的，这一额外开销也有办法压缩，所以总体一定是利大于弊的，要着眼全局来看；

- 在这个过程中对于 git 分支管理也具象化了很多：以上这几个 commit 都是在新分支 v2.0 （后改名为 refactor-threading ）上所做的提交，重构 + （简单）线程化 功能做完完成他的使命后再并回的主分支，防止改坏了影响主分支功能；

- 之所以说是简单线程化，在于 “多线程” 目前并没带来明显收益，反而额外挤压了 wait 时间，想要看到效果需要做到后续 “双端预览” 那一块或需要真正用到多线程的时候，所以目前看起来像是 “为了多线程而多线程”。况且功能也并不丰富，至少可以改进的地方有：

  - **槽状态机**

    ```
    FREE ──采集选中──▶ WRITING ──转换完──▶ READY ──take──▶ BUSY ──release──▶ FREE
    ```

    **丢旧保新**：没有 FREE 时，挤掉 seq 最小的 READY 帧（`dropped++`），写入新帧；三格全 BUSY/WRITING 时直接丢这一帧。主线程 `capture_take()` 永远取 seq 最大的 READY，所以画面不会越放越旧。

    **wake pipe**：采集线程每发布一帧写一个字节；主线程 `poll` 它，读到可读就把 pipe 读干净再取帧。pipe 两端非阻塞，写满也不会卡住采集。

-  实验结果记录见 performance.md ，相关知识见 obsidian；
  
  code -> git : 
  
    ```
     以上十个commit;
    ```
	```
	 tag: refactor-milestone
	```
	```
	 tag: thread-skeleton-milestone
	```
	```
	 tag: threading-milestone
	```




#   [ Buildroot ]——26_12_15

- driver: initialize last_jiffies to fix button debounce lockout、docs: record Buildroot bring-up, image state, and slim plan、build: ignore Buildroot image artifacts、buildroot: add rootfs overlay, kernel patch, and image config；

- 先看100ask提供的虚拟机上的SDK目录下都有什么，东西很全，Buildroot，busybox，工具链，Uboot，4-9.88 linux内核源码，很标准的目录结构，进Buildroot目录下查看，已经有很多.config文件，{且**`output/`**目录下：

  ```
  output/images/
    100ask_imx6ull-14x14.dtb   bootfs.ext4   emmc.img
    rootfs.ext4  rootfs.tar  zImage  u-boot-dtb.imx
  ```

  这说明 `Buildroot_2020.02.x` 这棵树 build 过，而且产物包括 **内核、dtb、U-Boot、bootfs、rootfs、emmc.img**，不是只有 rootfs。（关于以上各术语及各自区别联系见obsidian）}

  找出对应于我板子的（pro,emmc）（前者显然知道，后者不确定问ai跑一个命令也能知道，这里中间去了解了一些 emmc，sd，NAAD，和以前学过的FLASH，RAM等术语的概念，前后串联起来记忆更深了，看来在项目中学习知识是最快的、记忆最深的路径，因为FLASH这些之前单纯记忆的概念如果这里没再接触的话早就记忆模糊了，具体见obsidian）config 文件，在其基础上修改，这是最直接的思路，省去我们从头利用 busybox 或 Buildroot 构建 rootfs 的路径，关键在于其中.config文件太多了，有..._core_defconfig ，..._qt5_defconfig，.config，不知道其各自作用所以不知道我能用哪个，后面让 ai 看，初始判断 qt5 这个是最合适的：

  - **`core` 只是 rootfs 配置**：没有内核，也没有 U-Boot。拿它直接 `make all`，生成不了能启动的 `emmc.img`（genimage 需要 `u-boot-dtb.imx`，rootfs 里也没有 `/boot` 的内核和 dtb）；

  - **`qt5` 是官方完整流程**：内核、U-Boot、rootfs、genimage 都包含内置，手册 `6.5.2` 的例子用的就是它；

  - `.config` 是介于两者之间的东西：有内核、没有 U-Boot，包是全的。2024 年那套 `output/images` 就是用它构建的，`u-boot-dtb.imx` 是外面放进去的（或旧版本留下的）。

    **不要直接用 `core` 或 `qt5` 原样编译，也不要运行 `make clean`（会丢失预置产物并需要重编 5–6 小时）。**

  建议：

    1. **以 `qt5` defconfig 为底**，因为它把内核、U-Boot、rootfs、镜像的完整流程都配好了，踩坑最少；

    2. 新建一份自定义 defconfig

       ```
       configs/100ask_imx6ull_pro_camera_defconfig
       ```

       ，在干净输出目录 `O=output-camera`里构建：

       - 关掉 Qt5、LVGL、myir HMI 以及 core 里没有的包（用下面 `comm` 命令能精确列出差集）；
       - 保留内核和 U-Boot；

    3. **内核 dts 补丁**用 `BR2_LINUX_KERNEL_PATCH` 打进去，只保留 `lc_button / ap3216c / key pinctrl / gpio-keys disabled` 这些项目需要的，**去掉 dht11**；

    4. 自定义模块（`button_plat.ko`、`ap3216c.ko`）要针对 Buildroot 编译出的内核重新编译（手动页里也给了 `KERN_DIR=output/build/linux-origin_master`），并放进 overlay；

    5. rootfs overlay 里放 `LinuxCamera/`、`config/*.ini`、`S99camera`；

    另外需要注意：**`/boot` 在 rootfs 分区（mmcblk1p2）里**，手册明确确认了，不是独立分区；`bootfs.ext4` 是历史产物；

  

- 后面又发现：`core_defconfig` 并不是“没有内核配置”，它开头有这几行：
     ```c
      #include "100ask_imx6ull_Kernel.config"
      #include "100ask_imx6ull_Bootloaders.config"
      #include "systemV_core.config"
      #include "Core_systemFilesystem.config"
      #include "Hostutilities.config"
     ```

    也就是说，它是**一个“元配置”，真正的内容在 `configs/100ask/` 的分片里**

    后面确定链路后决定改用 core 的方案（省去用 qt5 还要处理关闭额外的包）(但是需要注意 core 仍包含 `ALSA_UTILS`、`PULSEAUDIO`、`BLUEZ_ALSA`、`GDB` 等一批与相机无关的包，后面再精简)，更改方案：

    - 用 **core defconfig** 作为基准（它本来就带内核、U-Boot、genimage 和 systemV 那套包）；

    - 不碰原 `output/`，用独立目录 `O=output-camera` 从头编译，避免 `make clean` 把 2024 年那套预置产物清掉；

    - 在自定义 defconfig 里加上：

      `BR2_LINUX_KERNEL_PATCH` 指向我们生成的 dts 补丁（从内核树加上那 84 行差异，`ap3216c`/`lc_button` 才会出现在新 dtb 里，`dht11` 那个节点先带上无妨，后面可删）；

【**于是动手**】：

- 先 diff 生成 dts 补丁：

    ```bash
    cd ~/100ask_imx6ull-sdk/Buildroot_2020.02.x

    mkdir -p board/100ask/nxp-imx6ull/linuxcamera
    diff -u \
      --label a/arch/arm/boot/dts/100ask_imx6ull-14x14.dts \
      --label b/arch/arm/boot/dts/100ask_imx6ull-14x14.dts \
      output/build/linux-origin_master/arch/arm/boot/dts/100ask_imx6ull-14x14.dts \
      ~/100ask_imx6ull-sdk/Linux-4.9.88/arch/arm/boot/dts/100ask_imx6ull-14x14.dts \
      > board/100ask/nxp-imx6ull/linuxcamera/0001-dts-lc-button-ap3216c.patch

    git -C output/build/linux-origin_master apply --check \
      "$PWD/board/100ask/nxp-imx6ull/linuxcamera/0001-dts-lc-button-ap3216c.patch" && echo PATCH_OK
    ```

- 再用独立目录加载 core 配置并挂补丁：

    ```bash
    make O=output-camera\
    100ask_imx6ull_pro_ddr512m_systemV_core_defconfig
    
    sed -i \
    's|^BR2_LINUX_KERNEL_PATCH=""|BR2_LINUX_KERNEL_PATCH="board/100ask/nxp-imx6ull/linuxcamera/0001-dts-lc-button-ap3216c.patch"|' output-camera/.config
    make O=output-camera olddefconfig
    grep '^BR2_LINUX_KERNEL_PATCH' output-camera/.config
    
     #存一份自定义配置
    make O=output-camera savedefconfig\
    BR2_DEFCONFIG=configs/100ask_imx6ull_pro_linuxcamera_defconfig
    
	```
  （命令解释见 obsidian）

 - 之后开编：
    ```bash
      nohup make O=output-camera -j"$(nproc)" > build-camera.log 2>&1 &
      tail -f build-camera.log
    ```

【**遇到一些问题**】：

- 执行到`grep "#include" > .split || true`后卡住不动——>>这行是 100ask 对 Buildroot 做的 `savedefconfig` 改造（用来处理带 `#include` 的 defconfig）在 `O=` 独立输出目录下漏传了文件名；grep 没有文件参数，就会一直等待标准输入，因此永远不会返回。——>>解决办法是用完整 `.config` 当 `defconfig` ，也能用；之后想重新加载它时，执行：
    ```bash
    make O=output-camera 100ask_imx6ull_pro_linuxcamera_defconfig
    ```

- `CMake Error at CMakeLists.txt:47 (cmake_minimum_required):  Compatibility with CMake < 3.5 has been removed from CMake.`——>>原因是 Ubuntu 里的 CMake 版本太新：CMake 4.x 移除了对 `cmake_minimum_required(VERSION < 3.5)` 的兼容，而 Buildroot 2020.02 里的旧包（libical）还在用 2.x 的写法。——>>解决办法是：

  由于**系统 `/usr/bin/cmake` 是 3.x**（Ubuntu 20.04 默认就是 3.16）（4.x 这个版本是之前因为项目 Cmakelists 的需要 pip 装的）

  让构建用系统的 cmake，不用 4.x：

    ```bash
      export PATH=/usr/bin:/bin:$PATH
      which cmake
      cmake --version          # 确认是 3.x
    ```

- 另外使用 `core` 配置时，必须手动启用 librsync（手册 6.5.1 提到过）——>>

  ```bash
  cd ~/100ask_imx6ull-sdk/Buildroot_2020.02.x
  make O=output-camera menuconfig
  ```

    在 menuconfig 中按 `/` 搜索 `LIBRSYNC`，跳到对应位置后按空格启用，退出时保存。它会在 menuconfig 里自动带上所需依赖。退出后`grep -E '^BR2_PACKAGE_LIBRSYNC=' output-camera/.config `应该输出 `BR2_PACKAGE_LIBRSYNC=y`;

【**之后等待编译完成**】（大概两到三个小时，取决于虚拟机配置）（看到`writing MBR`再检查 output-camera 目录就可以确认完成了，没自动退出的话ctrl + c手动退出）就可以烧写镜像到板子上了：

- 100ask提供了烧录工具，十分方便（对应于手册，且官网也有视频教程），把 `output-camera/images/100ask-imx6ull-pro-512d-systemv-v1.img` 和`u-boot-dtb.imx`复制到烧写工具的 `files/` 目录，改名为 `emmc.img`。启动拨码切到 USB 模式（`X X OFF ON`），接上 OTG，上电，用工具“烧写整个系统”写 EMMC。烧完后拨回 EMMC 模式（`OFF OFF ON OFF`）再上电。

- 这一次是全量构建，效果只是把我们改过的 dtb 并进了Buildroot（上电后dtb 里已经有 `lc_button`、`ap3216c@1e`、`gpio-keys`（disabled），说明 dts 补丁生效），只做了这一件事，镜像 1.5G，而如果单纯为了这个目的的话`adb push dtb /boot` 一条命令就完了，但我们走通了**全量编译**：工具链、内核、U-Boot、326 个包、rootfs、镜像。这一步是一次性的。之后加应用、加脚本、改 rootfs 都是增量的，不会再走几小时——前提是保留 `output-camera/`，不 `make clea`，所以是有价值的；

- 之后添加自己的项目文件到板子上、新增`S99camera`启动脚本，然后在 `output-camera/.config` 里把 overlay 追加进去：

    - 从当前板子拉程序、配置和模块：

      ```bash
        mkdir -p ~/lc-overlay/root/LinuxCamera/{config,driver} \
                 ~/lc-overlay/etc/init.d ~/lc-overlay/etc/network
      
        adb pull /root/LinuxCamera/test_camera_preview ~/lc-overlay/root/LinuxCamera/
        adb pull /root/LinuxCamera/config/camera.ini ~/lc-overlay/root/LinuxCamera/config/
        adb pull /root/LinuxCamera/config/lcd.ini ~/lc-overlay/root/LinuxCamera/config/
        adb pull /root/LinuxCamera/driver/button_plat.ko ~/lc-overlay/root/LinuxCamera/driver/
        adb pull /root/LinuxCamera/driver/ap3216c.ko ~/lc-overlay/root/LinuxCamera/driver/
      
        modinfo ~/lc-overlay/root/LinuxCamera/driver/button_plat.ko | grep vermagic
        modinfo ~/lc-overlay/root/LinuxCamera/driver/ap3216c.ko | grep vermagic
      ```
      
      新内核的 vermagic 是：
    
        ```
        4.9.88 SMP preempt mod_unload modversions ARMv7 p2v8
        ```
    
    - 再写 overlay：
    
        ```shell
        cat > ~/lc-overlay/etc/init.d/S99camera <<'EOF'
        #!/bin/sh
        case "$1" in
        start)
            insmod /root/LinuxCamera/driver/button_plat.ko 2>/dev/null
            insmod /root/LinuxCamera/driver/ap3216c.ko 2>/dev/null
            cd /root/LinuxCamera || exit 0
            mkdir -p images
            ./test_camera_preview >/root/camera.out 2>&1 &
            ;;
        stop)
            killall test_camera_preview 2>/dev/null
            ;;
        esac
        exit 0
        EOF
        chmod +x ~/lc-overlay/etc/init.d/S99camera
        
        cat > ~/lc-overlay/etc/network/interfaces <<'EOF'
        auto lo
        iface lo inet loopback
        
        auto eth0
        iface eth0 inet static
            address 192.168.10.50
            netmask 255.255.255.0
        EOF
        ```
    
    - 然后放进 Buildroot 树并改配置：

        ```bash
        mkdir -p board/100ask/nxp-imx6ull/linuxcamera-overlay
        cp -a ~/lc-overlay/. board/100ask/nxp-imx6ull/linuxcamera-overlay/
        
        sed -i 's|^BR2_ROOTFS_OVERLAY="board/100ask/nxp-imx6ull/rootfs-overlay/systemV"|BR2_ROOTFS_OVERLAY="board/100ask/nxp-imx6ull/rootfs-overlay/systemV board/100ask/nxp-imx6ull/linuxcamera-overlay"|' output-camera/.config
        grep '^BR2_ROOTFS_OVERLAY=' output-camera/.config
        ```
    
    - 改完执行增量构建：

        ```bash
        nohup make O=output-camera -j"$(nproc)" > build-camera.log 2>&1 &
        tail -f build-camera.log
        ```
    
        把新生成的 `output-camera/images/100ask-imx6ull-pro-512d-systemv-v1.img` 和`u-boot-dtb.imx `复制到烧写工具 `files/` 并改名为 `emmc.img`，USB 模式烧 EMMC，烧完切回 EMMC 启动；
    
    之后遇到几个问题：
    
    - **烧写失败**——把虚拟机先挂起，防止跟主机烧写程序抢串口；
    
    - **屏幕没有自动出画面**——>>相机程序没有执行权限，`adb pull` 出来的二进制默认是 `0644`，没有执行位。所以模块加载完、`cd` 完、`mkdir` 完，到启动程序这一步被系统拒绝。`camera.log` 不存在也是这个原因。——>>

        ```bash
        # 1. 给 overlay 里的程序加执行权限
        chmod +x board/100ask/nxp-imx6ull/linuxcamera-overlay/root/LinuxCamera/test_camera_preview
        
        # 4. 增量重建
        nohup make O=output-camera -j"$(nproc)" > build-camera.log 2>&1 &
        
        # 5. 编完后确认 target 里的权限也对了（Buildroot 的 rsync 会保留权限）
        ls -l output-camera/target/root/LinuxCamera/test_camera_preview
        ```
    
    - **板子网络连接有问题**——>> 接线与配置问题 ——>>
    
        ```shell
        # 看哪个口真的有链路
        for i in eth0 eth1; do
            echo -n "$i carrier="; cat /sys/class/net/$i/carrier; echo
        done
        
        # 现在是 eth1 还是 eth0 有 carrier，就用哪个；按 debug-log 应该是 eth1
        ip link set eth1 up
        ip addr add 192.168.10.50/24 dev eth1
        ip addr show eth1
        
        # 手动 ifup 现在是否成功
        /sbin/ifup -a; echo rc=$?
        ```
        
        ——>>
        
    - 读取 `carrier` 报 `Invalid argument`，是因为接口处于 DOWN 状态，此时该文件不可读，并不表示没有网卡；
    
    - `ip link set eth1 up` 报 `No such device`，但 eth1 本身存在；这是接口 `open` 失败，驱动返回 ENODEV。因此 `eth1` 没有 PHY；
    - 执行 `ip link set eth0 up` 时，内核打印出：
    
        ```
        Generic PHY 20b4000.ethernet-1:01: attached PHY driver
        ```
    
        这说明当前这个内核中，带 PHY 的接口是 eth0。旧 debug-log 中记录的 eth1，是旧内核下的结论；新内核中接口编号与 PHY 的对应关系变了。

        另外，`ifup -a` 在开机时报 `No such device`，也是因为它配置的是 `eth1`：`ifup` 先把 IP 加到了 eth1（所以后来 `ip addr add ... eth1` 报 File exists），随后 `ip link set eth1 up` 失败，接口一直处于 DOWN 状态，因此 ping 不通。——把 VM 上 overlay 中的接口改回 `eth0`：

        ```shell
        cd ~/100ask_imx6ull-sdk/Buildroot_2020.02.x
        cat > board/100ask/nxp-imx6ull/linuxcamera-overlay/etc/network/interfaces <<'EOF'
        auto lo
        iface lo inet loopback

        auto eth0
        iface eth0 inet static
            address 192.168.10.50
            netmask 255.255.255.0
        EOF
        ```

        并把网线接到板子上第二个口，即可；
    
    - **“POKY + 进度条”显示**——>> PSplash 启动后占着 `/dev/fb0`，默认画面就是 POKY 和一条进度条——>>`cat > ~/lc-overlay/etc/init.d/S99camera <<'EOF'` 中在 "insmod 后，cd 前"的位置加上`killall psplash 2>/dev/null;sleep 1`启动相机前杀掉 psplash；——>>还是不行，`S99camera` 执行的 `killall psplash` 是在系统启动最后才执行，所以开机最初的几十秒仍会显示 POKY。要彻底去掉，需要从 rcS 中删除这一行——>>
    
        修改 VM 中的 overlay：

        ```shell
        cd ~/100ask_imx6ull-sdk/Buildroot_2020.02.x
        
        grep -n psplash board/100ask/nxp-imx6ull/rootfs-overlay/systemV/etc/init.d/rcS
        
        # 把厂商 rcS 复制到我们的 overlay，删掉 psplash 那一行
        mkdir -p board/100ask/nxp-imx6ull/linuxcamera-overlay/etc/init.d
        sed '/psplash/d' board/100ask/nxp-imx6ull/rootfs-overlay/systemV/etc/init.d/rcS \
            > board/100ask/nxp-imx6ull/linuxcamera-overlay/etc/init.d/rcS
        chmod +x board/100ask/nxp-imx6ull/linuxcamera-overlay/etc/init.d/rcS
        ```

        这样，`linuxcamera-overlay` 中的 `rcS` 会覆盖厂商的 `rcS`，其他 `insmod` 内容保持不变。`S99camera` 中的 `killall psplash` 仍可保留，作为保底措施。
        
        
    
    以上修改完后重新编译：
    
    ```shell
    nohup make O=output-camera -j"$(nproc)" > build-camera.log 2>&1 &
    tail -f build-camera.log
    ```
    
    、烧镜像；
    
    
    
    - **开机前几分钟按下按键没反应**——>> Linux 内核启动时，`jiffies` 的初值不是 0，而是：`#define INITIAL_JIFFIES ((unsigned long)(unsigned int)(-300 * HZ))`，也就是大约 **5 分钟后才回绕到 0**。原驱动里每个按键的 `last_jiffies` 初始为 0，而中断处理里有：

        ```c
        if (pressed &&
            time_before(jiffies, b->last_jiffies + msecs_to_jiffies(20)))
            return IRQ_HANDLED;
        ```

        上电后的前 5 分钟内，`jiffies` 是一个接近 `ULONG_MAX` 的大数，`time_before(jiffies, 20ms)` 恒为真。于是每次按下都被当成“还在去抖窗口内”直接丢掉，中断计数正常增长，但 `input_report_key()` 一次都不会被调用。等 `jiffies` 回绕后，比较恢复正常，按键才开始响应。——>>

        - 保留按下/松开电平状态机，一次物理按下只会产生一次 press；

        - 恢复双边沿中断；

        - 唯一真正的行为修改：在 probe 时把 `last_jiffies` 初始化成当前 `jiffies`，消除 5 分钟窗口。

          然后：

        ```shell
        cd driver/button_plat
        make clean
        make KDIR=~/100ask_imx6ull-sdk/Buildroot_2020.02.x/output-camera/build/linux-origin_master \
        CROSS_COMPILE=~/100ask_imx6ull-sdk/Buildroot_2020.02.x/output-camera/host/bin/arm-buildroot-linux-gnueabihf-
        ```

          ```shell
        cd ~/100ask_imx6ull-sdk/Buildroot_2020.02.x
        cp ~/LinuxCamera/driver/button_plat/button_plat.ko \
        board/100ask/nxp-imx6ull/linuxcamera-overlay/root/LinuxCamera/driver/button_plat.ko
        
        make O=output-camera -j"$(nproc)"
          ```

          再把新生成的 `emmc.img` 和 `u-boot-dtb.imx` 放回烧写工具，重新烧录。以后每次上电，S99 会加载这个新模块。

    code -> git : 

    ```
     以上四个commit;
    ```
	```
	 tag: buildroot-image-milestone
	```




#   [ buildroot_slim ]——26_12_16

- buildroot: slim rootfs and shrink image to 134 MiB、docs: record slim image and 9.07s boot result、docs: update debug-log  for buildroot；

- 以上 [ buildroot ]  做完烧录、开机自启（关闭开机动画、按键，网络问题均已解决）没问题后，归档相关文件并提交 git ,

  ```bash
  cd ~/Desktop/LinuxCamera
  BR=~/100ask_imx6ull-sdk/Buildroot_2020.02.x
  
  mkdir -p buildroot/overlay buildroot/kernel buildroot/config
  
  # 先看会拷哪些文件，确认没有 .ko 和 test_camera_preview
  rsync -avn --exclude='*.ko' --exclude='test_camera_preview' \
    "$BR/board/100ask/nxp-imx6ull/linuxcamera-overlay/" \
    buildroot/overlay/
  
  # 列表没问题后再执行
  rsync -av --exclude='*.ko' --exclude='test_camera_preview' \
    "$BR/board/100ask/nxp-imx6ull/linuxcamera-overlay/" \
    buildroot/overlay/
  
  cp "$BR/board/100ask/nxp-imx6ull/linuxcamera/0001-dts-lc-button-ap3216c.patch" \
     buildroot/kernel/
  cp "$BR/configs/100ask_imx6ull_pro_linuxcamera_defconfig" \
     buildroot/config/
  cp "$BR/output-camera/.config" \
     buildroot/config/config.snapshot
  cp "$BR/board/100ask/nxp-imx6ull/genimage.cfg" \
     buildroot/config/
  ```

  补充两点：

  - `config.snapshot` 按原样快照，它的**内容不是 `make savedefconfig` 生成的**；当前这份 `.config` 才是绑定到 `output-camera` 的真实配置，`defconfig` 可能不是最新。
  - 这里的内核补丁是 Buildroot 的 `0001-dts-lc-button-ap3216c.patch`，不是 `driver/button_plat/lc_button.patch`，两者不要混用。

  ​	归档后的布局为：

  ```text
  buildroot/
  ├── README.md
  ├── overlay/                                  # Buildroot 打包时拷进 rootfs
  │   ├── etc/init.d/rcS
  │   ├── etc/init.d/S99camera
  │   ├── etc/network/interfaces
  │   └── root/LinuxCamera/
  │       ├── config/camera.ini
  │       ├── config/lcd.ini
  │       └── driver/                           # 目前为空
  ├── kernel/0001-dts-lc-button-ap3216c.patch
  └── config/
      ├── 100ask_imx6ull_pro_linuxcamera_defconfig
      ├── config.snapshot
      └── genimage.cfg
  ```

  布局中各文件的解释见 obsidian；

- 归档后下一步就是精简，精简前还有一些工作：

  一是在 VM 上查看体积和包分布（这里命令见 obsidian），决定精简对象；二是在板子上测量启动时间基线（当前还没有统一的计时方式，先选一个可重复的指标：**从内核启动到 `test_camera_preview` 进程创建的时间**。之后无论删除包、去掉服务还是提前 `S99camera`，都能用它作为“精简前/精简后”的对比）:

  ```bash
  pid=$(pidof test_camera_preview)
  echo "pid=$pid"
  if [ -n "$pid" ]; then
      CLK=$(getconf CLK_TCK 2>/dev/null || echo 100)
      echo "CLK_TCK=$CLK"
      awk -v hz="$CLK" '{printf "camera_start=%.2f s after kernel start\n", $22/hz}' /proc/$pid/stat
  fi
  ```

  `/proc/<pid>/stat` 第 22 项是进程的 `starttime`，单位为 clock ticks，默认按 100 ticks/s 计算；ARM 上通常如此。这个数不含 U-Boot，也不含相机进程启动后到第一帧的时间，但正好覆盖我们要优化的 rootfs、服务和启动顺序这一段；（代码段解释见 obsidian）

- 运行以上命令确认精简对象后（交给 ai 大人给我做的判断）就开始精简：

	```bash
	cd ~/100ask_imx6ull-sdk/Buildroot_2020.02.x
	
  # 确认 output-lite 还不存在；
  if [ -d output-lite ]; then echo "output-lite exists, STOP"; else echo "output-lite not present"; fi
	
  # 用当前已同步的 defconfig 初始化新的 O= 目录
  make O=output-lite 100ask_imx6ull_pro_linuxcamera_defconfig
	
  # 在 menuconfig 里关包；先不 make -j
  make O=output-lite menuconfig
	```

	 menuconfig 里按符号名搜索即可（按 / 输入符号名）；需要关闭的清单如下:
  
  ```text
  图形/GL
  BR2_PACKAGE_MESA3D
  BR2_PACKAGE_LLVM
  BR2_PACKAGE_LIBDRM（如果关掉 Mesa 后它还是 y，就一起关）
  
  音频
  BR2_PACKAGE_PULSEAUDIO
  BR2_PACKAGE_ALSA_LIB
  BR2_PACKAGE_ALSA_UTILS
  BR2_PACKAGE_BLUEZ_ALSA
  
  蓝牙/无线/拨号
  BR2_PACKAGE_BLUEZ5_UTILS
  BR2_PACKAGE_BLUEZ_TOOLS
  BR2_PACKAGE_WPA_SUPPLICANT
  BR2_PACKAGE_IW
  BR2_PACKAGE_WIRELESS_TOOLS
  BR2_PACKAGE_PPPD
  
  非相机应用
  BR2_PACKAGE_SWUPDATE
  BR2_PACKAGE_LIBRSYNC
  BR2_PACKAGE_MOSQUITTO
  BR2_PACKAGE_MJPG_STREAMER
  
  调试/测试工具
  保留 BR2_PACKAGE_GDB 和 BR2_PACKAGE_GDB_SERVER（gdbserver 还要用），只关：
  BR2_PACKAGE_GDB_DEBUGGER
  BR2_PACKAGE_GDB_TUI（如果还开着）
  BR2_PACKAGE_STRACE
  BR2_PACKAGE_TCPDUMP
  BR2_PACKAGE_IPERF3
  BR2_PACKAGE_BMON
  BR2_PACKAGE_IOSTAT
  BR2_PACKAGE_MII_DIAG
  BR2_PACKAGE_SPIDEV_TEST
  BR2_PACKAGE_CAN_UTILS
  BR2_PACKAGE_LINUX_TOOLS（去掉 perf/trace）
  
  系统服务和设备数据库
  BR2_PACKAGE_DBUS（先把上面依赖它的包关掉，再关它；）
  BR2_PACKAGE_EUDEV_ENABLE_HWDB（保留 eudev 本身，只关闭 hwdb）
  先保留：OPENSSH、telnet、gdbserver、eudev 本身、BusyBox、glibc、E2FSPROGS、I2C_TOOLS、网络初始化脚本。OPKG、GNUPG2、JPEG、LVGL 示例文件先不在此轮处理。
  
  如果某个选项因为还被其他包选中而暂时关不掉，不要强行改 .config，先保存退出即可；依赖关系在 menuconfig 里是分层的，可能要先关闭上层包，再重新进入 menuconfig。先不要开始 make O=output-lite -j...。
  ```

- 精简后就开始构建：

  ```bash
  cd ~/100ask_imx6ull-sdk/Buildroot_2020.02.x
  
  make O=output-lite -j"$(nproc)" > build-lite.log 2>&1
  echo "make exit=$?"
  tail -40 build-lite.log
  ```

  同样需要注意 CMake 版本等问题，这里不赘述，编译过程中遇到报错就解决后再重试编译，不会从头开始；

  编译结束后，运行：

  ```bash
  du -sh output-lite/target
  du -sh output-lite/images/*
  ls -l output-lite/target/etc/init.d/
  ```

  查看空间占用并结合之前的分区情况决定精简后分区方案（同样是交给 ai 制定方案）：

  - **设置 rootfs.ext2 为 128M**

      `target` 现在只有 67M，128M 给 ext4 元数据和 5% 保留块留了足够余量；后面删掉厂商 LVGL 文件后还可以再评估缩小。

      ```bash
      make O=output-lite menuconfig
      ```

      在 menuconfig 里搜索 `BR2_TARGET_ROOTFS_EXT2_SIZE`，把 `500M` 改成 `128M`，保存退出。**不要运行 `make savedefconfig`。**

  - **修改 genimage 分区大小**

      ```bash
      board/100ask/nxp-imx6ull/genimage.cfg
      ```

      只改这两处大小：

      ```diff
        partition rootfs-1 {
            partition-type = 0x83
            bootable = "yes"
      -     size = 1000M
      +     size = 4M
        }
        partition rootfs-2 {
            partition-type = 0x83
            bootable = "yes"
            image = "rootfs.ext4"
      -     size = 1500M
      +     size = 128M
        }
      ```

      `u-boot` 的 offset 不要动，分区顺序不要动，`userdate` 这轮先保持 500M。p1 只缩不删，目的就是让 `rootfs-2` 仍然是 **第 2 个分区**。

  - **重新生成镜像**

      ```bash
      make O=output-lite -j"$(nproc)" > build-lite-2.log 2>&1
      echo "make exit=$?"
      tail -30 build-lite-2.log
      ```

  正常情况下这次只会重新生成 `rootfs.ext2`、`rootfs.tar` 和最终镜像，不会重新编译工具链和包；

  之后烧写、上板，运行：

  ```bash
  pid=$(pidof test_camera_preview)
  CLK=$(getconf CLK_TCK 2>/dev/null || echo 100)
  echo "pid=$pid CLK_TCK=$CLK"
  awk -v hz="$CLK" '{printf "camera_start=%.2f s after kernel start\n", $22/hz}' /proc/$pid/stat
  ```

  记录精简后启动耗时，写入文档（这里第一次上电耗时稍大（20s），之后会小很多（9s））；

  code -> git : 

  ```
   以上三个commit;
  ```
  ```
   tag: buildroot-slim-milestone
  ```



#  [ watchdog ]——26_12_17

- watchdog: arm imx2-wdt from application、 docs: record watchdog verification；

- 看门狗的概念之前学过，逻辑都清楚、硬件上也有所理解，不过没用过，但总体而言这里的工作进展的很顺利；

- ai 帮助实现，先确定 “应用内喂狗，退出时不做 magic close” 的策略，之后直接写代码实现，测试文件简单测试、测试没问题合到 test_camera_preview 里，测试、没问题再烧到镜像里，测试、同样没问题：按 `kill -9 $(pidof test_camera_preview)`异常退出引发一分钟（看门狗超时时间默认标准，具体取决于不同硬件驱动初始化值和应用端覆盖设置）内板子 reboot，正常预览或  /stream 超过 2 倍 timeout，确认不复位，另外，app.c 中有

      const char *watchdog_env = getenv("CAMERA_WATCHDOG");
      
        if (watchdog_env != NULL && strcmp(watchdog_env, "0") == 0) {
            LOG_INFO("watchdog: disabled by CAMERA_WATCHDOG=0");
        } else if (watchdog_open(&wd, "/dev/watchdog") < 0) {
            LOG_WARN("watchdog: continue without it");
        }

  设置环境变量的逻辑，因此调试时如果需要停掉进程而不复位，可以手动用： `CAMERA_WATCHDOG=0 ./test_camera_preview` 运行；

- 这一块具体的解释，包括但不限于应用看门狗背后的驱动对应的实现、一些注意事项、本项目中看门狗的其他应用策略（我们这里只是选择的较为简单、相对最高效的一种）等见 obsidian，源码见`Linux-4.9.88\drivers\watchdog\watchdog_dev.c `文件结合着看；

	 code -> git : 

  ```
   以上两个commit;
  ```
  ```
   tag: watchdog-milestone
  ```