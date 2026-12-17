cmake_minimum_required(VERSION 3.16)
project(camera VERSION 0.1.0 LANGUAGES C)

find_package(Threads REQUIRED)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Debug/Release/RelWithDebInfo" FORCE)
endif()

# ---------- 第三方 inih ----------
add_library(inih STATIC
    third_party/inih/ini.c
)
target_include_directories(inih PUBLIC
    third_party/inih
)

# ---------- 自己的核心库 ----------
add_library(camera_core STATIC
    src/config.c
    src/log.c
    src/lcd.c
    src/yuyv.c
    src/camera.c
    src/osd.c
    src/touch.c
    src/http.c
    src/backlight.c   # 修改：背光
    src/lux.c         # 修改：光感
    src/autolight.c   # 修改：自动亮度策略
    src/settings.c    # 修改：设置页
    src/app.c         # 修改：v2.0 拆分，应用主体
    src/display.c     # 修改：v2.0 拆分，预览上屏
    src/snapshot.c    # 修改：v2.0 拆分，拍照
    src/keys.c        # 修改：v2.0 拆分，按键
    src/capture.c     # 修改：v2.0 线程化，采集线程骨架
    src/watchdog.c    # v2.0 看门狗
)
target_include_directories(camera_core PUBLIC
    include
)
target_compile_options(camera_core PRIVATE
    -Wall -Wextra
)
target_compile_definitions(camera_core PUBLIC
    _POSIX_C_SOURCE=200809L
)
target_link_libraries(camera_core PRIVATE
    inih
)
target_link_libraries(camera_core PUBLIC
    Threads::Threads
)

# ---------- 正式程序 ----------
add_executable(camera
    src/main.c
)
target_compile_options(camera PRIVATE
    -Wall -Wextra
)
target_link_libraries(camera PRIVATE
    camera_core
)

# ---------- V4L2 测试 ----------
add_executable(test_Get_images
    tests/manual/test_Get_images.c
)
target_compile_options(test_Get_images PRIVATE
    -Wall -Wextra
)

target_link_libraries(test_Get_images PRIVATE
    camera_core
)

# --------- lcd 测试 -----------
add_executable(test_Draw_region
     tests/manual/test_Draw_region.c
)
target_compile_options(test_Draw_region PRIVATE
    -Wall -Wextra
)

target_link_libraries(test_Draw_region PRIVATE
    camera_core
)

# ---------- YUYV Trans 测试 ----------
add_executable(test_Trans_YUYV
    tests/manual/test_Trans_YUYV.c
)
target_compile_options(test_Trans_YUYV PRIVATE
    -Wall -Wextra
)

target_link_libraries(test_Trans_YUYV PRIVATE
    camera_core
)

# --------- camera preview 测试 -----------
add_executable(test_camera_preview
    tests/manual/test_camera_preview.c
)
target_compile_options(test_camera_preview PRIVATE
    -Wall -Wextra
)

target_link_libraries(test_camera_preview PRIVATE
    camera_core
)

# --------- 配置模块的独立测试 -----------
add_executable(config_test
    tests/unit/config_test.c
)
target_link_libraries(config_test PRIVATE
    camera_core
)

# --------- 看门狗模块的独立测试 -----------
add_executable(watchdog_test
    tests/unit/watchdog_test.c
)
target_compile_options(watchdog_test PRIVATE
    -Wall -Wextra
)
target_link_libraries(watchdog_test PRIVATE
    camera_core
)

# --------- 光感直读的小测试 -----------
add_executable(test_lux
    tests/manual/test_lux.c
)
target_compile_options(test_lux PRIVATE
    -Wall -Wextra
)
target_link_libraries(test_lux PRIVATE
    camera_core
)

# --------- 采集线程骨架的测试（v2.0） -----------
add_executable(test_capture
    tests/manual/test_capture.c
)
target_compile_options(test_capture PRIVATE
    -Wall -Wextra
)
target_link_libraries(test_capture PRIVATE
    camera_core
)

# ---------- 安装 ----------
install(TARGETS camera
    RUNTIME DESTINATION bin
)
install(FILES config/camera.ini
    DESTINATION etc/camera
)
install(FILES config/lcd.ini
	DESTINATION etc/lcd
)
install(FILES config/trans.ini
	DESTINATION etc/trans
)
