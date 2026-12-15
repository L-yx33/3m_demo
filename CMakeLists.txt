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

enable_testing()
add_subdirectory(test)
