# match3_demo —— Cocos2d-x 3.17.2 三消小游戏（校招作品）

一个自制的三消休闲小游戏，面向 **C++ 客户端 / 游戏客户端开发** 校招岗位的作品集项目。
玩法规模不大（8×8 棋盘、三消、连锁、步数与目标分），但按正式项目的工程方式来组织：
**核心规则层与引擎彻底解耦、可单测、可服务端复算；表现层做对象池与自动合批；
美术与音频全部程序化生成（零版权问题）；性能数据可复现，并如实记录一次被数据否决的优化尝试。**

---

## 1. 亮点（都有数据或测试支撑）

| 亮点 | 说明 |
|---|---|
| **数据/表现分离** | `m3core` 纯 C++ 静态库（零引擎依赖）：棋盘、匹配、下落补充、死局检测/重排、一局状态机。可直接单测，也可搬到服务端按相同 seed 复算分数防作弊 |
| **确定性随机** | 自实现 xorshift32 + `seed`：同一 seed + 同一操作序列 ⇒ 同一棋盘与分数（可复现、可验证） |
| **逐轮连锁动画** | Core 每轮输出完整轨迹 `ClearStep{matches, clearedCells, falls, spawns, gainedScore}`；表现层逐轮演「消除闪白 → 棋子下落 → 顶部掉入 → 得分/连击提示」 |
| **对象池** | 棋子节点（`Sprite`）与闪白节点（`DrawNode`）走 `m3::ObjectPool<T>` 复用，带新建/复用统计 |
| **自动合批** | 64 枚棋子从各自 `DrawNode`（64 次 DrawCall）改为共享 `pieces.png` 图集的 `Sprite` → **DrawCall 69 → 6**（-91%），60 FPS |
| **程序化素材** | 4 帧糖果风棋子图集 + 4 个音效 + 8s 循环 BGM 全部由 `tools/gen_assets.ps1` 生成（无第三方素材/版权风险，可一键重生成） |
| **测试** | 37 个 GoogleTest 用例（Core 层 + 对象池），`ctest` 全绿；覆盖逐轮轨迹不变量、非法输入不改状态、seed 复现等 |
| **可复现微基准** | `M3_BENCH=1` 启动即跑 `Label::createWithSystemFont` 计时基准，结果写 `bench_result.txt` |
| **诚实记录取舍** | 对引擎 `CCLabel.cpp` 做过一处系统字体纹理缓存补丁，微基准实测无收益（0.016 → 0.018 ms/op）→ **已回退**，补丁与数据保留在 `engine-patches/` 与性能报告里 |

---

## 2. 架构

```
        ┌──────────────────────────────────────────────┐
        │  Classes/  (cocos2d-x 3.17.2 表现层, C++)      │
        │  App · View（BoardView）· 待补 Fx/Net/Util    │  依赖 cocos2d
        └───────────────┬──────────────────────────────┘
                        │  只消费 MoveReport（数据），不碰规则
        ┌───────────────▼──────────────────────────────┐
        │  m3core (include/m3 + src/core, 纯 C++)       │  零引擎依赖
        │  Board · MatchFinder · GravityResolver        │  可单测 / 可服务端复算
        │  DeadlockDetector · BoardFill · GameSession   │
        │  BoardRng · ObjectPool<T>（util）             │
        └──────────────────────────────────────────────┘
```

**设计约定**

1. `include/m3/**`、`src/core/**` 内不得 `#include "cocos2d.h"`；
2. 表现层不持有 `Board` 内部指针，只消费 `MoveReport` 与坐标数据；
3. 客户端与服务端共用同一份 Core：同 `seed` + 同操作序列 ⇒ 同分数（防作弊）；
4. 规则层不抛异常、不做 IO、不用全局状态与单例；用户输入错误用返回值表达。

---

## 3. 目录结构

