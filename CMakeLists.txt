cmake_minimum_required(VERSION 3.24)
project(FU_CalcDemo LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if (MSVC)
    add_compile_options(/utf-8)          # 源码含中文注释必须
endif()
if (NOT CMAKE_EXPORT_COMPILE_COMMANDS)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
endif()

# ---------------------------------------------------------------------------
# 定位并引入 FastUI（独立示例工程接入方式见 FastUI/examples/PROJECT_FORMAT.md）
# 优先级：-DFUI_DIR > 环境变量 FASTUI_DIR > 位于 FastUI 仓库内（examples/_extern/<name> 按需检出）时的 ../.. 或 ../../.. > 同级 ../FastUI
# EXCLUDE_FROM_ALL：只构建本示例实际依赖的目标
# ---------------------------------------------------------------------------
if (NOT FUI_DIR)
    if (DEFINED ENV{FASTUI_DIR})
        set(FUI_DIR "$ENV{FASTUI_DIR}")
    elseif (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../include/fui/fui.h")
        get_filename_component(FUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
    elseif (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../../include/fui/fui.h")
        get_filename_component(FUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
    else()
        get_filename_component(FUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../FastUI" ABSOLUTE)
    endif()
endif()
if (NOT EXISTS "${FUI_DIR}/include/fui/fui.h")
    message(FATAL_ERROR "FastUI not found at FUI_DIR='${FUI_DIR}'. Pass -DFUI_DIR=<FastUI source dir>")
endif()

set(FUI_BUILD_TESTS OFF)                 # 不构建 FastUI 自带测试
set(FUI_BUILD_EXAMPLES OFF)              # 不构建 FastUI 内置验证项目
set(FUI_RENDER_BACKEND "vk" CACHE STRING "FastUI render backend: vk | stub")
set(FUI_DEV_UI ON CACHE BOOL "FastUI dev mode: runtime .fui parse + hot reload")
list(APPEND CMAKE_PREFIX_PATH "${FUI_DIR}/third_party/SDL3/cmake")
find_package(SDL3 CONFIG REQUIRED)       # SDL3::SDL3 为目录作用域 imported target，这里也 find 一次供复制 dll
add_subdirectory("${FUI_DIR}" FastUI EXCLUDE_FROM_ALL)

# ---------------------------------------------------------------------------
# CalcDemo 应用（MODE 跟随 FUI_DEV_UI：dev 运行时解析 + 热重载；release 纯代码生成）
# ---------------------------------------------------------------------------
add_executable(fui_calc_demo
    src/main.cpp
    src/calc_expr.cpp
    src/calc_app.cpp
)
fui_add_ui(fui_calc_demo FUI src/calc_demo.fui STYLE src/calc_demo.fstyle)
target_include_directories(fui_calc_demo PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(fui_calc_demo PRIVATE fui_app fui::render_backend)
if (MSVC)
    target_compile_options(fui_calc_demo PRIVATE /W4 /permissive-)
endif()
if (WIN32)
    # GUI 子系统：双击/启动时不弹出黑色控制台窗口（CLI 模式通过 attach_parent_console 复用已有终端）。
    set_target_properties(fui_calc_demo PROPERTIES WIN32_EXECUTABLE TRUE)
    if (MSVC)
        target_link_options(fui_calc_demo PRIVATE /ENTRY:mainCRTStartup)
        # 延迟加载 SDL3.dll：缺失时进程仍能启动，由框架运行时自检弹窗提示而不是系统错误框。
        target_link_options(fui_calc_demo PRIVATE /DELAYLOAD:SDL3.dll)
        target_link_libraries(fui_calc_demo PRIVATE delayimp)
    endif()
endif()
add_custom_command(TARGET fui_calc_demo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:SDL3::SDL3>" "$<TARGET_FILE_DIR:fui_calc_demo>")

# ---------------------------------------------------------------------------
# 测试：同一份测试 + 控制器代码分别链接 dev / gen 生成实现（无需 OS 窗口，不链接后端）
# ---------------------------------------------------------------------------
enable_testing()

add_executable(fui_calc_demo_test_dev tests/calc_demo_test.cpp src/calc_expr.cpp src/calc_app.cpp)
fui_add_ui(fui_calc_demo_test_dev FUI src/calc_demo.fui STYLE src/calc_demo.fstyle MODE dev)
target_include_directories(fui_calc_demo_test_dev PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(fui_calc_demo_test_dev PRIVATE fui_core)
if (MSVC)
    target_compile_options(fui_calc_demo_test_dev PRIVATE /W4 /permissive-)
endif()
add_test(NAME fui_calc_demo_test_dev COMMAND fui_calc_demo_test_dev)

add_executable(fui_calc_demo_test_gen tests/calc_demo_test.cpp src/calc_expr.cpp src/calc_app.cpp)
fui_add_ui(fui_calc_demo_test_gen FUI src/calc_demo.fui STYLE src/calc_demo.fstyle MODE gen)
target_include_directories(fui_calc_demo_test_gen PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(fui_calc_demo_test_gen PRIVATE fui_core)
if (MSVC)
    target_compile_options(fui_calc_demo_test_gen PRIVATE /W4 /permissive-)
endif()
add_test(NAME fui_calc_demo_test_gen COMMAND fui_calc_demo_test_gen)
