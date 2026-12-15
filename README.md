# match3_demo —— Cocos2d-x 3.17.2 三消休闲游戏（校招 C++ 客户端作品）

面向「C++ 客户端 / Cocos2d-x 引擎」校招岗位的个人项目：**玩法规模很小（三消 + 关卡），
但按正式项目的工程方法来组织**——核心规则层脱离引擎可单测、可服务端复算；表现层做对象池 /
合批 / 内存治理；并提供设计文档、接口文档与性能优化报告。

> 当前状态：**Phase 4（性能优化 + 引擎实验）已完成**（Win32/Debug）。已有：Core 规则层 + 逐轮轨迹、37 个 GoogleTest 用例、
> 图集 `Sprite` 棋盘 + 逐轮连锁动画 + 对象池 + 音效/BGM；棋子共享 `pieces.png` 图集后 **DrawCall 69 → 6**；
> 引擎 `CCLabel.cpp` 系统字体纹理缓存补丁用自带微基准（`M3_BENCH=1`）实测**无收益已回退**，过程记入 `engine-patches/` 与性能报告。
> 尚未做：存档、联网、Android。

---

## 1. JD 要求 ↔ 本项目对应产出

| 岗位职责 / 要求 | 本项目中的对应物 | 状态 |
| --- | --- | --- |
| C++ + cocos2d-x 开发休闲手游 | 三消玩法（交换 / 连锁 / 死局重排 / 步数 / 计分） | Core ✅ / View ✅（色块占位 + 逐轮连锁动画 + 对象池） |
| 研究、优化 cocos2d-x 引擎 | 读引擎渲染批处理机制 → 共享图集自动合批（DrawCall 69→6）；另尝试 1 处引擎源码补丁（系统字体纹理缓存），微基准实测无收益已回退 | ✅+实验记录 |
| iOS/Android 设计与实现、**编写接口文档** | `docs/api/core-api.md` | ✅ 模板已写 |
| 独立完成子系统/模块设计、**编写设计文档** | `docs/design/board-core.md` | ✅ |
| 保证系统可用性与稳定性 | 非法输入不改变状态、安全阀、确定性 RNG、断言边界 | ✅ |
| 优化游戏性能与交互体验 | `docs/perf/optimization-report.md`（基线：DrawCall 69→6，其余待填） | 🟡 进行中 |

---

## 2. 架构（数据与表现分离）

```
        ┌──────────────────────────────────────────────┐
        │  Classes/  (cocos2d-x 3.17.2 表现层, C++)      │
        │  App · View · Fx · Net · Util                │  依赖 cocos2d
        └───────────────┬──────────────────────────────┘
                        │  只通过 MoveReport / 坐标数据 单向通信
        ┌───────────────▼──────────────────────────────┐
        │  m3core (include/m3 + src/core, 纯 C++)       │  零引擎依赖
        │  Board · MatchFinder · GravityResolver        │  可单测 / 可搬服务端
        │  DeadlockDetector · GameSession · BoardRng    │  复算分数防作弊
        └──────────────────────────────────────────────┘
```

**硬约束（面试必讲）**

1. `include/m3/**`、`src/core/**` 里 **不允许** `#include "cocos2d.h"`；
2. 表现层不持有 `Board` 内部指针，只消费 `MoveReport` 与坐标列表；
3. 客户端与服务端共用同一份 Core：同 `seed` + 同操作序列 ⇒ 同分数（防作弊）；
4. 规则层不抛异常、不做 IO、不用全局状态与单例。

---

## 3. 目录结构