```
CMakeLists.txt            顶层：m3core + GoogleTest 自测；可选接引擎表现层
include/m3/core/          Core 层公开头文件（接口契约）
include/m3/util/          object_pool.h
src/core/                 Core 层实现
test/                     GoogleTest 用例（按模块一个文件，共 37 例）
  test_support.h            夹具（loadBoard / hasEmpty / makeDeadlockBoard）
  test_board.cpp            Board 存取、交换、边界
  test_match_finder.cpp     匹配查找
  test_gravity_resolver.cpp 下落与补充（含轨迹校验）
  test_board_fill.cpp       拒绝式填充 / 匹配修复
  test_deadlock_detector.cpp 死局检测 / 重洗
  test_game_session.cpp     对局规则、逐轮轨迹不变量、可复现性
  test_object_pool.cpp      对象池复用 / 重置 / 销毁
Classes/
  App/                      AppDelegate（开窗、设计分辨率、基准模式入口）
  View/                     BoardView（图集棋盘、触摸交换、逐轮动画、音效/BGM）
  Fx/ Net/ Util/            规划中（见 Classes/README.md）
Resources/
  textures/pieces.png       4 帧棋子图集（程序生成）
  audio/*.wav               消除/连击/无效/通关音效 + 循环 BGM（程序生成）
  fonts/ levels/            占位
tools/gen_assets.ps1       素材生成脚本（PNG 图集 + WAV）
engine-patches/            对引擎源码的补丁记录（0001 已实测无收益回退）
proj.win32/main.cpp        Win32 入口
docs/
  architecture.md           架构与分层规则
  toolchain-setup.md        环境准备与引擎接入步骤
  design/board-core.md      Board 子系统设计文档
  api/core-api.md           Core 层接口文档
  perf/optimization-report.md  性能优化报告（基线、方法、数据、取舍）
```

---

## 4. 构建与运行

### 只编 Core 层 + 测试（不需要引擎，任何环境可跑）

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure      # 37 tests
```

### 带引擎表现层（Win32，仅当设置了 `COCOS2DX_ROOT`）

```powershell
$env:COCOS2DX_ROOT = '<cocos2d-x 3.17.2 源码目录>'      # 仅当前会话生效，仓库不写死路径
cmake -S . -B build -G "Visual Studio 17 2022" -A Win32 "-DCMAKE_POLICY_VERSION_MINIMUM=3.5"
cmake --build build --config Debug --target match3_demo
# 产物：build/bin/match3_demo/Debug/match3_demo.exe（首次会一起编引擎，约 5~15 分钟）
```

- 必须 `-A Win32`：引擎第三方预编译库只带 x86；
- CMake 4.x 需要 `CMAKE_POLICY_VERSION_MINIMUM=3.5`（引擎子工程声明了旧版本号）；
- 微基准：`$env:M3_BENCH='1'` 后启动 exe，结果写入同目录 `bench_result.txt`。

依赖说明：GoogleTest v1.15.2 由 CMake `FetchContent` 首次配置时下载（约 0.9 MB 到 `build/_deps`，sha256 校验，镜像优先、GitHub 官方回退；可用 `-DM3_GTEST_URL=` 覆盖）。

---

## 5. 性能基线与数据（Win32/Debug，450×800，引擎 Stats 面板）

| 指标 | 值 |
|---|---|
| 帧率 | 60 FPS（锁上限） |
| DrawCall (GL calls) | **6**（优化前 69） |
| GL verts | 796 |
| 正式资源体积 | 409 KB（6 个文件，全部程序生成） |
| 测试 | 37/37 ctest 通过 |

详见 `docs/perf/optimization-report.md`（含测量方法、优化条目、被数据否决的尝试与原因）。

---

## 6. 已知限制 / 下一步

- 目前只在 **Win32（Windows 桌面）** 上编译与验证；Android 真机/打包、iOS 未做；
- 存档、弱网/排行榜、多关卡 JSON 数据驱动尚未开始；
- 表现层目前只有 `BoardView` 一个场景，粒子/音效池等 `Fx` 模块按需补；
- 引擎补丁 `0001` 因实测无收益未采用（见 `engine-patches/README.md`）。
