# 架构说明

## 1. 分层与依赖方向

```
App ──> View ──> (消费数据)           ┐
       View ──> Fx / Util            ├─ 依赖 cocos2d.h
       Net  ──> Util                 ┘

View / Game / Net ──> m3core（纯 C++，单向依赖）
```

**规则**

| 规则 | 原因 |
| --- | --- |
| `src/core/**` 不得 include 任何 cocos2d 头文件 | 能脱离引擎单测；能把同一份逻辑搬到服务端复算 |
| 表现层只读 `MoveReport` / 坐标，不读写 `Board` 内部 | 表现层随时可换（换引擎 / 补 UI）不影响规则 |
| 规则层不做 IO、不抛异常、不用全局状态与单例 | 可复现、可测、可多局并存 |
| 随机数只来自 `BoardRng(seed)` | 同 seed 同操作 ⇒ 同结果（单测可复现 / 服务端可验分） |
| 渲染对象一律经 `Util/ObjectPool` 获取与回收 | 减少 create/remove 带来的分配与 GC 抖动 |

## 2. 一帧内的数据流

```
玩家触摸 (View)
   → 推断出一次相邻交换 Coord a, b
   → GameSession::trySwap(a, b)                 [Core, 纯数据结算]
   → 返回 MoveReport { steps[], clearedCount, gainedScore, reshuffled }
   → View 逐轮演出每个 ClearStep：
        clearedCells → 闪白 + 回收棋子节点
        falls(from→to) → 已有节点 MoveTo 目标格
        spawns → 从对象池取新节点，从棋盘上方掉入
        每轮结束：弹出本轮得分 / COMBO
   → 全部轮次结束后：HudLayer 刷新分数 / 步数；判断 isWin / isOutOfMoves
   → ChapterFlow 决定：下一关 / 失败重试
```

Core 只产出**数据**（每轮消掉的格子、新生成格子的坐标），不产生任何 `Node` / `Action` 对象。
好处：Core 的运行结果与帧率、动画时长完全解耦，单测里可以一次性跑完整局。

## 3. 为什么不用 `Action` 驱动游戏逻辑

- `Action` 由 `Scheduler` 每帧 `step`，逻辑正确性依赖帧率与动画时长；
- `Action` 难以中断 / 难以回滚，异常路径（断线、切后台、暂停）不好写；
- 逻辑放 Core 才能单测与服务端复算。

**结论**：`Action` 只用于「纯表现」的短动画；带状态含义的流程（消除→下落→补充→连锁）
由 Core 算完再交给 View 播，View 侧用自写状态机 + 时间累加驱动（见 `View/AnimStateMachine`）。

## 4. 代码规范

- C++14（与 cocos2d-x 3.17.2 默认工具链兼容，不用 C++17/20 特性）；
- 命名：`PascalCase` 类型，`camelCase` 方法，`snake_case_` 私有成员，`kConstant` 常量；
- 头文件 `#pragma once`，只 include 必需头文件（前置声明优先）；
- 参数能 `const&` 就 `const&`；不返回裸 `new` 出来的对象；
- 断言只用于「程序员写错了」（如越界访问）；用户输入错误用返回值表达（`report.valid = false`）；
- 每个 `Classes/` 模块必须自带 1 页设计说明（模板见 `docs/design/board-core.md`）。

## 5. 待补模块（Phase 1+）

| 模块 | 职责 | 关键点 |
| --- | --- | --- |
| `View/BoardView` | 棋盘渲染、触摸命中换算 | 坐标换算支持多分辨率与安全区 |
| `View/AnimStateMachine` | 消除/下落/回退动画编排 | 可打断、暂停恢复（切后台） |
| `Util/ObjectPool<T>` | 棋子节点复用 | 已实现（`include/m3/util/object_pool.h`）：工厂 retain / reset 清状态 / destroy release；带 created/reused 统计 |
| `Fx/` | 粒子、音效、轻微震屏 | 音效并发上限；粒子复用 |
| `Net/ApiClient` | 排行榜上报、超时重试、幂等 | 断线重连；重复提交不重复计分 |
| `Game/ProgressModel` | 关卡进度存档 | 原子写 + 校验 + 版本号 |
