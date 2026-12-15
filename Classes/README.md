# Classes/ —— 表现层（cocos2d-x 3.17.2）

> 这一层**只能单向依赖** Core（`m3core`），不允许反向。Core 不得 include 任何 cocos2d 头文件。

| 目录 | 职责 | 关键点（面试会问） |
| --- | --- | --- |
| `App/` | `AppDelegate`、`GameScene`、`LoadingScene` | 启动流程、`setDesignResolutionSize`、`GLView` 创建 |
| `View/` | `BoardView`、`PieceView`、`HudLayer`、`AnimStateMachine` | 触摸命中换算、坐标换算、动画可打断、状态机 |
| `Fx/` | `ParticlePool`、`SoundMgr`、`ScreenShake` | 粒子复用、音效并发上限 |
| `Net/` | `ApiClient`、`RankService` | 超时/重试/幂等、断线重连、防重复计分 |
| `Util/` | `ObjectPool`、`EventBus`、`Logger`、`FrameProfiler` | 池化回收清状态、事件解绑防悬空回调 |

**约定**

1. `View` 只消费 `m3::MoveReport` 和坐标列表，不持有 `Board` 内部指针；
2. 逻辑用 `m3::GameSession` 结算，**不要**用 `Action` 驱动规则；
3. 创建节点优先走对象池；
4. 每个模块进代码前，先在此目录放一页 `<模块名>.design.md`（模板见 `docs/design/board-core.md`）。

**状态**：`App/AppDelegate` 与 `View/BoardView` 已实现（色块占位棋盘 + 点击交换 + **逐轮连锁动画**），Win32/Debug 编译通过。
棋盘动画消费 `m3::MoveReport::steps`（每轮的 clearedCells / falls / spawns），棋子节点与闪白节点走 `m3::ObjectPool` 复用（`include/m3/util/object_pool.h`）。
`Fx/` / `Net/` 尚未开始；`Util/` 里 EventBus / Logger / FrameProfiler 待做。
