# 工具链与 cocos2d-x 3.17.2 接入步骤

## 0. 需要的环境（版本，不含本机路径）

| 组件 | 版本 |
| --- | --- |
| MSVC | VS2022（C++ 工具链） |
| CMake | 已安装（注意：4.x 需额外传 `-DCMAKE_POLICY_VERSION_MINIMUM=3.5`，见第 2 节） |
| Python | 3.x（仅用于辅助脚本；引擎构建用 CMake，不依赖 Python） |
| cocos2d-x 源码 | tag `cocos2d-x-3.17.2`（仓库外） |
| 第三方库 | `v3-deps-158`，解压到 `<引擎目录>/external` |
| Android SDK / NDK | 可选，待办（未安装） |

> 所有本机路径都不写进仓库：统一通过 `-DCOCOS2DX_ROOT=...` 或环境变量 `COCOS2DX_ROOT` 传入。

## 1. 第一步：获取 cocos2d-x 3.17.2 源码

- 来源：GitHub `cocos2d/cocos2d-x` tag `cocos2d-x-3.17.2`（源码 tar.gz 约 73 MB，不含第三方预编译库）。
- 第三方库：`cocos2d/cocos2d-x-3rd-party-libs-bin` tag `v3-deps-158`（zip 约 134 MB），
  解压后全部内容放 `<引擎目录>/external/`，其中 `fbx-conv` 等移到 `<引擎目录>/tools/`
  （即官方 `download-deps.py` 做的事；该脚本要求 Python 2.7，环境跑不了就手工照做）。
- **下载前先确认来源与体积**（按项目约定）。
- 引擎与第三方库都放在仓库外，不要把引擎源码放进本仓库。

## 2. 第二步：用 CMake 构建（推荐，绕开老脚本）

cocos2d-x 3.17.2 支持 CMake，推荐直接用它，不依赖 `cocos console` / Python 脚本
（本机 Python 3.12 与 3.17.2 的老脚本不兼容，且老脚本需要 Python 2.7）。

**引擎路径不写进仓库**：CMakeLists 依次读 `-DCOCOS2DX_ROOT=...`、环境变量 `COCOS2DX_ROOT`，
两者都没有时只构建 Core 层与测试（表现层跳过）。

```powershell
# 仅本会话生效（不修改系统环境变量）
$env:COCOS2DX_ROOT = '<引擎目录>'
cmake -S . -B build -G "Visual Studio 17 2022" -A Win32
```

引擎侧（Win32 / x86，因为第三方预编译库只带了 win32）：

```powershell
cmake -S <引擎目录> -B <引擎目录>/build_win32 -G "Visual Studio 17 2022" -A Win32 `
      -DBUILD_TESTS=OFF "-DCMAKE_POLICY_VERSION_MINIMUM=3.5"
cmake --build <引擎目录>/build_win32 --config Release --target cocos2d
```

> 踩过的坑：CMake 4.x 已移除对 `cmake_minimum_required(<3.5)` 的兼容，而引擎 `external/` 子工程仍写旧版本号
> → 需要 `-DCMAKE_POLICY_VERSION_MINIMUM=3.5`（PowerShell 下带小数点参数必须加引号）。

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
