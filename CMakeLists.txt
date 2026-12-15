cmake_minimum_required(VERSION 3.16)

project(match3_demo LANGUAGES CXX)

# ---------------------------------------------------------------------------
# 顶层 CMake 只负责「引擎无关的 Core 层」：纯 C++ 静态库 + 自测。
# 引擎接入（cocos2d-x 3.17.2 表现层）等源码就位后再加一个 engine 目标，
# 见 docs/toolchain-setup.md。Core 不 include 任何 cocos2d 头文件。
# ---------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

if(MSVC)
    set(M3_WARNINGS /W4 /utf-8)
else()
    set(M3_WARNINGS -Wall -Wextra -Wpedantic)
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
    # TODO(Phase 1)：引擎表现层目标（Classes/App · View · Fx · Net · Util）接在这里
    # add_subdirectory(engine)
else()
    message(STATUS "COCOS2DX_ROOT 未设置：只构建 m3core 与测试（不编表现层）")
endif()

# ---------------------------------------------------------------------------
# 测试框构：GoogleTest v1.15.2（官方 tag 的 tar.gz，872 KB）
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