```
CMakeLists.txt              顶层：只构建 m3core 静态库 + GoogleTest 自测（不依赖引擎）
include/m3/core/            Core 层公开头文件（接口契约）
include/m3/util/           object_pool.h（对象池，纯 C++）
src/core/                   Core 层实现
test/                       GoogleTest 用例，按模块一个文件
  test_support.h              夹具（loadBoard / hasEmpty / makeDeadlockBoard）
  test_board.cpp              Board 存取、交换、边界
  test_match_finder.cpp       匹配查找
  test_gravity_resolver.cpp   下落与补充（含轨迹轨迹校验）
  test_board_fill.cpp         拒绝式填充 / 匹配修复
  test_deadlock_detector.cpp  死局检测 / 重洗
  test_game_session.cpp       对局规则、逐轮轨迹不变量、可复现性
  test_object_pool.cpp        ObjectPool 复用/重置/销毁
Classes/
  App/                      AppDelegate / GameScene / LoadingScene
  View/                     BoardView / PieceView / HudLayer / 动画状态机
  Fx/                       ParticlePool / SoundMgr / ScreenShake
  Net/                      ApiClient（超时/重试/幂等）/ RankService
  Util/                     ObjectPool / EventBus / Logger / FrameProfiler
Resources/                  图集、字体、音效、关卡 JSON（当前资源均由 `tools/gen_assets.ps1` 程序生成，无版权问题）
proj.win32/                 Windows 工程（cocos2d-x 3.17.2 生成）
engine-patches/             对引擎源码的补丁记录（0001 已实测无收益回退，见其 README）
tools/                      gen_assets.ps1（生成图集与音频）
docs/
  architecture.md           架构与分层规则
  toolchain-setup.md        环境现状 + 3.17.2 接入步骤
  design/board-core.md      Board 子系统设计文档
  api/core-api.md           Core 层接口文档
  perf/optimization-report.md  性能优化报告（待填数据）
  interview/qa.md           面试高频问题答案要点
```

---

## 4. 构建与自测

```powershell
# VS2022 生成器（本机路径示例）
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

测试框构：**GoogleTest v1.15.2**，由 CMake `FetchContent` 在首次 configure 时下载（约 0.9 MB 到
`build/_deps`，不进仓库）。直连 GitHub 可能被卡，所以 CMakeLists 里优先用 GitHub 加速镜像、
官方地址回退，并用 `URL_HASH SHA256` 校验内容；需要换地址时：`-DM3_GTEST_URL="<地址>"`。

跑单个测试：`build\test\Debug\m3core_test.exe --gtest_filter=GameSessionTest.*`

### 带引擎表现层（Win32，仅当设置了 COCOS2DX_ROOT）

```powershell
# 仅当前会话生效，不改系统环境变量
$env:COCOS2DX_ROOT = '<cocos2d-x 3.17.2 源码目录>'
# 必须 -A Win32：第三方预编译库只有 x86；CMake 4.x 需带 POLICY 兼容参数
cmake -S . -B build -G "Visual Studio 17 2022" -A Win32 "-DCMAKE_POLICY_VERSION_MINIMUM=3.5"
cmake --build build --config Debug --target match3_demo
# 产物：build/bin/match3_demo/Debug/match3_demo.exe（首次会把引擎源码一起编，约 5~15 分钟）
```

微基准（用于验证/否决引擎优化，结果写 exe 同目录 `bench_result.txt`）：

```powershell
$env:COCOS2DX_ROOT = '<引擎目录>'
$env:M3_BENCH = '1'
Start-Process build\bin\match3_demo\Debug\match3_demo.exe -WorkingDirectory build\bin\match3_demo\Debug -Wait
Get-Content build\bin\match3_demo\Debug\bench_result.txt
```

> 按项目约定：**未经许可不编译 / 不跑测试**。上面的命令等你确认后再执行。

---

## 5. 性能目标（数据待测，测完回填 `docs/perf/optimization-report.md`）

| 指标 | 目标 | 实测（优化前） | 实测（优化后） |
| --- | --- | --- | --- |
| 帧率（中低端 Android） | 稳定 60 FPS | — | — |
| DrawCall | < 15 | — | — |
| 内存峰值 | < 120 MB | — | — |
| 首屏加载 | < 2 s | — | — |
| 安装包体 | < 30 MB | — | — |

---

## 6. 文档索引

- 架构与分层：`docs/architecture.md`
- 环境与引擎接入：`docs/toolchain-setup.md`
- 模块设计：`docs/design/board-core.md`
- 接口文档：`docs/api/core-api.md`
- 性能报告：`docs/perf/optimization-report.md`
- 面试准备：`docs/interview/qa.md`
