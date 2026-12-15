# 工具链与 cocos2d-x 3.17.2 接入步骤

## 0. 本机环境现状（2026-07 记录）

| 组件 | 现状 |
| --- | --- |
| MSVC | VS2022，安装路径 `D:\vs2022\vsualstudio` |
| MinGW | `E:\mingw64\bin\g++.exe` |
| CMake | `E:\cmake-4.2.1-windows-x86_64\bin\cmake.exe`（4.2.1） |
| Python | `D:\conda\python.exe`（3.12.7） |
| cocos2d-x 源码 | **未下载** |
| Android SDK / NDK | **未检测到**（`ANDROID_SDK_ROOT` / `ANDROID_NDK_HOME` 为空） |

## 1. 第一步：获取 cocos2d-x 3.17.2 源码

- 来源：GitHub `cocos2d/cocos2d-x` tag `cocos2d-x-3.17.2`（Release zip 约 200+ MB，含引擎与第三方库）。
- **需要你批准网络下载**（按项目约定，下载前会先确认来源与体积）。
- 建议放在仓库外，例如 `E:\cocos2d-x-3.17.2`，不要把引擎源码放进本仓库。

## 2. 第二步：用 CMake 构建（推荐，绕开老脚本）

cocos2d-x 3.17.2 支持 CMake，推荐直接用它，不依赖 `cocos console` / Python 脚本
（本机 Python 3.12 与 3.17.2 的老脚本不兼容，且老脚本需要 Python 2.7）。

流程：

1. 引擎侧先编一次 `cocos2d` 目标（Debug + Win32/x64）；
2. 本项目新增 `Classes/` 表现层与一个引擎目标（`cocos_add_executable` / 直接 `target_link_libraries` 到 `cocos2d`）；
3. `Resources/` 作为资源目录拷贝到可执行文件同目录（3.17.2 的 `cocos_add_resources` 帮助脚本可省掉这一步）。

> 注意：3.17.2 默认 C++ 标准为 C++11，本项目 Core 层用 C++14（MSVC 默认足够）；
> 若引擎构建时强制 `-std=c++11`，则把 Core 降到 C++11（不影响当前代码，`constexpr`/`auto` 已够用）。

## 3. 第三步：Android（等有设备/NDK 时再做，不阻塞简历）

- 3.17.2 官方推荐 NDK **r19c / r20b**，更高版本编译必挂；
- 需要 Android SDK + `platform-tools`/`build-tools`、JDK 8/11（Gradle 老版本）；
- 目标 ABI：`armeabi-v7a` + `arm64-v8a`（3.17.2 支持 64 位，可上架）；
- 计划产物：真机 60 FPS 录屏 + `adb dumpsys gfxinfo` / Android Studio Profiler 数据。

## 4. 待办清单

- [ ] 下载 cocos2d-x 3.17.2 源码（**需批准网络下载**）
- [ ] 编译引擎 `cocos2d` 目标，确认本机 VS2022 工具链可用
- [ ] 建 `proj.win32` + `Classes/App` 的 HelloWorld 场景，确认能跑起来
- [ ] 接入 `m3core`（`target_link_libraries(... m3core)`）
- [ ] 装 Android SDK/NDK r20b，跑真机
- [ ] 第一版性能基线测量并填入 `docs/perf/optimization-report.md`
