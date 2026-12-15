cmake_minimum_required(VERSION 3.16)

# 需要同时启用 C 与 CXX：引擎的 external 里混有 C 源文件
project(match3_demo)

if(MSVC)
    set(M3_WARNINGS /W4 /utf-8)
else()
    set(M3_WARNINGS -Wall -Wextra -Wpedantic)
endif()

# ---------------------------------------------------------------------------
# 引擎路径：仓库里一律不写死本机路径。
# 解析顺序：-DCOCOS2DX_ROOT=<path>  →  环境变量 COCOS2DX_ROOT  →  未设置则跳过引擎目标。
# 未设置时只构建 Core 层 + GoogleTest，clone 下来即可直接跑。
# ---------------------------------------------------------------------------
set(COCOS2DX_ROOT "" CACHE PATH "cocos2d-x 源码根目录（也可用环境变量 COCOS2DX_ROOT）")
if(NOT COCOS2DX_ROOT AND DEFINED ENV{COCOS2DX_ROOT})
    set(COCOS2DX_ROOT "$ENV{COCOS2DX_ROOT}")
endif()

if(COCOS2DX_ROOT)
    if(NOT EXISTS "${COCOS2DX_ROOT}/cocos/2d/CCNode.h")
        message(FATAL_ERROR "COCOS2DX_ROOT=${COCOS2DX_ROOT} 看起来不是 cocos2d-x 3.17.2 源码目录")
    endif()
    message(STATUS "cocos2d-x root: ${COCOS2DX_ROOT}")

    # 跟官方模板一致：引入引擎的 CMake 模块，再把引擎源码作为子目录一起构建。
    # 注意：include(CocosBuildSet) 会把 CMAKE_CXX_STANDARD 重置为 11（引擎口径），
    # 所以下面会再改回 14 给我们的 Core 层用。
    set(COCOS2DX_ROOT_PATH "${COCOS2DX_ROOT}")
    set(CMAKE_MODULE_PATH "${COCOS2DX_ROOT_PATH}/cmake/Modules")
    include(CocosBuildSet)
    add_subdirectory("${COCOS2DX_ROOT_PATH}/cocos" "${ENGINE_BINARY_PATH}/cocos/core")
else()
    message(STATUS "COCOS2DX_ROOT 未设置：只构建 m3core 与测试（不编表现层）")
endif()

# ---------------------------------------------------------------------------
# Core 层：引擎无关的纯 C++ 静态库（可单测，也可搬到服务端复算分数）
# C++14：Core 用到聚合初始化 + 默认成员初始化器（C++11 不支持）
# ---------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

add_library(m3core STATIC
    src/core/board.cpp
    src/core/board_fill.cpp
    src/core/match_finder.cpp
    src/core/gravity_resolver.cpp
    src/core/deadlock_detector.cpp
    src/core/game_session.cpp
)

target_include_directories(m3core PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_compile_options(m3core PRIVATE ${M3_WARNINGS})

# ---------------------------------------------------------------------------
# 测试框架：GoogleTest v1.15.2（官方 tag 的 tar.gz，872 KB）
# 首次 configure 时由 FetchContent 下载到 build/_deps，不进仓库。
#
# 直连 GitHub 在国内常被卡住，因此：先把 GitHub 加速镜像放前面，官方地址做回退；
# 用 URL_HASH 保证拿到的是官方包（内容校验，镜像不可信也不影响）。
# 如你没镜像/想换地址，可自行覆盖：
#   cmake -S . -B build -DM3_GTEST_URL="<你的完整 tar.gz 地址或本地路径>"
# ---------------------------------------------------------------------------
include(FetchContent)

set(M3_GTEST_SHA256 "7b42b4d6ed48810c5362c265a17faebe90dc2373c885e5216439d37927f02926")
if(NOT DEFINED M3_GTEST_URL)
    set(M3_GTEST_URL
        "https://ghfast.top/https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz"
        "https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz"
    )
endif()

FetchContent_Declare(
    googletest
    URL ${M3_GTEST_URL}
    URL_HASH SHA256=${M3_GTEST_SHA256}
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
# MSVC：让 gtest 用动态 CRT（/MD /MDd），避免与我们默认编译选项不一致
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

enable_testing()
add_subdirectory(test)

# ---------------------------------------------------------------------------
# 表现层（仅当 COCOS2DX_ROOT 可用时构建）
# Win32 第三方预编译库只有 x86 → 需要 -A Win32 配置
# ---------------------------------------------------------------------------
if(COCOS2DX_ROOT)
    set(APP_NAME match3_demo)

    set(GAME_SOURCES
        Classes/App/AppDelegate.cpp
        Classes/View/BoardView.cpp
        proj.win32/main.cpp
    )
    set(GAME_HEADERS
        Classes/App/AppDelegate.h
        Classes/View/BoardView.h
    )

    add_executable(${APP_NAME} ${GAME_SOURCES} ${GAME_HEADERS})
    target_link_libraries(${APP_NAME} PRIVATE cocos2d m3core)
    target_include_directories(${APP_NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Classes
        ${COCOS2DX_ROOT_PATH}/cocos/audio/include
    )
    # 表现层直接 include 引擎头文件，不开 /W4，避免引擎头文件的警告淹没自己的代码；
    # 但 /utf-8 必须加：源文件是 UTF-8 带中文注释，系统代码页 936 下会报 C4819，
    # 且 MSVC 会把紧跟的代码吞进注释（踩过：WIN32_LEAN_AND_MEAN 被吃掉 → winsock 重定义）
    if(MSVC)
        target_compile_options(${APP_NAME} PRIVATE /utf-8)
    endif()
    setup_cocos_app_config(${APP_NAME})

    if(WINDOWS)
        cocos_copy_target_dll(${APP_NAME})
        cocos_copy_target_res(${APP_NAME}
            COPY_TO "$<TARGET_FILE_DIR:${APP_NAME}>/Resources"
            FOLDERS "${CMAKE_CURRENT_SOURCE_DIR}/Resources"
        )
    endif()
endif()
